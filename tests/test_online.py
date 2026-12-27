"""Opt-in TT multiplayer tests with separate game processes and profiles.

TTR_GAME_UI=1 and TTR_DISC enable the local network tests. Set TTR_RELAY to a
built gt3r-relay for session codes. With an international build, TTR_DISC_EU
and optionally TTR_DISC_JP exercise regional matching. All traffic is local.
"""
import os
from pathlib import Path
import re
import socket
import subprocess
from tempfile import TemporaryDirectory
import time
import unittest


ROOT = Path(__file__).resolve().parents[1]
APP = Path(os.environ.get("TTR_APP", ROOT / "build" / "ttr")).resolve()
DISC = os.environ.get("TTR_DISC")
EU_DISC = os.environ.get("TTR_DISC_EU")
JP_DISC = os.environ.get("TTR_DISC_JP")
RELAY = os.environ.get("TTR_RELAY")


def free_port():
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
        udp.bind(("127.0.0.1", 0))
        return udp.getsockname()[1]


@unittest.skipUnless(os.environ.get("TTR_GAME_UI") == "1" and DISC,
                     "set TTR_GAME_UI=1 and TTR_DISC for the native UI")
class OnlineGameTest(unittest.TestCase):
    def setUp(self):
        temp = TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.folder = Path(temp.name)
        self.port = free_port()
        self.server = ""

    def spawn(self, folder, args, **env):
        with (folder / "client.log").open("wb") as log:
            proc = subprocess.Popen(args, cwd=ROOT, env={**os.environ, **env},
                                    stdout=log, stderr=subprocess.STDOUT)

        def stop():
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
        self.addCleanup(stop)
        return proc, folder

    def client(self, name, args, keys, end, *, disc=DISC, language="", address="", course="tt_tsukuba"):
        folder = self.folder / name
        folder.mkdir()
        if course == "club_ring":
            recipes = folder / "mods" / "club" / "courses"
            recipes.mkdir(parents=True)
            (recipes / "club_ring.ini").write_text("[course]\nname = Club Ring\nbase = tt_tsukuba\n")
        selections = ("bike = ttsu0020\nopponents = 2\ncpu1 = ttho0035\ncpu2 = ttka0017\ncpu_ahead = 1"
                      if name == "Host" else "bike = ttya0030\ncontrols = 2\nsteering = 1")
        (folder / "config.ini").write_text(
            "[video]\naspect = 16:9\nloading_page = quick\n[online]\n"
            f"name = {name}\nserver = {self.server}\nport = {self.port}\n"
            f"address = {address}\n"
            f"course = {course}\nlaps = 1\n{selections}\n")
        return self.spawn(folder, [APP, disc, *args, "--keys", keys, "--shot", folder / "final.png",
                                   "--shot-frame", str(end)], TTR_DATA_DIR=str(folder), TTR_TRACE_ONLINE="1",
                          TTR_TRACE_INPUT="1", TTR_NET_LOOPBACK="1", TTR_RSPEC_PAGES="0", GT4R_WINDOW="960x540", TTR_LANGUAGE=language)

    def wait_for(self, client, pattern):
        proc, folder = client
        deadline = time.monotonic() + 40
        while time.monotonic() < deadline:
            log = (folder / "client.log").read_text(errors="replace")
            match = re.search(pattern, log)
            if match:
                return match
            if proc.poll() is not None:
                break
            time.sleep(.05)
        self.fail(f"Missing {pattern} in {folder.name}\n{log[-2000:]}")

    def finish(self, client, seat, tick, course="tt_tsukuba"):
        proc, folder = client
        code = proc.wait(timeout=120)
        log = (folder / "client.log").read_text(errors="replace")
        self.assertEqual(code, 0, log[-2000:])
        self.assertNotRegex(log, r"TT online: |script error|no button named|TT stage [^:]+:")
        self.assertIn(f"TT online loaded seat={seat} riders=4 players=2 course={course} laps=1", log)
        self.assertIn("TT online returned to lobby", log)
        match = re.search(fr"TT online seat={seat} tick={tick} hash=([0-9a-f]+)", log)
        self.assertIsNotNone(match, log[-2000:])
        return log, match[1]

    def test_launcher_discovery_ride_and_retire(self):
        # Pressing the throttle in the lobby would unready the guest. Give
        # both clients time to join, confirm and start before applying it.
        retire = "start,wait10,select,up,cross,wait12,left,cross,wait65"
        host = self.client("Host", ["--screen", "title"],
                           "wait108,select,wait24,down,down,cross,wait30,down,down,cross,wait435,waitready,start,cross,"
                           "wait120,gas=1,wait710,shot:race,wait200,gas=0,wait10," + retire, 1910)
        self.wait_for(host, "hosting on UDP port")
        guest = self.client("Guest", ["--screen", "online"],
                            "wait100,up,cross,wait85,start,cross,wait350,gas=1,wait700,shot:race,"
                            "gas=0,wait35," + retire, 1720)
        self.wait_for(guest, "joined as player 1")
        host_log, first = self.finish(host, 0, 720)
        guest_log, second = self.finish(guest, 1, 720)
        self.assertEqual(first, second)
        self.assertRegex(host_log, r"rider=1 tick=\d+ time=0 out=1")
        for i, log in enumerate([host_log, guest_log]):
            self.assertRegex(log, fr"TT input tick=\d+ slot={i} count=0 .*gas=4096")
        self.assertNotEqual((host[1] / "race.png").read_bytes(), (guest[1] / "race.png").read_bytes())
        self.assertIn("address = 127.0.0.1:", (guest[1] / "config.ini").read_text())

    def test_required_mod_course(self):
        host = self.client("Host", ["--host"],
                           "waitready,wait20,start,cross,wait390,start,select,up,cross,wait12,left,cross,wait125,quit",
                           6600, course="club_ring")
        self.wait_for(host, "hosting on UDP port")
        declined = self.client("Decline", ["--screen", "online"], "wait115,up,cross,wait100,circle,wait500", 750)
        self.wait_for(declined, "joined as player 1")
        self.wait_for(host, r"player 1 \([^)]+\) left: left")
        self.assertIsNone(declined[0].poll(), "declining should leave the lobby while the game stays open")
        self.assertFalse(list((declined[1] / "mods").glob("dl-*")))
        guest = self.client("Guest", ["--screen", "online"],
                            "wait115,up,cross,wait100,cross,wait165,start,cross,wait810", 1240)
        self.wait_for(guest, "installed course club_ring")
        installed = list((guest[1] / "mods").glob("dl-*/courses/club_ring.ini"))
        self.assertEqual(len(installed), 1)
        self.assertIn("tt_tsukuba", installed[0].read_text())
        self.assertEqual(self.finish(host, 0, 120, "club_ring")[1], self.finish(guest, 1, 120, "club_ring")[1])

    @unittest.skipUnless(EU_DISC, "set TTR_DISC_EU with an international build")
    def test_release_groups(self):
        # Starting two incompatible guests can take longer than the race.
        # Keep polling the lobby until the compatible guest has readied up.
        host = self.client("Host", ["--host"],
                           "waitready,wait20,start,cross,wait390,start,select,up,cross,wait12,left,cross,wait125,quit",
                           3600, disc=EU_DISC, language="FR")
        self.wait_for(host, "hosting on UDP port")
        # Force an address join even though incompatible LAN listings are hidden.
        for name, disc, group in [("US", DISC, "US 1.00"), ("Japan", JP_DISC, "Japan 1.02")]:
            if not disc:
                continue
            other = self.client(name, ["--screen", "online"], "wait35,down,down,down,cross,enter,wait75",
                                158, disc=disc, address=f"127.0.0.1:{self.port}")
            self.wait_for(other, re.escape(f"the host plays Europe 1.00, you {group}; discs must match"))
            self.assertNotIn("joined as player", (other[1] / "client.log").read_text())
        # A different menu language on the same release discovers this lobby
        # and still gets the first free seat after the failed attempts.
        guest = self.client("Guest", ["--screen", "online"], "wait115,up,cross,wait70,start,cross,wait800",
                            1070, disc=EU_DISC, language="DE")
        self.wait_for(guest, "joined as player 1")
        hlog, first = self.finish(host, 0, 120)
        glog, second = self.finish(guest, 1, 120)
        self.assertEqual(first, second)
        for log, lang in [(hlog, "french"), (glog, "german")]:
            self.assertIn(f"group=ttr-eu-1.00/3 language={lang}", log)

    def test_grid_and_bike_setup(self):
        # Preview a different circuit, change a CPU rider's skill, then
        # fit a soft front tire and switch away from the bike and back.
        # Each change opens on the current maker before the model list.
        host, folder = self.client("Host", ["--host", "--fast"],
                                   "wait25,cross,wait25,down,wait12,cross,wait15,"
                                   "up,cross,wait10,down,down,down,right,triangle,wait20,"
                                   "square,wait20,triangle,wait15,down,cross,wait25,right,wait15,"
                                   "triangle,wait15,square,wait20,cross,wait10,down,cross,wait24,"
                                   "square,wait15,cross,wait10,up,cross,wait25", 540)
        code = host.wait(timeout=60)
        log = (folder / "client.log").read_text(errors="replace")
        self.assertEqual(code, 0, log[-1500:])
        self.assertNotRegex(log, r"TT online: |script error|no button named")
        config = (folder / "config.ini").read_text()
        self.assertIn("course = tt_laguna", config)
        self.assertIn("cpu1_skill = 2", config)
        self.assertIn("bike = ttsu0020", config)
        sheets = dict(re.findall(r"^(tt[a-z]{2}\d+) = (.+)$", config, re.MULTILINE))
        self.assertEqual(len(sheets), 2)
        self.assertEqual(sheets["ttsu0020"].split("/")[1].split()[3], "5")
        self.assertFalse(list(folder.rglob("*.ttr")))

    @unittest.skipUnless(RELAY, "set TTR_RELAY to the gt3r-relay executable")
    def test_join_link(self):
        self.server = f"127.0.0.1:{self.port}"
        relay = self.spawn(self.folder, [RELAY, "--port", str(self.port)])
        self.wait_for(relay, "listening on UDP")
        host = self.client("Host", ["--host"], "wait1200", 1200)
        code = self.wait_for(host, r"Session code: ([0-9A-Z-]+)")[1]
        url = f"ttr://join/{code}?server=127.0.0.1%3A{self.port}"
        guest = self.client("Guest", [url], "wait600", 600)
        self.wait_for(guest, "joined as player 1")

    @unittest.skipUnless(RELAY, "set TTR_RELAY to the gt3r-relay executable")
    def test_running_join_link(self):
        self.server = f"127.0.0.1:{self.port}"
        relay = self.spawn(self.folder, [RELAY, "--port", str(self.port)])
        self.wait_for(relay, "listening on UDP")
        host = self.client("Host", ["--host"], "wait3600", 3600)
        code = self.wait_for(host, r"Session code: ([0-9A-Z-]+)")[1]
        url = f"ttr://join/{code}?server={self.server}"
        # Desktop URL delivery works without Discord. An active ride must
        # keep control until the player returns to the launcher.
        title = self.client("Title", ["--screen", "title"], f"wait85,drop:{url},wait2400", 2700)
        self.wait_for(title, "joined as player 1")
        exit_ride = "start,wait46,select,wait15," + "down," * 13 + "cross,wait150"
        rider = self.client("Rider", ["--screen", "race"],
                            f"wait90,drop:{url},wait100,shot:still_riding,wait15," + exit_ride, 1200)
        self.wait_for(rider, "joined as player 2")
        log = (rider[1] / "client.log").read_text(errors="replace")
        self.assertIn("still_riding.png", log.split("joined as player 2")[0])
        self.assertNotIn("no control named", log)

    @unittest.skipUnless(RELAY, "set TTR_RELAY to the gt3r-relay executable")
    def test_copy_invite(self):
        self.server = f"127.0.0.1:{self.port}"
        relay = self.spawn(self.folder, [RELAY, "--port", str(self.port)])
        self.wait_for(relay, "listening on UDP")
        # Scripted clients trace the clipboard request without modifying it.
        copy = "wait180,select,wait20,circle,wait1100"
        host = self.client("Host", ["--host"], copy, 2400)
        code = self.wait_for(host, r"Session code: ([0-9A-Z-]+)")[1]
        self.wait_for(host, "TT lobby copy " + re.escape(code))
        url = self.wait_for(host, r"TT lobby copy (ttr://join/\S+)")[1]
        self.assertEqual(url, f"ttr://join/{code}?server={self.server}")
        # A link to a different relay requires confirmation. Using it once
        # must preserve the guest's default and still share the real lobby.
        self.server = f"127.0.0.1:{free_port()}"
        cancelled, folder = self.client("Cancel", [url], "wait80,triangle,wait100", 200)
        self.assertEqual(cancelled.wait(timeout=30), 0)
        self.assertNotIn("joined as player", (folder / "client.log").read_text(errors="replace"))
        guest = self.client("Guest", [url], "wait60,cross," + copy, 1200)
        self.wait_for(guest, "joined as player 1")
        self.wait_for(guest, "TT lobby copy " + re.escape(code))
        self.wait_for(guest, "TT lobby copy " + re.escape(url))
        self.assertIn("server = " + self.server, (guest[1] / "config.ini").read_text())

    @unittest.skipUnless(RELAY, "set TTR_RELAY to the gt3r-relay executable")
    def test_session_code(self):
        self.server = f"127.0.0.1:{self.port}"
        relay = self.spawn(self.folder, [RELAY, "--port", str(self.port)])
        self.wait_for(relay, "listening on UDP")
        host = self.client("Host", ["--host"],
                           "waitready,wait20,start,cross,wait350,start,select,up,cross,wait10,left,cross,wait110,quit",
                           2400)
        code = self.wait_for(host, r"Session code: ([0-9A-Z-]+)")[1]
        guest = self.client("Guest", ["--join", code], "wait130,start,cross,wait630", 780)
        self.wait_for(guest, "joined as player 1")
        self.assertEqual(self.finish(host, 0, 120)[1], self.finish(guest, 1, 120)[1])


if __name__ == "__main__":
    unittest.main()
