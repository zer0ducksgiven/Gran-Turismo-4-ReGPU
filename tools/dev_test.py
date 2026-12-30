"""Runs tests, a line for each, and says at the end what failed. The exit code is 0 only when nothing did.

  tools/dev test                          the quick ones: no game is opened (under a minute)
  tools/dev test check                    the foundation's tests and checkers (tools/check_all.sh)
  tools/dev test regression               player journeys through GT Mode (tests/regression)
  tools/dev test rygar | ai | automation  the live tests of Rygar Edition | the computer's drivers | the automation
  tools/dev test tests/rygar/test_race_e2e.py            one file
  tools/dev test TestWalls test_start_e2e.TestWall       classes by name, wherever they are
  tools/dev test regression -k ztune_new                 only what has this in its name

The live tests play a copy of the build made at the start, so a build meanwhile changes nothing for them, and you can build
and play the next version while they run. Two games are open at once, over everything on this computer (GT4_TEST_GAMES).
Each test's output: build/logs/test.
"""
import ast
import contextlib
import hashlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import gt4_env as env
import gt4_games as games
from gt4_env import ROOT, WINDOWS

LOGS = ROOT / "build/logs/test"
CARD = ROOT / "build/regression/_existing_save_card"
SKIP = 77  # the exit code of a test that can't run here


class Test:
    def __init__(self, name, cmd, live=False, limit=600, first=False):
        self.name, self.cmd, self.live, self.limit, self.first = name, [str(c) for c in cmd], live, limit, first


def sh(path, *args):
    return [env.bash() or "bash", ROOT / path, *args]


def py(*args):
    return [env.python(), "-B", *args]


def quick():
    out = [Test("tools/dev", py(ROOT / "tests/dev/test_dev.py")),
           Test("automation core (C++)", sh("tests/automation/run_unit.sh")),
           Test("automation client", py(ROOT / "tests/automation/test_gt4_auto.py")),
           Test("computer drivers", sh("tests/ai/run_unit.sh")),
           Test("pad (C++)", sh("tests/pad/run_unit.sh")),
           Test("car and event tables (C++)", sh("tests/tables/run_unit.sh", *([env.disc()[0]] if env.disc()[0] else []))),
           Test("renderer (C++)", sh("tests/renderer/run.sh")),
           Test("renderer (Python)", py("-m", "unittest", "discover", "-s", ROOT / "tests/renderer")),
           Test("shader compiler", sh("tests/shadercompiler/build_shader_compiler.sh")),
           Test("the engine simulator (C++)", sh("tests/rygar/run_engine_sim.sh")),
           Test("Rygar Edition's gearboxes", sh("tests/rygar/run_gearbox.sh")),
           Test("Rygar Edition's rules", sh("tests/rygar/run_unit.sh", *([env.disc()[0]] if env.disc()[0] else [])))]
    if not WINDOWS:
        out.append(Test("Linux build", py(ROOT / "tests/linux/test_linux_build.py")))
    return out


def classes(path):
    """{class: its test methods} of a test file, read without running it. A class that only others are made from has none."""
    tree = {n.name: n for n in ast.parse(path.read_text(encoding="utf-8")).body if isinstance(n, ast.ClassDef)}

    def methods(name):
        node = tree.get(name)
        if node is None:
            return []
        own = [f.name for f in node.body if isinstance(f, ast.FunctionDef) and f.name.startswith("test")]
        return own + [m for b in node.bases if isinstance(b, ast.Name) for m in methods(b.id) if m not in own]
    base = {b.id for n in tree.values() for b in n.bases if isinstance(b, ast.Name)}
    return {name: methods(name) for name in tree if name.startswith("Test") and methods(name) or name not in base and methods(name)}


def live_file(path, only=None):
    """A live test file's classes, a process each; of tests/regression each method (a game each, and minutes)."""
    out, short = [], path.stem
    for name, methods in classes(path).items():
        if only and name != only.split(".")[0]:
            continue
        if "." in (only or ""):
            methods = [only.split(".")[1]]
        if path.parent.name == "regression" or "." in (only or ""):
            out += [Test(f"{short}.{m}", py(path, f"{name}.{m}", "-v"), live=True, limit=1500) for m in methods]
        else:
            out.append(Test(f"{short}.{name}", py(path, name, "-v"), live=True, limit=1200))
    if path.parent.name == "regression" and any("existing" in t.name for t in out) and not os.environ.get("GT4_REGRESSION_SAVE"):
        out.insert(0, Test("regression's memory card", py("-c", "import sys; sys.path.insert(0, sys.argv[1]); import gtmode; print(gtmode.existing_save_card())", ROOT / "tests/regression"),
                           live=True, limit=900, first=True))
    return out


LIVE = {"regression": "tests/regression/test_*.py", "ai": "tests/ai/test_*_e2e.py", "rygar": "tests/rygar/test_*_e2e.py", "automation": "tests/automation/test_e2e_automation.py"}
SUITES = {"quick": quick, "check": lambda: [Test("check_all", sh("tools/check_all.sh"), limit=1800)],
          "launcher": lambda: [Test("launcher", sh("tests/launcher/run.sh"), limit=900)],
          **{k: (lambda g=g: [t for p in sorted(ROOT.glob(g)) for t in live_file(p)]) for k, g in LIVE.items()}}


def pick(what):
    """The tests a word on the command line names."""
    if what in SUITES:
        return SUITES[what]()
    if what == "all":
        return [t for s in SUITES.values() for t in s()]
    path = Path(what)
    path = path if path.is_file() else ROOT / what
    if path.is_file():
        if path.suffix == ".sh":
            return [Test(path.stem, sh(path))]
        path = path.resolve()
        return live_file(path) if any(path in ROOT.glob(g) for g in LIVE.values()) else [Test(path.stem, py(path))]
    named = next((p for g in LIVE.values() for p in ROOT.glob(g) if p.stem == what), None)
    if named:
        return live_file(named)
    name = what.split(".")
    file, cls = (name[0], ".".join(name[1:])) if name[0].startswith("test_") and len(name) > 1 else (None, what)
    out = []
    for g in LIVE.values():
        for p in sorted(ROOT.glob(g)):
            if file in (None, p.stem):
                if cls.split(".")[0] in classes(p):
                    out += live_file(p, cls)
                elif file is None:
                    out += [t for c, ms in classes(p).items() if cls in ms for t in live_file(p, f"{c}.{cls}")]
    return out


def freeze():
    """A copy of the build for these tests, by its contents: the same build is copied once. The last few are kept."""
    exe = env.exe()
    if exe is None:
        return None
    name = hashlib.sha256(exe.read_bytes()).hexdigest()[:12]
    base = ROOT / "build/frozen"
    folder = base / name
    if not (folder / "gt4pc.exe").is_file():
        new = base / f"{name}.{os.getpid()}"
        shutil.rmtree(new, ignore_errors=True)
        new.mkdir(parents=True)
        shutil.copy2(exe, new / "gt4pc.exe")
        env.copy_folders(exe, new)
        dll = env.d3dcompiler()
        if dll and not WINDOWS:
            shutil.copy2(dll, new / "d3dcompiler_47.dll")
        try:
            new.rename(folder)
        except OSError:  # (another run made the same one meanwhile)
            shutil.rmtree(new, ignore_errors=True)
    os.utime(folder)
    for old in sorted((d for d in base.iterdir() if d.is_dir()), key=lambda d: d.stat().st_mtime)[:-4]:
        if time.time() - old.stat().st_mtime > 6 * 3600:  # (tests may be running on a newer one)
            shutil.rmtree(old, ignore_errors=True)
    return folder / "gt4pc.exe"


def end_with_us():
    """Our tests end when this process does, however it ends. (Their games do anyway: tools/gt4_games.py.)
    Windows: a job object that everything we start is in. Linux: a signal each child asks for (preexec)."""
    if not WINDOWS:
        import ctypes
        libc = ctypes.CDLL(None)
        return {"preexec_fn": lambda: libc.prctl(1, signal.SIGTERM)}  # PR_SET_PDEATHSIG
    import ctypes
    from ctypes import wintypes

    class Limits(ctypes.Structure):  # JOBOBJECT_EXTENDED_LIMIT_INFORMATION
        _fields_ = [("times", ctypes.c_int64 * 2), ("flags", wintypes.DWORD), ("sizes", ctypes.c_size_t * 2), ("processes", wintypes.DWORD), ("affinity", ctypes.c_size_t),
                    ("priority", wintypes.DWORD), ("scheduling", wintypes.DWORD), ("io", ctypes.c_uint64 * 6), ("memory", ctypes.c_size_t * 4)]
    k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    k32.CreateJobObjectW.restype = k32.GetCurrentProcess.restype = wintypes.HANDLE
    job = k32.CreateJobObjectW(None, None)
    limits = Limits(flags=0x2000)  # JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE
    k32.SetInformationJobObject(wintypes.HANDLE(job), 9, ctypes.byref(limits), ctypes.sizeof(limits))
    k32.AssignProcessToJobObject(wintypes.HANDLE(job), wintypes.HANDLE(k32.GetCurrentProcess()))
    return {"creationflags": subprocess.CREATE_NO_WINDOW | subprocess.BELOW_NORMAL_PRIORITY_CLASS | subprocess.CREATE_NEW_PROCESS_GROUP}


def summary(text):
    """How many tests a log ran, as its last line says."""
    ran, skipped = re.findall(r"^Ran (\d+) tests?", text, re.M), re.findall(r"skipped=(\d+)", text)
    if not ran:
        return "", False
    return f"{ran[-1]} test{'' if ran[-1] == '1' else 's'}" + (f", {skipped[-1]} skipped" if skipped else ""), bool(skipped) and ran[-1] == skipped[-1]


def shown(text, lines=16):
    """The part of a failed test's log worth reading first: from its first failure on."""
    text = [line for line in text.splitlines() if line.strip()]
    at = next((i for i, line in enumerate(text) if re.match(r"(ERROR|FAIL): |FAIL  |.*\berror:", line)), None)
    if at is None or len(text) - at <= lines:
        return text[-lines:]
    # a Python traceback says what went wrong at its end
    end = next((i for i in range(at + 1, len(text)) if re.match(r"(=|-){60,}|Ran \d+ test", text[i]) and i > at + 2), len(text))
    return text[at:at + 1] + text[max(at + 1, end - lines + 1):end]


class Runner:
    def __init__(self, tests, environ, limit, how):
        self.tests, self.environ, self.limit, self.how = tests, environ, limit, how
        self.lock, self.running, self.bad, self.skipped, self.passed = threading.Lock(), {}, [], [], 0
        self.stopped = self.no_card = False

    def one(self, t):
        if self.stopped:
            return
        if self.no_card and "existing" in t.name:
            self.bad.append(t.name)
            return
        log = LOGS / (re.sub(r"[^\w.]+", "_", t.name).strip("_") + ".log")
        start, late = time.monotonic(), False
        with open(log, "wb") as f:
            p = subprocess.Popen(t.cmd, cwd=ROOT, env=self.environ, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT, **self.how)
            with self.lock:
                self.running[p.pid] = p
            try:
                rc = p.wait(timeout=self.limit or t.limit)
            except subprocess.TimeoutExpired:
                late, rc = True, self.end(p)
            finally:
                with self.lock:
                    self.running.pop(p.pid, None)
        if late and WINDOWS:
            self.let_go(log)
        text = log.read_text(encoding="utf-8", errors="replace")
        count, none = summary(text)
        took = f"{time.monotonic() - start:.0f} s" + (f", {count}" if count else "")
        with self.lock:
            if self.stopped:
                return
            if rc == SKIP or (rc == 0 and none):
                self.skipped.append(t.name)
                why = next((m[1] for m in re.finditer(r"skipped ['\"](.+?)['\"]$", text, re.M)), text.strip().splitlines()[-1] if text.strip() else "")
                print(f"SKIP  {t.name}: {why[:200]}", flush=True)
            elif rc == 0:
                self.passed += 1
                print(f"PASS  {t.name}  ({took})", flush=True)
            else:
                self.bad.append(t.name)
                self.no_card = self.no_card or t.first
                why = f"stopped at its limit of {self.limit or t.limit:.0f} s" if late else f"exit {rc}, {took}"
                print(f"FAIL  {t.name}  ({why})  {log.relative_to(ROOT)}", flush=True)
                print("\n".join("      " + line[:220] for line in shown(text)), flush=True)

    @staticmethod
    def end(p):
        """Asks a test to end (it closes its game), then ends it."""
        with contextlib.suppress(OSError):
            p.terminate()
        try:
            return p.wait(timeout=20)
        except subprocess.TimeoutExpired:
            p.kill()
            return p.wait()

    @staticmethod
    def let_go(log, seconds=10):
        """Waits until nothing writes a log any more. (Windows: a venv's python.exe only starts the real one, which ends a
        moment after it. Until then the log can't be deleted, nor renamed, not even to its own name.)"""
        until = time.monotonic() + seconds
        while time.monotonic() < until:
            try:
                return os.rename(log, log)
            except PermissionError:
                time.sleep(0.05)

    def all(self):
        try:
            for part, at_once in ((lambda t: not t.live, 4), (lambda t: t.live and t.first, 1), (lambda t: t.live and not t.first, max(1, int(os.environ.get("GT4_TEST_GAMES", "2"))))):
                with ThreadPoolExecutor(at_once) as pool:
                    try:
                        list(pool.map(self.one, [t for t in self.tests if part(t)]))
                    except BaseException:
                        self.stopped = True
                        with self.lock:
                            left = list(self.running.values())
                        for p in left:
                            with contextlib.suppress(OSError):
                                p.terminate()
                        raise
        finally:
            for p in list(self.running.values()):
                self.end(p)


def arguments(p):
    import argparse
    p.formatter_class = argparse.RawDescriptionHelpFormatter
    p.add_argument("what", nargs="*", help="a suite (quick, check, launcher, regression, rygar, automation, all), a file, or a class")
    p.add_argument("-k", dest="like", metavar="TEXT", help="only those with this in their name")
    p.add_argument("--list", action="store_true", help="say which would run")
    p.add_argument("--exe", help="this gt4pc.exe, as it is, instead of a copy of the build")
    p.add_argument("--limit", type=float, help="seconds for each test, instead of its own limit")
    p.add_argument("--headless", action="store_true", help="nothing is drawn and the GPU has no part in it: for tests that take no pictures")
    p.add_argument("--cpu", action="store_true", help="drawn by the CPU, a few frames a second: for one that does")


def run(a):
    tests = []
    for what in a.what or ["quick"]:
        found = pick(what)
        if not found:
            print(f"no test is called {what} (suites: {', '.join([*SUITES, 'all'])}; or a file, or a class of a live test)")
            return 2
        for t in found:
            if t.name not in {x.name for x in tests}:
                tests.append(t)
    if a.like:
        tests = [t for t in tests if a.like in t.name or t.first]
        if not any(t.live and not t.first and "existing" in t.name for t in tests):
            tests = [t for t in tests if not t.first or a.like in t.name]
    if a.list or not tests:
        print("\n".join(("live   " if t.live else "quick  ") + t.name for t in tests) or f"nothing has {a.like} in its name")
        return 0 if tests else 2
    environ = {**os.environ, "GT4_PYTHON": env.python(), "PYTHONDONTWRITEBYTECODE": "1", "PYTHONIOENCODING": "utf-8", "PYTHONUTF8": "1"}
    if any(t.live for t in tests):
        exe = Path(a.exe).resolve() if a.exe else freeze()
        if exe is None or not exe.is_file():
            print("no build to test: tools/dev build")
            return 1
        environ["GT4_EXE"] = str(exe)
        for name, find in (("GT4_DISC", env.disc), ("GT4_SPECII_IMAGE", env.specii)):
            p, where = find()
            if p:
                environ[name] = str(p)
            elif name == "GT4_DISC":
                print(f"no disc image: {where}")
                return 1
        if games.fault() and not a.cpu and not a.headless:
            print(f"the graphics driver failed under a test game, so none starts for now:\n{games.fault()}\nLook into it, then tools/dev stop --gpu-ok (or test with --headless or --cpu)")
            return 1
        for given, name in ((a.cpu, "GT4_TEST_CPU"), (a.headless, "GT4_TEST_HEADLESS")):
            if given:
                environ[name] = "1"
        if any(t.first for t in tests):
            shutil.rmtree(CARD, ignore_errors=True)
            environ["GT4_REGRESSION_CARD"] = str(CARD)
        print(f"{len(tests)} tests on {exe.relative_to(ROOT) if ROOT in exe.parents else exe}", flush=True)
    LOGS.mkdir(parents=True, exist_ok=True)
    if not WINDOWS and os.nice(0) < 10:
        os.nice(10 - os.nice(0))

    def stop(*_):
        raise KeyboardInterrupt
    signal.signal(signal.SIGTERM, stop)
    start, r = time.monotonic(), Runner(tests, environ, a.limit, end_with_us())
    try:
        r.all()
    except KeyboardInterrupt:
        print("stopped")
        return 130
    took = time.monotonic() - start
    (LOGS / "last.json").write_text(json.dumps({"passed": r.passed, "failed": r.bad, "skipped": r.skipped, "seconds": round(took), "exe": environ.get("GT4_EXE")}, indent=1))
    print(f"{r.passed} passed, {len(r.bad)} failed" + (f", {len(r.skipped)} skipped" if r.skipped else "") + f" in {took:.0f} s" + (f": {', '.join(r.bad)}" if r.bad else ""))
    return 1 if r.bad else 0
