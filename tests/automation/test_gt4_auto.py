#!/usr/bin/env python3
"""Fast host-only unit tests for tools/gt4_auto.py using a local mock TCP server."""
import base64
import json
import os
import socket
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402


class MockServer:
    def __init__(self, handler):
        self.handler = handler
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.listen(4)
        self.port = self.sock.getsockname()[1]
        self.stop_flag = False
        self.received = []
        self.thread = threading.Thread(target=self._loop, daemon=True)
        self.thread.start()

    def _loop(self):
        self.sock.settimeout(0.2)
        while not self.stop_flag:
            try:
                conn, _ = self.sock.accept()
            except socket.timeout:
                continue
            except OSError:
                break
            threading.Thread(target=self._client, args=(conn,), daemon=True).start()

    def _client(self, conn):
        buf = bytearray()
        with conn:
            while not self.stop_flag:
                try:
                    data = conn.recv(4096)
                except OSError:
                    break
                if not data:
                    break
                buf.extend(data)
                while b"\n" in buf:
                    nl = buf.index(b"\n")
                    line = bytes(buf[:nl]).decode("utf-8")
                    del buf[: nl + 1]
                    req = json.loads(line)
                    self.received.append(req)
                    resp = self.handler(req)
                    if "id" in req:
                        resp["id"] = req["id"]
                    conn.sendall((json.dumps(resp) + "\n").encode("utf-8"))

    def close(self):
        self.stop_flag = True
        try:
            self.sock.close()
        except OSError:
            pass


class TestGT4AutoClient(unittest.TestCase):
    def test_protocol_and_helpers(self):
        fake_png = b"\x89PNG\r\n\x1a\nFAKEPNG"

        def handle(req):
            cmd = req["cmd"]
            if cmd == "ping":
                return {"ok": True, "pong": True}
            if cmd == "screenshot":
                return {
                    "ok": True,
                    "width": 640,
                    "height": 480,
                    "png_base64": base64.b64encode(fake_png).decode("ascii"),
                }
            if cmd == "get_ui_state":
                return {
                    "ok": True,
                    "ui_active": True,
                    "focused_widget": 0x1000,
                    "widgets": [
                        {"addr": 0x0500, "text": "TopRoot", "visible": True, "enabled": True, "focused": False, "x": 0, "y": 0, "w": 640, "h": 480},
                        {"addr": 0x1000, "text": "Arcade", "visible": True, "enabled": True, "focused": True, "x": 10, "y": 20, "w": 100, "h": 30},
                        {"addr": 0x2000, "text": "HiddenBtn", "visible": False, "enabled": True, "focused": False, "x": 0, "y": 0, "w": 10, "h": 10},
                    ],
                }
            if cmd == "get_logs":
                return {
                    "ok": True,
                    "lines": ["[   0.1000] boot ok"],
                    "entries": [{"seq": 7, "line": "[   0.1000] boot ok"}],
                    "next_seq": 7,
                }
            if cmd == "get_events":
                return {"ok": True, "events": [{"seq": 1, "tag": "page", "text": "TopRoot", "times": 1, "age_s": 0.2}], "next_seq": 1}
            if cmd == "get_perf_stats":
                return {"ok": True, "fps": 60.0, "phys_step_mean_us": 250.0}
            if cmd == "get_camera":
                return {"ok": True, "has_view": True, "eye": [1.0, 2.0, 3.0], "fov_deg": 55.0}
            if cmd == "get_threads":
                return {"ok": True, "current_tid": 1, "threads": [{"id": 1, "status_name": "run"}]}
            if cmd == "get_input_state":
                return {"ok": True, "pad": {"active": False, "mask": 0}, "mouse": {"active": False}, "wheel": {"active": False}}
            if cmd == "get_history":
                return {"ok": True, "count": 1, "frames": [{"race_step": 10, "cars": []}]}
            if cmd == "read_mem":
                return {"ok": True, "data_base64": base64.b64encode(b"\x01\x02\x03\x04").decode("ascii")}
            if cmd == "fail_me":
                return {"ok": False, "error": "boom"}
            return {"ok": True}

        srv = MockServer(handle)
        self.addCleanup(srv.close)

        with gt4_auto.GT4Client("127.0.0.1", srv.port) as c:
            self.assertTrue(c.ping())
            with tempfile.TemporaryDirectory() as td:
                out_png = Path(td) / "shot.png"
                png, w, h = c.screenshot(out_png)
                self.assertEqual((png, w, h), (fake_png, 640, 480))
                self.assertEqual(out_png.read_bytes(), fake_png)

            ui = c.get_ui_state()
            self.assertEqual(c.root_screen(ui), "TopRoot")
            fw = c.focused_widget(ui)
            self.assertIsNotNone(fw)
            self.assertEqual(fw["text"], "Arcade")
            widgets = c.find_widgets(name="arcade", visible=True, ui_state=ui)
            self.assertEqual(len(widgets), 1)
            self.assertEqual(widgets[0]["addr"], 0x1000)
            self.assertTrue(c.skip_countdown()["ok"])
            lg = c.get_logs_since(since=0, filter="boot")
            self.assertEqual(lg["next_seq"], 7)
            self.assertEqual(c.get_events()["events"][0]["tag"], "page")
            self.assertAlmostEqual(c.get_perf_stats()["fps"], 60.0)
            self.assertAlmostEqual(c.get_camera()["fov_deg"], 55.0)
            self.assertEqual(c.get_threads()["threads"][0]["status_name"], "run")
            self.assertFalse(c.get_input_state()["pad"]["active"])
            self.assertEqual(c.get_history()["count"], 1)

            self.assertEqual(c.read_mem(0x620000, 4), b"\x01\x02\x03\x04")
            with self.assertRaises(gt4_auto.GT4AutoError):
                c.call("fail_me")
            with self.assertRaises(ValueError):
                c.teleport_car(car=0)  # neither distance nor x/z

    def test_offset_spline(self):
        # Going straight along -Z: right of travel is +X.
        pts = [
            {"x": 0.0, "y": 1.0, "z": 0.0},
            {"x": 0.0, "y": 1.0, "z": -10.0},
            {"x": 0.0, "y": 1.0, "z": -20.0},
        ]
        shifted = gt4_auto.GT4Client.offset_spline(pts, lateral_offset_m=3.0, speed=25.0)
        self.assertAlmostEqual(shifted[1]["x"], 3.0, places=4)
        self.assertAlmostEqual(shifted[1]["z"], -10.0, places=4)
        self.assertEqual(shifted[1]["speed"], 25.0)


class TestNoConsole(unittest.TestCase):
    """No console window opens with the game: Windows and Wine open one, over whatever the player is doing, for a console
    program that nothing with a terminal started (the launcher, a test, a script)."""

    def test_windowed_program(self):
        try:
            exe = gt4_auto.find_default_exe()
        except Exception as e:
            self.skipTest(f"no gt4pc.exe: {e}")
        with open(exe, "rb") as f:
            head = f.read(4096)
        pe = int.from_bytes(head[0x3C:0x40], "little")
        self.assertEqual(head[pe:pe + 4], b"PE\0\0")
        self.assertEqual(int.from_bytes(head[pe + 24 + 68:pe + 24 + 70], "little"), 2, "2: a windowed program, 3: a console one")


class TestGameFolders(unittest.TestCase):
    """The folder a test game runs in, and what sweep takes away: only the old ones of sessions that ended, and only
    those of games open no more. On a machine where TMPDIR is memory, what a session leaves there stays in memory."""

    def test_only_old_unreferenced_game_folders_go(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            old, fresh, other = d / "gt4_auto_abcdefgh", d / "gt4_auto_12345678", d / "gt4_auto_unit"
            for p in (old, fresh, other):
                p.mkdir()
            os.utime(old, (0, 0))  # (older than any session)
            (d / "notes.txt").write_text("not a game's")
            gt4_auto.sweep(d)
            self.assertFalse(old.exists(), "an old game folder of no session went")
            self.assertTrue(fresh.exists(), "a folder a game could be in went")
            self.assertTrue(other.exists(), "a unit test's output folder is not a game's")
            self.assertTrue((d / "notes.txt").exists())

    def test_a_game_open_keeps_its_folder(self):
        with tempfile.TemporaryDirectory() as d:
            d = Path(d)
            game = d / "gt4_auto_zzzzzzzz"
            game.mkdir()
            os.utime(game, (0, 0))
            with mock.patch.object(gt4_auto.gt4_games, "games", return_value=[{"run": "r", "work_dir": str(game)}]):
                gt4_auto.sweep(d)
            self.assertTrue(game.exists(), "the folder of a game open now went")


class TestCompatData(unittest.TestCase):
    """One Wine folder per Proton, so two versions run at once do not share a registry: a test that ran Proton 9 and
    10 together failed on the shared one."""

    def test_one_folder_per_proton(self):
        p10 = Path("/games/Steam/steamapps/common/Proton 10.0/proton")
        p9 = Path("/games/Steam/steamapps/common/Proton 9.0/proton")
        ge = Path("/games/compatibilitytools.d/GE-Proton9-24/proton")
        self.assertEqual(gt4_auto.compat_data(p10, {}), gt4_auto.ROOT / "build/test-compatdata-Proton_10.0")
        self.assertEqual(gt4_auto.compat_data(p9, {}), gt4_auto.ROOT / "build/test-compatdata-Proton_9.0")
        self.assertEqual(gt4_auto.compat_data(ge, {}), gt4_auto.ROOT / "build/test-compatdata-GE-Proton9-24")
        self.assertNotEqual(gt4_auto.compat_data(p10, {}), gt4_auto.compat_data(p9, {}))

    def test_the_environment_names_it_instead(self):
        p = Path("/games/Steam/steamapps/common/Proton 10.0/proton")
        self.assertEqual(gt4_auto.compat_data(p, {"GT4_COMPATDATA": "/somewhere/else"}), Path("/somewhere/else"))


if __name__ == "__main__":
    unittest.main(verbosity=2)
