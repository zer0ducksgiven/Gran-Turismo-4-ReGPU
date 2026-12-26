#!/usr/bin/env python3
"""The tools' own tests (tools/dev.py, dev_test.py, gt4_games.py, gt4_env.py), on Windows and Linux: no build, no disc and no
game. The games here are Python processes that sleep, called gt4pc.exe on their command line.

  python3 tests/dev/test_dev.py [-v]
"""
import contextlib
import io
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import dev  # noqa: E402
import dev_test  # noqa: E402
import report_files  # noqa: E402
import reproduce  # noqa: E402
import gt4_auto  # noqa: E402
import gt4_env as env  # noqa: E402
import gt4_games as games  # noqa: E402

FAKE = """
import os, subprocess, sys
sys.path.insert(0, sys.argv[1])
import gt4_games as games
def fake(run, label="fake", mark=True):
    e = dict(os.environ, **({"GT4_TEST_RUN": run} if mark else {}))
    p = subprocess.Popen([sys.executable, "-c", "import time; time.sleep(60)", "gt4pc.exe"], env=e, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return p, games.opened(run, p, "gt4pc.exe", "here", label, sys.argv[2]) if mark else None
"""


def until(what, seconds=15):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if what():
            return True
        time.sleep(0.05)
    return False


class Games(unittest.TestCase):
    def setUp(self):
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_dev_test_"))
        self.work = self.dir / "gt4_auto_x"
        self.work.mkdir()
        patch = mock.patch.dict(os.environ, {"GT4_TEST_STATE": str(self.dir / "state"), "GT4_TEST_GAMES": "1", "GT4_TEST_GPU_GUARD": "1"})
        patch.start()
        self.addCleanup(patch.stop)
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.addCleanup(self.end_all)
        self.left = []

    def end_all(self):
        for r in games.games():
            games.kill(r)
        for p in self.left:
            p.kill()
            p.wait()
            for f in (p.stdin, p.stdout):
                if f:
                    f.close()

    def owner(self, code):
        """A process of its own that runs code after FAKE."""
        p = subprocess.Popen([sys.executable, "-B", "-c", FAKE + code, str(ROOT / "tools"), str(self.work)], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        self.left.append(p)
        return p

    def test_a_game_ends_with_whoever_opened_it(self):
        p = self.owner("fake('one'); print('up', flush=True); input()")
        self.assertEqual(p.stdout.readline().strip(), "up")
        self.assertEqual([r["run"] for r in games.games()], ["one"])
        p.kill()  # (no chance to clean up)
        self.assertTrue(until(lambda: not games.games()))
        self.assertTrue(until(lambda: not self.work.exists()), "its folder stays")

    def test_the_watcher_lives_as_long_as_the_game(self):
        p = self.owner("g, r = fake('two'); print(g.pid, flush=True); input(); g.kill(); g.wait(); print('gone', flush=True); input()")
        pid = int(p.stdout.readline())
        self.assertIsNotNone(games.born(pid))
        p.stdin.write("\n"), p.stdin.flush()
        self.assertEqual(p.stdout.readline().strip(), "gone")
        self.assertTrue(until(lambda: not list((self.dir / "state").glob("*.json"))))

    def test_a_game_somebody_plays_is_left_alone(self):
        p = self.owner("g, _ = fake('', mark=False); fake('three'); print(g.pid, flush=True); input(); g.kill()")
        pid = int(p.stdout.readline())
        with contextlib.redirect_stdout(io.StringIO()):
            dev.main(["stop", "--all"])
        self.assertEqual(games.games(), [])
        self.assertIsNotNone(games.born(pid))
        p.stdin.write("\n"), p.stdin.flush()

    def test_no_more_than_the_places(self):
        first = self.owner("p = games.Place(); print('in', flush=True); input(); p.release(); print('out', flush=True); input()")
        self.assertEqual(first.stdout.readline().strip(), "in")
        second = self.owner("p = games.Place(); print('in', flush=True); input()")
        time.sleep(1.2)
        got = []
        import threading
        t = threading.Thread(target=lambda: got.append(second.stdout.readline().strip()), daemon=True)
        t.start()
        t.join(0.5)
        self.assertEqual(got, [], "two at once")
        first.stdin.write("\n"), first.stdin.flush()
        t.join(10)
        self.assertEqual(got, ["in"])

    def test_a_place_comes_back_when_its_process_is_killed(self):
        first = self.owner("p = games.Place(); print('in', flush=True); input()")
        first.stdout.readline()
        first.kill()
        first.wait()
        games.Place().release()

    def test_a_process_with_a_game_gets_its_second_at_once(self):
        a, b = games.Place(), games.Place()
        b.release(), a.release()
        self.assertEqual(games._mine, 0)

    def test_after_a_gpu_fault_no_game_starts(self):
        (games.state(make=True) / "gpu_fault").write_text("while x was open:\namdgpu: ring gfx_0.0.0 timeout")
        with self.assertRaisesRegex(gt4_auto.GT4AutoError, "gpu-ok"):
            gt4_auto.GT4Instance.launch(exe=__file__, disc=__file__)
        old = time.time() - games.FAULT_LASTS - 1
        os.utime(games.state() / "gpu_fault", (old, old))
        self.assertIsNone(games.fault())
        os.utime(games.state() / "gpu_fault")
        with contextlib.redirect_stdout(io.StringIO()):
            dev.main(["stop", "--gpu-ok"])
        self.assertIsNone(games.fault())

    def test_a_fault_ends_the_game_and_is_kept(self):
        p = self.owner("""
games.Faults.new = lambda self: ["amdgpu: page fault"] if os.path.exists(os.path.join(os.environ["GT4_TEST_STATE"], "now")) else []
g, r = fake('four')
import threading
threading.Thread(target=games.watch, args=('four', os.getpid(), games.born(os.getpid())), daemon=True).start()
print('up', flush=True); g.wait(); print('ended', flush=True)""")
        self.assertEqual(p.stdout.readline().strip(), "up")
        (games.state(make=True) / "now").touch()
        self.assertEqual(p.stdout.readline().strip(), "ended")
        self.assertTrue(until(lambda: games.fault()))
        self.assertIn("page fault", games.fault())

    def test_a_fault_the_game_itself_tells_of(self):
        p = self.owner("fake('five'); print('up', flush=True); input()")
        self.assertEqual(p.stdout.readline().strip(), "up")
        with open(self.work / "gt4.log", "w") as f:
            f.write("[ 12.3] presenter: the GPU device was lost while presenting (887A0005): 887A0006, hung\n")
        self.assertTrue(until(games.fault))
        self.assertIn("887A0006", games.fault())
        self.assertTrue(until(lambda: not games.games()))
        self.assertIn("887A0006", (games.state() / "gpu_fault.log").read_text(), "the game's log is kept")

    def test_what_a_fault_is(self):
        for line in ("host kernel: amdgpu 0000:03:00.0: amdgpu: [gfxhub] page fault (src_id:0 ring:24 vmid:6 pasid:32815)",
                     "host kernel: amdgpu 0000:03:00.0: amdgpu: ring gfx_0.0.0 timeout, signaled seq=1, emitted seq=3",
                     "host kernel: amdgpu 0000:03:00.0: amdgpu: GPU reset begin!", "host kernel: NVRM: Xid (PCI:0000:01:00): 109, pid=1",
                     "host kernel: i915 0000:00:02.0: [drm] GPU HANG: ecode 12:1:85dffffb", "host kernel: xe 0000:03:00.0: [drm] Tile0: GT0: Engine reset: engine_class=rcs"):
            self.assertRegex(line, games.FAULT)
        for line in ("host kernel: amdgpu 0000:03:00.0: amdgpu: SMU is resumed successfully!", "host kernel: usb 1-2: reset high-speed USB device", "host kernel: NVRM: loading NVIDIA UNIX"):
            self.assertNotRegex(line, games.FAULT)


class Env(unittest.TestCase):
    def test_the_main_checkout_of_a_worktree(self):
        with tempfile.TemporaryDirectory() as d:
            main, tree = Path(d).resolve() / "main", Path(d).resolve() / "tree"
            (main / ".git/worktrees/tree").mkdir(parents=True), tree.mkdir()
            (tree / ".git").write_text(f"gitdir: {(main / '.git/worktrees/tree').as_posix()}\n")
            self.assertEqual(env.main_checkout(tree), main)
            self.assertEqual(env.main_checkout(main), main)

    def test_gt4_ini(self):
        with tempfile.TemporaryDirectory() as d:
            ini = Path(d) / "gt4.ini"
            ini.write_text("disc = first.iso\n# disc = no.iso\n  disc =  C:\\My Games\\GT4.iso   # mine\nspecii_image =\n")
            self.assertEqual(env.ini_value(ini, "disc"), "C:\\My Games\\GT4.iso")
            self.assertIsNone(env.ini_value(ini, "specii_image"))
        if not env.WINDOWS:
            self.assertEqual(env.host_path("Z:\\home\\me\\GT4.iso"), Path("/home/me/GT4.iso"))

    def test_a_disc_named_that_is_not_there_is_an_error_not_another_disc(self):
        with mock.patch.dict(os.environ, {"GT4_DISC": str(ROOT / "nosuch.iso")}):
            p, why = env.disc()
            self.assertIsNone(p)
            self.assertIn("nosuch.iso", why)


class Headers(unittest.TestCase):
    """Which game code a changed header makes out of date (tools/dev.py stale_objects)."""

    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix="gt4_dev_test_")).resolve()
        self.addCleanup(shutil.rmtree, self.root, True)
        for name, text in {"src/game/include/mine.h": "int a;", "src/game/include/outer.h": '#include "mine.h"', "src/game/include/theirs.h": "", "src/game/include/free.h": "",
                           "src/game/override/race/uses.cpp": '#include "outer.h"', "src/game/override/race/other.cpp": '#include "free.h"', "tools/port_build.py": "1",
                           "third_party/gt4-decomp/include/gt4/theirs.h": "", "build/game/triage.json": "{}"}.items():
            (self.root / name).parent.mkdir(parents=True, exist_ok=True)
            (self.root / name).write_text(text)
        (self.root / ".gitignore").write_text("/build\n/third_party\n")
        for cmd in (["init", "-q"], ["add", "-A"]):
            subprocess.run(["git", "-C", str(self.root), *cmd], check=True, capture_output=True)
        for name, value in {"ROOT": self.root, "BUILD": self.root / "build", "DECOMP": self.root / "third_party/gt4-decomp"}.items():
            p = mock.patch.object(dev, name, value)
            p.start()
            self.addCleanup(p.stop)
        patch = mock.patch.dict(dev.git.__kwdefaults__, at=self.root)
        patch.start()
        self.addCleanup(patch.stop)
        tree = dev.work_tree()
        (self.root / "build/game/headers.json").write_text(json.dumps(dev.stale_objects(tree)[1]))
        folder = self.root / f"build/{env.BUILT}"
        folder.mkdir()
        (folder / "game.key").write_text(" ".join([dev.git("rev-parse", f"{tree}:src"), dev.git("rev-parse", f"{tree}:tools"), "x", "y"]))

    def stale(self, name=None):
        if name:
            (self.root / name).write_text("int changed;")
        return dev.stale_objects(dev.work_tree())[0]

    def test_nothing_changed(self):
        self.assertEqual(self.stale(), [])

    def test_a_header_of_ours_through_another(self):
        self.assertEqual(self.stale("src/game/include/mine.h"), ["race/uses.cpp"])

    def test_one_the_decompilation_includes_too(self):
        self.assertEqual(self.stale("src/game/include/theirs.h"), "all")

    def test_the_way_it_is_compiled(self):
        self.assertEqual(self.stale("tools/port_build.py"), "all")

    def test_the_index_is_left_as_it_was(self):
        (self.root / "new.txt").write_text("x")
        dev.work_tree()
        self.assertIn("?? new.txt", dev.git("status", "--porcelain"))


class Setup(unittest.TestCase):
    def test_a_linked_toolchain(self):
        with tempfile.TemporaryDirectory() as d:
            there, here = Path(d) / "main tools/llvm", Path(d) / "tree/tools/llvm"
            (there / "bin").mkdir(parents=True)
            (there / "bin/clang").write_text("x")
            dev.link(here, there)
            self.assertEqual((here / "bin/clang").read_text(), "x")
            os.rmdir(here) if env.WINDOWS else here.unlink()  # (the link alone)
            self.assertTrue((there / "bin/clang").is_file())

    def test_the_windows_build_step_by_step(self):
        ran = []
        with tempfile.TemporaryDirectory() as d:
            build = Path(d)
            (build / "core").mkdir()
            (build / "logs").mkdir()
            for name in ("ram.bin", "syscalls.txt"):
                (build / "core" / name).write_text("x")

            def logged(name, cmd, extra=None, append=False):
                (build / "logs/build.log").write_text("")
                ran.append(Path(str(cmd[2] if len(cmd) > 2 else cmd[0])).name)
                return 0
            out = build / env.BUILT
            with mock.patch.multiple(dev, BUILD=build, LOGS=build / "logs", logged=logged):
                self.assertEqual(dev.build_windows(False, {}, "HEAD"), 0)
                self.assertEqual(ran, ["port_import.py", "port_build.py", "port_link.py", "build64.cmd"])
                (build / "game").mkdir()
                (build / "game/gt4game.lib").write_text("x")
                with mock.patch.object(dev, "key_of", lambda _: (out / "game.key").read_text().split()):
                    ran.clear()
                    self.assertEqual(dev.build_windows(False, {}, "HEAD"), 0)
                    self.assertEqual(ran, ["build64.cmd"], "nothing changed: the game code isn't touched")
                    if env.WINDOWS:  # a game that runs keeps its exe
                        shutil.copy2(shutil.which("cmd"), out / "gt4pc.exe")
                        p = subprocess.Popen([str(out / "gt4pc.exe"), "/c", "pause"], stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
                        dev.build_windows(False, {}, "HEAD")
                        aside = list(out.glob("gt4pc_running_*.exe"))
                        p.communicate(b"\n")
                        self.assertEqual(len(aside), 1)


class Tests(unittest.TestCase):
    """tools/dev test"""

    def test_what_a_name_means(self):
        self.assertEqual([t.name for t in dev_test.pick("test_start_e2e.TestWall")], ["test_start_e2e.TestWall"])
        self.assertGreater(len(dev_test.pick("TestOff")), 1)
        self.assertEqual(dev_test.pick("NoSuchTest"), [])
        self.assertIn("test_sunday_cup.test_ztune_new_save", [t.name for t in dev_test.pick("tests/regression/test_sunday_cup.py")])
        self.assertTrue(all(t.live for t in dev_test.pick("rygar")))
        self.assertFalse(any(t.live for t in dev_test.pick("quick")))

    def test_no_live_class_is_left_out(self):
        for pattern in dev_test.LIVE.values():
            for path in ROOT.glob(pattern):
                self.assertTrue(dev_test.live_file(path), f"{path} has no test that runs")

    def runs(self, limit=None, **codes):
        with tempfile.TemporaryDirectory() as d, mock.patch.object(dev_test, "LOGS", Path(d)), mock.patch.object(dev_test, "ROOT", Path(d)):
            r = dev_test.Runner([dev_test.Test(k, [sys.executable, "-c", v]) for k, v in codes.items()], dict(os.environ), limit, {})
            out = io.StringIO()
            with contextlib.redirect_stdout(out):
                r.all()
        return r, out.getvalue()

    def test_how_they_end(self):
        r, said = self.runs(good="print('Ran 3 tests in 1s')", bad="import sys; print('src/a.cpp:3: error: no'); sys.exit(3)", absent="import sys; print('no compiler'); sys.exit(77)")
        self.assertEqual((r.passed, r.bad, r.skipped), (1, ["bad"], ["absent"]))
        self.assertIn("src/a.cpp:3: error: no", said)
        self.assertIn("3 tests", said)

    def test_a_test_that_hangs(self):
        start = time.monotonic()
        r, said = self.runs(limit=1, hangs="import time; time.sleep(50)")
        self.assertEqual(r.bad, ["hangs"])
        self.assertIn("limit of 1 s", said)
        self.assertLess(time.monotonic() - start, 25)

    def test_a_test_that_hangs_and_leaves_a_process(self):
        # it has the log open for some seconds more: Windows can't delete the folder (runs) until then
        left = "import subprocess, sys, time; subprocess.Popen([sys.executable, '-c', 'import time; time.sleep(6)']); time.sleep(50)"
        r, said = self.runs(limit=2, hangs=left)
        self.assertEqual(r.bad, ["hangs"])
        self.assertIn("limit of 2 s", said)

    def test_a_log_still_open(self):
        with tempfile.TemporaryDirectory() as d:
            log, tries = Path(d) / "a.log", []

            def rename(a, b):
                tries.append((a, b))
                if len(tries) < 3:
                    raise PermissionError(32, "in use")
            with mock.patch.object(dev_test.os, "rename", rename):
                dev_test.Runner.let_go(log)
                self.assertEqual(tries, [(log, log)] * 3)
            with mock.patch.object(dev_test.os, "rename", side_effect=PermissionError(32, "in use")):
                start = time.monotonic()
                dev_test.Runner.let_go(log, 0.2)  # (not for ever)
                self.assertLess(time.monotonic() - start, 5)

    def test_the_part_of_a_log_that_says_why(self):
        log = "\n".join(["noise"] * 50 + ["=" * 70, "FAIL: test_a (x)", "-" * 70, "Traceback (most recent call last):"] + ["  frame"] * 40 + ["AssertionError: 3 != 4", "", "-" * 70, "Ran 1 test in 2s"])
        shown = dev_test.shown(log)
        self.assertEqual((shown[0], shown[-1]), ("FAIL: test_a (x)", "AssertionError: 3 != 4"))


class ReportFiles(unittest.TestCase):
    def test_split_and_corrupt(self):
        def entry(name, data):
            return dict(name=name, size=len(data), sha256=hashlib.sha256(data).hexdigest())

        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            files = []
            for name in ("diagnostics.json", "events.json"):
                parts = []
                for i, data in enumerate((b"{", b"}"), 1):
                    path = root / f"{name}.part{i:04d}"
                    path.write_bytes(data)
                    parts.append(entry(path.name, data))
                files.append(dict(entry(name, b"{}"), parts=parts))
            (root / "manifest.json").write_text(json.dumps(dict(schema=1, files=files)))
            self.assertEqual(report_files.read_files(root)["events.json"], b"{}")
            (root / "events.json.part0002").write_bytes(b"!")
            with self.assertRaises(ValueError):
                report_files.read_files(root)


class Reproduce(unittest.TestCase):
    def setUp(self):
        self.doc = {"schema": 2, "edition": "retail", "runtime": {"ztune_active": "1"},
                    "settings": {"aspect": 2, "msaa": 4, "vspec": 0, "fullscreen": 1, "stick_deadzone_left": -1},
                    "race": {"course": "tsukuba", "firstCar": "ka_01", "cars": 6},
                    "rygarOptions": {"payout": 1.5}, "evoOff": ["auction"]}

    def test_preset(self):
        lines, race, size = reproduce.preset(self.doc)
        for expected in ["vspec = 1", "aspect = 4:3", "fullscreen = 0", "msaa = 4", "evo_off = auction",
                         "rygar_payout = 1.5", "stick_deadzone_left = auto"]:
            self.assertIn(expected, lines)
        self.assertEqual((640, 480), size)
        self.assertEqual("ka_01", race["car"])

    def test_reject_untrusted_settings(self):
        for field, value in [("disc", 1), ("width", 999999), ("aspect", 1.5), ("msaa", float("nan")),
                             ("msaa", "4\ndisc = bad"), ("msaa", True), ("vspec", 0.5), ("vr", 2), ("telemetry_target", 1)]:
            with self.subTest(field=field), self.assertRaises(ValueError):
                reproduce.preset(dict(self.doc, settings={field: value}))
        for changes in ({"race": dict(self.doc["race"], course="../x")}, {"race": dict(self.doc["race"], cars=65)},
                        {"race": dict(self.doc["race"], weatherSeed="1\nBAD")},
                        {"rygarOptions": {"payout": 45}}, {"evoOff": ["auction\nrygar = 1"]}, {"edition": "specii"}):
            with self.assertRaises(ValueError):
                reproduce.preset(dict(self.doc, **changes))


class Command(unittest.TestCase):
    """tools/dev itself, as typed."""

    def dev(self, *args):
        cmd = ["cmd", "/c", str(ROOT / "tools/dev.cmd")] if env.WINDOWS else [str(ROOT / "tools/dev")]
        return subprocess.run([*cmd, *args], capture_output=True, text=True, cwd=tempfile.gettempdir())

    def test_help_and_exit_codes(self):
        r = self.dev("help")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("tools/dev build", r.stdout)
        self.assertEqual(self.dev("test", "NoSuchTest").returncode, 2)

    def test_a_function(self):
        r = self.dev("fn", "SaveShaderCache", "-n", "3")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("src/host/gs_renderer.cpp:", r.stdout)
        self.assertEqual(self.dev("fn", "NoSuchFunction").returncode, 1)


if __name__ == "__main__":
    unittest.main()
