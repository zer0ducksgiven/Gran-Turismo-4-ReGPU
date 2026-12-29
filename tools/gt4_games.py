"""The games the tools and tests open (tools/gt4_auto.py): how many at once, whose they are, and their end. On Windows and Linux.

- No more than GT4_TEST_GAMES (2) are open at once on this computer, whichever test, worktree or thread opened them.
- Each has a watcher, a process of its own, that ends the game when the process that opened it is gone, however it went.
- The watcher also reads the system's log: at a fault of the graphics driver it ends the game, and no other test game starts
  until the fault has been looked at (`tools/dev stop --gpu-ok`) or is an hour old. GT4_TEST_GPU_GUARD=0 turns that off.
- Each has a record, so `tools/dev ps` lists them and `tools/dev stop` ends them. A game somebody plays has none: it is never touched.
"""
import argparse
import contextlib
import json
import os
import re
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

WINDOWS = os.name == "nt"
FAULT_LASTS = 3600.0  # seconds a GPU fault keeps other test games from starting
FAULT = re.compile(r"amdgpu.*(page fault|ring \S+ timeout|GPU reset|device wedged)|NVRM: Xid|\bi915\b.*GPU HANG"
                   r"|\bxe\b.*(GPU HANG|Engine reset|device wedged)")
LOST = re.compile(r"(presenter: the GPU device was lost|the graphics driver stopped responding).*")  # src/host/presenter.cpp, in gt4.log
# the display driver was reset (4101), and what NVIDIA's writes when the GPU stops answering
WINDOWS_FAULT = ("*[System[(EventID=4101 or (Provider[@Name='nvlddmkm'] and (EventID=13 or EventID=14 or EventID=153)))"
                 " and TimeCreated[timediff(@SystemTime) <= {ms}]]]")
DETACHED = {"creationflags": 0x00000008 | 0x00000200} if WINDOWS else {"start_new_session": True}  # DETACHED_PROCESS | NEW_PROCESS_GROUP


def state(make=False):
    """The folder all this user's test games are recorded in (not TMPDIR: every agent has its own)."""
    if os.environ.get("GT4_TEST_STATE"):
        d = Path(os.environ["GT4_TEST_STATE"])
    elif WINDOWS:
        d = Path(os.environ.get("LOCALAPPDATA") or tempfile.gettempdir()) / "gt4_test_games"
    else:
        d = Path(f"/tmp/gt4_test_games-{os.getuid()}")
    if make:
        d.mkdir(mode=0o700, parents=True, exist_ok=True)
    return d


# --------------------------------------------------------------------------------------------- processes

if WINDOWS:
    import ctypes
    import msvcrt
    from ctypes import wintypes

    _k32 = ctypes.WinDLL("kernel32", use_last_error=True)
    _k32.OpenProcess.restype = wintypes.HANDLE
    _k32.OpenProcess.argtypes = (wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
    _k32.WaitForSingleObject.argtypes = (wintypes.HANDLE, wintypes.DWORD)
    _k32.GetProcessTimes.argtypes = (wintypes.HANDLE,) + (ctypes.POINTER(wintypes.FILETIME),) * 4
    _k32.CloseHandle.argtypes = (wintypes.HANDLE,)

    def born(pid):
        """When process pid started, or None when it isn't running: with it a number used again isn't taken for the same."""
        h = _k32.OpenProcess(0x00100000 | 0x1000, False, int(pid))  # SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION
        if not h:
            return None
        try:
            if _k32.WaitForSingleObject(h, 0) == 0:  # ended, only its handles are left
                return None
            t = [wintypes.FILETIME() for _ in range(4)]
            if not _k32.GetProcessTimes(h, *map(ctypes.byref, t)):
                return None
            return t[0].dwHighDateTime << 32 | t[0].dwLowDateTime
        finally:
            _k32.CloseHandle(h)

    def _lock(f):
        f.seek(0)
        msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1)
else:
    import fcntl

    def born(pid):
        """When process pid started, or None when it isn't running: with it a number used again isn't taken for the same."""
        try:
            f = Path(f"/proc/{int(pid)}/stat").read_text().rsplit(")", 1)[1].split()
        except (OSError, IndexError):
            return None
        return None if f[0] in "ZX" else int(f[19])

    def _lock(f):
        fcntl.flock(f, fcntl.LOCK_EX | fcntl.LOCK_NB)


def _processes(run, exe):
    """Linux: the processes of a run's game (Proton, Wine's and the game). By the run in their environment and the exe in
    their command line: Wine's helpers have the environment of the first game too, but serve the others as well."""
    want, name, out = b"GT4_TEST_RUN=" + run.encode() + b"\0", exe.encode(), []
    for d in Path("/proc").iterdir():
        if d.name.isdigit() and int(d.name) != os.getpid():
            try:
                if name in (d / "cmdline").read_bytes() and want in (d / "environ").read_bytes() + b"\0":
                    out.append(int(d.name))
            except OSError:
                pass  # (another user's, or gone)
    return out


def alive(record):
    if born(record["pid"]) == record["born"]:
        return True
    return not WINDOWS and bool(_processes(record["run"], record["exe"]))


def kill(record):
    """Ends a game and what it started, at once."""
    if WINDOWS:  # (/T: gt4pc.exe starts itself again as its own child)
        if born(record["pid"]) == record["born"]:
            subprocess.run(["taskkill", "/F", "/T", "/PID", str(record["pid"])], capture_output=True, **DETACHED)
    else:
        for _ in range(3):  # (a game just starting: Proton's script may be between two processes)
            for pid in _processes(record["run"], record["exe"]):
                with contextlib.suppress(OSError):
                    os.kill(pid, signal.SIGKILL)
            time.sleep(0.1)
            if not _processes(record["run"], record["exe"]):
                break


# --------------------------------------------------------------------------------------------- records

def _file(run):
    return state() / f"{run}.json"


def write(record):
    state(make=True)
    f = _file(record["run"])
    new = f.with_suffix(".new")
    new.write_text(json.dumps(record), encoding="utf-8")
    os.replace(new, f)


def forget(run):
    with contextlib.suppress(OSError):
        _file(run).unlink()


def games():
    """The records of the test games open now, the oldest first. Those of games that ended are dropped."""
    out = []
    for f in state().glob("*.json"):
        try:
            r = json.loads(f.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            continue
        if alive(r):
            out.append(r)
        else:
            forget(r["run"])
    return sorted(out, key=lambda r: r["started"])


def older():
    """Linux: how many test games are open that a gt4_auto.py from before this file launched (another worktree's): they count too."""
    if WINDOWS:
        return 0
    found = set()
    for d in Path("/proc").iterdir():
        if d.name.isdigit():
            try:
                m = re.search(rb"gt4_auto_[^/\\\0]+(?=[/\\]bin[/\\]gt4pc\.exe)", (d / "cmdline").read_bytes())
                if m and b"GT4_TEST_RUN=" not in (d / "environ").read_bytes():
                    found.add(m[0])
            except OSError:
                pass
    return len(found)


# --------------------------------------------------------------------------------------------- places

_mine = 0
_mine_lock = threading.Lock()


class Place:
    """One of the places a test game may be open in; given back by release(), or when this process ends."""

    def __init__(self):
        global _mine
        self.file = None
        with _mine_lock:
            held, _mine = _mine, _mine + 1
        if held:  # a test of two games at once: were each to wait for its second, two of them would wait for ever
            return
        try:
            self._wait()
        except BaseException:
            with _mine_lock:
                _mine -= 1
            raise

    def _wait(self):
        state(make=True)
        n, said, since = max(1, int(os.environ.get("GT4_TEST_GAMES", "2"))), False, time.monotonic()
        while True:
            for i in range(n):
                f = open(state() / f"place{i}", "a+")
                try:
                    _lock(f)
                    if len(games()) + older() < n:  # (one whose opener is gone counts until its watcher has ended it)
                        self.file = f
                        return
                except OSError:
                    pass
                f.close()
            if not said and time.monotonic() - since > 5:
                said = True
                print(f"waiting: {n} test games are open already (tools/dev ps; GT4_TEST_GAMES changes how many)", file=sys.stderr, flush=True)
            time.sleep(0.5)

    def release(self):
        global _mine
        with _mine_lock:
            _mine -= 1
        if self.file:
            self.file.close()
            self.file = None


# --------------------------------------------------------------------------------------------- the GPU

def fault():
    """What the graphics driver said at the last fault under a test game, or None (or when that is an hour ago)."""
    if os.environ.get("GT4_TEST_GPU_GUARD") == "0":
        return None
    f = state() / "gpu_fault"
    try:
        return f.read_text(encoding="utf-8", errors="replace").strip() if time.time() - f.stat().st_mtime < FAULT_LASTS else None
    except OSError:
        return None


def fault_seen():
    with contextlib.suppress(OSError):
        (state() / "gpu_fault").unlink()


def reads_kernel_log():
    """Linux: whether this user may read what the graphics driver logs."""
    with contextlib.suppress(OSError):
        return bool(subprocess.run(["journalctl", "-k", "-n", "1", "-o", "cat", "-q"], capture_output=True).stdout.strip())
    return False


class Faults:
    """The graphics driver's faults from now on, out of the system's log. new() is what came since the last call."""

    def __init__(self, log):
        self.lines, self.proc, self.last = [], None, time.monotonic()
        self.log, self.read = Path(log), 0
        if WINDOWS or os.environ.get("GT4_TEST_GPU_GUARD") == "0":
            return
        try:
            self.proc = subprocess.Popen(["journalctl", "-kf", "-n", "0", "-o", "short-iso"], stdin=subprocess.DEVNULL,
                                         stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, errors="replace")
        except OSError:
            return  # (no systemd: no guard)
        threading.Thread(target=self._read, daemon=True).start()

    def _read(self):
        for line in self.proc.stdout:
            if FAULT.search(line):
                self.lines.append(line.strip())

    def new(self):
        with contextlib.suppress(OSError):  # (the game says it too, on every system: gt4.log)
            if self.log.stat().st_size > self.read and os.environ.get("GT4_TEST_GPU_GUARD") != "0":
                with open(self.log, "rb") as f:
                    f.seek(max(0, self.read - 200))
                    text = f.read()
                self.read += len(text) - min(self.read, 200)
                self.lines += [m[0] for m in LOST.finditer(text.decode(errors="replace"))]
        if WINDOWS and os.environ.get("GT4_TEST_GPU_GUARD") != "0" and time.monotonic() - self.last >= 2:
            ms, self.last = int((time.monotonic() - self.last) * 1000) + 500, time.monotonic()
            query = WINDOWS_FAULT.format(ms=ms)
            with contextlib.suppress(OSError):
                r = subprocess.run(["wevtutil", "qe", "System", f"/q:{query}", "/c:5", "/rd:true", "/f:text"], capture_output=True,
                                   text=True, errors="replace", creationflags=0x08000000)  # CREATE_NO_WINDOW
                self.lines += [r.stdout.strip()] if r.returncode == 0 and r.stdout.strip() else []
        out, self.lines = self.lines, []
        return out

    def close(self):
        if self.proc:
            self.proc.kill()


# --------------------------------------------------------------------------------------------- the watcher

def watch(run, owner, owner_born):
    """The watcher's own process: until the game of run has ended."""
    faults = None
    try:
        while True:
            try:
                record = json.loads(_file(run).read_text(encoding="utf-8"))
            except (OSError, ValueError):
                return  # closed by its owner
            faults = faults or Faults(Path(record["work_dir"]) / "gt4.log")
            lines = faults.new()  # (before asking if it lives: a game that lost its device ends by itself)
            if not alive(record) and not lines:
                forget(run)
                return
            if lines:
                (state() / "gpu_fault").write_text("\n".join([f"while {record['label']} was open (its log: {state() / 'gpu_fault.log'}):"] + lines[:8]), encoding="utf-8")
            orphan = born(owner) != owner_born
            if lines and not orphan:
                # (the game is given a moment to write into its log what it was drawing, and that log is kept: it is all there is to go by)
                until = time.monotonic() + 2
                while alive(record) and time.monotonic() < until:
                    time.sleep(0.2)
                with contextlib.suppress(OSError):
                    shutil.copyfile(Path(record["work_dir"]) / "gt4.log", state() / "gpu_fault.log")
            if lines or orphan:
                kill(record)
                forget(run)
                if orphan and Path(record["work_dir"]).name.startswith("gt4_auto_"):
                    shutil.rmtree(record["work_dir"], ignore_errors=True)
                return
            time.sleep(0.5)
    finally:
        if faults:
            faults.close()


def opened(run, proc, exe, root, label, work_dir):
    """Records a game just started and gives it its watcher."""
    record = {"run": run, "pid": proc.pid, "born": born(proc.pid), "exe": exe, "root": str(root), "label": label, "work_dir": str(work_dir),
              "port": 0, "owner": os.getpid(), "started": time.time()}
    write(record)
    env = {k: v for k, v in os.environ.items() if k != "GT4_TEST_RUN"}
    subprocess.Popen([sys.executable, "-B", str(Path(__file__).resolve()), "watch", run, str(os.getpid()), str(born(os.getpid()))],
                     env=env, cwd=str(state()), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, close_fds=True, **DETACHED)
    return record


def _cli():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    w = sub.add_parser("watch")
    w.add_argument("run")
    w.add_argument("owner", type=int)
    w.add_argument("born", type=int)
    a = ap.parse_args()
    watch(a.run, a.owner, a.born)


if __name__ == "__main__":
    _cli()
