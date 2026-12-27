"""Exercise TT's desktop Rich Presence against a private, local Discord IPC socket."""

import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
from tempfile import TemporaryDirectory
import time
import unittest

from test_online import APP, DISC, RELAY, ROOT, free_port


APP_ID = "1585731340219711511"


def send_frame(conn, message):
    body = json.dumps(message).encode()
    conn.sendall(struct.pack("<II", 1, len(body)) + body)


def read_frame(stream):
    header = stream.read(8)
    if len(header) != 8:
        raise AssertionError("Discord IPC closed before the next message")
    op, length = struct.unpack("<II", header)
    if length > 65536:
        raise AssertionError(f"Invalid Discord IPC length {length}")
    return op, json.loads(stream.read(length))


@unittest.skipUnless(sys.platform in ("darwin", "linux") and os.environ.get("TTR_GAME_UI") == "1" and DISC,
                     "set TTR_GAME_UI=1 and TTR_DISC on a desktop with Unix domain sockets")
class DiscordTest(unittest.TestCase):
    def setUp(self):
        root = TemporaryDirectory(dir="/tmp")
        self.addCleanup(root.cleanup)
        self.root = Path(root.name)
        self.server = ""
        self.port = free_port()

    def spawn(self, folder, args, env):
        with (folder / "log").open("wb") as log:
            proc = subprocess.Popen(args, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT)

        def stop():
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill()
                    proc.wait()
        self.addCleanup(stop)
        return proc

    def wait_for(self, name, pattern):
        deadline = time.monotonic() + 30
        while True:
            log = (self.root / name / "log").read_text(errors="replace")
            if match := re.search(pattern, log):
                return match
            if time.monotonic() > deadline:
                self.fail(f"Missing {pattern}: {log[-1500:]}")
            time.sleep(.05)

    def client(self, name, args, config="status = on", frames=120, allow=True, fast=True, keys=None):
        folder = self.root / name
        folder.mkdir()
        (folder / "config.ini").write_text(
            f"[discord]\n{config}\n[online]\nname = {name}\nserver = {self.server}\nport = {self.port}\n"
            "[video]\nloading_page = quick\n")
        # The shared IPC client tries XDG_RUNTIME_DIR first. Never start
        # Discord, use a real account, or install a URL handler in tests.
        listener = socket.socket(socket.AF_UNIX)
        self.addCleanup(listener.close)
        listener.bind(str(folder / "discord-ipc-0"))
        listener.listen()
        listener.settimeout(30)
        env = dict(os.environ, XDG_RUNTIME_DIR=str(folder), TTR_DATA_DIR=str(folder),
                   TTR_NET_LOOPBACK="1", TTR_RSPEC_PAGES="0", TTR_TRACE_ONLINE="1", TTR_DISCORD="1" if allow else "0",
                   GT4R_WINDOW="720x405")
        proc = self.spawn(folder, [APP, DISC, *args, "--keys", keys or f"wait{frames}",
                                   "--shot", folder / "end.png", "--shot-frame", str(frames),
                                   *(["--fast"] if fast else [])], env)
        return proc, listener

    def connect(self, listener, app_id=APP_ID):
        conn, _ = listener.accept()
        self.addCleanup(conn.close)
        conn.settimeout(30)
        stream = conn.makefile("rb")
        self.addCleanup(stream.close)
        self.assertEqual(read_frame(stream), (0, {"v": 1, "client_id": app_id}))
        send_frame(conn, {"cmd": "DISPATCH", "evt": "READY", "data": {}})
        op, subscription = read_frame(stream)
        self.assertEqual((op, subscription["cmd"], subscription["evt"]), (1, "SUBSCRIBE", "ACTIVITY_JOIN"))
        return conn, stream

    def activity(self, stream):
        op, message = read_frame(stream)
        self.assertEqual((op, message["cmd"]), (1, "SET_ACTIVITY"))
        return message["args"]["activity"]

    def test_disabled_and_scripted(self):
        for name, config, allow in (("Default", "", True), ("Scripted", "status = on", False),
                                    ("Invalid", "status = on\napp_id = bad", True)):
            with self.subTest(name=name):
                proc, listener = self.client(name, ["--screen", "hub"], config, frames=10, allow=allow)
                self.assertEqual(proc.wait(timeout=30), 0)
                listener.settimeout(.1)
                with self.assertRaises(socket.timeout):
                    listener.accept()

    def test_privacy_controls(self):
        # From the first Display row to Disc & saves. Turn on activity,
        # disable invitations and opt in to displaying the code separately.
        keys = ("wait30," + "r1," * 4 + "wait20," + "down," * 6 +
                "wait5,right,wait20,down,wait10,left,wait20,down,wait10,right,wait20")
        proc, listener = self.client("Settings", ["--screen", "settings"], config="", frames=320, keys=keys, fast=False)
        _, stream = self.connect(listener)
        self.assertNotIn("secrets", self.activity(stream))
        self.assertEqual(proc.wait(timeout=30), 0)
        config = (self.root / "Settings" / "config.ini").read_text()
        for setting in ("status = on", "allow_joins = off", "join_code = on"):
            self.assertIn(setting, config)

    def test_riding_and_shutdown(self):
        proc, listener = self.client("Ride", ["--screen", "race"])
        _, stream = self.connect(listener)
        activity = self.activity(stream)
        self.assertRegex(activity["details"], r"Arcade race · .*Tsukuba")
        self.assertRegex(activity["state"], r".+ · Lap 1/2 · [1-4](st|nd|rd|th) of 4")
        self.assertTrue(activity["assets"]["large_text"].startswith("Tourist Trophy R-Spec "))
        self.assertGreater(activity["timestamps"]["start"], 0)
        self.assertNotIn("party", activity)
        self.assertNotIn("secrets", activity)
        while self.activity(stream) is not None:
            pass
        self.assertEqual(proc.wait(timeout=30), 0)

    def test_launch_urls_keep_disc(self):
        # A Discord launch only wakes TT. The invitation comes over IPC.
        # Neither a wake-up nor an incomplete invitation is a disc path.
        wake = f"discord-{APP_ID}://"
        invalid = "ttr://join/?server=127.0.0.1"
        proc, listener = self.client("Launch", ["--screen", "race", invalid, wake],
                                     keys=f"wait30,drop:{wake},wait15,drop:{invalid},wait75")
        _, stream = self.connect(listener)
        current = self.activity(stream)
        self.assertIsNotNone(current, "The selected disc was lost on launch")
        self.assertIn("Tsukuba", current["details"])
        self.assertEqual(proc.wait(timeout=30), 0)
        log = (self.root / "Launch" / "log").read_text(errors="replace")
        self.assertNotIn("no control named", log)
        for url in (wake, invalid):
            self.assertNotIn("Could not open " + url, log)

    def test_direct_host_has_no_invite(self):
        app_id = "1234567890123456789"
        proc, listener = self.client("Host", ["--host"], f"status = on\napp_id = {app_id}\njoin_code = on",
                                     frames=480, fast=False)
        _, stream = self.connect(listener, app_id)
        current = self.activity(stream)
        if "party" not in current:
            current = self.activity(stream)
        self.assertEqual(current["details"], "Online battle")
        self.assertEqual(current["state"], "Hosting")
        self.assertEqual(current["party"]["size"], [1, 6])
        self.assertNotIn("secrets", current)
        self.assertEqual(proc.wait(timeout=30), 0)

    def relay_host(self, show_code=False, keys=None):
        self.server = f"127.0.0.1:{self.port}"
        self.spawn(self.root, [RELAY, "--port", str(self.port)], os.environ.copy())
        self.wait_for(".", "listening on UDP")
        config = "status = on" + ("\njoin_code = on" if show_code else "")
        _, listener = self.client("Host", ["--host"], config, frames=3600, fast=False, keys=keys)
        _, host = self.connect(listener)
        code = self.wait_for("Host", r"Session code: ([0-9A-Z-]+)")[1]
        current = self.activity(host)
        if "secrets" not in current:
            current = self.activity(host)
        if show_code:
            self.assertIn("Code " + code, current["state"])
        else:
            self.assertEqual(current["state"], "Hosting")
        self.assertEqual(current["party"]["size"], [1, 6])
        self.assertTrue(current["party"]["id"].startswith("ttr-"))
        secret = current["secrets"]["join"]
        self.assertEqual(secret, code.replace("-", "") + "|" + self.server)
        return code, secret, host

    @unittest.skipUnless(RELAY, "set TTR_RELAY for relay invitations")
    def test_invite_from_title(self):
        code, secret, _ = self.relay_host()
        _, listener = self.client("Guest", ["--screen", "title"],
                                  "status = on\njoin_code = on\nallow_joins = off", frames=1800, fast=False)
        conn, guest = self.connect(listener)
        self.assertEqual(self.activity(guest)["details"], "Title menu")
        send_frame(conn, {"cmd": "DISPATCH", "evt": "ACTIVITY_JOIN", "data": {"secret": secret}})
        self.wait_for("Guest", "joined as player 1")
        current = self.activity(guest)
        self.assertEqual(current["details"], "Online battle")
        self.assertIn("Code " + code, current["state"])
        self.assertNotIn("secrets", current)
        self.assertEqual(current["party"]["size"], [2, 6])

    @unittest.skipUnless(RELAY, "set TTR_RELAY for relay invitations")
    def test_full_lobby_withdraws_invitation(self):
        code, _, host = self.relay_host(show_code=True)
        for i in range(1, 6):
            self.client(f"Guest{i}", ["--join", code], config="", frames=3300, fast=False, allow=False)
        for i in range(1, 6):
            self.wait_for(f"Guest{i}", "joined as player")
        # The IPC client coalesces updates, so some seats may fill together.
        for _ in range(5):
            current = self.activity(host)
            if current["party"]["size"][0] == 6:
                break
        self.assertEqual(current["party"]["size"], [6, 6])
        self.assertNotIn("secrets", current)
        self.assertNotIn(code, current["state"])

    @unittest.skipUnless(RELAY, "set TTR_RELAY for relay invitations")
    def test_race_withdraws_invitation(self):
        code, _, host = self.relay_host(show_code=True, keys="waitready,wait20,start,cross,wait2400")
        self.client("Guest", ["--join", code], config="", frames=3000, fast=False, allow=False,
                    keys="wait200,start,cross,wait2500")
        self.wait_for("Guest", "joined as player 1")
        self.wait_for("Host", "TT online loaded seat=0")
        for _ in range(5):
            current = self.activity(host)
            if current["details"].startswith("Online battle · "):
                break
        self.assertIn("Online battle · ", current["details"])
        self.assertEqual(current["party"]["size"], [2, 6])
        self.assertNotIn("secrets", current)
        self.assertNotIn(code, current["state"])


if __name__ == "__main__":
    unittest.main()
