"""Opt-in end-to-end tests for the disc menus, a native ride and the file browsers.

Build ttr and the test drivers, then set TTR_GAME_UI=1 on a machine with a GPU and a display.
Use TTR_DISC for the US disc, TTR_DISC_EU for Europe and TTR_DISC_JP for Japan.
Uses the ordinary pad input, renderer and filesystem. No savestate, injected menu
actions, extracted artwork or pre-existing profile is required.
"""
import configparser
import json
import os
import re
from pathlib import Path
import struct
import subprocess
from tempfile import TemporaryDirectory
import unittest
import wave
import zlib


ROOT = Path(__file__).resolve().parents[1]
DISC = os.environ.get("TTR_DISC")
APP = Path(os.environ.get("TTR_APP", ROOT / "build" / "ttr")).resolve()


def png_rows(data, width, height):
    """Return SDL's filtered rows for checking content and motion inside a page."""
    depth, color, compression, method, interlace = data[24:29]
    if (depth, compression, method, interlace) != (8, 0, 0, 0) or color not in (2, 6):
        raise ValueError("Unsupported screenshot format")
    offset = 8
    chunks = []
    while offset + 12 <= len(data):
        size, tag = struct.unpack_from(">I4s", data, offset)
        if tag == b"IDAT":
            chunks.append(data[offset + 8:offset + 8 + size])
        offset += size + 12
    row_bytes = width * (4 if color == 6 else 3) + 1
    pixels = zlib.decompress(b"".join(chunks))
    if len(pixels) != row_bytes * height:
        raise ValueError("Incomplete screenshot")
    return pixels, row_bytes, 4 if color == 6 else 3


def has_detail(data, width, height, half=0, side_by_side=False, rect=None):
    """Check for picture content above the lower controls without a PNG library.

    SDL writes non-interlaced 8-bit RGB(A). Even with PNG row prediction,
    a solid background has constant per-channel values or zero residuals
    across the interior. Require detail on at least 12 separate lines.
    """
    pixels, row_bytes, stride = png_rows(data, width, height)
    detail = 0
    panel_width, panel_height = (width // 2, height) if side_by_side else (width, height // 2)
    left, top = (half * panel_width, 0) if side_by_side else (0, half * panel_height)
    x0, x1 = left + panel_width // 8, left + 7 * panel_width // 8
    y0, y1 = top + panel_height // 4, top + panel_height
    if rect:
        # Reference UI coordinates are 640 x 480.
        x0, y0, x1, y1 = (v * (width if i % 2 == 0 else height) // (640 if i % 2 == 0 else 480)
                          for i, v in enumerate(rect))
    for y in range(y0, y1):
        start = y * row_bytes + 1
        row = pixels[start + stride * x0:start + stride * x1]
        if len(set(row)) >= 12:
            detail += 1
            if detail == 12:
                return True
    return False


def ticks(command):
    if command.startswith("wait"):
        return int(command[4:])
    if command.startswith(("shot:", "type:", "typefile:")):
        return 1
    if command in ("release", "enter", "delete") or "=" in command:
        return 0
    return 8


# Controller, layout, dead zone, response, mouse steering, then rumble.
# Navigation skips the strength slider when rumble is off.
TO_RUMBLE = "down," * 5
RUMBLE_OFF_TO_MODE = "down," * 6
TO_RIDING_MODE = TO_RUMBLE + "down," + RUMBLE_OFF_TO_MODE

# One ordinary timed N-1 attempt from the title screen, through Save Ghost.
N1_REPLAY = ("wait80,down,wait30,cross,wait140,shot:welcome,cross,wait130,"
             "shot:world,cross,wait120,shot:school,cross,wait150,shot:lesson1,"
             "cross,wait190,shot:quick,cross,gas=1,wait129,shot:opening1,wait211,"
             "shot:opening2,wait372,shot:ride,wait1183,gas=0,brake=1,wait353,release,"
             "wait389,shot:prize,wait194,down,wait25,cross,wait230,right,right,right,"
             "right,right,wait55,cross,wait210,cross,wait115,cross,wait131,start,"
             "wait120,cross,wait245,shot:file,cross,wait162,shot:browser")
EU_DISC = os.environ.get("TTR_DISC_EU")
JP_DISC = os.environ.get("TTR_DISC_JP")
REGIONAL_DISCS = ((EU_DISC, "SCES-53372", "uk"), (JP_DISC, "SCPS-15105", "jp"))


class GameHarness:
    disc = DISC

    def setUp(self):
        self.menu_counter = 0xA0000000
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.data = Path(temp.name)
        (self.data / "config.ini").write_text("[video]\naspect = 4:3\nloading_page = quick\n")

    def run_game(self, name, keys, *expected, wide=False, trace_input=False, screen="title",
                 trace_sound=False, trace_effects=False, trace_meters=False, trace_camera=False, trace_video=False,
                 language=None, dialog=None):
        shot = self.data / (name + ".png")
        commands = keys.split(",")
        steps = sum(map(ticks, commands)) + 40
        # Recorded race inputs can exceed the Windows command line limit.
        # The app accepts the same script in a file on every desktop.
        if len(keys) > 16000:
            script = self.data / (name + ".keys")
            script.write_text(keys)
            keys = "@" + str(script)
        args = [APP, self.disc]
        if screen is not None:
            args.extend(["--screen", screen])
        args.extend(["--keys", keys, "--fast", "--shot", shot, "--shot-frame", str(steps)])
        # The VM records missing native functions and properties separately
        # from script exceptions. A page can still render with either missing.
        stubs = self.data / (name + ".stubs")
        # Boot draws a starter and paint before the naming dialog.
        env = dict(os.environ, TTR_DATA_DIR=str(self.data), TTR_TRACE_UI="1", TTR_RSPEC_PAGES="0",
                   TTR_MENU_COUNTER=str(self.menu_counter), GT4R_STUB_LOG=str(stubs))
        if language is not None:
            env["TTR_LANGUAGE"] = language
        if dialog is not None:
            env["GT4R_DIALOG"] = os.fspath(dialog)
        if trace_input:
            env["TTR_TRACE_INPUT"] = "1"
        if trace_sound:
            env["GT4R_SOUND_LOG"] = "1"
        if trace_camera:
            env["TTR_TRACE_CAMERA"] = "1"
        if trace_effects:
            env["TTR_TRACE_EFFECTS"] = "1"
        if trace_video:
            env["TTR_TRACE_VIDEO"] = "1"
            env["TTR_TRACE_WHEELS"] = "1"
        if trace_meters:
            env["TTR_TRACE_METERS"] = "1"
        proc = subprocess.run(args, cwd=ROOT, env=env, stdout=subprocess.PIPE,
                              stderr=subprocess.STDOUT, text=True, errors="replace", timeout=max(240, steps // 12))
        log = proc.stdout
        self.assertEqual(proc.returncode, 0, log[-3000:])
        if stubs.exists():
            self.assertEqual(stubs.read_text()[:1500], "", f"Unresolved menu calls in {name}")
        for line in log.splitlines():
            self.assertNotRegex(line, r"script error|TT menu:|no button named|--keys: could not read|TT stage [^:]+:")
        for marker in expected:
            self.assertIn(marker, log, f"Missing {marker!r} in {name}. Last messages follow.\n{log[-1500:]}")
        pictures = [self.data / (key[5:] + ".png") for key in commands if key.startswith("shot:")]
        for path in pictures + [shot]:
            data = path.read_bytes()
            self.assertEqual(data[:8], b"\x89PNG\r\n\x1a\n")
            width, height = struct.unpack_from(">II", data, 16)
            self.assertGreaterEqual(height, 448)
            host_page = path.stem.startswith("host_")
            self.assertEqual(width * 9, height * (16 if wide or host_page else 12))
            if path.stem in {"title", "choice", "setup", "world", "grid", "play", "again", "loaded", "dive", "cut"}:
                self.assertTrue(has_detail(data, width, height), f"Missing page layers in {path.name}")
            if path.stem in {"load_logo", "load_class"}:
                for rect in ((238, 165, 402, 253), (294, 339, 346, 390)):
                    self.assertTrue(has_detail(data, width, height, rect=rect), (path.name, rect))
                # A still-visible menu under the loading page would also pass the two checks above.
                self.assertFalse(has_detail(data, width, height, rect=(0, 0, 135, 135)), path.name)
            if path.stem in {"both_bikes", "countdown", "two_riders", "two_replays", "retry_grid"}:
                for half in range(2):
                    self.assertTrue(has_detail(data, width, height, half, wide),
                                    f"Blank half {half + 1} in {path.name}")
        if len(pictures) >= 2:
            self.assertFalse(pictures[0].read_bytes() == pictures[-1].read_bytes(), name)
        return log

    def create_rider(self, bike="honda_forza_z_05", paint=1, *, serial="", language=None):
        height = ("TTCursorProject::NumberInputDialog::Dialog::Buttons::Yes" if serial else
                  "TTBootProject::RiderHeightRoot::Dialog::Buttons::OK")
        # Japan and Europe edit the height in a number field first.
        edit = "cross,wait96," if serial else ""
        log = self.run_game("create", "wait80,down,wait29,cross,wait211,"
                            "shot:name,left,wait15,cross,wait30,right,wait12,cross,wait70,shot:confirm,"
                            "cross,wait112,shot:height," + edit + "cross,wait96,cross,wait206",
                            "TTBootProject::EntryRoot::Keyboard::UpperCase::key_l", height, language=language)
        self.assertEqual(log.count("TT focus boot TTCursorProject::ConfirmDialog::"), 2)
        self.card = self.data / "tt" / serial / "riders" / "rider-1.ttr"
        data = self.card.read_text()
        header = dict(line.split(" = ", 1) for line in data.split("\n[", 1)[0].splitlines() if " = " in line)
        self.assertEqual(header["rider"], "L")
        self.assertEqual(header["bike"], bike)
        # Paint zero is the implicit default in the rider header.
        self.assertEqual(int(header.get("paint", 0)), paint)
        self.assertIn(f"[bikes]\n{bike} = {paint} ", data)
        self.assertIn("days = 0", data)

    def check_ps2_copy(self, zone, region, serial=""):
        variable = f"TTR_{zone}_CARD"
        if not os.environ.get(variable):
            self.skipTest(f"Set {variable} to an isolated card with a fresh {zone} rider")
        card = self.stage_import(Path(os.environ[variable]))
        original = card.read_bytes()
        keys = ("wait49,shot:host_cards,cross,wait24,r1,wait12,r1,wait12,cross,wait14,shot:host_offer,"
                "cross,wait14,shot:host_licensed,l1,wait12,l1,wait12," + "down,wait10," * 7 +
                "shot:host_copy,cross,wait16,shot:host_approved,cross,wait33,shot:host_done")
        log = self.run_game("host_export", keys, f"TT editor exported PS2 TT-{zone}-1.ps2",
                            screen="saveeditor", language="FR" if zone == "EU" else None)
        self.assertRegex(log, r"TT editor imported PS2 days=[01] lessons=0 bikes=1")
        self.assertEqual(card.read_bytes(), original)
        self.assertFalse(list(self.data.rglob("*.ttr")))
        output = self.data / "exports" / f"TT-{zone}-1.ps2"
        first = output.read_bytes()
        self.assertFalse(first == original, "The exported card is unchanged. Use a rider with School tests still locked.")
        self.assertEqual(len(first), len(original))
        self.run_game("host_second_export", keys + ",start,wait23,shot:host_native",
                      f"TT editor exported PS2 TT-{zone}-2.ps2", "TT editor saved rider-1.ttr backup=",
                      screen="saveeditor")
        self.assertEqual(card.read_bytes(), original)
        self.assertEqual(output.read_bytes(), first)
        riders = self.data / "tt" / serial / "riders"
        native = (riders / "rider-1.ttr").read_bytes()
        if serial:
            self.assertIn(f"region = {region}\n".encode(), native)
        self.assertIn(f"{region}lt40009 =".encode(), native)
        self.assertNotIn(f"{region}lt40010 =".encode(), native)
        self.assertNotIn(f"{region}lt40010_0 =".encode(), native)
        program = APP.with_name("tt_tour_test" + APP.suffix)
        for copy in (output, output.with_name(f"TT-{zone}-2.ps2")):
            with TemporaryDirectory() as temp:
                subprocess.run([program, self.disc, "--import-card", copy, temp], check=True, timeout=90)
                self.assertEqual((Path(temp) / "riders/rider-1.ttr").read_bytes(), native)
        # The Riders page imports directly to a new slot and keeps the current rider selected.
        self.run_game("host_card_import", "wait50,down,wait20,cross,wait45,shot:host_imported",
                      screen="saves", dialog=output)
        self.assertEqual((riders / "rider-2.ttr").read_bytes(), native)
        self.assertEqual((riders / "active").read_text(), "rider-1.ttr")
        self.assertEqual(output.read_bytes(), first)
        self.start_s10(b"\ndays = 0\n" in native)

    def stage_import(self, source):
        folder = self.data / "imports"
        folder.mkdir(exist_ok=True)
        imported = folder / source.name
        imported.write_bytes(source.read_bytes())
        return imported

    def stage_replay(self, name):
        root = os.environ.get("TTR_REPLAYS")
        if not root or not (source := Path(root) / name).is_file():
            self.skipTest("set TTR_REPLAYS to a native replay folder containing " + name)
        folder = self.data / "replays"
        folder.mkdir(exist_ok=True)
        saved = folder / name
        saved.write_bytes(source.read_bytes())
        return saved

    def recorded_demo(self, slot, source=None):
        source = source or slot
        root = os.environ.get("TTR_DEMOS")
        if not root or not (source_path := Path(root) / (source + ".ttrp")).is_file():
            self.skipTest("set TTR_DEMOS to a native replay folder containing " + source)
        root = next((self.data / "tt" / serial for image, serial, _ in REGIONAL_DISCS
                     if image == self.disc), self.data)
        folder = root / "demonstrations"
        folder.mkdir(exist_ok=True)
        (folder / (slot + ".ttrp")).write_bytes(source_path.read_bytes())

    def drive_school(self, region):
        # Generate only controller requests. The desktop game must drive
        # from a fresh rider, adjudicate each attempt, save the results
        # and unlock the next class through its ordinary menus.
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        attempts = subprocess.run([driver, self.disc, "school", "--keys", "220"], capture_output=True,
                                  check=True, text=True, timeout=300).stdout.splitlines()
        self.assertEqual(len(attempts), 40)
        first = "wait80,down,wait30,cross,wait140,cross,wait130,cross,wait142"
        school = "wait80,down,wait30,cross,wait226,left,wait34,up,wait34,cross,wait139"
        present = ("wait80,down,wait30,cross,wait345,shot:cert,cross,wait264,shot:prize,"
                   "cross,wait255,shot:two,cross,wait228,shot:three,cross,wait271,triangle,"
                   "wait176,shot:q1,cross,wait253,shot:q2")
        demos = os.environ.get("TTR_DEMOS")
        for index, line in enumerate(attempts):
            lesson, ms, medal, handover, controls = line.split()
            level, number = divmod(index, 10)
            self.assertEqual(lesson, f"{region}lt{level + 1}00{number + 1:02}")
            nav = first if not index else school
            if level > 1:
                nav += ",right,wait31"
            if level % 2:
                nav += ",down,wait31"
            nav += ",cross,wait168" + ",right,wait24" * number + ",cross,wait203"
            signals = lesson[2:] in ("lt20003", "lt30003")
            watch = demos and (Path(demos) / (lesson + ".ttrp")).is_file()
            if watch:
                # Let the complete recorded ride finish, including the
                # approach, hold and camera tail. Then drive the same
                # attempt as the ordinary career in the same Quick visit.
                self.recorded_demo(lesson)
                if signals:
                    # Running a demonstration seeds its own camera at
                    # 33AF88. With this fixed counter the next live draw
                    # is 159 instead of 220. Generate the rider inputs for
                    # those signs and check the actual draw below.
                    attempt = subprocess.run([driver, self.disc, lesson, "--keys", "159"], capture_output=True,
                                             check=True, text=True, timeout=60).stdout.split()
                    self.assertEqual(attempt[0], lesson)
                    _, ms, medal, handover, controls = attempt
                wait = int(ms) * 60 // 1000 + 1550
                nav += f",right,wait25,cross,wait{wait},left,wait30"
            nav += ",cross"
            # Nine transition ticks precede the ride. A standing test
            # also holds the first 479 packets of the opening.
            nav += ",wait488," if handover == "0" else ",wait9,"
            label = {"1": "Bronze", "2": "Silver", "3": "Gold"}[medal]
            log = self.run_game(lesson, nav + controls + ",wait319,shot:award,wait37",
                                f"TT request license {lesson[2:]}",
                                f"TT result {lesson} ms={ms} place=1 {label} saved=1",
                                trace_input=signals)
            if watch:
                guide, live = log.split("TT command COMMAND_START", 1)
                self.assertIn(f"TT recorded demonstration {lesson} frames=", guide)
                self.assertRegex(guide, r"TT replay test goal code=[234] tick=[1-9]")
                self.assertNotIn("TT school guide", guide)
                self.assertNotIn(f"TT result {lesson} ", guide)
                self.assertIn(f"TT result {lesson} ms={ms}", live)
            if signals:
                self.assertIn(f"TT signals count={3 if level == 1 else 5} pattern={159 if watch else 220}",
                              live if watch else log)
            self.assertIn(f"{lesson} = 1 {medal} {ms} ", self.card.read_text())
            if number == 9:
                self.run_game(f"awards_{level + 1}", present)
                displayed = self.card.read_text().split("[displayed]\n")[1].split("\n\n")[0].splitlines()
                self.assertIn(f"{level} = 1", displayed)
                self.assertIn(f"{level + 4} = 1", displayed)
        self.assertIn("races = 40 40\n", self.card.read_text())

    def check_editor(self, region):
        # The shortcut on a rider returns to Saved Games. Opening S-10
        # should leave the last medal and every ranking for the player.
        before = self.card.read_bytes()
        active = self.card.parent / "active"
        archive = self.card.parent.parent / "backups"
        self.run_game("host_saved", "wait50,down,wait19,down,wait24,cross,wait24,shot:host_actions,"
                      "down,wait19,down,wait19,cross,wait15,r1,wait12,r1,wait12,cross,wait14,"
                      "shot:host_offer,cross,wait12,start,wait16,shot:host_written,triangle,wait35",
                      "TT editor saved rider-1.ttr backup=rider-1-", screen="saves")
        self.assertEqual(active.read_text(), self.card.name)
        backup, = archive.glob("*.ttr")
        self.assertEqual(backup.read_bytes(), before)
        edited = self.card.read_bytes()
        data = edited.decode()
        self.assertEqual(data.count(" = 1 1 0 0 0\n"), 39)
        self.assertIn(region + "lt40009 = 1 1 0 0 0", data)
        self.assertNotIn(region + "lt40010", data)
        self.assertNotIn("[ranks]", data)
        self.assertIn("races = 0 0\n", data)
        self.assertIn("prize_bikes = 0\n", data)
        # Recover the untouched file from the launcher's backup list.
        self.run_game("host_recovered", "wait32,down,wait14,cross,wait16,shot:host_copy,start,wait14,"
                      "shot:host_recovery,triangle,wait24", "TT editor saved rider-2.ttr backup=",
                      screen="saveeditor")
        self.assertEqual(active.read_text(), self.card.name)
        self.assertEqual(self.card.with_name("rider-2.ttr").read_bytes(), before)
        self.assertEqual(self.card.read_bytes(), edited)
        self.assertEqual(backup.read_bytes(), before)
        self.start_s10(True, "suit=kush0005 helmet=arai0014")

    def start_s10(self, first_day, *expected):
        # A first-day rider gets the welcome prompt. Returning riders start at the garage.
        enter = "wait140,cross,wait130," if first_day else "wait226,left,wait34,up,wait34,"
        log = self.run_game("s10", "wait80,down,wait30,cross," + enter + "cross,wait142,"
                            "shot:classes,right,wait31,down,wait31,cross,wait168" + ",right,wait24" * 9 +
                            ",shot:graduation,cross,wait240,shot:quick,cross,wait310,shot:play",
                            "TT request license lt40010", "TT ride tt_suzuka ttho0020 slots=1", *expected)
        self.assertNotIn("TTmodeProject::PresentRoot", log)

    def check_world_bike(self, saved):
        # The same key also indexes the garage order and Arcade unlock.
        # A second colour in the garage would use an @paint suffix.
        key = "honda_7honda_05"
        for section in ("bikes", "garage_order", "arcade_unlocks"):
            rows = saved.split(f"[{section}]\n", 1)[1].split("\n[", 1)[0].splitlines()
            matches = [row for row in rows if row.split(" = ", 1)[0].split("@", 1)[0] == key]
            self.assertEqual(len(matches), 1, (section, matches))
            self.assertTrue(matches[0].startswith(key + " = "), matches)
            if section == "arcade_unlocks":
                self.assertEqual(matches[0], key + " = 1")

    def world_podium(self, serial, movies, first_award):
        # Supply seven wins. Use the ordinary title, card, presentation
        # scripts and player for the entire delivery and re-entry.
        slot = self.data / "tt" / serial
        slot.mkdir(parents=True)
        generator = APP.with_name("tt_menu_test" + APP.suffix)
        subprocess.run([generator, self.disc, slot, "--world"], check=True, timeout=90)
        rider = slot / "riders" / "rider-1.ttr"
        pending = rider.read_text()
        self.assertIn("days = 7\n", pending)
        self.assertIn("options = 175 1 0 0 1 0 0\n", pending)
        self.assertNotIn("[displayed]", pending)
        self.assertNotIn("\nhonda_7honda_05 = ", pending)
        enter = "wait84,down,wait18,cross,wait332"
        ordinary = f"Menu movie mpeg/{movies}/start_game.pss"
        self.run_game("bike", enter, ordinary, "TTmodeProject::PresentRoot::CarPane::FG::OK")
        self.assertEqual(rider.read_text(), pending)
        number = enter + ",cross,wait291,cross,wait262,cross,wait271,cross,wait291,cross,wait324"
        self.run_game("number", number, ordinary, "GetDeckenPopup::Dialog::Buttons::Yes",
                      "ConfirmDialog::Dialog::Buttons::YesNo::No")
        self.assertEqual(rider.read_text(), pending)
        ending = "ending" if serial else "ending_us"
        film = f"Menu movie mpeg/{movies}/{ending}.pss"
        self.run_game("credits", number + ",right,wait22,cross,wait510", ordinary,
                      "ConfirmDialog::Dialog::Buttons::YesNo::Yes", film, "TT focus demo_movie -")
        saved = rider.read_text()
        self.assertIn("options = 175 1 0 0 1 0 1\n", saved)
        self.assertIn("days = 8\n", saved)
        awards = "".join(f"{i} = 1\n" for i in range(first_award, first_award + 3))
        self.assertIn("[displayed]\n" + awards, saved)
        self.assertIn("[numbers]\n101 = 1\n", saved)
        self.assertIn("ducati_999r_rm_05 = 101\n", saved)
        self.check_world_bike(saved)
        self.assertNotIn("last_place =", saved)
        self.assertNotIn("tt_world_0700 = 0 15", saved)
        # Crash/exit during the film. The rider alone must retain the
        # award, even in the presence of stale global settings.
        options = slot if serial else self.data
        with (options / "gt4r-options.txt").open("a") as settings:
            settings.write("can_watch_ending = 0\n")
        unlocked = f"Menu movie mpeg/{movies}/start_game2.pss"
        replay = self.run_game("replay", "wait96" + ",down,wait26" * 6 + ",cross,wait220,start,wait196",
                               unlocked, "::SelectBox::Ending", film)
        self.assertIn("::SelectBox::Ending", replay.split(film)[-1])
        log = self.run_game("home", enter, unlocked, "::WorldRoot::ScrollWindow::clip::space::Home")
        self.assertNotIn("PresentRoot::CarPane", log)
        self.assertEqual(rider.read_text(), saved)


@unittest.skipUnless(os.environ.get("TTR_GAME_UI") == "1" and DISC,
                     "set TTR_GAME_UI=1 and TTR_DISC for the native UI")
class GameTest(GameHarness, unittest.TestCase):
    # Start from TT mode's first starter prompt, after entering either
    # from the title or by loading a rider through the launcher.
    PRACTICE = ("cross,wait202,down,wait52,cross,wait268,down,wait47,cross,wait255,"
                "right,wait30,cross,wait240,down,wait42,cross,wait291,shot:grid")
    PRACTICE_VISIT = "wait84,down,wait18,cross,wait310," + PRACTICE + ",triangle,wait315,shot:done"

    def test_saved_games(self):
        self.create_rider()
        original = self.card.read_bytes()
        active = self.card.parent / "active"
        second = self.card.with_name("rider-2.ttr")
        self.run_game("host_return", "wait54,cross,wait156,left,wait16,cross,wait30,triangle,wait40,select,wait96",
                      "Keyboard::LowerCase::key_l", screen="saves")
        self.assertEqual(active.read_text(), self.card.name)
        self.assertEqual(self.card.read_bytes(), original)
        self.assertFalse(second.exists())
        self.run_game("second", "wait54,shot:host_saves,cross,wait156,shot:entry,left,wait16,left,wait18,"
                      "cross,wait33,right,wait15,right,wait15,cross,wait84,shot:confirm,cross,wait106,shot:height,"
                      "up,wait22,cross,wait28,up,wait21,cross,wait48,shot:hchoice,down,wait24,cross,wait114,"
                      "cross,wait214", "Keyboard::UpperCase::key_k",
                      "RiderHeightRoot::Dialog::Buttons::OK", "TT focus ttmode", screen="saves")
        self.assertIn("rider = K\n", second.read_text())
        self.assertIn("options = 173 ", second.read_text())
        self.assertEqual(active.read_text(), second.name)
        self.assertEqual(self.card.read_bytes(), original)
        # Put K first, including on filesystems with one-second timestamps.
        os.utime(self.card, (1000000000, 1000000000))
        for slot, index, height in [(self.card, 3, 175), (second, 2, 173)]:
            keys = "wait50," + "down,wait20," * index + "cross,wait33,cross,wait310,"
            self.run_game(f"load_{height}", keys + self.PRACTICE + ",cross,wait384,shot:play",
                          "TT request practice tt_arc_sample_2", f"TT form race type=1 height={height} ",
                          "suit=kush0005 helmet=arai0014", screen="saves")
            self.assertEqual(active.read_text(), slot.name)

    def test_save_editor(self):
        self.create_rider()
        self.check_editor("us")

    def test_editor_rider_imports(self):
        self.create_rider()
        active = self.card.with_name("active")
        before = self.card.read_bytes(), active.read_bytes()
        imports = self.data / "imports"
        imports.mkdir(exist_ok=True)
        # Unsupported files sort before the real import. A valid rider in
        # each one makes this exercise filtering, independent of decoding.
        for name in ("a.p2s", "b.bin", "c.ttrp", "rider.TtR"):
            (imports / name).write_bytes(before[0])
        self.run_game("host_imported", "wait36,down,wait13,cross,wait21,shot:host_copy,start,wait24",
                      "TT editor saved rider-2.ttr backup=", screen="saveeditor")
        self.assertEqual(self.card.with_name("rider-2.ttr").read_bytes(), before[0])
        self.assertEqual((self.card.read_bytes(), active.read_bytes()), before)
        self.assertTrue(all(path.read_bytes() == before[0] for path in imports.iterdir()))
        self.assertFalse((self.data / "replays").exists())

    def test_editor_file_picker(self):
        self.create_rider()
        original = self.card.read_bytes()
        choose = "wait48,down,wait14,down,wait14,cross,wait28,start,wait26"
        import_rider = "wait48,down,wait20,cross,wait45"
        for name in ("old.p2s", "memory.bin"):
            path = self.data / name
            path.write_bytes(original)
            log = self.run_game("host_ignored", choose, screen="saveeditor", dialog=path)
            self.assertNotIn("TT editor saved", log)
            self.run_game("host_ignored_rider", import_rider, screen="saves", dialog=path)
            self.assertEqual(list(self.card.parent.glob("*.ttr")), [self.card])
            self.assertEqual(path.read_bytes(), original)
        self.run_game("host_rider", choose, "TT editor saved rider-2.ttr backup=",
                      screen="saveeditor", dialog=self.card)
        self.assertEqual(self.card.with_name("rider-2.ttr").read_bytes(), original)
        self.run_game("host_import_rider", import_rider, screen="saves", dialog=self.card)
        self.assertEqual(self.card.with_name("rider-3.ttr").read_bytes(), original)
        self.assertEqual(self.card.with_name("active").read_text(), self.card.name)

    @unittest.skipUnless(os.environ.get("TTR_US_SCHOOL_CARD"), "requires a US PS2 card with 40 School results")
    def test_editor_completed_card(self):
        original = Path(os.environ["TTR_US_SCHOOL_CARD"])
        card = self.stage_import(original)
        log = self.run_game("host_original", "wait36,shot:host_found,cross,wait22,shot:host_profile,"
                            "r1,wait12,r1,wait15,shot:host_license,start,wait18,shot:host_saved",
                            "TT editor saved rider-1.ttr backup=", screen="saveeditor")
        self.assertRegex(log, r"TT editor imported PS2 days=\d+ lessons=40 bikes=\d+")
        self.assertEqual(card.read_bytes(), original.read_bytes())
        rider = self.data / "tt" / "riders" / "rider-1.ttr"
        self.assertEqual(len(re.findall(r"^uslt\d+_0 = ", rider.read_text(), re.M)), 40)
        self.start_s10(False)

    def test_editor_ps2_copy(self):
        self.check_ps2_copy("US", "us")

    def test_editor_challenge_prize(self):
        # An edited win is a record only. The separate prize action
        # hands the exact paint to the project's normal award pages.
        self.create_rider()
        self.run_game("host_prize", "wait34,cross,wait21" + ",r1,wait13" * 4 +
                      ",down,wait16,right,wait16,r1,wait15,shot:host_earned,cross,wait16,"
                      "shot:host_color,cross,wait16,shot:host_confirm,cross,wait16,start,wait24",
                      "TT editor saved rider-1.ttr backup=rider-1-",screen="saveeditor")
        pending = self.card.read_text()
        self.assertIn("challenge = ttc01_honda_ftr223_tri_05 0", pending)
        self.assertNotIn("\nhonda_ftr223_tri_05 = ", pending)
        self.assertIn("days = 0\n", pending)
        self.assertIn("prize_bikes = 0\n", pending)
        self.run_game("collected", "wait84,down,wait18,cross,wait332,shot:gift,cross,wait291,"
                      "shot:exhaust,cross,wait262,cross,wait271,cross,wait291,cross,wait324",
                      "TTmodeProject::PresentRoot::CarPane::FG::OK","TTmodeProject::MachineListRoot")
        paid = self.card.read_text()
        self.assertNotIn("challenge = ", paid)
        self.assertIn("races = 0 0\n", paid)
        self.assertIn("ttc01_honda_ftr223_tri_05 = 1 0 0 0 0", paid)
        self.assertIn("prize_bikes = 1\n", paid)
        self.assertIn("days = 1\n", paid)
        self.assertIn("\nhonda_ftr223_tri_05 = 0 ", paid)
        again = self.run_game("one_prize", "wait84,down,wait18,cross,wait332",
                              "TTmodeProject::WorldRoot")
        self.assertNotIn("TTmodeProject::PresentRoot", again)
        self.assertEqual(self.card.read_text(), paid)

    def test_create_in_editor(self):
        # Enter from the hub with no rider. Edit the rider, then
        # inspect the save that the ordinary game will load on restart.
        self.run_game("host_new", "wait42,right,wait12" + ",down,wait12" * 3 +
                      ",shot:host_hub,cross,wait25,shot:host_none,cross,wait12,cross,wait10," +
                      "square,wait10," * 5 + "cross,wait8,right,wait8,cross,wait8,start,wait12,"
                      "down,wait12,right,wait12,shot:host_renamed,r1,wait12,down,wait12,cross,wait12,"
                      "cross,wait12,down,wait12,cross,wait12,down,wait12,right,wait12,shot:host_favorite,"
                      "r1,wait12,down,wait13,down,wait13,cross,wait13,down,wait13,square,wait13,"
                      "shot:host_pad,up,wait9,left,wait9,cross,wait9,up,wait9,up,wait9,left,wait9,"
                      "cross,wait9,down,wait9,down,wait9,down,wait9,right,wait9,cross,wait9,cross,"
                      "wait9,cross,wait9,start,wait9,shot:host_entered,r1,wait12,cross,wait12,cross,"
                      "wait12,cross,wait12,r1,wait12,cross,wait12,cross,wait12,r1,wait12,shot:host_prizes,"
                      "r1,wait12,cross,wait12,cross,wait12,r1,wait12,right,wait12,down,wait12,right,wait12,"
                      "r1,wait12,cross,wait12,cross,wait12,start,wait16,shot:host_saved",
                      "TT editor saved rider-1.ttr backup=", screen="hub")
        card = self.data / "tt" / "riders" / "rider-1.ttr"
        data = card.read_text()
        self.assertIn("rider = Ab\n", data)
        self.assertIn("options = 176 ", data)
        self.assertIn("races = 1 1\n", data)
        self.assertIn("uslt10001_0 = 27000 0 3\n", data)
        self.assertIn("uslt10001 = 1 3 27000 0 0\n", data)
        self.assertIn("suit = kush0005\n", data)
        self.assertIn("suit = rstc0020\n", data)
        for key, count in [("bikes", 132), ("favorite_bikes", 1), ("arcade_unlocks", 54),
                           ("closet", 214), ("results", 96)]:
            lines = data.split(f"[{key}]\n")[1].split("\n\n")[0].splitlines()
            self.assertEqual(len(lines), count, key)
        # Discard a second edit. The number pad must not silently clamp
        # an empty test time to 1 ms or an out-of-range one to bronze.
        self.run_game("host_left", "wait32,cross,wait15,r1,wait12,r1,wait13,down,wait13,down,wait13,"
                      "cross,wait13,down,wait13,down,wait13,square,wait13,start,wait13,"
                      "square,wait13,up,up,up,cross,cross,cross,cross,cross,start,wait12,"
                      "shot:host_invalid,start,wait15,right,wait12,triangle,wait15,triangle,wait15,"
                      "shot:host_discard,down,wait12,cross,wait15", screen="saveeditor")
        self.assertEqual(card.read_text(), data)
        self.assertFalse(list((self.data / "tt" / "backups").glob("*.ttr")))

    def test_manual_save(self):
        self.create_rider()
        options = self.data / "gt4r-options.txt"
        with options.open("a") as f:
            f.write("\nauto_save = 0\n")
        original = self.card.read_bytes()
        save = (self.PRACTICE_VISIT + ",triangle,wait215,right,wait33,right,wait45,shot:map,"
                "cross,wait188,shot:home," + "right,wait23," * 4 + "cross,wait116,shot:confirm,")
        reenter = "wait84,down,wait18,cross,wait328"
        self.run_game("decline", save + "triangle,wait135", "TT command COMMAND_EXIT")
        self.assertEqual(self.card.read_bytes(), original)
        self.run_game("starter_again", reenter, "TT focus ttmode TTCursorProject::ConfirmDialog::Dialog::Buttons::OK")
        self.run_game("accept", save + "cross,wait284,shot:after,cross,wait155", "TT command COMMAND_EXIT")
        self.assertIn("days = 2\ndistance = 0 0\nday_event = 8 15 14 3 359999999 146028888248", self.card.read_text())
        self.run_game("return_home", reenter, "TTmodeProject::WorldRoot::ScrollWindow::clip::space::Home")
        self.assertIn("auto_save = 0", options.read_text())

    def test_first_launch_and_resume(self):
        # Exercise the public launch command with no selected screen,
        # preset video settings, save or extracted content.
        (self.data / "config.ini").unlink()
        log = self.run_game("first_boot", "wait32,start,wait300,type:rIDx,wait30,type:\bEr,wait75,enter,"
                            "wait85,cross,wait112,cross,wait96,cross,wait350",
                            "TTBootProject::EntryRoot::Keyboard::key_backspace",
                            "TTBootProject::RiderHeightRoot::Dialog::Buttons::OK",
                            "Menu movie mpeg/tt/opening_us.pss", screen=None, wide=True)
        # Only name and height require a decision. No card prompts before
        # the editor, after the save or when resuming the same rider.
        self.assertEqual(log.count("TT focus boot TTCursorProject::ConfirmDialog::"), 2)
        slots = self.data / "tt" / "riders"
        rider, = slots.glob("*.ttr")
        self.assertEqual((slots / "active").read_text(), rider.name)
        original = rider.read_bytes()
        self.assertIn(b"rider = Rider\n", original)
        log = self.run_game("reopen", "wait36,start,wait410,start,wait177,shot:title,down,wait30,"
                            "cross,wait320,cross,wait310,shot:world",
                            "TT focus arcade TTArcadeProject::TopRoot",
                            "TT focus ttmode TTmodeProject::WorldRoot", screen=None, wide=True)
        self.assertNotIn("TTBootProject::EntryRoot", log)
        self.assertNotIn("TT focus boot TTCursorProject::ConfirmDialog::", log)
        self.assertEqual(list(slots.glob("*.ttr")), [rider])
        self.assertEqual(rider.read_bytes(), original)

    def test_first_save_failure(self):
        # A large replay library must not trigger the console's card-full
        # path. Block just the atomic write and expect a real save error.
        (self.data / "replays").mkdir()
        with (self.data / "replays" / "large.ttrp").open("wb") as replay:
            replay.truncate(8 * 1024 * 1024)
        slots = self.data / "tt" / "riders"
        (slots / "rider-1.ttr.tmp").mkdir(parents=True)
        log = self.run_game("failed", "wait32,start,wait300,type:rider,wait75,enter,wait85,"
                            "cross,wait112,cross,wait96,cross,wait250", "TT save: Unable to write", screen=None)
        failure = log.split("TT save: Unable to write", 1)[1]
        self.assertIn("TT focus boot TTCursorProject::ConfirmDialog::Dialog::Buttons::OK", failure)
        self.assertFalse((slots / "active").exists())
        self.assertFalse(list(slots.glob("*.ttr")))

    def test_boot_garage_draws(self):
        # Boot takes a playlist seed, then initGarage draws the bike and
        # paint. Only the hardware counter is fixed for each new rider.
        base = self.data
        for ticks, model, paint in (
            (0xA0000000, "honda_forza_z_05", 1),
            (0xB8000000, "honda_ftr223_tri_05", 0),
            (0, "suzuki_skywave250_types_05", 2),
            (0x10000000, "suzuki_skywave250ss_05", 2),
            (0x28000000, "yamaha_grand_majesty250_05", 2),
            (0x40000000, "yamaha_tw225e_05", 2),
        ):
            with self.subTest(model=model):
                self.menu_counter = ticks
                self.data = base / model
                self.data.mkdir()
                (self.data / "config.ini").write_bytes((base / "config.ini").read_bytes())
                self.create_rider(model, paint)

    def test_bike_details(self):
        self.create_rider()
        log = self.run_game("details_home", "wait84,down,wait18,cross,wait296,cross,wait249,right,wait33,"
                            "down,wait39,cross,wait203," + "right,wait34," * 7 + "shot:details,cross,wait235,shot:doc,"
                            + "down,wait42," * 3 + "shot:more," + "up,wait42," * 3 + "shot:back,triangle,wait188",
                            "TTmodeProject::DocRoot::ScrollWindow")
        self.assertEqual(log.count("::HScrollBox::SelectBox::Doc"), 2)
        # Only the description column. Keep the cursor, heading and scroll bar out.
        def body(stage):
            data = (self.data / (stage + ".png")).read_bytes()
            w, h = struct.unpack_from(">II", data, 16)
            pixels, stride, channels = png_rows(data, w, h)
            a, b = int(.19 * w) * channels + 1, int(.46 * w) * channels + 1
            return b"".join(pixels[y * stride + a:y * stride + b] for y in range(h * 35 // 100, h * 82 // 100))

        first, more, back = map(body, ("doc", "more", "back"))
        changed = sum(a != b for a, b in zip(first, more))
        self.assertGreater(changed, len(first) // 12)
        self.assertLess(sum(a != b for a, b in zip(first, back)), changed // 3)

    def test_riding_form_replay(self):
        self.create_rider()
        original = self.card.read_text()
        # The first visit opens School. Select Home, Riding Form and
        # raise Form A's torso roll ten steps. Close both menu pages.
        self.run_game("form", "wait84,down,wait18,cross,wait296,cross,wait249,right,wait33,down,wait39,"
                      "cross,wait203,right,wait28,right,wait28,cross,wait258,shot:form_a,down,wait32,"
                      "down,wait33,down,wait27,cross,wait31," + "right,wait7," * 10 +
                      "shot:rolled,cross,wait36,triangle,wait91,triangle,wait249",
                      "TTmodeProject::FormEditRoot::Tab::FormA", "TTmodeProject::FormEditRoot::SwingSlider")
        first = self.card.read_text().split("[forms]\n0 = ", 1)[1].splitlines()[0]
        self.assertEqual(float(first.split()[5]), 19)
        rider = "type=1 height=175 roll=19.0 seat=0.000 suit=kush0005 helmet=arai0014"
        # Reload the card, run a partial Practice lap and save it independently.
        self.run_game("practice", "wait84,down,wait18,cross,wait311,left,wait27,left,wait56,cross,wait269,"
                      "down,wait48,cross,wait256,cross,wait287,cross,wait245,shot:laguna,gas=1,wait300,"
                      "gas=0,start,wait93,down,wait20,cross,wait182,right,wait24,right,wait24,right,wait37,"
                      "cross,wait235,cross,wait115,cross,wait131,start,wait120,cross,wait246,cross,wait162",
                      "TT request freerun freerun", "TT form race " + rider, "TT command COMMAND_SAVE_REPLAY")
        self.assertEqual(len(list((self.data / "replays").glob("*.ttrp"))), 1)
        # Theater must use the recording, even with the original 9-degree profile.
        self.card.write_text(original)
        self.run_game("watch", "wait80,down,wait18,down,wait22,cross,wait262,right,wait55,cross,wait32,"
                      "right,wait43,cross,wait105,wait344,wait221,shot:recorded",
                      "TT form replay " + rider, "TT playback tt_laguna ttho0032 slots=1")

    # Practice, Laguna Seca, Free Race. Start with a different rival.
    FREE_RACE = ("wait84,down,wait18,cross,wait310,cross,wait203,down,wait53,cross,wait269,down,wait48,"
                 "cross,wait256,right,wait31,cross,wait241,down,wait42,shot:rival,cross,wait291,shot:grid,")

    def test_editor_sheets(self):
        self.create_rider()
        # Select Set B, raise rear preload, copy to C and save. The next
        # process must apply B when building both the grid and the ride.
        edit = ("wait33,cross,wait13,r1,wait12,down,wait10,down,wait10,cross,wait12,shot:host_bike,"
                "down,wait10,right,wait12,shot:host_pick,down,wait10,cross,wait13,shot:host_settings,"
                "down,wait12,right,wait12,shot:host_seven," + "down,wait10," * 9 +
                "shot:host_copy,cross,wait11,down,wait9,cross,wait10,cross,wait15,shot:host_copied,start,wait18")
        self.run_game("host_tune", edit, "TT editor saved rider-1.ttr backup=rider-1-", screen="saveeditor")
        data = self.card.read_text()
        self.assertIn("[active_set]\nhonda_forza_z_05 = 1", data)
        for sheet in ("b", "c"):
            self.assertIn(f"[set_{sheet}]\nhonda_forza_z_05 = 0 0 0 7 ", data)
        log = self.run_game("edited_ride", self.FREE_RACE + "cross,wait283,shot:run",
                            "TT request practice tt_arc_sample_2", "TT ride tt_laguna ttho0032 slots=2")
        rows = re.findall(r"TT entry race slot=0 bike=(\S+ paint=\S+ preload=\S+)", log)
        self.assertEqual(rows, ["ttho0032 paint=1 preload=6/7"] * 2)

    def test_free_race_sheets(self):
        self.create_rider()
        grid = self.FREE_RACE
        # Choose Set B on the quick page, raise rear preload to seven and apply.
        edit = ("right,wait24,cross,wait231,up,wait26,cross,wait26,down,wait26,cross,wait161,cross,"
                "wait140,up,wait24,up,wait24,up,wait24,cross,wait55,right,wait24,cross,wait36,shot:pre,"
                "down,wait24,down,wait24,down,wait24,cross,wait160,triangle,wait162,triangle,wait111,"
                "cross,wait243,shot:tuned,")
        log = self.run_game("practice_replay", grid + edit + "left,wait38,cross,wait262,shot:run,gas=1,"
                            "wait279,gas=0,start,wait94,down,wait23,cross,wait231,right,wait35,cross,"
                            "wait301,shot:playing", "TT request practice tt_arc_sample_2",
                            "TT command COMMAND_SETTINGS", "TT command COMMAND_START",
                            "TT ride tt_laguna ttho0032 slots=2", "TT command COMMAND_REPLAY",
                            "TT playback tt_laguna ttho0032 slots=2")
        self.assertIn("[active_set]\nhonda_forza_z_05 = 1", self.card.read_text())
        self.assertIn("[set_b]\nhonda_forza_z_05 = 0 0 0 7 ", self.card.read_text())
        entries = re.findall(r"TT entry (race|replay) slot=([01]) (.*)", log)
        by_slot = [[(phase, data) for phase, k, data in entries if k == str(i)] for i in range(2)]
        for slot in by_slot:
            self.assertEqual([phase for phase, _ in slot], ["race", "race", "race", "replay"])
            self.assertEqual(slot[-2][1], slot[-1][1])
        self.assertIn("bike=ttho0032 paint=1 preload=6/6", by_slot[0][0][1])
        self.assertIn("bike=ttho0032 paint=1 preload=6/7", by_slot[0][-1][1])
        self.assertEqual(len({data for _, data in by_slot[1]}), 1)

    def test_photo_ride_and_course_days(self):
        self.create_rider()
        # First visit accepts the starting motorcycle. Exit two quick
        # pages without starting so neither has a lap or any mileage.
        self.run_game("practice_day", self.PRACTICE_VISIT,
                      "TT request practice tt_arc_sample_2", "TT command COMMAND_EXIT")
        course = " 359999999 146028888248"
        self.assertIn("days = 2\ndistance = 0 0\nday_event = 8 15 14 3" + course, self.card.read_text())
        home = "wait84,down,wait18,cross,wait310,left,"
        free = home + ("wait27,left,wait55,cross,wait268,down,wait47,cross,wait255,"
                       "cross,wait286,shot:grid,triangle,")
        # Leave the same file blocked through Retry and then keep this
        # visit in memory. Back alone must not resubmit a disk write.
        before = self.card.read_bytes()
        blocked = self.card.with_suffix(".ttr.tmp")
        blocked.mkdir()
        (blocked / "occupied").touch()
        log = self.run_game("blocked_day", free + "wait240,shot:failed_day,cross,wait161,shot:retry_day,"
                            "triangle,wait74,right,wait25,cross,wait290,shot:back_to_course",
                            "TT request freerun freerun", "TT menu save blocked")
        self.assertEqual(log.count("TT menu save blocked"), 2)
        self.assertEqual(log.count("TT command COMMAND_EXIT"), 3)
        self.assertIn("TT focus ttmode TTmodeProject::CourseEntryRoot", log.rsplit("TT command COMMAND_EXIT", 1)[1])
        self.assertEqual(self.card.read_bytes(), before)
        (blocked / "occupied").unlink()
        blocked.rmdir()
        self.run_game("empty_day", free + "wait340,shot:done",
                      "TT request freerun freerun", "TT command COMMAND_EXIT")
        self.assertIn("days = 3\ndistance = 0 0\nday_event = 8 15 14 1" + course, self.card.read_text())
        # Photo Ride. Select on track changes the camera. Confirm Exit
        # to watch the automatic replay, where Select opens the finder.
        ride = ("wait36,cross,wait250,right,wait38,cross,wait260,down,wait36,cross,wait248,"
                "cross,wait265,shot:grid,gas=1,wait155,select,wait42,shot:live,wait540,gas=0,"
                "start,wait78,shot:pause,down,wait20,cross,wait95,shot:exit,down,wait18,cross,"
                "wait136,shot:replay,select,wait66,shot:finder,select,wait74,shot:back,start,wait217,shot:quick,")
        # Play the same recording again, develop the first mark, and
        # leave. The diary gets one course day and one distance sample.
        log = self.run_game("photo_day", home + ride + "right,wait42,cross,wait197,shot:replaytwo,start,"
                            "wait213,right,wait48,shot:best,cross,wait312,shot:shots,left,wait63,cross,wait198,"
                            "shot:dev,square,wait184,shot:again,triangle,wait297,triangle,wait300,shot:done",
                            "TT request photo_drive freerun", "TT rules laps=0 standing=0",
                            "TT command COMMAND_BEST_SHOT", "TT Best Shot count=3", "TT Best Shot develop=1",
                            "PhotoSaveProject::PreviewRoot::PR", "TT command COMMAND_EXIT", trace_input=True)
        before, after = log.split("TT command COMMAND_REPLAY")
        self.assertEqual(before.count("TT viewfinder photo ride"), 1)
        self.assertLess(before.index("TT playback tt_laguna"), before.index("TT viewfinder"))
        self.assertIn("TT playback tt_laguna", after)
        self.assertIn("days = 4\ndistance = 266 0\nday_event = 8 15 14 4" + course, self.card.read_text())

    @staticmethod
    def pause_and_retry(second_player=False):
        # Select opens the shared pause menu. Enter this player's Controls,
        # change Normal to Professional, resume and choose the disc's Retry.
        return ("start,wait75,select,wait110," + "down," * (7 if second_player else 5) +
                "wait32,cross,wait85," + TO_RIDING_MODE +
                "wait80,right,wait20,right,wait34,triangle,wait70,start,wait110,"
                "start,wait80,down,wait24,cross,wait55,cross,")

    @unittest.skipUnless(os.environ.get("TTR_GAME_SCHOOL") == "1", "full school career through the UI")
    def test_school_career(self):
        self.create_rider()
        self.drive_school("us")

    def test_license_retry_controls(self):
        self.create_rider()
        start = ("wait80,down,wait30,cross,wait140,cross,wait130,cross,wait120,"
                 "cross,wait150,cross,wait190,cross,wait590,")
        log = self.run_game("retry_license", start + self.pause_and_retry() + "wait585",
                            "TT request license lt10001", trace_input=True)
        self.assertEqual(re.findall(r"TT controls slot=0 separate=(\d) auto_tuck=(\d)", log),
                         [("0", "1"), ("1", "0")])
        self.assertIn('professional_control_1p = "PRO"', (self.data / "gt4r-options.txt").read_text())

    def test_recorded_title(self):
        self.recorded_demo("Rdemo000")
        self.run_game("recorded_title", "wait96,triangle,wait1060,shot:demo,start,wait302,shot:again",
                      "TT recorded demonstration Rdemo000 frames=7062",
                      "TT theater attract Rdemo000", "TT playback tt_tsukuba",
                      "TT title camera dive=0 riders=4", "TT title camera update=0 target=0",
                      "TT title camera update=900 target=2", "TT theater end=2", "TT attract return arcade")

    def test_tandem_film(self):
        # Use a real demonstration as a Theater ride. Save both exposures
        # on a new rider's card and open the negative in another process.
        self.recorded_demo("uslt20005")
        self.create_rider()
        folder = self.data / "replays"
        folder.mkdir(exist_ok=True)
        (folder / "tandem.ttrp").write_bytes((self.data / "demonstrations/uslt20005.ttrp").read_bytes())
        self.run_game("tandem_photo", "wait80,down,wait18,down,wait22,cross,wait262,right,wait55,"
                      "cross,wait32,right,wait43,cross,wait105,wait344,wait554,shot:seats,"
                      "select,wait48,square,wait37,cross,wait104,start,wait128,up,wait32,cross,wait38,"
                      "up,up,wait22,cross,wait47,down,wait40,cross,wait108,cross,wait170,cross,wait139",
                      "TT playback tt_fisco_slalom ttho0013 slots=1 hold=479",
                      "TT tandem photo capture exposures=2")
        self.assertEqual(len(list((self.data / "memorycard").glob("SCUS-97502F*/thumbnail"))), 1)
        self.run_game("tandem_develop", "wait80,down,wait30,cross,wait140,cross,wait160,down,wait73,"
                      "right,wait69,cross,wait170,cross,wait213,right,wait49,cross,wait95,right,wait25,"
                      "cross,wait183,cross,wait203,shot:preview,cross,wait163,start,wait180,cross,wait330,"
                      "shot:developed,cross,wait255", "TT tandem photo develop exposures=2",
                      "PhotoSaveProject::PreviewRoot::PR")
        self.assertEqual(len(list((self.data / "memorycard").glob("SCUS-97502P*/thumbnail"))), 1)

    def test_recorded_school(self):
        self.recorded_demo("uslt10001")
        self.create_rider()
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('automatic_gear = 0\nlicense_transmission_MT = 0\n'
                           'professional_control_1p = "PRO"\nsteering_assist_1p = "SIMULATION"\n'
                           'strict_judgment = 1\nactive_steering_1p = 1\n')
        before = self.card.read_bytes()
        log = self.run_game("recorded_school", "wait80,down,wait30,cross,wait140,cross,wait130,cross,wait120,"
                            "cross,wait150,cross,wait190,right,wait25,cross,wait2360,shot:demo,"
                            "wait530,left,wait30,cross,wait231", "TT request license lt10001",
                            "TT recorded demonstration uslt10001 frames=2622",
                            "TT command COMMAND_DEMONSTRATION", "TT command COMMAND_START", trace_input=True)
        guide, live = log.split("TT command COMMAND_START", 1)
        preview, movie = guide.split("TT command COMMAND_DEMONSTRATION", 1)
        self.assertIn("TT school preview uslt10001 tick=120 best=0", preview)
        self.assertNotIn("TT replay test goal", preview)
        self.assertIn("TT playback tt_testcourse_500m", movie)
        self.assertIn("TT replay test goal code=2 tick=1664", movie)
        self.assertNotIn("TT school guide", guide)
        self.assertIn("TT rules laps=1 standing=1 strict=1 active=1", live)
        self.assertIn("separate=1 auto_tuck=0 rumble=1 manual=1 steering=3", live)
        self.assertEqual(before, self.card.read_bytes())

    def test_reject_unrelated_demo(self):
        # A misplaced file must not start a different test or affect the rider.
        self.recorded_demo("uslt10001", "uslt10002")
        self.check_manual_license(reject=True)

    def test_manual_license(self):
        self.check_manual_license()

    def check_manual_license(self, reject=False):
        self.create_rider()
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('automatic_gear = 0\nlicense_transmission_MT = 0\n'
                           'professional_control_1p = "PRO"\nsteering_assist_1p = "SIMULATION"\n'
                           'strict_judgment = 1\nactive_steering_1p = 1\n')
        # Demonstration owns its controls while it plays. Start must
        # recover the rider's options on the already loaded course.
        log = self.run_game("manual", "wait80,down,wait30,cross,wait140,cross,wait130,cross,wait120,"
                            "cross,wait150,cross,wait190,right,wait25,cross,wait2190,shot:demo,"
                            "wait260,left,wait30,cross,wait231", "TT request license lt10001",
                            "TT command COMMAND_DEMONSTRATION", "TT command COMMAND_START", trace_input=True)
        guide, live = log.split("TT command COMMAND_START", 1)
        self.assertIn("TT rules laps=1 standing=1 strict=0 active=0", guide)
        self.assertIn("separate=0 auto_tuck=1 rumble=1 manual=0 steering=1", guide)
        if reject:
            self.assertIn("TT demonstration uslt10001 rejected: Wrong School recording", guide)
        self.assertIn("TT school guide uslt10001 code=3 scored=1 failed=0", guide)
        self.assertIn("TT result uslt10001 ms=28616 place=1 Demonstration saved=0", guide)
        self.assertIn("TT rules laps=1 standing=1 strict=1 active=1", live)
        self.assertIn("separate=1 auto_tuck=0 rumble=1 manual=1 steering=3", live)

    def save_lesson(self):
        self.create_rider()
        # Start on the map, go to School, hold the accelerator through the
        # starting sequence, stop in the marked box, then save from the quick menu.
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('display_license_bestline = 1\nunit_velocity = "KMPH"\nunit_power = "KW"\n')
        self.run_game("lesson", N1_REPLAY,
                      "TT request license lt10001", "TT command COMMAND_START",
                      "TT ride tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=0",
                      "TT result uslt10001 ms=28066 place=1 Gold saved=1",
                      "TT test board code=2 grade=0 movie=1 orbit=0", "TT test exit retry=0",
                      "TT School preview last ride uslt10001 frames=",
                      "TT display slot=0 view=1 metric=1 line=1", "TT command COMMAND_SAVE_GHOST",
                      "LaboModeProject::SaveReplayRoot", "Sound: stream bgm/us/tt_gold.ads",
                      trace_input=True, trace_sound=True)
        after = self.card.read_text()
        # The save dialog is still inside the test visit. It has not
        # advanced the calendar for the test yet.
        self.assertIn("days = 1", after)
        self.assertIn("uslt10001 = 1 3 28066 28066 1", after)
        self.assertEqual(len(list((self.data / "replays").glob("*.ttrp"))), 1)
        return after

    def test_device_benchmark(self):
        # Both tests run in the game's separate benchmark process. Neither
        # should replace the player's choices or the other test's results.
        config = self.data / "config.ini"
        config.write_text("[video]\nmsaa = 1\nrender_scale = 0.75\ndynamic_resolution = off\n"
                          "car_detail = original\ncar_reflections = off\n[ride]\ncourse = tt_laguna\n")
        before = config.read_bytes()
        env = dict(os.environ, TTR_DATA_DIR=str(self.data), GT4R_WINDOW="960x540", GT4R_DEVICE_TEST_RT="0")
        current = self.data / "device_test_current.ini"
        recommend = self.data / "device_test.ini"

        def measure(file, mode):
            args = [APP, self.disc, "--device-test", file, "--headless", "--pace", "off"]
            if mode == "current":
                args.append("--device-test-current")
            proc = subprocess.run(args, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                  text=True, errors="replace", timeout=240)
            self.assertEqual(proc.returncode, 0, proc.stdout[-1500:])
            report = configparser.ConfigParser(interpolation=None)
            report.read(file, encoding="utf-8")
            self.assertEqual(report.get("device_test", "status"), "done")
            self.assertEqual(report.get("device_test", "mode"), mode)
            self.assertGreater(report.getint("result", "frames"), 0)
            self.assertGreater(report.getfloat("result", "frame_avg_ms"), 0)
            self.assertEqual(config.read_bytes(), before)
            return report

        measured = measure(current, "current")
        self.assertFalse(recommend.exists())
        self.assertFalse(measured.getboolean("device_test", "dynamic_resolution"))
        self.assertAlmostEqual(measured.getfloat("device_test", "ran_scale"), 0.75)
        self.assertEqual(measured.getint("values", "msaa"), 1)
        self.assertEqual(measured.get("values", "car_detail"), "original")
        self.assertFalse(measured.getboolean("values", "car_reflections"))
        snapshot = current.read_bytes()
        suggested = measure(recommend, "recommend")
        self.assertTrue(suggested.getboolean("device_test", "dynamic_resolution"))
        self.assertEqual(current.read_bytes(), snapshot)
        self.assertFalse(list(self.data.rglob("*.ttr*")))

    def test_replay_benchmark(self):
        self.save_lesson()
        replay, = (self.data / "replays").glob("*.ttrp")
        files = [self.card, replay, self.data / "config.ini", self.data / "gt4r-options.txt"]
        before = {f: f.read_bytes() for f in files}

        def benchmark(source, success):
            out = source.with_suffix(".json")
            result = subprocess.run([APP, self.disc, "--benchmark", source, "--benchmark-out", out,
                                     "--benchmark-warmup", "10", "--benchmark-timeout", "90",
                                     "--benchmark-music", "off", "--headless"],
                                    env=dict(os.environ, TTR_DATA_DIR=str(self.data), GT4R_WINDOW="720x405"),
                                    capture_output=True, timeout=120)
            self.assertEqual(result.returncode == 0, success, result.stderr[-1300:])
            report = json.loads(out.read_bytes())
            self.assertEqual(report["valid"], success, report["error"])
            self.assertEqual({f: f.read_bytes() for f in files}, before)
            return report

        report = benchmark(replay, True)
        run, riding = report["benchmark"], report["replay"]
        self.assertTrue(run["input_locked"] and run["fixed_forward_playback"])
        self.assertTrue(riding["exact_playback_matches"])
        self.assertEqual(riding["end_state_check"], "tt_reference_playback")
        self.assertEqual((riding["course"], riding["bike"]), ("tt_testcourse_500m", "ttya0013"))
        self.assertGreater(riding["input_frames"], 1000)
        self.assertEqual(riding["input_frames"], riding["consumed_frames"])
        self.assertEqual(run["measured_frames"], riding["input_frames"] - 10)
        self.assertEqual(run["measured_sim_ticks"], run["measured_frames"])
        self.assertGreater(run["mean_fps"], 0)
        self.assertTrue(report["system"]["bike_reflections"])
        version = subprocess.check_output([APP, "--version"], text=True, timeout=15)
        for name, field in (("TT", "git_commit"), ("GT4", "gt4_revision"), ("GT3", "gt3_revision")):
            revision = report["system"][field] or "Unknown"
            self.assertIn(f"{name} revision  {revision}", version)
        damaged = replay.with_name("truncated.ttrp")
        damaged.write_bytes(before[replay][:12])
        rejected = benchmark(damaged, False)
        self.assertTrue(rejected["error"])
        self.assertEqual(rejected["benchmark"]["measured_frames"], 0)

    def test_replay_playlist(self):
        after = self.save_lesson()
        # Two distinct filenames give the playlist two independent entries.
        saved, = (self.data / "replays").glob("*.ttrp")
        # A native recording in a disc slot should use the same VFS
        # as the menu. The card playlist is empty for this first visit.
        mod = self.data / "mods" / "local"
        path = mod / "files" / "replayTT" / "Rdemo000" / "Rdemo000"
        path.parent.mkdir(parents=True)
        (mod / "mod.ini").write_text("[mod]\nname = Local ride\n")
        path.write_bytes(saved.read_bytes())
        result = self.run_game("local_demo", "wait96,triangle,wait1060,shot:demo,start,wait302,shot:again",
                               "TT theater attract Rdemo000", "TT playback tt_testcourse_500m",
                               "TT title camera update=0 target=0", "TT title camera update=900 target=0",
                               "TT theater end=2", "TT attract return arcade")
        phase = int(result.split("TT attract replay phase=")[1][0])
        self.assertIn(f"TT title camera dive={int(phase == 2)} riders=1", result)
        self.assertEqual(self.card.read_text(), after)
        path.unlink()
        copy = saved.with_name("second.ttrp")
        copy.write_bytes(saved.read_bytes())
        theater = "wait80,down,wait18,down,wait22,cross,wait262,"
        select = theater + "right,wait55,shot:folder,"
        add = ("cross,wait32,shot:list,right,wait43,shot:entry,down,wait25,down,wait24,shot:add,"
               "cross,wait65,shot:opt,cross,wait136,shot:added,cross,wait100,shot:ok,")
        self.run_game("create_list", select + add + "cross,wait120", "Common::Command::VBox::ToListMov")
        self.assertTrue((self.data / "memorycard" / "SCUS-97502LSTRPLAY").is_dir())
        self.run_game("append_list", select + "down,wait21," + add + "wait20",
                      "Common::Command::VBox::ToListMov")
        play = ("down,wait45,cross,wait146,shot:list,right,wait47,cross,wait33,shot:selected,"
                "right,wait50,shot:play,cross,wait390,shot:view,")
        log = self.run_game("series", theater + play + "wait2445,shot:second,start,wait240,shot:back",
                            "TT theater end=0", "TT theater end=2", trace_sound=True)
        # 3723E0 asks for group 10 on a replay finish. The US disc's
        # name for it is surprising even on a gold N-1 recording.
        self.assertEqual(log.count("Sound: stream bgm/us/tt_lose.ads"), 1)
        self.assertEqual(log.count("TT replay test goal code=2 tick=1684"), 1)
        order = [s.split("TT theater playlist ")[1] for s in log.splitlines() if "TT theater playlist " in s]
        self.assertCountEqual(order, [saved.name, copy.name])
        self.assertIn("ReplayTheaterRoot::Scroll::List::ReplayItem", log.split("TT theater end=2")[-1])
        # 33D870 uses Start alone. Cross must leave playback running.
        log = self.run_game("attract", "wait96,shot:title,triangle,wait550,shot:show,cross,wait120,"
                            "shot:still_playing,start,wait7,shot:fading,wait12,shot:dimmed,wait10,"
                            "shot:exited,wait222", "TT attract replay",
                            "TT theater attract " + order[0], "TT theater end=2", "TT attract return arcade")
        self.assertEqual(log.count("TT attract replay"), 1)
        before, closing = log.split("TT replay stop tick=")
        self.assertIn("still_playing.png", before)
        fading, exited = closing.split("TT theater end=2")
        self.assertIn("fading.png", fading)
        self.assertIn("dimmed.png", fading)
        self.assertIn("exited.png", exited)
        # Move the first file out of the replay folder. The launcher entry
        # skips it, plays the next and stops at two missing-file encounters.
        (saved.parent / order[0]).rename(self.data / "moved.ttrp")
        log = self.run_game("missing", "wait238," + play + "wait2280,shot:again",
                            "TT theater playlist " + order[1], "TT theater end=0", screen="theater")
        self.assertEqual(log.count("TT theater playlist "), 1)
        self.assertIn("ReplayTheaterRoot::Scroll::List::ReplayItem", log.split("TT theater end=0")[-1])

        # A card entry that was found but could not load is a negative
        # result at 10AAB8. It stops playback even with another good file.
        broken = saved.parent / order[0]
        broken.write_bytes(b"Truncated")
        bad = self.run_game("broken", "wait238," + play + "wait145,shot:again",
                            "TT theater: Invalid TT replay", screen="theater")
        self.assertNotIn("TT theater playlist ", bad)
        self.assertIn("ReplayTheaterRoot::Scroll::List::ReplayItem", bad.split("TT theater: Invalid TT replay")[-1])
        self.assertEqual(broken.read_bytes(), b"Truncated")
        broken.unlink()

        # Restore both entries and add a third. At the repeat threshold
        # the short-list rule no longer cuts the title sequence short.
        (self.data / "moved.ttrp").rename(saved.parent / order[0])
        third = saved.with_name("third.ttrp")
        third.write_bytes(saved.read_bytes())
        # New saves appear first. Labo's addPlayList appends, then calls
        # rotate(previous size) to put the new selection at the front.
        self.run_game("extend", select + add + "wait20", "Common::Command::VBox::ToListMov")
        log = self.run_game("continuous", "wait96,shot:title,triangle,wait540,shot:show,"
                            "wait2320,shot:second,wait2301,shot:movie,start,wait262,shot:back",
                            "TT attract demo_movie opening", "Menu movie mpeg/tt/opening_us.pss",
                            "TT attract return arcade")
        self.assertEqual(log.count("TT theater end=0"), 2)
        self.assertEqual([s.split("TT theater attract ")[1] for s in log.splitlines()
                          if "TT theater attract " in s], [third.name, order[0]])
        self.assertNotIn("TT theater end=2", log)
        self.assertEqual(self.card.read_text(), after)

    @unittest.skipUnless(os.environ.get("TTR_PLAYER_REPLAY"), "requires a native 2-lap Tsukuba Single Race .ttrp")
    def test_imported_replay_theater(self):
        source = Path(os.environ["TTR_PLAYER_REPLAY"])
        folder = self.data / "replays"
        saved = folder / source.name
        folder.mkdir()
        saved.write_bytes(source.read_bytes())
        self.assertEqual(saved.read_bytes(), source.read_bytes())
        log = self.run_game("imported_ride", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                            "cross,wait330,shot:play,wait15000,shot:back",
                            "TT theater single " + saved.name, "TT playback tt_tsukuba ttsu0020 slots=4 hold=0 ghost=0",
                            "TT theater end=0", screen="theater")
        self.assertEqual(log.count("TT theater end="), 1)
        self.assertIn("ReplayTheaterRoot::Scroll::List::ReplayItem", log.split("TT theater end=0")[-1])
        self.assertEqual(saved.read_bytes(), source.read_bytes())

    def test_battle_replay(self):
        saved = self.stage_replay("battle.ttrp")
        data = saved.read_bytes()
        self.assertIn(b"2P Battle", zlib.decompress(data[16:]))
        log = self.run_game("both_players", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                            "cross,wait480,shot:two_replays,wait820,shot:back", "TT theater single " + saved.name,
                            "TT playback tt_laguna ", "slots=2 hold=599", "TT theater end=0", screen="theater")
        self.assertEqual(log.count("TT theater end="), 1)
        self.assertEqual(saved.read_bytes(), data)
        self.assertFalse(list(self.data.rglob("*.ttr")))

    def test_event_replay(self):
        self.check_event_replay("cup-retired.ttrp", 406, 2616)

    def test_event_finish(self):
        self.check_event_replay("cup-finish.ttrp", 22133, 356760)

    def check_event_replay(self, name, frames, result):
        saved = self.stage_replay(name)
        before = saved.read_bytes()
        info = zlib.decompress(before[16:])
        self.assertIn(b"Championship", info)
        self.assertIn(f"lap = {frames} {result} 0 0 0".encode(), info)
        self.assertIn(b"grid = 3012", info)
        log = self.run_game("personal_round", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                            f"cross,wait307,shot:play,wait{frames+244},shot:back", "TT theater single " + saved.name,
                            "TT playback tt_apricot ", "TT theater end=0", screen="theater")
        self.assertEqual(log.count("TT theater end="), 1)
        self.assertFalse(list(self.data.rglob("*.ttr")))
        self.assertEqual(saved.read_bytes(), before)

    def test_challenge_replay(self):
        saved = self.stage_replay("tmax.ttrp")
        before = saved.read_bytes()
        self.assertIn(b"Challenge Mode", zlib.decompress(before[16:]))
        log = self.run_game("personal_challenge", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                            "cross,wait330,shot:play,wait6500,shot:back", "TT theater single " + saved.name,
                            "TT playback tt_tsukuba ", "TT replay test goal code=2 tick=5352",
                            "TT theater end=0", screen="theater")
        self.assertNotIn("Challenge won saved=1", log)
        self.assertEqual(saved.read_bytes(), before)
        self.assertFalse(list(self.data.rglob("*.ttr")))

    def test_school_replay(self):
        saved = self.stage_replay("school.ttrp")
        self.assertFalse(list((self.data / "demonstrations").glob("*.ttrp")))
        self.assertFalse(list(self.data.rglob("*.ttr")))
        before = saved.read_bytes()
        self.assertEqual(before[:8], b"GT4RRPL2")
        self.assertIn(b"License N-1", zlib.decompress(before[16:]))
        self.run_game("personal_n1", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                      "cross,wait932,shot:play,wait2510,shot:back", "TT theater single " + saved.name,
                      "TT playback tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=0", "TT theater end=0",
                      screen="theater")
        self.assertEqual(saved.read_bytes(), before)
        self.assertFalse(list(self.data.rglob("*.ttr")))
        # A personal School best run doubles as a loadable ghost.
        self.create_rider()
        self.run_game("imported_ghost", "wait80,down,wait30,cross,wait140,cross,wait130,cross,wait120,"
                      "cross,wait150,cross,wait190,right,right,right,wait38,cross,wait180,shot:entry,"
                      "cross,wait253,left,left,left,wait55,shot:loaded,cross,wait710,shot:race",
                      "TT command COMMAND_LOAD_GHOST", "TT ghost approach first=0 held=479",
                      "TT ride tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=1")
        self.assertNotIn("uslt10001 =", self.card.read_text())
        self.assertEqual(saved.read_bytes(), before)

    def test_license_theater_ghost_photo(self):
        after = self.save_lesson()
        commands = "wait80,down,wait18,down,wait22,cross,wait262,right,wait55,cross,wait32,right,wait43"
        theater = commands + ",cross,wait105,wait344,wait554"
        # Use the saved ride from Theater. The loop needs both the last
        # thumbnail and the neighboring exposure after the countdown.
        result = self.run_game("best", commands + ",down,wait45,cross,wait520,left,wait85,shot:grid,"
                      "cross,wait205,shot:develop,square,wait212,shot:again,triangle,wait203,shot:back",
                      "TT Best Shot count=6", "TT Best Shot develop=6",
                      "PhotoSaveProject::PreviewRoot::PR",
                      "TTBestShotProject::TopRoot::ScrollWindow::clip::space::item5")
        self.assertIn("TTBestShotProject::TopRoot::ScrollWindow::clip::space::item5",
                      result.split("PhotoSaveProject::PreviewRoot::PR", 1)[1])
        self.assertNotEqual((self.data / "grid.png").read_bytes(),
                            (self.data / "develop.png").read_bytes())
        replay = self.run_game("theater", theater + ",shot:play,wait120,shot:run,square,wait50,"
                      "shot:dive,cross,wait80,shot:cut,square,wait40,shot:display",
                      "LaboModeProject::ReplayTheaterRoot::Scroll::List::ReplayItem",
                      "TT playback tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=0", trace_video=True)
        self.assertIn("TT optics view=0 replay=1 split=0 haze=0 vignette=1", replay)
        self.assertGreaterEqual(replay.count("TT Dive tick="), 2)
        config = self.data / "config.ini"
        previous = config.read_text()
        config.write_text(previous + "\n[replays]\ngt4_photo_pause = off\n"
                          "[video]\nreplay_vignette = off\ndepth_of_field = off\n")
        paused = self.run_game("hold_theater", theater + ",wait155,select,wait80,shot:hold,select,wait74",
                               "TT replay paused=1", "TT replay paused=0", trace_video=True)
        self.assertIn("TT optics view=0 replay=1 split=0 haze=0 vignette=0 depth=0", paused)
        self.assertNotIn("TT viewfinder", paused)
        holds = re.findall(r"TT replay paused=(\d) tick=(\d+)", paused)
        self.assertEqual(holds[0][1], holds[1][1])
        config.write_text(previous)
        with (self.data / "gt4r-options.txt").open("a") as settings:
            # Loading a ghost explicitly bypasses Automatic Ghost (114370).
            settings.write("display_license_bestline = 0\nautomatic_ghost = 0\n")
        ghost = self.run_game("ghost", "wait84,down,wait18,cross,wait156,up,wait27,left,wait33,cross,"
                              "wait113,cross,wait132,cross,wait163,right,right,right,wait38,cross,wait180,"
                              "cross,wait253,left,left,left,wait55,shot:loaded,cross,wait555,shot:race,"
                              "start,wait93,down,wait18,cross,wait555,shot:retried",
                              "TT command COMMAND_LOAD_GHOST",
                              "TT ghost approach first=0 held=479", "TT ghost ready before release tick=0",
                              "TT ride tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=1",
                              "TT display slot=0 view=1 metric=1 line=0", trace_input=True)
        self.assertEqual(ghost.count("TT ghost ready before release tick=0"), 1)
        self.assertEqual(ghost.count("TT ghost approach first=0 held=479 ready=1"), 2)
        self.assertEqual(ghost.count("TT ride tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=1"), 2)
        self.run_game("shoot", theater + ",select,wait48,square,wait37,cross,wait104,start,"
                      "wait128,up,wait32,cross,wait38,shot:film,up,up,wait22,cross,wait47,"
                      "shot:film2,down,wait40,cross,wait108,shot:film3,cross,wait170,"
                      "shot:film4,cross,wait139", "PhotoSaveProject::PreviewRoot::PR")
        images = list((self.data / "memorycard").glob("SCUS-97502F*/thumbnail"))
        self.assertEqual(len(images), 1)
        self.assertGreater(images[0].stat().st_size, 0)
        photo_lab = "wait84,down,wait18,cross,wait156,left,wait38,cross,wait170,cross,wait213"
        self.run_game("develop", photo_lab + ",right,wait49,cross,wait95,right,wait25,cross,wait183,cross,"
                      "wait203,shot:preview,cross,wait163,start,wait180,cross,wait330,shot:developed,"
                      "cross,wait255",
                      "LaboModeProject::PhotoRoot::Common::Command::VBox::Development",
                      "PhotoSaveProject::PreviewRoot::PR")
        prints = list((self.data / "memorycard").glob("SCUS-97502P*/thumbnail"))
        self.assertEqual(len(prints), 1)
        self.assertGreater(prints[0].stat().st_size, 0)
        # The live viewfinder has a real destination picker, unlike the
        # developed-photo shortcut to the rider's card. Inspect the actual
        # USB JPEG. The first luminance entries distinguish 95 from 50.
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('photo_quality = "STANDARD"\nustorage_photo_quality = "SUPER_FINE"\n'
                           'photo_save_slot = 2\n')
        self.run_game("usb", theater + ",select,wait48,square,wait37,cross,wait104,start,wait128,"
                      "shot:destination,cross,wait136,shot:saving,cross,wait197,shot:usb_ok,cross,wait134",
                      "PhotoSaveProject::SaveDialog::Dialog::Buttons::Yes",
                      "TTCursorProject::ConfirmDialog::Dialog::Buttons::OK")
        jpeg = (self.data / "photos" / "img0001.jpg").read_bytes()
        self.assertTrue(jpeg.startswith(b"\xff\xd8") and jpeg.endswith(b"\xff\xd9"))
        table = jpeg.index(b"\xff\xdb\x00\x43\x00") + 5
        self.assertEqual(jpeg[table:table+4], bytes([2, 1, 1, 1]))
        self.assertEqual(list((self.data / "memorycard").glob("SCUS-97502P*/thumbnail")), prints)
        self.run_game("album", photo_lab + ",down,wait28,cross,wait145,shot:photos,right,wait48,"
                      "cross,wait72,right,wait30,shot:cmd,down,wait24,cross,wait145,shot:create_list,"
                      "cross,wait188,shot:newlist,cross,wait159,shot:added",
                      "PhotoRoot::Common::Command::VBox::ToSlide")
        self.assertTrue((self.data / "memorycard" / "SCUS-97502LSTSLIDE").is_dir())
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write("slide_bgm_volume_raw = 64\n")
        show = self.run_game("slideshow", photo_lab + ",down,wait23,down,wait26,cross,wait188,"
                             "shot:list,right,wait39,shot:selection,right,wait36,down,wait22,shot:play,"
                             "cross,wait390,shot:slide1,wait300,shot:slide2")
        # WorldRoot can also display saved photos. Check the full-screen show itself.
        self.assertIn("PhotoRoot::Common::Command::VBox::Play", show)
        scene = show.split("PhotoRoot::Common::Command::VBox::Play")[-1]
        self.assertIn("TT album photos=1", scene)
        self.assertIn("TT album load=1", scene)
        self.assertRegex(scene, r"TT menu stream=\S+ volume=0\.650000")
        self.assertEqual(self.card.read_text(), after)

    @staticmethod
    def start_ftr():
        return ("wait80,down,wait30,cross,wait140,cross,wait130,shot:world,right,wait28,cross,"
                "wait152,shot:mode,cross,wait139,shot:bike,cross,wait146,shot:pick,cross,wait176,"
                "shot:models,cross,wait212,shot:color,cross,wait153,shot:confirm,cross,wait231,"
                "shot:quick,cross")

    def test_challenge_foul_retry(self):
        self.create_rider()
        # Let the motion finish and choose the movie's default Retry item.
        # The live session keeps advancing after recording has closed.
        log = self.run_game("foul", self.start_ftr() + ",wait800,shot:fallen,wait203,shot:choices,"
                            "cross,wait248,shot:retry",
                            "TT test board code=-1 grade=3 movie=1 orbit=1 tick=420",
                            "TT test exit retry=1 tick=1052 recorded=900")
        self.assertEqual(log.count("TT ride tt_mini ttho0008 slots=2 hold=0"), 2)
        self.assertNotIn("challenge = ", self.card.read_text())

    def test_challenge_and_prize(self):
        self.create_rider()
        # Generate host controls on the same disc. The rider has to win by
        # leading for ten seconds, even though the final sort puts it second.
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        ride = subprocess.run([driver, DISC, "pursuit", "--keys"], capture_output=True,
                              check=True, text=True, timeout=90).stdout.splitlines()[-1]
        request = self.start_ftr() + ",wait9,"
        # Replay the win. Leave the instruments off at the first split, then
        # press Square twice. Restart before accepting the pending prize.
        log = self.run_game("challenge", request + ride + ",wait120,shot:goal,wait300,shot:results,down,"
                      "wait25,cross,wait235,shot:after,right,wait32,cross,wait1434,shot:plain,"
                      "square,wait96,shot:dive,square,wait900,shot:display,wait3410,shot:chasing,"
                      "wait389,shot:final,wait500,shot:returned,triangle,wait208,shot:award",
                      "TT request challenge ttc01_honda_ftr223_tri_05", "TT command COMMAND_START",
                      "TT ride tt_mini ttho0008 slots=2 hold=0",
                      "TT result ttc01_honda_ftr223_tri_05 ms=105166 place=2 Challenge won saved=1",
                      "TT test board code=2 grade=0 movie=1 orbit=1", "TT test exit retry=0",
                      "TT command COMMAND_EXIT", "TTmodeProject::PresentRoot::CarPane::FG::OK",
                      "TT board tick=1058 effect=chime2 order=[L3P2] value=[ -3]",
                      "TT board tick=5769 effect=reach order=[L2P1] value=[ 10]",
                      "TT board tick=6188 effect=count2_s1 order=[L1P1] value=[ 03]",
                      "TT board tick=6368 effect=count2_s2 order=[L1P2] value=[ 00] replay=0",
                      "TT replay test goal code=2 tick=6368", trace_sound=True)
        live, replay = log.split("TT command COMMAND_REPLAY", 1)
        self.assertNotIn("TT board tick=1058 ", replay)
        self.assertIn("TT board tick=2272 effect=chime2 order=[L3P2] value=[ -2] replay=1", replay)
        self.assertIn("TT board tick=6368 effect=count2_s2 order=[L1P2] value=[ 00] replay=1", replay)
        for phase, splits in ((live, 6), (replay, 5)):
            for name, count in (("chime2", splits), ("reach", 1), ("count2_d", 6),
                                ("count2_s1", 3), ("count2_s2", 1)):
                self.assertEqual(phase.count(f"Sound: {name} at "), count, name)
        pending = self.card.read_text()
        self.assertIn("challenge = ttc01_honda_ftr223_tri_05 0", pending)
        self.assertNotIn("\nhonda_ftr223_tri_05 = ", pending)
        self.assertIn("days = 1\n", pending)
        self.run_game("prize", "wait84,down,wait18,cross,wait332,shot:resume,cross,wait291,"
                      "shot:reward,cross,wait262,shot:reward2,cross,wait271,shot:again,cross,"
                      "wait291,shot:prized,cross,wait324,shot:home",
                      "TTmodeProject::PresentRoot::CarPane::FG::OK", "TTmodeProject::MachineListRoot")
        saved = self.card.read_text()
        self.assertNotIn("challenge = ", saved)
        self.assertIn("ttc01_honda_ftr223_tri_05 = 1 0 105166 105166 1", saved)
        self.assertIn("days = 2\ndistance = 0 0\nday_event = 1 0 4 0 0 1121", saved)
        self.assertIn("\nhonda_ftr223_tri_05 = 0 ", saved)
        log = self.run_game("owned", "wait84,down,wait18,cross,wait260,cross,wait241,cross,"
                            "wait325,shot:garage", "TTmodeProject::MachineListRoot")
        self.assertNotIn("TTmodeProject::PresentRoot", log)
        self.assertEqual(self.card.read_text(), saved)

    def test_world_podium(self):
        self.world_podium("", "tt", 184)

    def test_world_decline(self):
        slot = self.data / "tt"
        slot.mkdir()
        generator = APP.with_name("tt_menu_test" + APP.suffix)
        subprocess.run([generator, DISC, slot, "--world"], check=True, timeout=90)
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write("can_watch_ending = 1\n")
        self.run_game("decline", "wait84,down,wait18,cross,wait332,cross,wait291,cross,wait262,"
                      "cross,wait271,cross,wait291,left,wait26,cross,wait580,start,wait344",
                      "Menu movie mpeg/tt/start_game.pss", "::GetDeckenPopup::Dialog::Buttons::No",
                      "Menu movie mpeg/tt/ending_us.pss", "::WorldRoot::ScrollWindow::clip::space::Home")
        saved = (slot / "riders" / "rider-1.ttr").read_text()
        self.assertIn("options = 175 1 0 0 1 0 1\n", saved)
        self.assertIn("ducati_999r_rm_05 = 15\n", saved)
        self.assertNotIn("[numbers]", saved)
        self.assertIn("shei0018 = 2\n", saved)
        self.check_world_bike(saved)

    def test_title_movies(self):
        # Cancel enters the title's demonstration sequence. MovieRoot
        # has no focused button. Both Activate and Start skip it.
        log = self.run_game("return", "wait96,shot:title,triangle,wait209,shot:opening,cross,"
                            "wait156,shot:again,wait1230,shot:idle,start,wait153,shot:loaded",
                            "TT attract demo_movie opening", "Menu movie mpeg/tt/opening_us.pss",
                            "TT attract return arcade")
        self.assertIn("TT attract unsupported recording replayTT/Rdemo000/Rdemo000", log)
        self.assertIn("TT attract unsupported recording replayTT/Rdemo001/Rdemo001", log)
        self.assertEqual(log.count("TT attract demo_movie opening"), 2)
        self.assertEqual(log.count("TT attract return arcade"), 2)

    def test_movie_settings(self):
        # The saved flag is applied in the disc's demonstration script.
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('enableAC3 = 1\nsound_type = "PROLOGIC2"\n')
        log = self.run_game("sound", "wait96,triangle,wait209,shot:opening,cross,wait156,shot:again",
                            "TT attract demo_movie opening", "TT attract return arcade")
        self.assertRegex(log, r"Movie mpeg/tt/opening_us\.pss: Dolby Digital (5\.1|unavailable, using standard audio)")

    def test_loading_pages(self):
        self.create_rider()
        self.card.write_text(self.card.read_text().replace("days = 0", "days = 2"))
        # A fresh configuration must show the disc loading pages by default.
        (self.data / "config.ini").write_text("[video]\naspect = 4:3\n")
        self.run_game("quick", "wait84,down,wait18,cross,wait142,shot:load_logo,wait292,shot:world,"
                      "up,wait27,left,wait33,cross,wait113,cross,wait132,cross,wait117,shot:load_class,"
                      "wait158,shot:lesson1", "TT loading black original", "TT loading capture original",
                      "TT request license lt10001")

    def championship_entry(self, preview=False, model='yamaha_tmax_rm_05', index=6):
        # Give this temporary rider the required racing model.
        self.create_rider()
        save = self.card.read_text().replace("days = 0", "days = 2")
        # Both the selected paint in [tt] and the owned paint in [bikes]
        # must refer to the same copy of the replacement model.
        self.card.write_text(save.replace("paint = 1\n", "paint = 0\n", 1)
                             .replace("honda_forza_z_05 = 1 ", "honda_forza_z_05 = 0 ", 1)
                             .replace("honda_forza_z_05", model))
        world = "wait84,down,wait18,cross,wait228,up,wait35,right,wait34,cross,wait180"
        enter = (world + ",cross,wait153" + ",down,wait23" * index
                 + ",cross,wait120,cross,wait185")
        if preview:
            return enter + ",right,wait65,cross,wait162,right,wait45,cross,wait270"
        enter += ",cross,wait170,cross,wait365"
        resume = world + ",shot:resume,cross,wait250"
        return enter, resume

    def test_championship_setup_and_form(self):
        # The quick page changes both selections after the four bikes
        # have loaded. Starting qualifying must sample them again.
        enter, _ = self.championship_entry()
        tune = (",right,wait38,right,wait40,cross,wait160,up,wait25,cross,wait38,down,wait25,"
                "cross,wait160,cross,wait140,up,wait27,up,wait27,up,wait27,cross,wait55,right,wait28,"
                "cross,wait36,down,wait22,down,wait22,down,wait22,cross,wait160,triangle,wait162,"
                "shot:changed,triangle,wait110,shot:confirm,cross,wait235")
        form = (",right,wait39,cross,wait145,up,wait30,cross,wait58,down,wait22,cross,wait62,"
                "down,wait30,cross,wait133")
        race = (",left,wait35,left,wait36,cross,wait347,shot:qual,start,wait80,down,wait19,"
                "cross,wait220,shot:after,left,wait38,cross,wait326")
        log = self.run_game("changed_grid", enter + tune + form + race,
                            "TT command COMMAND_SETTINGS", "OptionMenu::popup::vbox::Form B",
                            "TT command COMMAND_FREE_QUALIFY", "TT command COMMAND_START")
        grid, sessions = log.split("TT command COMMAND_FREE_QUALIFY")
        self.assertIn("height=175 roll=9.0", grid)
        self.assertIn("bike=ttya0024 paint=0 preload=6/6", grid)
        for run in sessions.split("TT command COMMAND_START"):
            self.assertIn("TT form race type=0 height=175 roll=-2.0 seat=0.008", run)
            self.assertIn("TT entry race slot=0 bike=ttya0024 paint=0 preload=6/7", run)
            self.assertIn("TT ride tt_newyork ttya0024 slots=4", run)
            self.assertNotIn("height=175 roll=9.0", run)
        self.assertIn("[active_set]\nyamaha_tmax_rm_05 = 1", self.card.read_text())

    def test_series_draw_and_restore(self):
        # In this field two rivals change places under TT's integer kg/PS
        # sort. A one-make grid cannot distinguish a fresh draw from resume.
        riders = ("yamaha_tzr250spr_rm_95", "honda_nsr250r_se_rm_93",
                  "yamaha_rz250_rm_80", "honda_ns250r_rm_84")
        enter, resume = self.championship_entry(model=riders[0], index=7)
        first = self.run_game("draw", enter + ",right,wait50,cross,wait325,shot:practice,"
                              "start,wait80,down,wait19,cross,wait180,shot:grid,left,wait48,cross,wait325,shot:start",
                              "TT request championship tt_2sto_0300", "TT qualifying time=-1 grid=4",
                              "TT command COMMAND_START", "TT ride tt_grandvalley_east ttya0026 slots=4")
        second = self.run_game("restored", resume + ",shot:grid,cross,wait320,shot:start",
                               "TT series tt_2sto round=1 grid=4", "TT command COMMAND_START")
        for log, order in ((first, (4, 1, 2, 3)), (second, (4, 1, 3, 2))):
            race = log.split("TT command COMMAND_START")[-1]
            for slot, (bike, place) in enumerate(zip(riders, order)):
                line = f"{place} slot={slot} bike={bike}"
                self.assertIn("TT championship row=" + line + " points=0", log)
                self.assertIn("TT championship start=" + line, race)

    def test_event_preview(self):
        enter = self.championship_entry(preview=True)
        with (self.data / "gt4r-options.txt").open("a") as options:
            options.write('\nprofessional_control_1p = "PRO"\nactive_steering_1p = 1\n'
                          'strict_judgment = 1\nautomatic_gear = 0\n')
        before = self.card.read_text()
        keys = (enter + ",wait231,shot:play,cross,wait65,shot:onboard,up,wait60,shot:changed"
                ",select,wait50,shot:paused,start,wait75,shot:pause2,triangle,wait54"
                ",square,wait152,shot:dive,square,wait89,shot:normal,start,wait15,shot:fade,wait355,shot:back")
        log = self.run_game("preview", keys, "TT request race_view tt_tmax_0301",
                            "TT demo tt_newyork ttya0024 slots=4", "TT rules laps=3 standing=0 strict=0 active=0",
                            "TT controls slot=0 separate=0 auto_tuck=1 rumble=1 manual=0",
                            "TT preview view=0 target=0 dive=0", "TT preview view=0 target=3 dive=0",
                            "TT preview view=-1 target=3 dive=1", "TT preview view=-1 target=3 dive=0",
                            "TT preview stop tick=", trace_input=True)
        pause = re.findall(r"TT preview paused=(\d) tick=(\d+)", log)
        self.assertEqual(len(pause), 2)
        self.assertEqual(pause, [("1", pause[0][1]), ("0", pause[0][1])])
        self.assertEqual(log.count("TT preview stop tick="), 1)
        self.assertIn("TT focus ttmode TTmodeProject::EventCourseRoot::ScrollWindow", log.split("TT preview stop tick=")[1])
        self.assertNotIn("TT series points", log)
        for a, b in (("play", "onboard"), ("onboard", "changed"), ("dive", "normal"), ("normal", "fade")):
            self.assertNotEqual((self.data / (a + ".png")).read_bytes(), (self.data / (b + ".png")).read_bytes())
        # Entering the event advances the diary. Watching the CPU field
        # earns no mileage, result, reward or championship progress.
        expected = before.replace("paint = 0\n", "", 1).replace("days = 2", "days = 3")
        expected = expected.replace("distance = 0 0\n", "distance = 0 0\nday_event = 3 14 14 0 0 150323859803\n")
        self.assertEqual(self.card.read_text(), expected)

    @unittest.skipUnless(os.environ.get("TTR_GAME_SERIES") == "1", "timed desktop qualification")
    def test_timed_championship_grid(self):
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        enter, _ = self.championship_entry()
        ride = subprocess.run([driver, DISC, "tmax_qualify", "--keys"], capture_output=True,
                              check=True, text=True, timeout=450).stdout.splitlines()[-1]
        leave = ",start,wait80,down,wait19,cross,wait180"
        # A second practice without a timed lap leaves this order intact.
        keys = (enter + ",right,wait50,cross,wait9," + ride + ",shot:flying" + leave +
                ",shot:qualified,cross,wait325" + leave +
                ",shot:retained,left,wait50,cross,wait295,shot:start")
        log = self.run_game("timed_grid", keys, "TT request championship tt_tmax_0300",
                            "TT ride tt_newyork ttya0024 slots=4", "TT qualifying time=142604 grid=4",
                            "TT qualifying time=-1 grid=4", "TT command COMMAND_START")
        first, second = log.split("TT qualifying time=")[1:]
        race = second.split("TT command COMMAND_START")[-1]
        for slot, place in enumerate((4, 2, 3, 1)):
            entry = f"{place} slot={slot} bike=yamaha_tmax_rm_05"
            for label in (first, second):
                self.assertIn("TT championship row=" + entry + " points=0", label)
            self.assertIn("TT championship start=" + entry, race)
        self.assertIn("[series]\nid = tt_tmax\nround = 0", self.card.read_text())

    @unittest.skipUnless(os.environ.get("TTR_GAME_SERIES") == "1", "three-lap career entry")
    def test_street_race_from_garage(self):
        self.create_rider()
        # Same Forza Z color as the Grand Valley East reference slot.
        initial = self.card.read_text().replace("days = 0", "days = 2")
        self.card.write_text(initial.replace("paint = 1\n", "paint = 4\n", 1)
                             .replace("honda_forza_z_05 = 1 ", "honda_forza_z_05 = 4 ", 1))
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        ride = subprocess.run([driver, DISC, "street", "--keys"], capture_output=True,
                              check=True, text=True, timeout=450).stdout.splitlines()[-1]
        pad = self.data / "street.pad"
        subprocess.run([driver, DISC, "street", pad], check=True, capture_output=True, timeout=450)
        enter = ("wait84,down,wait18,cross,wait228,up,wait35,right,wait34,cross,wait180,cross,wait153,"
                 "shot:event,cross,wait150,shot:cup,cross,wait190,shot:circuit,cross,wait188,shot:ready,"
                 "cross,wait331,shot:grid,cross,wait9,")
        leave = (",wait515,shot:finish,cross,wait340,shot:movie,start,wait285,shot:after,"
                 "triangle,wait228,shot:exit")
        log = self.run_game("street", enter + ride + leave, "TT request solo_event tt_street_1_0001",
                            "TT entry race slot=0 bike=ttho0032 paint=4",
                            "TT entry race slot=1 bike=ttya0010 paint=0", "TT Single results first=2 tick=19954",
                            "TT playback tt_grandvalley_east ttho0032 slots=2",
                            "TTQuickRaceEventProject::AfterRoot", "TT command COMMAND_EXIT", trace_input=True)
        # Compare the launcher input path to the packets consumed by both
        # conductors in Session.test_career_from_preview.
        raw = pad.read_bytes()
        self.assertEqual(len(raw), 19954 * 16)
        inputs = re.findall(r"TT input tick=(\d+) slot=0 count=0 kind=(\d+) flags=(\d+) "
                            r"steer=(-?\d+) gas=(\d+) brake=(\d+)", log)
        self.assertEqual(len(inputs), 20518)
        for i, args in enumerate(inputs):
            if i < 19954:
                packet = struct.unpack_from("<BBxxhxxhh", raw, 16*i)
            elif i in (20470, 20471):  # Cross on the results screen
                packet = (2, 0, 0, 4096, 0)
            else:
                packet = (0, 0, 0, 0, 0)
            tick, kind, flags, steer, gas, brake = map(int, args)
            self.assertEqual((tick, flags, kind, steer, gas, brake), (i, *packet))
        card = self.card.read_text()
        self.assertIn("tt_street_1_0001 = 2 0 329888 108900 1", card)
        self.assertIn("days = 3", card)
        self.assertIn("races = 1 0", card)
        self.assertIn("day_event = 3 1 14 0 108900 150323859787", card)
        self.assertIn("distance = 9281 0", card)

    @unittest.skipUnless(os.environ.get("TTR_GAME_SERIES") == "1", "full nine-lap desktop series")
    def test_scored_championship(self):
        # Drive every round through the game's ordinary controls. Between
        # rounds even the application process goes away. Only the rider
        # file carries the entrants, their paints and the points forward.
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        enter, resume = self.championship_entry()
        paints = None
        for n, (track, tick, elapsed, best) in enumerate((
            ("newyork", 26116, 431069, 142901),
            ("apricot", 21028, 346313, 114715),
            ("akasaka", 28049, 463347, 153470)
        ), 1):
            ride = subprocess.run([driver, DISC, f"tmax{n}", "--keys"], capture_output=True,
                                  check=True, text=True, timeout=450).stdout.splitlines()[-1]
            keys = (enter if n == 1 else resume) + ",cross,wait9," + ride
            keys += ",wait515,shot:finish,cross,wait154,shot:points,cross,wait303,shot:added"
            if n > 1:
                keys += ",cross,wait225,cross,wait245,shot:standings,cross,wait236"
            log = self.run_game(f"scored{n}", keys,
                                f"TT series tt_tmax round={n} grid=4 total={3*(n-1)} final={int(n==3)}",
                                f"TT ride tt_{track} ttya0024 slots=4",
                                f"TT Single results first=2 tick={tick}",
                                f"TT playback tt_{track} ttya0024 slots=4")
            card = self.card.read_text()
            self.assertIn(f"tt_tmax_030{n} = 4 0 {elapsed} {best} 1", card)
            for row, (slot, earned) in enumerate(((1, 10), (2, 6), (3, 4), (0, 3))):
                for phase in ([1] if n == 1 else [1, 2, 3]):
                    self.assertIn(f"TT series points phase={phase} row={row} slot={slot} "
                                  f"before={earned*(n-1)} add={earned} total={earned*n}", log)
                if n < 3:
                    self.assertIn(f"\n{slot} = yamaha_tmax_rm_05 {earned*n}\n", card)
            if n < 3:
                self.assertIn(f"[series]\nid = tt_tmax\nround = {n}", card)
                grid = [line for line in card.split("[series]\n")[1].split("\n[")[0].splitlines()
                        if line.startswith("paint")]
                self.assertEqual(grid, [f"paint{i} = {i}" for i in range(4)])
                self.assertNotIn("\nplates = ", card)
                if paints is not None:
                    self.assertEqual(grid, paints)
                paints = grid
        self.assertNotIn("[series]", card)
        self.assertIn("tt_tmax_0300 = 4 0 0 0 1", card)

    @unittest.skipUnless(os.environ.get("TTR_TMAX_CARD"), "set TTR_TMAX_CARD to a suspended TMAX .ps2 card")
    def test_editor_suspended_card(self):
        # Win the TMAX RM, keep paint 1 and number 5, then exit the first
        # race in last place. Suspend at Apricot Hill and save to a PS2 card.
        source = Path(os.environ["TTR_TMAX_CARD"])
        card = self.stage_import(source)
        self.run_game("host_import_grid", "wait36,cross,wait24," + "down,wait8," * 5 +
                      "cross,wait16,shot:host_standings,triangle,wait16,start,wait23,shot:host_saved",
                      "TT editor saved rider-1.ttr backup=", screen="saveeditor")
        self.assertEqual(card.read_bytes(), source.read_bytes())
        expected = (self.data / "tt" / "riders" / "rider-1.ttr").read_bytes()
        with TemporaryDirectory() as temp:
            program = APP.with_name("tt_tour_test" + APP.suffix)
            subprocess.run([program, DISC, "--import-card", card, temp], check=True, timeout=90)
            self.assertEqual((Path(temp) / "riders/rider-1.ttr").read_bytes(), expected)
        self.assertIn(b"[series]\nid = tt_tmax\nround = 1\n", expected)
        self.assertIn(b"[plates]\nyamaha_tmax_rm_05 = 5\n", expected)
        self.assertNotIn(b"\nplates = ", expected)
        self.run_game("resume_grid", "wait84,down,wait18,cross,wait228,up,wait35,right,wait34,cross,wait180,"
                      "shot:resume,cross,wait250,shot:grid", "TT series tt_tmax round=2 grid=4 total=0 final=0",
                      "TT championship row=4 slot=0 bike=yamaha_tmax_rm_05 points=0 paint=1 plate=5",
                      "TT championship row=1 slot=1 bike=yamaha_tmax_rm_05 points=10 paint=3 plate=-1",
                      "TT championship row=2 slot=2 bike=yamaha_tmax_rm_05 points=6 paint=2 plate=-1",
                      "TT championship row=3 slot=3 bike=yamaha_tmax_rm_05 points=4 paint=0 plate=-1")

    def test_championship_numbers(self):
        enter, resume = self.championship_entry()
        # Distinguish the player's garage number from the three numbers
        # assigned during the draw. Both paths resume the same round.
        self.card.write_text(self.card.read_text().replace("[end]", "[plates]\nyamaha_tmax_rm_05 = 5\n\n[end]"))
        advance = (",cross,wait270,start,wait92,down,wait20,cross,wait103,down,wait16,cross,wait250,"
                   "right,right,right,wait55,cross,wait272,shot:second")
        live = self.run_game("retained", enter + advance, "TT command COMMAND_NEXT_RACE",
                             "TT series tt_tmax round=2 grid=4")
        self.assertNotIn("\nplates = ", self.card.read_text())
        restored = self.run_game("rehydrated", resume + ",shot:second", "TT series tt_tmax round=2 grid=4")
        for i, plate in enumerate((5, 31, 84, 40)):
            self.assertGreaterEqual(live.count(f"paint={i} plate={plate}"), 2)
            self.assertIn(f"paint={i} plate={5 if i == 0 else -1}", restored)

    def test_editor_championship(self):
        # A suspended one-make field has four equal labels. Keep identities
        # by slot through the editor and the next grid sort.
        _, resume = self.championship_entry()
        field = "[series]\nid = tt_tmax\nround = 1\n"
        for i, score in enumerate((10, 6, 4, 3)):
            field += f"{i} = yamaha_tmax_rm_05 {score}\npaint{i} = {i}\n"
        self.card.write_text(self.card.read_text().replace("[end]", field + "\n[end]"))
        before = self.card.read_bytes()
        visit = "wait34,cross,wait20," + "down,wait10," * 5 + "shot:host_series,cross,wait18,shot:host_standings,"
        self.run_game("host_editor_points", visit + "cross,wait20", screen="saveeditor")
        self.assertEqual(self.card.read_bytes(), before)
        self.run_game("restored_points", resume + ",shot:grid",
                      "TT series tt_tmax round=2 grid=4 total=10 final=0",
                      "TT championship row=4 slot=0 bike=yamaha_tmax_rm_05 points=10",
                      "TT championship row=1 slot=1 bike=yamaha_tmax_rm_05 points=6",
                      "TT championship row=2 slot=2 bike=yamaha_tmax_rm_05 points=4",
                      "TT championship row=3 slot=3 bike=yamaha_tmax_rm_05 points=3")
        self.assertIn(field, self.card.read_text())
        self.run_game("host_editor_retire", visit + "cross,wait15,down,wait16,cross,wait15,shot:host_retire,"
                      "cross,wait16,start,wait18,shot:host_saved", "TT editor saved rider-1.ttr backup=rider-1-",
                      screen="saveeditor")
        self.assertNotIn("[series]", self.card.read_text())

    def test_abandon_championship(self):
        enter, resume = self.championship_entry()
        self.run_game("new_series", enter + ",shot:first_round", "TT series tt_tmax round=1")
        self.assertIn("[series]\nid = tt_tmax", self.card.read_text())
        # sureNoSuspended asks both questions before abandonRace.
        decline = resume.split(",shot:resume", 1)[0] + ",right,wait27,cross,wait212,shot:abandon"
        self.run_game("retain_series", decline + ",left,wait29,cross,wait230,triangle,wait240,cross,wait285",
                      "TT focus arcade TTArcadeProject::TopRoot::StartScroll::SelectBox::TTmode")
        self.assertIn("[series]\nid = tt_tmax", self.card.read_text())
        self.run_game("leave_series", decline + ",cross,wait212,shot:confirmed,cross,wait255,"
                      "triangle,wait259,cross,wait300,shot:returned",
                      "TT focus ttmode TTCursorProject::ConfirmDialog::Dialog::Buttons::OK",
                      "TT focus arcade TTArcadeProject::TopRoot::StartScroll::SelectBox::TTmode")
        self.assertNotIn("[series]", self.card.read_text())
        self.assertIn("days = 2", self.card.read_text())

    def test_championship(self):
        enter, resume = self.championship_entry()
        retire = (",cross,wait270,shot:start,start,wait92,shot:pause,down,wait20,cross,wait103,"
                  "shot:confirm,down,wait16,cross,wait250,shot:points")
        self.run_game("qualify", enter + ",shot:grid,right,wait50,cross,wait325,shot:practice,"
                      "start,wait80,down,wait19,cross,wait180", "TT request championship tt_tmax_0300",
                      "TT cursor target TTmodeProject::EventRaceRoot::ScrollBox::SelectBox::EventItem5::Number",
                      "TT command COMMAND_FREE_QUALIFY", "TT qualifying time=-1 grid=4")
        self.assertIn("[series]\nid = tt_tmax\nround = 0", self.card.read_text())
        # Make only this temporary rider's replacement file unwritable.
        # The already confirmed retirement must not retry on every tick,
        # advance the series or lose the retirement flag on a manual retry.
        before = self.card.read_bytes()
        blocked = self.card.with_suffix(".ttr.tmp")
        blocked.mkdir()
        (blocked / "occupied").touch()
        log = self.run_game("card_full", resume + retire + ",right,wait22,cross,wait81,"
                            "shot:retry_save,triangle,wait76,shot:back_to_pause",
                            "TT ride tt_newyork ttya0024 slots=4")
        attempts = re.findall(r"TT save blocked at tick=(\d+) retired=(\d)", log)
        self.assertEqual(len(attempts), 2)
        self.assertEqual(attempts[0], attempts[1])
        self.assertEqual(attempts[0][1], "1")
        self.assertNotIn("TTQuickChampionshipProject::AfterRoot", log)
        self.assertEqual(self.card.read_bytes(), before)
        (blocked / "occupied").unlink()
        blocked.rmdir()
        self.run_game("round1", resume + retire, "TT series tt_tmax round=1 grid=4 total=0 final=0",
                      "TT ride tt_newyork ttya0024 slots=4", "TTQuickChampionshipProject::AfterRoot")
        card = self.card.read_text()
        self.assertIn("round = 1", card)
        for pts in [0, 10, 6, 4]:
            self.assertIn("yamaha_tmax_rm_05 " + str(pts) + "\n", card)
        self.run_game("round2", resume + retire + ",right,right,right,wait55,cross,wait272,shot:finalgrid",
                      "TT series tt_tmax round=2 grid=4 total=0 final=0", "TT command COMMAND_NEXT_RACE",
                      "TT series tt_tmax round=3 grid=4 total=0 final=1")
        self.run_game("round3", resume + retire + ",left,wait48,cross,wait322,shot:cup,triangle,wait192",
                      "TT series tt_tmax round=3 grid=4 total=0 final=1", "TT command COMMAND_EXIT",
                      "TTmodeProject::EventCourseRoot::ScrollWindow::clip::space::ChampionItem")
        self.assertNotIn("[series]", self.card.read_text())
        # 349A18 suppresses an overall result for a rider on zero points.
        for n in range(1, 4):
            self.assertIn(f"tt_tmax_030{n} = 0 0 0 0 1", self.card.read_text())
        self.assertNotIn("tt_tmax_0300 =", self.card.read_text())

    @staticmethod
    def two_riders(first="", second="", bike=""):
        return ("wait65,cross,wait65,right,wait22,right,wait22,right,wait35,"
                f"cross,wait135,cross,wait100,cross,wait105,{bike}cross,wait75,cross,wait75,"
                f"cross,wait166,{first}cross,wait135,cross,wait155,cross,wait75,cross,wait75,"
                f"cross,wait166,{second}cross,wait135,shot:both_bikes,cross,")

    @staticmethod
    def controls_to_display():
        # The folded Settings tile sits between Battle and Photo Lab.
        # Change rumble and riding mode, then return to Screen above it.
        return ("wait78," + "down,wait24," * 4 + "cross,wait192,shot:options,"
                "down,wait24,right,wait28,right,wait28,shot:settings,"
                "cross,wait124,shot:ask,cross,wait120,shot:host_controls," +
                TO_RUMBLE + "left,wait20," + RUMBLE_OFF_TO_MODE +
                "right,wait20,shot:host_mode,triangle,wait59,shot:grid,up,wait58,"
                "cross,wait125,shot:ask_screen,cross,wait128,shot:host_display,")

    def test_brake_lights(self):
        # In the default chase view on Tsukuba's straight, the lens stays
        # inside this patch while the suspension moves under braking.
        def tail_red(shot):
            data = (self.data / (shot + ".png")).read_bytes()
            w, h = struct.unpack_from(">II", data, 16)
            pixels, stride, channels = png_rows(data, w, h)
            total = 0
            for y in range(63 * h // 100, 76 * h // 100):
                self.assertEqual(pixels[y * stride], 0, "Expected unfiltered screenshot rows")
                for x in range(47 * w // 100, 53 * w // 100):
                    at = y * stride + 1 + x * channels
                    r, g, b = pixels[at:at + 3]
                    total += r * max(0, r - max(g, b) - 30)
            return total

        config = self.data / "config.ini"
        video = config.read_text()
        # Aprilia uses two switch branches and lamp emission, Honda's
        # CB750F has a brake-only branch, and Yamaha uses baked textures.
        for model in ("ttap0001", "ttya0004", "ttho0012"):
            with self.subTest(model=model):
                config.write_text(video + f"\n[ride]\nmodel = {model}\ncourse = tt_tsukuba\n")
                keys = "wait306,shot:coast,brake=1,wait9,shot:braking,release,wait15,shot:released"
                separate = model == "ttho0012"
                if separate:
                    (self.data / "gt4r-options.txt").write_text('professional_control_1p = "PRO"\n')
                    keys += ",handbrake=1,wait9,shot:rear"
                log = self.run_game("lights", keys, f"TT ride tt_tsukuba {model} ", screen="race", trace_meters=True)
                base = max(tail_red("coast"), tail_red("released"))
                self.assertGreater(tail_red("braking"), base)
                if separate:
                    self.assertIn("front=1.0000 rear=0.0000", log)
                    self.assertIn("front=0.0000 rear=1.0000", log)
                    self.assertGreater(tail_red("rear"), base)
                else:
                    self.assertIn("front=1.0000 rear=1.0000", log)

    def test_optional_lighting_and_spray(self):
        # The GPU builds the optional passes asynchronously. A backend
        # without them must still run the whole original simulation.
        def ride(name, model, course, options, keys):
            (self.data / "config.ini").write_text(
                "[video]\naspect = 4:3\nloading_page = quick\n" + options +
                f"\n[ride]\nmodel = {model}\ncourse = {course}\n")
            return self.run_game(name, keys, f"TT ride {course} {model} slots=4",
                                 screen="race", trace_video=True, trace_effects=True)

        night = ride("night", "ttho0032", "tt_route5", "lighting_shading = full", "wait380,gas=1,wait290")
        built = "Optional rendering passes' pipelines built"
        if built in night and "TT effects tick=480 " in night.split(built)[1]:
            self.assertRegex(night, r"hdr=1 full=1 rays=0 night=1 lights=[1-9]")
        route = "wait380,gas=1,wait160,steer=-1,wait150,steer=0,wait65,shot:turn,steer=1,wait160,shot:dirt"
        runs = [ride(mode, "ttya0024", "tt_laguna", "tire_spray = " + mode, route)
                for mode in ("original", "volumetric")]
        ticks = [re.findall(r"TT effects tick=.*", log) for log in runs]
        self.assertGreaterEqual(len(ticks[0]), 950)
        self.assertEqual(ticks[0], ticks[1])
        self.assertNotIn("TT spray reset=", runs[0])
        if built in runs[1] and "TT effects tick=840 " in runs[1].split(built)[1]:
            self.assertIn("TT spray reset=0 bikes=4 wheels=2", runs[1])
            self.assertNotRegex(runs[1], r"TT spray .* wheels=(?:9|\d\d)")

    def test_landscape_touch_ride(self):
        # Touch only, at 16:9. Leave the original 4:3 title via its guarded
        # shortcut, select a finish, and carry the bike through to the grid.
        from unittest.mock import patch
        with patch.dict(os.environ, GT4R_TOUCH="1", GT4R_WINDOW="1280x720"):
            self.run_game("touch_ride", "wait100,click:34:22,wait22,shot:host_back,"
                          "click:166:280,wait41,shot:host_bikes,click:321:325,wait24,"
                          "click:340:225,wait16,shot:host_silver,click:570:324,wait54,"
                          "shot:host_setup,click:571:34,wait178",
                          "TT focus arcade TTArcadeProject::TopRoot", "TT ride tt_tsukuba ttap0001 slots=4",
                          "contact=0 paint=1", "bike_kg=189", screen="title", trace_input=True)
        self.assertNotEqual((self.data / "host_bikes.png").read_bytes(), (self.data / "host_silver.png").read_bytes())

    def test_landscape_fixed_finish(self):
        # The Aprilia Factory RM has one finish. Select must not open a
        # redundant choice or consume Start on the next step.
        from unittest.mock import patch
        with patch.dict(os.environ, GT4R_WINDOW="1280x720", GT4R_TOUCH="0"):
            self.run_game("single_finish", "wait30,down,down,wait12,shot:host_fixed,"
                          "select,wait15,shot:host_selected,start,wait40,shot:host_fixed_setup,start,wait178",
                          "TT ride tt_tsukuba ttap0003 slots=4", "contact=0 paint=0",
                          "bike_kg=176", screen="database", trace_input=True)
        self.assertEqual((self.data / "host_fixed.png").read_bytes(),
                         (self.data / "host_selected.png").read_bytes())

    def test_landscape_bike_picker(self):
        # The first Cross opens Makers at the current bike's maker.
        # The second opens its bikes. Right changes only the preview paint.
        self.run_game("bike_picker", "wait28,down,down,cross,wait24,cross,wait12,down,right,wait30,"
                      "shot:host_finish,cross,wait20,shot:host_setup,start,wait180",
                      "TT ride tt_tsukuba ttsu0006 slots=4", "contact=0 paint=1",
                      screen="quickrace", trace_input=True)
        saved = (self.data / "config.ini").read_text()
        self.assertIn("model = ttsu0006", saved)
        self.assertIn("paint = 1", saved)
        # One Back from Makers cancels. Reopen, preview a different bike,
        # then go back through Makers to setup without changing the ride.
        self.run_game("bike_back", "wait28,down,down,cross,wait20,triangle,wait12,cross,wait20,"
                      "cross,wait12,up,triangle,wait12,triangle,wait20,start,wait180",
                      "TT ride tt_tsukuba ttsu0006 slots=4", "contact=0 paint=1",
                      screen="quickrace", trace_input=True)

    def test_landscape_touch_course(self):
        from unittest.mock import patch
        with patch.dict(os.environ, GT4R_WINDOW="1280x720", GT4R_TOUCH="1"):
            # Dragging the course list scrolls without accepting a row.
            # Back discards the preview. Use course returns to the setup.
            self.run_game("touch_course", "wait30,click:110:82,wait25,shot:host_before_drag,"
                          "drag:142:240:142:95,wait40,shot:host_scrolled,click:46:33,wait20,"
                          "click:110:82,wait12,click:145:174,wait22,shot:host_preview,"
                          "click:571:34,wait28,click:571:34,wait180",
                          "TT ride tt_laguna ttsu0020 slots=4", screen="quickrace", trace_input=True)
        self.assertNotEqual((self.data / "host_before_drag.png").read_bytes(),
                            (self.data / "host_scrolled.png").read_bytes())
        self.assertIn("course = tt_laguna", (self.data / "config.ini").read_text())

    def test_landscape_course_picker(self):
        from unittest.mock import patch
        with patch.dict(os.environ, GT4R_WINDOW="1280x720", GT4R_TOUCH="0"):
            # Focus starts on Course. Browsing and cancelling preserve the ride.
            self.run_game("course_back", "wait35,cross,wait30,shot:host_tsukuba,down,wait35,"
                          "shot:host_laguna,triangle,wait12,start,wait180",
                          "TT ride tt_tsukuba ttsu0020 slots=4", screen="quickrace", trace_input=True)
            # Search result 0 is not disc row 0. Enter submits just the
            # search. Confirm accepts the preview and returns to setup.
            self.run_game("course_use", "wait35,cross,wait15,l2,wait15,type:laguna,enter,wait20,"
                          "shot:host_matches,cross,wait25,shot:host_selected,start,wait180",
                          "TT ride tt_laguna ttsu0020 slots=4", screen="eventcreator", trace_input=True)
        self.assertIn("course = tt_laguna", (self.data / "config.ini").read_text())

    def test_launcher_selection(self):
        def choose(bike, paint, course):
            (self.data / "config.ini").write_text(
                "[video]\naspect = 4:3\nloading_page = quick\n"
                f"[ride]\nmodel = {bike}\npaint = {paint}\ncourse = {course}\n")

        choose("ttya0024", 2, "tt_laguna")
        # TMAX RM has four paints. Change from the third to the fourth.
        self.run_game("paint", "wait60,down,down,down,right,wait30,shot:host_paint,start,wait175",
                      "TT ride tt_laguna ttya0024 slots=4", "contact=0 paint=3", screen="quickrace",
                      trace_input=True)
        for screen, keys in (("race", "wait180"), ("eventcreator", "wait60,start,wait180")):
            self.run_game(screen, keys, "TT ride tt_laguna ttya0024 slots=4", "contact=0 paint=3",
                          screen=screen, trace_input=True)
        # A missing circuit, bike or color must not discard the other valid choice.
        choose("ttya0024", "1x", "missing")
        self.run_game("bad_course", "wait180", "TT ride tt_tsukuba ttya0024 slots=4", "paint=0",
                      screen="race", trace_input=True)
        choose("missing", 1, "tt_laguna")
        self.run_game("bad_bike", "wait180", "TT ride tt_laguna ttsu0020 slots=4", "paint=0",
                      screen="race", trace_input=True)

    # The end of the R-Spec pause list is always Suspend, Exit.
    # Only the rows above them depend on course and controller features.
    SUSPEND = "start,wait46,select,wait15," + "down," * 13 + "up,wait18,cross,wait25,"
    RESUME = "wait30," + "down," * 7 + "wait22,cross,wait89,"

    def test_suspend_race(self):
        slot = self.data / "tt" / "race.ttrs"
        options = self.data / "gt4r-options.txt"
        options.write_text('arcade_time_limit = 60\nrace_laps = 4\n')
        run = "wait90,gas=1,wait240,gas=0,wait15,"
        # Make the atomic write fail. Cancel and keep riding the same
        # field, then try again. No profile or replay should be published.
        blocking = slot.with_suffix(".ttrs.new")
        blocking.mkdir(parents=True)
        (blocking / "keep").write_text("busy")
        log = self.run_game("write_blocked", run + self.SUSPEND +
                            "left,cross,wait25,triangle,wait15,triangle,wait45",
                            "TT suspend failed:", screen="race")
        self.assertNotIn("TT suspended ", log)
        self.assertFalse(slot.exists())
        (blocking / "keep").unlink()
        blocking.rmdir()
        self.run_game("host_suspended", run + self.SUSPEND + "left,cross,wait55",
                      "TT suspended tt_tsukuba tick=345", screen="race")
        saved = slot.read_bytes()
        # Host options, including the selected circuit, may have changed.
        options.write_text('arcade_time_limit = 0\nrace_laps = 2\n')
        with (self.data / "config.ini").open("a") as cfg:
            cfg.write("[ride]\ncourse = tt_laguna\nmodel = ttya0024\n")
        self.run_game("resumed", self.RESUME + "shot:holding,start,wait75",
                      "TT resumed tt_tsukuba tick=345", screen="hub")
        self.assertEqual(slot.read_bytes(), saved)
        # Suspend this run again and verify it kept the original inputs.
        self.run_game("host_again", self.RESUME + "start,wait92," + self.SUSPEND + "left,cross,wait55",
                      "TT resumed tt_tsukuba tick=345", "TT suspended tt_tsukuba tick=", screen="hub")
        second = slot.read_bytes()
        self.assertNotEqual(second, saved)
        slot.write_bytes(second[:14])
        self.run_game("host_corrupt", self.RESUME + "wait12", "Cannot read the suspended TT race", screen="hub")
        self.assertEqual(slot.read_bytes(), second[:14])
        slot.write_bytes(second)
        end = self.run_game("host_ended", self.RESUME + "select,wait20," + "down," * 13 + "cross,wait60",
                            "TT resumed tt_tsukuba tick=", screen="hub")
        self.assertGreater(int(re.search(r"TT resumed tt_tsukuba tick=(\d+)", end)[1]), 420)
        self.assertFalse(slot.exists())
        self.assertFalse(list(self.data.rglob("*.ttr")))
        self.assertFalse(list(self.data.rglob("*.ttrp")))

    def test_suspend_standing_start(self):
        self.run_game("host_event_saved",
                      "wait60,down,left,down,right,down,right,wait18,start,wait80,gas=1,wait640,gas=0,wait30," +
                      self.SUSPEND + "left,cross,wait55",
                      "TT ride tt_tsukuba ttsu0020 slots=4 hold=479", "TT suspended tt_tsukuba tick=278",
                      screen="eventcreator")
        self.run_game("event_resumed", self.RESUME + "start,wait50",
                      "TT resumed tt_tsukuba tick=278", screen="hub")

    def test_launcher_riding_options(self):
        options = self.data / "gt4r-options.txt"
        options.write_text('professional_control_1p = "PRO"\nactive_steering_1p = 1\n'
                           'steering_assist_1p = "SIMULATION"\nstrict_judgment = 1\nrace_laps = 4\n')
        pro = "TT controls slot=0 separate=1 auto_tuck=0 rumble=1 manual=0 steering=3"
        self.run_game("direct", "wait180", pro, "TT rules laps=4 standing=0 strict=1 active=1",
                      screen="race", trace_input=True)
        self.run_game("custom", "wait60,down,left,down,right,down,right,wait18,shot:host_event,"
                      "start,wait188", pro, "TT rules laps=3 standing=1 strict=1 active=1 contact=5",
                      screen="eventcreator", trace_input=True)
        # Change laps and transmission in Quick Ride, then switch to
        # Semi-Pro in the shared editor. Only the last edit is global.
        self.run_game("quick", "wait60,down,right,wait10,down,down,right,wait10,down,wait15,"
                      "shot:host_setup,cross,wait70," + TO_RIDING_MODE +
                      "left,wait24,shot:host_edit,triangle,wait58,shot:host_changed,start,wait188",
                      "TT rules laps=5 standing=0 strict=1 active=1",
                      "TT controls slot=0 separate=0 auto_tuck=0 rumble=1 manual=1",
                      screen="quickrace", trace_input=True)
        saved = options.read_text()
        self.assertIn('professional_control_1p = "SEMIPRO"', saved)
        self.assertIn("race_laps = 4\n", saved)
        self.run_game("again", "wait180", "TT rules laps=4 standing=0 strict=1 active=1",
                      "TT controls slot=0 separate=0 auto_tuck=0 rumble=1 manual=0",
                      screen="race", trace_input=True)

    def test_nested_controls(self):
        # R1 twice from Screen opens Controls without leaving TT Options.
        # Saving an independent copy here would let the stale live options
        # overwrite both riding modes on the way back to the title.
        one = TO_RUMBLE + RUMBLE_OFF_TO_MODE
        log = self.run_game("nested", self.controls_to_display() +
                            "r1,wait26,r1,wait29,cross,wait78," + one +
                            "right,wait16,shot:host_one,triangle,wait52,down,wait26,cross,wait72," +
                            TO_RIDING_MODE + "right,wait19,shot:host_two,triangle,wait54,triangle,wait79,"
                            "shot:back,down,wait39,cross,wait126,cross,wait134," + one +
                            "wait24,shot:host_again,triangle,wait55,triangle,wait128,cross,wait277",
                            "TT Options -> Display Settings")
        self.assertEqual(log.count("TT Options -> Controller Settings player=1"), 2)
        self.assertNotRegex(log, r"TTOptionProject::(Controller|Keyconfig|Steering|Screen)Root")
        saved = (self.data / "gt4r-options.txt").read_text()
        self.assertIn('professional_control_1p = "PRO"', saved)
        self.assertIn('professional_control_2p = "SEMIPRO"', saved)
        self.run_game("restart", self.two_riders() + "wait510",
                      "TT controls slot=0 separate=1 auto_tuck=0 rumble=0",
                      "TT controls slot=1 separate=0 auto_tuck=0 rumble=1", trace_input=True)

    def test_options_from_grid(self):
        # Enter Options with the preview already loaded. Disable vibration
        # and choose Semi-Pro, then return, start and leave via pause.
        self.create_rider()
        log = self.run_game("grid_options",
                            "wait64,cross,wait60,cross,wait90,cross,wait100,cross,wait110,cross,wait45,"
                            "cross,wait55,cross,wait55,cross,wait160,right,wait24,right,wait24,cross,wait185,"
                            "down,wait24,right,wait28,right,wait28,cross,wait124,cross,wait120,"
                            + TO_RUMBLE + "left,wait20," + RUMBLE_OFF_TO_MODE +
                            "right,wait20,triangle,wait59,triangle,wait116,cross,wait245,left,wait34,"
                            "left,wait34,cross,wait585,start,wait65,down,wait18,cross,wait350,triangle,wait160",
                            "TT Options -> Controller Settings player=1", "TT command COMMAND_START",
                            "TT controls slot=0 separate=0 auto_tuck=0 rumble=0 manual=0",
                            "TT command COMMAND_EXIT", trace_input=True)
        projects = re.findall(r"TT project (\S+) quick=(\d)", log)
        self.assertEqual(projects[-5:], [("quick-arcade", "1"), ("option", "1"),
                                         ("quick-arcade", "1"), ("quick-arcade", "1"), ("arcade", "0")])
        self.assertNotRegex(log, r"TTOptionProject::(Controller|Keyconfig|Steering|Screen)Root")
        self.assertIn('professional_control_1p = "SEMIPRO"', (self.data / "gt4r-options.txt").read_text())

    def test_settings_redirects(self):
        with (self.data / "config.ini").open("a") as ini:
            ini.write("\n[player1]\nrace = original\n")
        log = self.run_game("returned", self.controls_to_display() +
                            "triangle,wait90,shot:menu,triangle,wait110,cross,wait330",
                            "TT Options -> Controller Settings player=1", "TT Options -> Display Settings")
        self.assertNotRegex(log, r"TTOptionProject::(Controller|Keyconfig|Steering|Screen)Root")
        self.assertIn("TTArcadeProject::TopRoot", log.split("TT Options -> Display Settings")[-1])
        settings = self.data / "gt4r-options.txt"
        saved = settings.read_text()
        self.assertIn('professional_control_1p = "SEMIPRO"', saved)
        self.assertIn('professional_control_2p = "NORMAL"', saved)
        self.assertIn('wide_mode = 0', saved)
        # An old controller record set steering to RX, swapped Cross
        # and Circle and reversed the pedals. Only its rumble bit counts.
        offset = saved.index('controllers_1p = "') + len('controllers_1p = "')
        self.assertEqual(saved[offset + 58:offset + 60], "00")
        legacy = "00ffff00ffffff0708ffff04030001121307040a0502030806ff101109"
        settings.write_text(saved[:offset] + legacy + saved[offset + 58:])
        log = self.run_game("classic", self.two_riders() + "wait601,cross,wait30,circle,wait12",
                            "TT request split_battle", "TT controls slot=0 separate=0 auto_tuck=0 rumble=0",
                            "TT controls slot=1 separate=0 auto_tuck=1 rumble=1", trace_input=True)
        frames = [s.split("slot=0 count=0 ")[1] for s in log.splitlines()
                  if "TT input" in s and "slot=0 count=0 " in s]
        held = [s.split("gas=")[1].split()[0] + "/" + s.split("actions=")[1]
                for s in frames if "gas=0 " not in s or not s.endswith("actions=0")]
        self.assertEqual(held, ["1/0", "1/0", "0/8", "0/8"])

    def test_pause_and_demo_picture(self):
        self.create_rider()
        file = self.data / "gt4r-options.txt"
        with file.open("a") as settings:
            settings.write('race_color_correction = "1 -2 -3 4"\nreplay_color_correction = "-2 0 1 1"\n')
        # The live pause movie edits only brightness and contrast.
        self.run_game("edits", self.laguna_start() +
                      "cross,wait605,start,wait63,shot:paused,down,wait18,down,wait18,cross,wait45,"
                      "shot:picture,right,wait16,shot:brighter,down,wait18,left,wait18,shot:contrast,"
                      "down,wait18,cross,wait40,start,wait120,shot:live,start,wait64,down,wait25,cross,wait420",
                      "TT picture race 1 -2 -3 4", "TT picture race 2 -3 -3 4")
        # N-1 Demo uses replay picture settings despite having no replay file.
        self.run_game("demo", "wait80,down,wait30,cross,wait140,cross,wait130,shot:world,"
                      "cross,wait120,cross,wait150,cross,wait190,shot:quick,right,wait25,cross,"
                      "wait390,shot:run,wait392,start,wait210",
                      "TT command COMMAND_DEMONSTRATION", "TT picture demo -2 0 1 1",
                      "TT demo tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=0")
        self.assertIn('race_color_correction = "2 -3 -3 4"', file.read_text())
        self.assertIn('replay_color_correction = "-2 0 1 1"', file.read_text())

    def test_extended_views(self):
        self.create_rider()
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('view_type = "SUBJECTIVE"\nview_type_2p = "SUBJECTIVE"\n')
        config = self.data / "config.ini"
        with config.open("a") as cfg:
            cfg.write("\n[cameras]\nrace_views = all\nin_car_shake = off\n")
        log = self.run_game("views", self.two_riders() + "wait650," + "select,wait24," * 8 +
                            "start,wait60,down,wait18,down,wait18,cross,wait350",
                            "TT playback tt_laguna", trace_camera=True)
        live = log.split("TT playback")[0]
        for player, expected in [(0, [0, 20, 7, 14, 18, 1, 6, 0, 20]), (1, [0])]:
            views = [int(i) for i in re.findall(rf"TT camera slot={player} view=(\d+)", live)]
            self.assertEqual([v for i, v in enumerate(views) if not i or v != views[i-1]], expected)
        self.assertIn("last_view = 20", config.read_text())
        self.run_game("restored", self.two_riders() + "wait678", "TT display slot=0 view=20",
                      "TT display slot=1 view=0", trace_input=True)
        # A subsequent edit to the original view takes precedence.
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('view_type = "BONNET"\n')
        self.run_game("override", self.two_riders() + "wait678", "TT display slot=0 view=6",
                      "TT display slot=1 view=0", trace_input=True)

    def test_bike_detail_and_shake(self):
        self.create_rider()
        with (self.data / "gt4r-options.txt").open("a") as settings:
            settings.write('view_type = "SUBJECTIVE"\n')
        config = self.data / "config.ini"
        keys = self.start_ftr() + ",gas=1,wait165,shot:road,wait110"
        sequences, pictures = [], []
        for policy, shake in [("original", "on"), ("original", "off"), ("full", "off")]:
            config.write_text("[video]\naspect = 4:3\nloading_page = quick\n"
                              f"car_detail = {policy}\n[cameras]\nin_car_shake = {shake}\n")
            log = self.run_game(policy + shake, keys, "TT ride tt_mini ttho0008", trace_camera=True, trace_video=True)
            frames = re.findall(r"TT camera slot=0 view=0 tick=\d+ subject=0 seed=.*", log)
            self.assertGreater(len(frames), 200)
            sequences.append(frames)
            pictures.append((self.data / "road.png").read_bytes())
            self.assertRegex(log, r"TT wheels frame=\d+ mode=1 tread=1,1 face=1,1")
            if policy == "original":
                self.assertIn("TT detail view=0 slot=1 forced=-1 limit=220 body=0 tires=1,1 rims=1,1", log)
            else:
                self.assertIn("TT detail view=0 slot=1 forced=0 limit=220 body=0 tires=0,0 rims=0,0", log)
                self.assertNotRegex(log, r"TT detail .* (?:body|tires|rims)=[12]")
        self.assertEqual(sequences[0], sequences[1])
        self.assertNotEqual(pictures[0], pictures[1])

    def test_split_views_and_pictures(self):
        file = self.data / "gt4r-options.txt"
        grades = 'race_color_correction = "1 -2 -3 4"\nreplay_color_correction = "-2 0 1 1"\n'
        file.write_text('view_type = "BONNET"\nview_type_2p = "OVERLOOK"\nunit_velocity = "KMPH"\n' + grades)
        # Change P1 from helmet to road before leaving through pause.
        # Pause and resume replay with a different picture profile.
        self.run_game("camera", self.two_riders() +
                      "wait652,shot:live,select,wait46,shot:change,start,wait61,down,wait18,down,wait18,"
                      "cross,wait670,shot:replay,start,wait65,cross,wait128,shot:resumed",
                      "TT display slot=0 view=6 metric=1 line=0",
                      "TT display slot=1 view=1 metric=1 line=0", "TT Battle replay=1 halves=1",
                      "TT picture race 1 -2 -3 4", "TT picture replay -2 0 1 1",
                      "TT camera slot=0 view=6 ", "TT camera slot=0 view=0 ", "TT camera slot=1 view=1 ",
                      trace_input=True, trace_camera=True)
        saved = file.read_text()
        self.assertIn('view_type = "SUBJECTIVE"', saved)
        self.assertIn('view_type_2p = "OVERLOOK"', saved)
        for line in grades.splitlines():
            self.assertIn(line, saved)

    @staticmethod
    def laguna_start():
        return ("wait64,shot:title,cross,wait60,cross,wait90,shot:course,cross,wait100,"
                "shot:capacity,cross,wait110,shot:choice,cross,wait45,cross,wait55,cross,"
                "wait55,shot:setup,cross,wait160,shot:grid,cross,")

    def test_local_race_music(self):
        # Two seconds of audio can expire before we reach pause. Give
        # each file thirty seconds so the only changes are user actions.
        folder = self.data / "music"
        folder.mkdir(exist_ok=True)
        for n in (1, 2, 3):
            with wave.open(str(folder / f"Track {n}.wav"), "wb") as song:
                song.setparams((1, 2, 8000, 0, "NONE", "NONE"))
                cycle = (b"\0\x08" * (8 * n) + b"\0\xf8" * (8 * n))
                song.writeframes(cycle * (15000 // n))
        config = self.data / "config.ini"
        with config.open("a") as settings:
            settings.write("\n[music]\nsource = yours\n")
        def tracks(name, keys=""):
            log = self.run_game(name, self.laguna_start() + "cross,wait605" + keys, "Sound: song ", trace_sound=True)
            self.assertNotIn("Sound: stream bgm/us/tt_race", log)
            lines = [line for line in log.splitlines() if "Sound: song " in line]
            self.assertFalse(any("not played" in line for line in lines))
            return [int(line.split("Track ")[-1].split(".wav")[0]) for line in lines]
        self.assertEqual(tracks("custom", ",start,wait63,r1,wait18,l1,wait18,start,wait50"), [1, 2, 1])
        self.assertIn("race_song = yours:", config.read_text())
        # Same reuses the last heard track. Next continues after track
        # two even though the player used Previous before leaving.
        with config.open("a") as settings:
            settings.write("\n[music]\nnext_race = same\n")
        self.assertEqual(tracks("same"), [1])
        config.write_text(config.read_text().replace("next_race = same", "next_race = next"))
        self.assertEqual(tracks("next"), [3])

    def test_sound_type(self):
        # Use the actual output popup, apply and confirm the save.
        keys = ("wait78," + "down,wait24," * 4 + "cross,wait192,shot:main," +
                "right,wait28," * 4 + "shot:sound,cross,wait148,shot:gain," +
                "down,wait18," * 7 + "cross,wait24,up,wait24,cross,wait50,shot:mono,"
                "down,wait19,down,wait19,cross,wait172,shot:closed,triangle,wait103,cross,wait240")
        self.run_game("sound_type", keys, "SoundRoot::Pane::Type::OptionMenu::popup::vbox::Mono")
        settings = (self.data / "gt4r-options.txt").read_text()
        self.assertIn('sound_type = "MONOPHONIC"', settings)
        # SoundRoot loads 115/8, then commits index 14 * 8 for each slider.
        for group in ("menu_bgm", "menu_se", "race_bgm", "race_se", "replay_bgm", "replay_se", "slide_bgm"):
            self.assertIn(group + "_volume_raw = 112", settings)
        log = self.run_game("restart_sound", self.laguna_start() + "wait680", "TT command COMMAND_START",
                            "Sound: stream bgm/us/tt_race01.ads at 0.3325", trace_sound=True)
        menu, race = log.split("TT command COMMAND_START", 1)
        for scene in (menu, race):
            self.assertIn("Sound: stream routing=mono L=2723/2723 R=2723/2723", scene)
            self.assertNotIn("Sound: stream routing=stereo", scene)

    def test_race_music(self):
        start = self.laguna_start()
        cmds = "wait605,start,wait63,shot:paused,r1,wait18,shot:next,l1,wait18,shot:previous,start,wait50"
        log = self.run_game("music", start + cmds, "Sound: stream paused", "Sound: stream on", trace_sound=True)
        tracks = [line.split("Sound: stream bgm/us/")[1].split(".ads")[0]
                  for line in log.splitlines() if "Sound: stream bgm/us/tt_race" in line]
        self.assertEqual(tracks, ["tt_race01", "tt_race02", "tt_race01"])
        self.assertNotEqual((self.data / "paused.png").read_bytes(), (self.data / "next.png").read_bytes())
        # Revisiting track one never rewinds the playlist cursor.
        self.assertIn("list_position = 2", (self.data / "config.ini").read_text())
        (self.data / "gt4r-options.txt").write_text("race_bgm = 0\nreplay_bgm = 1\n")
        self.run_game("muted", start + "wait360", "Sound: stream bgm/us/tt_race03.ads at 0.0000",
                      trace_sound=True)

    def test_duel_finish(self):
        (self.data / "gt4r-options.txt").write_text(
            'race_laps = 1\ntire_damage = 2\npenalty_type = "SPEED_LIMITATION"\n'
            'race_display_config = 1\nrace_display_lap = 0\nrace_display_suggested_gear = 0\n')
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        ride = subprocess.run([driver, DISC, "duel", "--keys"], capture_output=True,
                              check=True, text=True, timeout=120).stdout.splitlines()[-1]
        keys = (self.laguna_start() + "wait9," + ride +
                ",wait565,shot:result,cross,wait305,shot:movie,up,wait121,shot:opponent,"
                "down,wait117,shot:player,start,wait261")
        log = self.run_game("duel", keys, "TT Single results first=2 tick=8263",
                            "TT panels slot=0 place=0.00 times=0.00 event=",
                            "place=1.00 times=0.00 event=T1   0'35.718 gap=+ 0'02.576",
                            "event=L1/1   2'14.675 gap=+ 0'04.789",
                            "TT playback tt_laguna ttho0008 slots=2 hold=0 ghost=0", trace_meters=True)
        live, replay = log.split("TT playback", 1)
        self.assertIn("TTQuickArcadeProject::ArcadeRoot", replay)
        self.assertIn("wear=1 tires=00fc08,00fc00", live)
        self.assertIn("wear=1 tires=00fc20,00fc20", live)
        # Ignore grid and preload messages printed on return to Quick.
        targets = []
        for line in replay.splitlines():
            if "TT meter frame=" not in line:
                continue
            slot = int(line.split("slot=")[1].split()[0])
            if not targets or targets[-1] != slot:
                targets.append(slot)
                colors = "wear=0 tires=000000,000000" if slot else "wear=1 tires=00fc00,00fc00"
                self.assertIn(colors, line)
        self.assertEqual(targets, [0, 1, 0])

    def test_battle_finish(self):
        (self.data / "gt4r-options.txt").write_text("split_race_laps = 1\n")
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        ride = subprocess.run([driver, DISC, "battle", "--keys"], capture_output=True,
                              check=True, text=True, timeout=90).stdout.splitlines()[-1]
        # Exit on the result page with player two still on course. Exit
        # from the replay must give control back to course selection.
        log = self.run_game("returned", self.two_riders() + "wait592," + ride +
                            ",wait555,shot:result,cross,wait223,shot:playing,wait542,shot:two_replays,"
                            "start,wait62,down,wait19,down,wait19,cross,wait296",
                            "TT Battle results first=1 tick=7677", "TT Battle replay=1 halves=1")
        self.assertIn("TTArcadeProject::CourseRoot::CrsScroll", log.split("TT Battle replay=1")[-1])

    def test_split_battle(self):
        self.split_battle(wide=False)

    def test_split_side_by_side(self):
        (self.data / "config.ini").write_text("[video]\naspect = 16:9\nsplit_screen = side_by_side\nloading_page = quick\n")
        self.split_battle(wide=True)

    def split_battle(self, wide):
        marker = "TT battle laps=2 handicap=0 boost=1 wear=0"
        if wide:
            (self.data / "gt4r-options.txt").write_text(
                "split_race_laps = 7\nsplit_handicap = -45\nsplit_boost_level = 2\nsplit_tire_damage = 1\n"
                "replay_2p_split = 0\n")
            marker = "TT battle laps=7 handicap=-45 boost=2 wear=1"
        # The first visit to vf105 is live. Leaving through pause enters
        # replay mode, where Retry must start a fresh live visit.
        movie = "one_replay" if wide else "two_replays"
        log = self.run_game("two_riders", self.two_riders() + "wait490,shot:countdown,"
                      "gas=1,wait320,release,start,wait59,shot:paused,down,wait15,down,wait15,cross,"
                      f"wait755,shot:{movie},start,wait60,down,wait15,cross,wait431,shot:retry_grid,"
                      "wait294", "TTArcadeProject::SplitRoot::P2::Buttons::Select",
                      "TTArcadeProject::SplitRoot::RaceStart", "TT request split_battle", marker,
                      "TT ride tt_laguna ttya0024 slots=2 hold=599 ghost=0",
                      "TT playback tt_laguna ttya0024 slots=2 hold=599 ghost=0",
                      f"TT Battle replay=1 halves={int(not wide)}", wide=wide, trace_meters=True, trace_video=True)
        self.assertEqual(log.count("TT Battle replay=0 halves=1"), 2)
        before, replay, retry = re.split(r"TT Battle replay=[01] halves=[01]", log)[1:]
        # A new visit draws frame zero before its first input tick.
        def modes(visit):
            return set(re.findall(r"TT wheels frame=\d+ mode=(\d+) ", visit))

        self.assertRegex(before, r"TT wheels frame=\d+ mode=0 tread=0,0 face=0,0")
        self.assertEqual(modes(before), {"0"})
        self.assertEqual(modes(replay), {"1", "16"} if wide else {"0"})
        self.assertEqual(modes(retry), {"0"})
        colors = "wear=1 tires=00fc00,00fc00" if wide else "wear=0 tires=000000,000000"
        for slot in (0, 1):
            self.assertRegex(before, rf"TT meter frame=\d+ slot={slot} .* {colors}")

    def test_battle_retry_controls(self):
        self.create_rider()
        start = self.two_riders()
        log = self.run_game("retry_battle", start + "wait700," + self.pause_and_retry(True) + "wait740",
                            "TT request split_battle", trace_input=True)
        controls = r"TT controls slot=(\d) separate=(\d) auto_tuck=(\d)"
        self.assertEqual(re.findall(controls, log), [("0", "0", "1"), ("1", "0", "1")] * 2)
        self.assertIn('professional_control_2p = "PRO"', (self.data / "gt4r-options.txt").read_text())
        fresh = self.run_game("fresh_battle", start + "wait718", "TT request split_battle", trace_input=True)
        self.assertEqual(re.findall(controls, fresh), [("0", "0", "1"), ("1", "1", "0")])

    def test_battle_particles_rewind(self):
        # The TZR touches down across replay frame 1199 (six live sparks).
        # Rewind from 1806 to 1206, then compare the resumed simulation
        # including its random state, free list and delayed scrape levels.
        (self.data / "gt4r-options.txt").write_text(
            'professional_control_1p = "PRO"\nreplay_2p_split = 0\n')
        start = self.two_riders(bike="right,wait28,right,wait28,right,wait42,")
        log = self.run_game("scrape", start + "wait615,gas=1,wait492,steer=1,wait88,steer=-1,wait155,"
                            "steer=1,wait651,release,start,wait59,down,wait15,down,wait15,cross,"
                            "wait1826,select,wait35,l1,wait55,select,wait205,"
                            "select,wait25,l1,wait55,l1,wait55,l1,wait90,select,wait95",
                            "TT ride tt_laguna ttya0026 slots=2 hold=599", "TT Battle replay=1 halves=0",
                            "TT effects restored frame=1199", trace_effects=True, trace_camera=True,
                            trace_meters=True, trace_video=True)
        live, movie = log.split("TT playback tt_laguna")
        for view in (0, 1):
            self.assertIn(f"TT optics view={view} replay=0 split=1 haze=0 vignette=0 depth=0 hdr=0 full=0 rays=0", live)
        self.assertIn("TT optics view=0 replay=1 split=0 haze=0 vignette=1", movie)
        # The rider falls three times. During the 72 positive ticks,
        # only that rider switches to a course camera. A remount returns
        # to the selected view on the first nonpositive tick.
        falls = re.findall(r"TT fall camera slot=(\d+) tick=(\d+) counter=(\d+) cut=(\d+)", live)
        expected = [("0", str(start + i), str(72 - i), str(int(i == 0)))
                    for start in (657, 964, 1226) for i in range(72)]
        self.assertEqual(falls, expected)
        for start in (657, 964, 1226):
            for offset in (-1, 0, 71, 72):
                frame = 599 + start + offset
                camera = -1 if 0 <= offset < 72 else 1
                self.assertIn(f"TT meter frame={frame} slot=0 view={camera} ", live)
                self.assertIn(f"TT meter frame={frame} slot=1 view=1 ", live)
        play, seek = movie.split("TT effects restored frame=1199")
        seek, back = seek.split("TT effects restored frame=", 1)
        # The camera receives 600 before TT decrements the countdown.
        # The first race tick is already at 600, and 326978 shows
        # the last sample at -1. A seek must use the same anchor.
        line = back.rsplit("TT effects restored frame=0", 1)[-1]
        for log in (play, line):
            self.assertIn("TT replay opening slot=0 tick=1 active=1 clip=4", log)
            self.assertIn("TT replay opening slot=0 tick=60 active=1 clip=4", log)
            self.assertIn("TT replay opening slot=0 tick=61 active=1 clip=4", log)
            self.assertIn("TT replay opening slot=0 tick=62 active=0", log)
        self.assertNotIn("TT effects drawn", live)
        for view in (0, 1):
            self.assertIn(f"TT smoke drawn view={view} items=1 offscreen=0", live)

        def frames(text):
            return re.findall(r"TT effects tick=[1-9]\d* contact=\d+ bursts=\d+ active=\d+ state=\w+ smoke=\d+", text)

        def views(text):
            return re.findall(r"TT camera slot=0 view=\d+ tick=[1-9]\d* subject=\d+ seed=\w+ steer=\w+ shake=\w+ tuck=\w+", text)

        before, resumed = views(play), views(seek)
        self.assertGreaterEqual(len(resumed), 200)
        self.assertEqual(resumed, before[600:600 + len(resumed)])
        race = frames(live)
        self.assertIn("tick=600 contact=1 bursts=1 active=6 ", race[599])
        for text, offset in ((play, 0), (seek, 600)):
            self.assertIn("TT effects drawn view=0 items=1", text)
            self.assertIn("TT smoke drawn view=0 items=1 offscreen=0", text)
            updates = frames(text)
            self.assertGreaterEqual(len(updates) + offset, 800)
            self.assertEqual(updates, race[offset:offset + len(updates)])

    def test_battle_equipment(self):
        def tires(direction):
            return ("up,wait12,up,wait12,cross,wait12," + direction +
                    ",wait10,cross,wait10,down,wait12,down,wait12,")
        self.run_game("tires", self.two_riders(tires("up"), tires("down")) + "wait100",
                      "TT setup slot=0 tires=2/2 grid=4", "TT setup slot=1 tires=4/4 grid=4",
                      trace_input=True)

    def test_arcade_quick_tune(self):
        # FTR fixed gearing. Confirm, reopen, move power a third step and
        # cancel. Only the two confirmed steps may reach the start.
        self.run_game("tuned",
                      "wait64,cross,wait60,cross,wait90,cross,wait100,cross,wait110,cross,wait45,"
                      "cross,wait55,cross,wait55,cross,wait160,right,wait15,cross,wait40,shot:quick,"
                      "cross,wait10,right,wait5,right,wait5,cross,wait12,down,wait8,cross,wait12,"
                      "left,wait5,cross,wait12,down,wait8,cross,wait10,down,wait8,cross,wait12,"
                      "down,wait8,cross,wait10,down,wait8,cross,wait12,down,wait8,cross,wait14,"
                      "down,wait6,cross,wait9,down,wait9,cross,wait45,shot:grid,cross,wait30,"
                      "down,wait10,cross,wait10,right,wait5,cross,wait10,up,wait10,right,wait10,"
                      "cross,wait45,shot:again,left,wait14,cross,wait125",
                      "QuickTunePopup::Pane::Buttons::CancelOK::No",
                      "TT setup slot=0 tires=1/1 grid=0 power=2 weight=-1 speed=0 form=2 bike_kg=117 mass=187.810",
                      "TT controls slot=0 separate=0 auto_tuck=1 rumble=1 manual=1", trace_input=True)

    def test_promoted_ghost(self):
        saved = self.stage_replay("promoted.ttrp")
        data = saved.read_bytes()
        self.assertIn(b"TTB1", zlib.decompress(data[16:]))
        config = self.data / "config.ini"
        config.write_text(config.read_text()+"\n[replays]\ngt4_photo_pause = off\n")
        # Rewind while the slot is active. The ghost gets a turn to
        # itself at the finish, even after a scrubber keyframe restore.
        log = self.run_game("visit", "wait315,right,wait53,cross,wait39,right,wait43,shot:entry,"
                            "cross,wait330,shot:play,wait2700,select,wait36,l1,wait92,select,wait9100",
                            "TT theater single " + saved.name, "TT playback tt_laguna ttho0032 slots=1 hold=0 ghost=1",
                            "TT effects restored frame=", "TT replay ghost tick=10279 best=144978 place=2",
                            "TT theater end=0", screen="theater", trace_effects=True)
        self.assertEqual(log.count("TT theater end="), 1)
        self.assertEqual(saved.read_bytes(), data)
        self.assertFalse(list(self.data.rglob("*.ttr")))

    def test_best_lap(self):
        full = self.stage_replay("laguna.ttrp")
        original_file = full.read_bytes()
        self.assertNotIn(b"TTG1", zlib.decompress(original_file[16:]))
        saved = self.stage_replay("laguna-best.ttrp")
        self.assertIn(b"TTG1", zlib.decompress(saved.read_bytes()[16:]))
        self.assertFalse(list(self.data.rglob("*.ttr")))
        # TT Mode's Practice menu lists best runs for this bike and course.
        # The full visit lives in the same folder and must remain intact.
        self.create_rider()
        (self.data / "gt4r-options.txt").write_text("automatic_ghost = 0\n")
        practice = ("wait84,down,wait18,cross,wait310,cross,wait202,down,wait55,cross,wait268,"
                    "down,wait47,cross,wait255,cross,wait286,")
        self.run_game("imported_ghost", practice + "right,wait16," * 4 +
                      "cross,wait180,shot:best_run,cross,wait253,left,left,left,left,wait55,cross,wait306",
                      "TT command COMMAND_LOAD_GHOST", "TT ghost approach first=1688 held=0 ready=1",
                      "TT ride tt_laguna ttho0032 slots=1 hold=0 ghost=1")
        self.assertEqual(full.read_bytes(), original_file)

    def test_trial_ghost(self):
        self.create_rider()
        driver = APP.with_name("tt_ride_test" + APP.suffix)
        ride = subprocess.run([driver, DISC, "trial", "--keys"], capture_output=True,
                              check=True, text=True, timeout=120).stdout.splitlines()[-1]
        quick = ("wait64,cross,wait60,right,wait24,right,wait32,cross,wait90,cross,wait100,"
                 "cross,wait110,shot:model,cross,wait45,cross,wait55,cross,wait55,cross,wait160,")
        save = (",shot:ghost,start,wait100,shot:pause,down,wait18,cross,wait420,shot:check,"
                + "right,wait18," * 6 + "shot:highlight,cross,wait210,shot:save,cross,wait115,"
                "cross,wait131,start,wait120,cross,wait245,shot:file,cross,wait162,shot:browser")
        self.run_game("lap", quick + "cross,wait9," + ride + save,
                      "TT time trial line tick=1311 lap=0 time=0 ghost=0 place=1 automatic=1",
                      "TT time trial line tick=8800 lap=1 time=124817 ghost=124817 place=2 automatic=1",
                      "TT command COMMAND_SAVE_GHOST", "LaboModeProject::SaveReplayRoot")
        self.assertEqual(len(list((self.data / "replays").glob("*.ttrp"))), 1)
        # 10D898 passes a2=0. Manual playback survives disabling
        # automatic replacement, even after restarting the application.
        (self.data / "gt4r-options.txt").write_text("automatic_ghost = 0\n")
        load = ("right,wait16,right,wait16,right,wait16,shot:lbutton,cross,wait180,shot:gallery,"
                "cross,wait253,shot:reloaded,left,left,left,wait55,shot:back,")
        self.run_game("manual", quick + load + "cross,wait9," + ride + ",shot:ride",
                      "TT command COMMAND_LOAD_GHOST", "TT ghost approach first=1311 held=0",
                      "TT ghost ready before release tick=0", "TT ride tt_laguna ttya0008 slots=1 hold=0 ghost=1",
                      "TT time trial line tick=1311 lap=0 time=0 ghost=124817 place=1 automatic=0",
                      "TT time trial line tick=8800 lap=1 time=124817 ghost=124817 place=2 automatic=0")
        self.run_game("off", quick + "cross,wait9," + ride + ",shot:empty",
                      "TT ride tt_laguna ttya0008 slots=1 hold=0 ghost=0",
                      "TT time trial line tick=8800 lap=1 time=124817 ghost=0 place=1 automatic=0")

    def test_trial_quick_tune(self):
        # TZ125 generated six-speed, hard front, soft rear.
        self.run_game("mixed",
                      "wait64,cross,wait60,right,wait24,right,wait32,cross,wait90,cross,wait100,"
                      "cross,wait110,cross,wait45,cross,wait55,cross,wait55,cross,wait160,right,"
                      "wait15,right,wait15,cross,wait40,cross,wait10,right,wait10,cross,wait12,"
                      "down,wait8,down,wait8,down,wait8,down,wait8,cross,wait10,up,wait8,cross,"
                      "wait12,down,wait8,cross,wait10,down,wait8,cross,wait14,shot:tires,down,"
                      "wait10,down,wait10,cross,wait40,shot:grid,left,wait12,left,wait12,cross,wait125",
                      "QuickTunePopup::Pane::GearMaxSpeed::slider",
                      "TT setup slot=0 tires=2/4 grid=3 power=0 weight=0 speed=23 form=1 bike_kg=72 mass=142.000",
                      trace_input=True)

    def test_arcade_clock(self):
        for mode, select, tick, page in (("duel", "", 2057, "TTQuickArcadeProject::ArcadeRoot"),
                                          ("trial", "right,wait24,right,wait32,", 1981,
                                           "TTQuickTimeTrialProject::TimeTrialRoot")):
            with self.subTest(mode=mode):
                (self.data / "gt4r-options.txt").write_text(
                    'arcade_time_limit = 30\ntire_damage = 2\npenalty_type = "SPEED_LIMITATION"\n')
                log = self.run_game(mode, "wait64,cross,wait60," + select +
                                    "cross,wait90,cross,wait100,cross,wait110,cross,wait45,"
                                    "cross,wait55,cross,wait55,cross,wait160,cross,wait340,"
                                    "shot:timer,wait1750,shot:zero,wait330",
                                    f"TT Arcade time limit tick={tick}",
                                    f"TT Arcade time driver=2 tick={tick}",
                                    f"TT Arcade time exit tick={tick+210}")
                self.assertIn("TT status slot=0 tick=120 code=5 message=[GET ON THE THROTTLE]", log)
                if mode == "trial":
                    # The rider warning has cleared. The display holds for two more ticks.
                    self.assertIn("TT status slot=0 tick=180 code=0 message=[GET ON THE THROTTLE]", log)
                self.assertIn(page, log.split("TT Arcade time exit")[-1])
                self.assertNotIn("TT result ", log)

    def test_arcade_from_title(self):
        route = self.laguna_start().replace(
            "cross,wait60,cross", "cross,wait60,shot:tip_start,wait90,shot:tip_move,"
            "wait170,shot:tip_gap,wait155,shot:tip_return,cross", 1)
        self.run_game("arcade", route + "wait80,gas=1,wait240,start,wait60",
                      "TTArcadeProject::SettingPopup::Pane::Buttons::OK",
                      "TTQuickArcadeProject::ArcadeRoot::HScrollBox::SelectBox::Start",
                      "TT ride tt_laguna ttho0008 slots=2 hold=0 ghost=0",
                      "TT status slot=0 tick=60 code=5 message=[GET ON THE THROTTLE]",
                      "TT status slot=0 tick=120 code=6 message=[GET READY TO RIDE]")
        # The first Arcade prompt is 0.349 pixels over the threshold.
        # It fills the band, moves left, disappears, then comes back.
        for name, left, right in (("start", True, True), ("move", True, False),
                                  ("gap", False, False), ("return", True, True)):
            image = (self.data / f"tip_{name}.png").read_bytes()
            w, h = struct.unpack_from(">II", image, 16)
            self.assertEqual(has_detail(image, w, h, rect=(5, 446, 120, 479)), left, name)
            self.assertEqual(has_detail(image, w, h, rect=(560, 446, 634, 479)), right, name)


@unittest.skipUnless(os.environ.get("TTR_GAME_UI") == "1" and (EU_DISC or JP_DISC),
                     "set TTR_GAME_UI=1 and TTR_DISC_EU or TTR_DISC_JP for regional desktop checks")
class RegionalGameTest(GameHarness, unittest.TestCase):
    def test_suspend_slots(self):
        # Use one data directory across all disc changes.
        saved = {}
        for image, serial, _ in REGIONAL_DISCS:
            if image:
                with self.subTest(disc=serial):
                    self.disc = image
                    slot = self.data / "tt" / serial / "race.ttrs"
                    self.run_game("host_suspend", "wait90,gas=1,wait240,gas=0,wait15," +
                                  GameTest.SUSPEND + "left,cross,wait55",
                                  "TT suspended tt_tsukuba tick=345", screen="race")
                    saved[slot] = slot.read_bytes()
                    self.run_game("resumed", GameTest.RESUME + "start,wait50",
                                  "TT resumed tt_tsukuba tick=345", screen="hub")
        self.assertFalse((self.data / "tt" / "race.ttrs").exists())
        for slot, data in saved.items():
            self.assertEqual(slot.read_bytes(), data)

    @unittest.skipUnless(EU_DISC, "set TTR_DISC_EU for European cards")
    def test_editor_european_card(self):
        self.disc = EU_DISC
        self.check_ps2_copy("EU", "uk", "SCES-53372")

    @unittest.skipUnless(JP_DISC, "set TTR_DISC_JP for Japanese cards")
    def test_editor_japanese_card(self):
        self.disc = JP_DISC
        self.check_ps2_copy("JP", "jp", "SCPS-15105")

    def test_save_editor(self):
        for image, serial, region in REGIONAL_DISCS:
            if image:
                with self.subTest(disc=serial):
                    self.disc = image
                    self.create_rider(serial=serial)
                    self.check_editor(region)

    @unittest.skipUnless(EU_DISC, "set TTR_DISC_EU for the three European bikes")
    def test_european_models(self):
        self.disc = EU_DISC
        config = self.data / "config.ini"
        video = config.read_text()
        for model in ("ttka0019", "ttka0020", "ttyo0004"):
            with self.subTest(model=model):
                config.write_text(video + f"\n[ride]\nmodel = {model}\ncourse = tt_laguna\n")
                self.run_game("ride", "wait35,start,wait180,gas=1,wait260",
                              f"TT ride tt_laguna {model} slots=4", screen="quickrace")
                self.assertIn(f"model = {model}", config.read_text())
        # Direct start keeps the course but picks a valid bike on a disc
        # that lacks the last European selection. Don't erase that choice.
        for image in (JP_DISC, DISC):
            if image:
                with self.subTest(disc=image):
                    self.disc = image
                    self.run_game("other", "wait280", "TT ride tt_laguna ttsu0020 slots=4", screen="race")
                    self.assertIn("model = ttyo0004", config.read_text())

    @unittest.skipUnless(EU_DISC, "set TTR_DISC_EU for the European menus")
    def test_languages(self):
        self.disc = EU_DISC
        for code in ("GB", "FR", "DE", "IT", "ES", "unsupported"):
            with self.subTest(language=code):
                # No saved language in this profile yet.
                expected = "GB" if code == "unsupported" else code
                self.run_game("title", "wait120", f"region=uk language={expected}",
                              "TT focus arcade TTArcadeProject::TopRoot", "mpeg/tt_pal/start_game.pss",
                              "25.00 pictures a second", language=code)

    def test_international_endings(self):
        for image, serial, movies, first_award in ((EU_DISC, "SCES-53372", "tt_pal", 187),
                                                   (JP_DISC, "SCPS-15105", "tt", 177)):
            if image:
                with self.subTest(disc=serial):
                    self.disc = image
                    self.world_podium(serial, movies, first_award)

    @unittest.skipUnless(os.environ.get("TTR_GAME_SCHOOL") == "1", "full school career through the UI")
    def test_school_career(self):
        for image, serial, region in REGIONAL_DISCS:
            if image:
                with self.subTest(disc=serial):
                    self.disc = image
                    self.create_rider(serial=serial, language="FR")
                    self.assertIn(f"region = {region}", self.card.read_text())
                    self.drive_school(region)

    def test_switch_discs(self):
        # Keep one data directory across power-on, a timed test and Theater
        # on each supplied disc. Use the real European chooser to select French.
        previous = {}
        for image, serial, region, language, bikes, challenges, series in (
            (EU_DISC, "SCES-53372", "uk", "FR", 135, 93, 23),
            (JP_DISC, "SCPS-15105", "jp", "JP", 125, 86, 22),
            (DISC, "SCUS-97502", "us", "US", 132, 92, 23),
        ):
            if not image:
                continue
            with self.subTest(disc=serial):
                self.disc = image
                eu = region == "uk"
                select = "down,wait40,cross,wait180," if eu else ""
                edit = "cross,wait96," if region != "us" else ""
                keys = ("wait32,start,wait250," + select + "wait90,type:l,wait48,enter,wait70,"
                        "cross,wait112," + edit + "cross,wait96,cross,wait355")
                opening = {"uk": "tt_pal/opening", "jp": "tt/opening", "us": "tt/opening_us"}[region]
                log = self.run_game(region + "_create", keys, "TT disc " + serial,
                                    f"Menu movie mpeg/{opening}.pss",
                                    f"bikes={bikes} tracks=42 challenges={challenges} series={series}",
                                    screen=None, language="GB")
                self.assertEqual(log.count("TT focus boot TTCursorProject::ConfirmDialog::"), 2)
                if eu:
                    self.assertIn("TT language FR", log)
                root = self.data if region == "us" else self.data / "tt" / serial
                slots = self.data / "tt" if region == "us" else root
                rider = slots / "riders" / "rider-1.ttr"
                options = root / "gt4r-options.txt"
                self.assertIn("rider = L", rider.read_text())
                if region != "us":
                    self.assertIn(f"region = {region}", rider.read_text())
                if eu:
                    self.assertIn('language = "FR"', options.read_text())
                    self.assertIn('unit_velocity = "KMPH"', options.read_text())
                ms, medal, grade = (28099, "Silver", 2) if eu else (28066, "Gold", 3)
                lesson = region + "lt10001"
                self.run_game(region + "_lesson", N1_REPLAY, f"region={region} language={language}",
                              f"TT result {lesson} ms={ms} place=1 {medal} saved=1",
                              f"TT display slot=0 view=1 metric={int(region != 'us')}",
                              f"TT School preview last ride {lesson} frames=", "TT command COMMAND_SAVE_GHOST",
                              f"Sound: stream bgm/{region}/tt_{medal.lower()}.ads",
                              trace_input=True, trace_sound=True, language="IT")
                self.assertIn(f"{lesson} = 1 {grade} {ms} {ms} 1", rider.read_text())
                replays = list((root / "replays").glob("*.ttrp"))
                self.assertEqual(len(replays), 1)
                self.run_game(region + "_theater", "wait80,down,wait18,down,wait22,cross,wait262,right,"
                              "wait55,cross,wait32,right,wait43,cross,wait105,wait344,wait554,"
                              "shot:play,wait120,shot:run,square,wait50",
                              "TT playback tt_testcourse_500m ttya0013 slots=1 hold=479 ghost=0")
                # A native best run can also play as a local demonstration.
                # The preview must leave the original ride and results alone.
                guide = root / "demonstrations" / (lesson + ".ttrp")
                guide.parent.mkdir(exist_ok=True)
                saved = rider.read_bytes()
                guide.write_bytes(replays[0].read_bytes())
                self.run_game(region + "_guide", "wait80,down,wait30,cross,wait226,left,wait34,up,wait34,"
                              "cross,wait142,cross,wait150,cross,wait190,right,wait25,cross,wait320",
                              f"TT recorded demonstration {lesson} frames=", "TT command COMMAND_DEMONSTRATION")
                self.assertEqual(rider.read_bytes(), saved)
                self.assertEqual(guide.read_bytes(), replays[0].read_bytes())
                for path, contents in previous.items():
                    self.assertEqual(path.read_bytes(), contents, str(path))
                for path in (rider, replays[0], guide):
                    previous[path] = path.read_bytes()
                if options.exists():
                    self.assertIn(f'language = "{language}"', options.read_text())
                    previous[options] = options.read_bytes()


def smoke():
    """Playable-build checks requiring only the disc, desktop and local test driver."""
    if os.environ.get("TTR_GAME_UI") != "1" or not DISC:
        raise SystemExit("Set TTR_DISC to the US disc image and TTR_GAME_UI=1 for the desktop checks.")
    for path in (Path(DISC), APP, APP.with_name("tt_ride_test" + APP.suffix)):
        if not path.is_file():
            raise SystemExit(f"Missing {path}")
    return unittest.TestSuite(GameTest(name) for name in (
        "test_first_launch_and_resume",
        "test_landscape_touch_ride",
        "test_settings_redirects",
        "test_duel_finish",
        "test_split_battle",
        "test_manual_save",
        "test_save_editor",
        "test_license_theater_ghost_photo",
        "test_challenge_and_prize",
        "test_championship",
    ))


if __name__ == "__main__":
    unittest.main()

