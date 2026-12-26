#!/usr/bin/env python3
"""Everything done daily in this checkout, on Windows and on Linux (docs/DEVELOPING.md):

  tools/dev setup                 make this checkout ready to build: toolchain, gt4-decomp, Python packages, disc
  tools/dev doctor                what is there and what is missing
  tools/dev build                 build the game (one line when it works, the errors when it doesn't)
  tools/dev test [what...]        run tests on a copy of the build; without a name the quick ones (test --list: all)
  tools/dev play                  start the launcher on this checkout's build, and return
  tools/dev ps                    the test games open on this computer
  tools/dev stop [id...]          end this checkout's test games (--all: every checkout's)
  tools/dev game                  open a hidden game and keep it, to look into with the three below
  tools/dev reproduce FILE        reproduce a sanitized report in an isolated game
  tools/dev py "g.status()"       Python on the open game, g being its tools/gt4_auto.py client
  tools/dev shot out.png          its picture
  tools/dev sheet out.png a.png b.png ...   several pictures in one
  tools/dev fn NAME|ADDRESS       a function's source: the port's, and the decompilation's it replaces

Each has its own help: tools/dev build -h. The exit code is 0 only when all went well. Full logs: build/logs.
"""
import argparse
import bisect
import contextlib
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gt4_env as env  # noqa: E402
import gt4_games as games  # noqa: E402
from gt4_env import ROOT, WINDOWS  # noqa: E402

BUILD = ROOT / "build"
LOGS = BUILD / "logs"
DECOMP = ROOT / "third_party/gt4-decomp"
DECOMP_URL = "https://github.com/gustavocanepa/gt4-decomp"
GLM = ("https://github.com/g-truc/glm", "1.0.1", "0af55ccecd98d4e5a8d1fad7de25ba429d60e863")
TOOLCHAIN = ("llvm", "d3dcompiler") if WINDOWS else ("llvm", "winsdk", "d3dcompiler", "dotnet")  # links to the main checkout's
HIDE = {"creationflags": 0x08000000} if WINDOWS else {}  # CREATE_NO_WINDOW


def say(text):
    print(text, flush=True)


def die(text):
    sys.exit(f"dev: {text}")


def git(*args, at=ROOT, check=True):
    r = subprocess.run(["git", "-C", str(at), *args], capture_output=True, text=True, encoding="utf-8", errors="replace", **HIDE)
    if check and r.returncode:
        die(f"git {' '.join(args)}: {r.stderr.strip()}")
    return r.stdout.strip() if r.returncode == 0 else None


def rel(path):
    """path as said to the reader: from this checkout, with the slashes of this system."""
    try:
        return str(Path(path).relative_to(ROOT))
    except ValueError:
        return str(path)


def logged(name, cmd, extra=None, append=False):
    """Runs cmd with its output in build/logs/name.log. Its exit code."""
    LOGS.mkdir(parents=True, exist_ok=True)
    with open(LOGS / f"{name}.log", "ab" if append else "wb") as f:
        f.write(f"$ {' '.join(map(str, cmd))}\n".encode())
        f.flush()
        return subprocess.run([str(c) for c in cmd], cwd=ROOT, env={**os.environ, **(extra or {})}, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT, **HIDE).returncode


def errors(name, most=25):
    """What a build's log says went wrong."""
    lines = (LOGS / f"{name}.log").read_text(encoding="utf-8", errors="replace").splitlines()
    bad = [line for line in lines if re.search(r"\berror\b|undefined symbol|FAILED|failed|Traceback|Error:", line)]
    return "\n".join(line[:300] for line in (bad[:most] or lines[-most:]))


# ----------------------------------------------------------------------------------------------- setup

def link(new, to):
    """new becomes a link to the folder to. On Windows a junction: a symbolic link needs administrator rights there."""
    new.parent.mkdir(parents=True, exist_ok=True)
    if WINDOWS:
        import _winapi
        _winapi.CreateJunction(str(to), str(new))
    else:
        new.symlink_to(to, target_is_directory=True)


def llvm_ok():
    clang = ROOT / "tools/llvm/bin" / ("clang.exe" if WINDOWS else "clang")
    want = re.search(r"^LLVM_VERSION=(\S+)", (ROOT / "linux/toolchain.env").read_text(), re.M)[1]
    try:
        out = subprocess.run([str(clang), "--version"], capture_output=True, text=True, **HIDE).stdout
    except OSError:
        return False, want
    return f"clang version {want}" in out, want


def setup_toolchain():
    main = env.main_checkout()
    for name in TOOLCHAIN:
        here, there = ROOT / "tools" / name, main / "tools" / name
        if os.path.lexists(here) and not here.exists():
            here.unlink()  # (a link whose folder is gone)
        if main != ROOT and not here.exists() and there.exists():
            link(here, there.resolve())
            say(f"tools/{name}: linked to the main checkout's")
    ok, want = llvm_ok()
    if not WINDOWS:
        rc = subprocess.run(["bash", str(ROOT / "linux/build.sh"), "setup"]).returncode  # (it asks for Microsoft's licence)
        return rc == 0
    if not ok:
        say(f"tools\\llvm: LLVM {want} for Windows (x64) is needed there: https://github.com/llvm/llvm-project/releases/tag/llvmorg-{want}")
    return ok


def decomp_state():
    """(the commit src/game/decomp.lock asks for, the one checked out or None)"""
    want = re.search(r"^commit = (\w+)", (ROOT / "src/game/decomp.lock").read_text(), re.M)[1]
    return want, git("rev-parse", "HEAD", at=DECOMP, check=False) if (DECOMP / ".git").exists() else None


def setup_decomp():
    want, have = decomp_state()
    if have == want:
        return True
    if have is None:
        shared = env.main_checkout() / "third_party/gt4-decomp"
        if shared != DECOMP and (shared / ".git").exists() and git("cat-file", "-e", want + "^{commit}", at=shared, check=False) is not None:
            git("worktree", "add", "--detach", "--force", str(DECOMP), want, at=shared)
        else:
            say("gt4-decomp: cloning (once)")
            git("clone", "-q", "--no-checkout", DECOMP_URL, str(DECOMP))
            git("checkout", "-q", want, at=DECOMP)
    else:
        if git("cat-file", "-e", want + "^{commit}", at=DECOMP, check=False) is None:
            git("fetch", "-q", "origin", want, at=DECOMP)
        if git("checkout", "-q", "--detach", want, at=DECOMP, check=False) is None:
            say("third_party/gt4-decomp has changes of its own in the way of the commit in src/game/decomp.lock: look at git status there")
            return False
    say(f"third_party/gt4-decomp: at {want[:9]}, as src/game/decomp.lock asks")
    return True


def key_of(checkout):
    """What the game code of a checkout was last built from (linux/build.sh writes it, build_windows below too):
    [git tree of src, git tree of tools, commit of gt4-decomp, version of LLVM]"""
    try:
        return (checkout / f"build/{env.BUILT}/game.key").read_text().split()
    except OSError:
        return []


def setup_objects():
    """A new worktree starts from the main checkout's compiled game code: the build then compiles what differs, in seconds;
    from nothing it compiles 30,000 files in 10 minutes."""
    main = env.main_checkout()
    key = key_of(main)
    if main == ROOT or (BUILD / "game").exists() or len(key) != 4 or not (main / "build/game/gt4game.lib").is_file():
        return
    if key[2] != decomp_state()[0] or key[3] != llvm_ok()[1] or blobs(key[1], "port_build.py") != blobs("HEAD:tools", "port_build.py"):
        say("build/game: the main checkout's was built in another way; the first build here compiles all of it (10 minutes)")
        return
    start = time.time()
    new = BUILD / "game.new"
    shutil.rmtree(new, ignore_errors=True)
    BUILD.mkdir(exist_ok=True)
    if WINDOWS:  # (robocopy: many files at once, dates kept. Its exit codes below 8 are successes)
        ok = subprocess.run(["robocopy", str(main / "build/game"), str(new), "/E", "/MT:16", "/NFL", "/NDL", "/NJH", "/NJS", "/NP"], capture_output=True, **HIDE).returncode < 8
    else:
        ok = subprocess.run(["cp", "-a", "--reflink=auto", str(main / "build/game"), str(new)]).returncode == 0
    if not ok:
        shutil.rmtree(new, ignore_errors=True)
        return
    # the import knows its own code by its path, and there it is the other checkout's
    manifest = new / "manifest.json"
    with contextlib.suppress(OSError, ValueError):
        m = json.loads(manifest.read_text(encoding="utf-8"))
        m["code"] = {str(ROOT / Path(k).relative_to(main)): v for k, v in m.get("code", {}).items()}
        manifest.write_text(json.dumps(m, indent=1, sort_keys=True), encoding="utf-8")
    (new / "headers.json").write_text(json.dumps(blobs(key[0], "game/include")), encoding="utf-8")
    new.rename(BUILD / "game")
    if (main / "build/core/ram.bin").is_file() and not (BUILD / "core").exists():
        shutil.copytree(main / "build/core", BUILD / "core")
    say(f"build/game: started from the main checkout's compiled game code ({time.time() - start:.0f} s)")


def setup_packages():
    python = Path(env.python())
    need = ROOT / "tools/requirements.txt"
    if python != Path(sys.executable) and logged("packages", [python, "-c", "import numpy, PIL, rabbitizer"]) == 0:
        return True
    venv = BUILD / "venv"
    uv = shutil.which("uv")
    say("build/venv: the Python packages of tools/requirements.txt")
    BUILD.mkdir(exist_ok=True)
    if uv:
        ok = logged("packages", [uv, "venv", "--clear", "--python", sys.executable, venv]) == 0
        ok = ok and logged("packages", [uv, "pip", "install", "--python", env.python(), "-r", need], append=True) == 0
    else:
        ok = logged("packages", [sys.executable, "-m", "venv", "--clear", venv]) == 0
        ok = ok and logged("packages", [env.python(), "-m", "pip", "install", "-q", "--disable-pip-version-check", "-r", need], append=True) == 0
    if not ok:
        say(f"  that failed (build/logs/packages.log):\n{errors('packages', 6)}")
    return ok


def setup_glm():
    dst, main = ROOT / "ref_src/glm", env.main_checkout() / "ref_src/glm"
    if (dst / "glm/glm.hpp").is_file():
        return True
    if main != dst and (main / "glm/glm.hpp").is_file():
        link(dst, main.resolve())
        return True
    url, tag, commit = GLM
    say(f"ref_src/glm: GLM {tag}, which tests/vumath compares with")
    if git("clone", "-q", "--depth", "1", "--branch", tag, "-c", "advice.detachedHead=false", url, str(dst), check=False) is None:
        return False
    if git("rev-parse", "HEAD", at=dst) != commit:
        shutil.rmtree(dst, ignore_errors=True)
        die(f"GLM {tag} is not the commit it was ({commit})")
    return True


def cmd_setup(a):
    for value, key in ((a.disc, "gt4.disc"), (a.specii, "gt4.specii")):
        if value:
            p = Path(value).expanduser().resolve()
            if not p.is_file():
                die(f"{p} isn't there")
            git("config", key, str(p))  # (in the repository's own configuration: every worktree has it)
    ok = setup_decomp()
    ok = setup_toolchain() and ok
    if ok:
        setup_objects()
    ok = (a.no_packages or setup_packages()) and ok
    ok = setup_glm() and ok
    # found in a gt4.ini: written down, so that worktrees find it when that folder is gone
    for find, key in ((env.disc, "gt4.disc"), (env.specii, "gt4.specii")):
        p, _ = find()
        if p and not env.git_config(key):
            git("config", key, str(p))
            say(f"git config {key}: {p}")
    say("")
    return cmd_doctor(a) if ok else 1


def cmd_doctor(_):
    import gt4_auto
    rows = []  # (fine, what, how it is, what to do)
    llvm, want = llvm_ok()
    rows.append((llvm, "compiler", f"LLVM {want} in tools/llvm" if llvm else f"no LLVM {want} in tools/llvm", "tools/dev setup"))
    if WINDOWS:
        vs = Path(os.environ.get("ProgramFiles(x86)", r"C:\Program Files (x86)")) / "Microsoft Visual Studio/Installer/vswhere.exe"
        rows.append((vs.is_file(), "Visual Studio", "installed" if vs.is_file() else "not found", "Visual Studio 2022 with C++ (docs/GAME-BUILD.md)"))
        rows.append((bool(env.bash()), "Git Bash", env.bash() or "not found", "Git for Windows (the .sh tests need it)"))
    else:
        rows.append(((ROOT / "tools/winsdk/crt/include").is_dir(), "Windows SDK", "tools/winsdk", "tools/dev setup"))
        proton = gt4_auto.find_proton()
        rows.append((bool(proton or shutil.which("wine")), "Proton", str(proton or shutil.which("wine") or "not found"), "install Proton in Steam, or set PROTON"))
        rows.append((bool(env.d3dcompiler()), "d3dcompiler_47.dll", rel(env.d3dcompiler() or "not found"), "tools/dev setup"))
        rows.append((bool(shutil.which("clang++") or shutil.which("g++") or shutil.which("podman")), "host C++", next((t for t in ("clang++", "g++", "podman") if shutil.which(t)), "not found"),
                     "clang++, g++ or podman, for the unit tests"))
    want, have = decomp_state()
    rows.append((have == want, "gt4-decomp", f"at {want[:9]}" if have == want else f"at {(have or 'nothing')[:9]}, src/game/decomp.lock asks for {want[:9]}", "tools/dev setup"))
    p, where = env.disc()
    rows.append((bool(p), "disc", f"{p}  ({where})" if p else where, "tools/dev setup --disc /path/to/GT4.iso"))
    p, where = env.specii()
    rows.append((bool(p) or None, "Spec II image", f"{p}  ({where})" if p else where, "tools/dev setup --specii /path/to/SpecII.iso, for the tests that need it"))
    have = subprocess.run([env.python(), "-c", "import numpy, PIL, rabbitizer"], capture_output=True, **HIDE).returncode == 0
    rows.append((have or None, "Python packages", rel(env.python()) if have else "numpy, pillow or rabbitizer missing", "tools/dev setup"))
    exe = env.exe()
    rows.append((bool(exe) or None, "build", f"{rel(exe)}, {time.strftime('%d %b %H:%M', time.localtime(exe.stat().st_mtime))}" if exe else "none yet", "tools/dev build"))
    cache = env.shader_cache()
    rows.append((bool(cache) or None, "shader cache", rel(cache) if cache else "none yet", "made by the first test game"))
    fault = games.fault()
    if not WINDOWS and not games.reads_kernel_log():
        rows.append((None, "GPU guard", "can't read the kernel's log (journalctl -k): it only sees what the game itself says", "join the group systemd-journal"))
    rows.append((not fault, "GPU", "no fault" if not fault else next((x for x in fault.splitlines() if games.FAULT.search(x) or games.LOST.search(x)), fault)[:160], "look into it, then tools/dev stop --gpu-ok"))
    for fine, what, state, fix in rows:
        say(f"{'ok  ' if fine else '--  ' if fine is None else 'BAD '} {what:20} {state}" + ("" if fine else f"\n     {'':20} -> {fix}"))
    return 1 if any(fine is False for fine, *_ in rows) else 0


# ----------------------------------------------------------------------------------------------- build

def blobs(tree, path):
    """{file under path: its git blob} in a git tree, {} when git doesn't have it any more."""
    out = git("ls-tree", "-r", tree, path + ("" if path.endswith(".py") else "/"), check=False) or ""
    return {line.split("\t")[1].split("/")[-1]: line.split()[2] for line in out.splitlines()}


def work_tree():
    """The checkout's files as they are now (tracked and new, not ignored), as a git tree."""
    index = Path(git("rev-parse", "--absolute-git-dir")) / "dev-index"
    shutil.copyfile(git("rev-parse", "--path-format=absolute", "--git-path", "index"), index)
    e = {**os.environ, "GIT_INDEX_FILE": str(index)}
    try:
        subprocess.run(["git", "-C", str(ROOT), "add", "-A"], env=e, capture_output=True, check=True, **HIDE)
        return subprocess.run(["git", "-C", str(ROOT), "write-tree"], env=e, capture_output=True, text=True, check=True, **HIDE).stdout.strip()
    finally:
        index.unlink(missing_ok=True)


def stale_objects(tree):
    """The game code tools/port_build.py would not compile again though a header it includes, or the way it is compiled,
    changed (it compares each file with its own object). "all", or the files to compile, each as under src/game/override."""
    known, now = BUILD / "game/headers.json", blobs(f"{tree}:src", "game/include")
    if not (BUILD / "game/triage.json").is_file():
        return [], now
    key = key_of(ROOT)
    try:
        before = json.loads(known.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        before = blobs(key[0], "game/include") if key else {}
    if not before:
        return [], now  # (nothing to compare with: as linux/build.sh and tools/rebuild.sh do)
    if key and blobs(key[1], "port_build.py") not in ({}, blobs(f"{tree}:tools", "port_build.py")):
        return "all", now
    changed = {n for n in {*before, *now} if before.get(n) != now.get(n)}
    if not changed:
        return [], now
    include = ROOT / "src/game/include"
    names = re.compile(r'^\s*#\s*include\s*["<](?:[^">]*/)?([^"/>]+)[">]', re.M)
    texts = {p: set(names.findall(p.read_text(encoding="utf-8", errors="replace"))) for p in include.rglob("*.h")}
    while True:  # (the headers that include one that changed changed too)
        more = {p.name for p, has in texts.items() if has & changed} - changed
        if not more:
            break
        changed |= more
    # one the decompilation's own sources see: put before every file, or in place of a header of theirs
    if "gt4port_prelude.h" in changed or any(p.name in changed for p in (DECOMP / "include").rglob("*.h")):
        return "all", now
    over = ROOT / "src/game/override"
    return [p.relative_to(over).as_posix() for p in over.rglob("*.c*") if set(names.findall(p.read_text(encoding="utf-8", errors="replace"))) & changed], now


def build_linux(force, extra):
    return logged("build", ["bash", ROOT / "linux/build.sh", "rebuild" if force else "build"], extra)


def build_windows(force, extra, tree):
    """build64.cmd's exe from the game code, as tools/rebuild.sh, without needing bash. A game that is running keeps its exe,
    moved aside: Windows lets it be renamed, not replaced."""
    py = [sys.executable, "-B"]
    out = BUILD / env.BUILT

    def step(*cmd):
        return logged("build", cmd, {"GT4_ARCH": "x64", **extra}, append=True)
    (LOGS / "build.log").unlink(missing_ok=True)
    core = BUILD / "core"
    if not (core / "ram.bin").is_file():
        disc, where = env.disc()
        if disc is None:
            die(f"the game's code is read from your disc image, the first time: {where}")
        if step(*py, "tools/core_dump.py", disc):
            return 1
    if not (core / "syscalls.txt").is_file() or not (core / "syscalls.txt").stat().st_size:
        r = subprocess.run([*py, "tools/syscalls.py"], cwd=ROOT, capture_output=True, **HIDE)
        if r.returncode:
            return r.returncode
        (core / "syscalls.txt").write_bytes(r.stdout)
    key = " ".join([git("rev-parse", f"{tree}:src"), git("rev-parse", f"{tree}:tools"), decomp_state()[1] or "none", llvm_ok()[1]])
    if force or " ".join(key_of(ROOT)) != key or not (BUILD / "game/gt4game.lib").is_file():
        if step(*py, "tools/port_import.py") or step(*py, "tools/port_build.py", *(["--force"] if force else [])) or step(*py, "tools/port_link.py"):
            return 1
        out.mkdir(parents=True, exist_ok=True)
        (out / "game.key").write_text(key + "\n")
    for old in out.glob("gt4pc_running_*.exe"):
        with contextlib.suppress(OSError):
            old.unlink()  # (still in use: it stays)
    exe = out / "gt4pc.exe"
    if exe.is_file():
        try:
            open(exe, "ab").close()
        except OSError:
            exe.rename(out / f"gt4pc_running_{time.strftime('%H%M%S')}.exe")
    for _ in range(3):
        rc = step("cmd", "/c", ROOT / "build64.cmd", "Release")
        if "malformed archive" not in (LOGS / "build.log").read_text(encoding="utf-8", errors="replace"):
            break
    return rc


def build(force=False, check=True):
    want, have = decomp_state()
    if not llvm_ok()[0] or have != want:
        say("this checkout isn't set up yet")
        if cmd_setup(argparse.Namespace(disc=None, specii=None, no_packages=False)):
            return 1
        say("")
    start, tree = time.time(), work_tree()
    stale, headers = stale_objects(tree)
    if stale == "all" and not force:
        force = True
        say("a header or setting of all the game code changed: compiling it all (10 minutes)")
    if not (BUILD / "game/gt4game.lib").is_file():
        say("the first build compiles all the game code (10 minutes)")
    if not force:
        for name in stale:
            with contextlib.suppress(OSError):
                os.utime(BUILD / "game/src" / name)
        if stale and not WINDOWS:  # (or linux/build.sh could find nothing changed since a build that failed)
            (BUILD / env.BUILT / "game.key").unlink(missing_ok=True)
    disc, _ = env.disc()
    extra = {"GT4_DISC": str(disc)} if disc else {}
    rc = build_windows(force, extra, tree) if WINDOWS else build_linux(force, extra)
    if rc:
        say(f"BUILD FAILED after {time.time() - start:.0f} s (build/logs/build.log):\n{errors('build')}")
        return 1
    (BUILD / "game/headers.json").write_text(json.dumps(headers), encoding="utf-8")
    if check and logged("check_build", [env.python(), "-B", ROOT / "tests/rygar/check_build.py"]):
        said = (LOGS / "check_build.log").read_text(encoding="utf-8", errors="replace").splitlines()[1:]
        say(f"BUILT, BUT NOT ALL OF IT ({time.time() - start:.0f} s): the exe runs without these sources of yours:\n" + "\n".join(said[:25]))
        return 1
    exe = BUILD / env.BUILT / "gt4pc.exe"
    changes = ", with uncommitted changes" if git("status", "--porcelain") else ""
    say(f"built {git('rev-parse', '--short', 'HEAD')}{changes} in {time.time() - start:.0f} s: {rel(exe)}")
    return 0


def cmd_build(a):
    return build(a.rebuild, not a.no_check)


# ----------------------------------------------------------------------------------------------- play

def seed_play(folder):
    """A folder never played from starts with the settings and a copy of the memory card of the game you do play."""
    if (folder / "gt4.ini").is_file():
        return
    disc, _ = env.disc()
    text, played = "", next((i for i in env.ini_files() if i.parent != folder), None)
    if played:
        text = played.read_text(encoding="utf-8", errors="replace")
        card = env.ini_value(played, "memcard")
        card = env.host_path(card) if card and env.host_path(card).is_absolute() else played.parent / (card or "memcard")
        if card.is_dir() and not (folder / "memcard").exists():
            shutil.copytree(card, folder / "memcard")
            say(f"{rel(folder / 'memcard')}: a copy of your memory card; what you do there stays there")
        text = re.sub(r"(?m)^\s*memcard\s*=.*\n?", "", text)
    if disc and not re.search(r"(?m)^\s*disc\s*=\s*\S", text):
        text += f"\ndisc = {disc}\n"
    (folder / "gt4.ini").write_text(text, encoding="utf-8")


def cmd_play(a):
    folder = BUILD / env.PLAY
    if not (folder / "gt4pc.exe").is_file():
        if build():
            return 1
    seed_play(folder)
    if WINDOWS:
        import make_linux
        out = BUILD / "launcher-windows"
        stamp, digest = out / ".source-sha256", make_linux.launcher_hash()
        if not (out / "GT4Launcher.exe").is_file() or not stamp.is_file() or stamp.read_text() != digest:
            if logged("launcher", ["dotnet", "publish", ROOT / "launcher/GT4Launcher/GT4Launcher.csproj", "-c", "Release", "-o", out, "--nologo", "-v", "q"]):
                die(f"the launcher didn't build (build/logs/launcher.log):\n{errors('launcher')}")
            stamp.write_text(digest)
        subprocess.Popen([str(out / "GT4Launcher.exe")], cwd=folder, env={**os.environ, "GT4_LAUNCHER_EXE": str(folder / "gt4pc.exe")}, close_fds=True,
                         stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, creationflags=0x00000008 | 0x00000200)
    else:
        cmd = [str(folder / "launcher/GT4Launcher")]
        # (out of this shell's session and, with systemd, of its service: whoever ran this may end before the player does)
        if shutil.which("systemd-run") and subprocess.run(["systemctl", "--user", "is-system-running"], capture_output=True, text=True).stdout.strip() in ("running", "degraded"):
            subprocess.run(["systemd-run", "--user", "--quiet", "--collect", f"--working-directory={folder}", *cmd], check=True)
        else:
            subprocess.Popen(cmd, cwd=folder, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    say(f"the launcher is starting, on {rel(folder)}")
    return 0


# ----------------------------------------------------------------------------------------------- test games

def ago(t):
    s = int(time.time() - t)
    return f"{s} s" if s < 90 else f"{s // 60} min" if s < 5400 else f"{s // 3600} h {s % 3600 // 60} min"


def players_games():
    """How many games are open that no test opened."""
    if WINDOWS:
        out = subprocess.run(["tasklist", "/FI", "IMAGENAME eq gt4pc.exe", "/FO", "CSV", "/NH"], capture_output=True, text=True, errors="replace", **HIDE).stdout
        return max(0, (out.count('"gt4pc.exe"') + 1) // 2 - len(games.games()))  # (each is two processes)
    found = 0
    for d in Path("/proc").iterdir():
        with contextlib.suppress(OSError):
            if d.name.isdigit() and re.search(rb"^[A-Za-z]:[^\0]*\\gt4pc\.exe\0", (d / "cmdline").read_bytes()):
                e = (d / "environ").read_bytes()
                found += b"GT4_TEST_RUN=" not in e and b"gt4_auto_" not in e
    return found


def cmd_ps(_):
    for r in games.games():
        say(f"{r['run']}  {r['label'][:28]:28}  open {ago(r['started']):10}  port {r['port'] or '-':<6}  {'here' if r['root'] == str(ROOT) else r['root']}")
    n = len(games.games())
    old, played = games.older(), players_games()
    say(f"{n} test game{'' if n == 1 else 's'} open" + (f", {old} of an older checkout's tests" if old else "") + (f"; {played} being played, not a test's" if played else ""))
    if games.fault():
        say(f"no test game starts for now, the graphics driver failed:\n{games.fault()}")
    return 0


def cmd_stop(a):
    if a.gpu_ok:
        games.fault_seen()
    n = 0
    for r in games.games():
        if r["run"] in a.id or (not a.id and (a.all or r["root"] == str(ROOT)) and not (a.gpu_ok and not a.all)):
            games.kill(r)
            games.forget(r["run"])
            shutil.rmtree(r["work_dir"], ignore_errors=True)
            n += 1
    say(f"{n} test game{'' if n == 1 else 's'} ended")
    return 0


def one_game():
    import gt4_auto
    open_ = [r for r in games.games() if r["port"] and r["root"] == str(ROOT)]
    kept = [r for r in open_ if r["label"] == "tools/dev game"] or open_
    if len(kept) != 1:
        die(f"{len(kept)} test games of this checkout are open; tools/dev game opens one")
    return gt4_auto.GT4Client("127.0.0.1", kept[0]["port"])


def cmd_reproduce(a):
    import reproduce
    import gt4_auto
    try:
        doc, (ini, race, size) = reproduce.read(a.file)
    except (OSError, ValueError, RecursionError) as e:
        die(f"cannot reproduce: {e}")
    runtime = doc["runtime"]
    if runtime.get("mods", "0") != "0":
        say("External mod files are not included. Supply the matching local GT4_MODS_DIR.")
    if not a.export and runtime.get("specii_files"):
        image, _ = env.specii()
        if not image:
            die("this session needs a local Spec II image (tools/dev setup --specii)")
        ini.append("specii_image = " + gt4_auto.to_wine_path(image))
    say("Direct race with the first listed car, without save progress or replay inputs." if race else "Starting at the menus.")
    profile = runtime.get("profile", "enhanced")
    if profile not in ("original", "original_hd", "enhanced"):
        die("unrecognized game profile")
    if a.export:
        out = Path(a.export)
        out.mkdir(parents=True, exist_ok=True)
        with (out / "repro.ini").open("x", encoding="utf-8") as f:
            f.write(f"settings_version = 4\nprofile = {profile}\n" + "\n".join(ini) + "\n")
        with (out / "race.json").open("x", encoding="utf-8") as f:
            json.dump({"direct_race": race, "weather": reproduce.weather(doc["race"])}, f, indent=2)
        return 0
    return cmd_game(argparse.Namespace(show=False, speed=6, ini=ini, size=size, menus=not race,
                                       race=json.dumps(race), minutes=10, profile=profile, weather=reproduce.weather(doc["race"])))


def cmd_game(a):
    """The game stays with a process of its own (_keep), which ends with it or when its time is up."""
    if any(r["label"] == "tools/dev game" and r["root"] == str(ROOT) for r in games.games()):
        die("one is open already (tools/dev ps, tools/dev stop)")
    how = {"hidden": not a.show, "speed": a.speed, "ini_extra": a.ini, "width": a.size[0], "height": a.size[1], "startup_timeout": 120.0}
    if getattr(a, "profile", None):
        how["profile"] = a.profile
        how["extra_env"] = a.weather
    if not a.menus:
        how["direct_race"] = json.loads(a.race) if a.race else {"course": a.course, "car": a.car, "grid_cars": a.cars, "skip_countdown": True}
    LOGS.mkdir(parents=True, exist_ok=True)
    said = LOGS / "game.log"
    with open(said, "wb") as f:
        proc = subprocess.Popen([sys.executable, "-B", __file__, "_keep", str(a.minutes), json.dumps(how)], stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT, **games.DETACHED)
    while proc.poll() is None:
        if "ready" in said.read_text(errors="replace").splitlines():
            say(f"open for {a.minutes} minutes: tools/dev py \"g.status()\", tools/dev shot out.png, tools/dev stop")
            return 0
        time.sleep(0.2)
    say(said.read_text(errors="replace").strip()[-3000:])
    return 1


def cmd_keep(a):
    import gt4_auto
    how = json.loads(a.how)
    inst = gt4_auto.GT4Instance.launch(label="tools/dev game", **how)
    try:
        if how.get("direct_race"):
            inst.client.wait_for_race(timeout=90)
            inst.client.set_speed(1.0)
        print("ready", flush=True)
        end = time.monotonic() + a.minutes * 60
        while time.monotonic() < end and games.alive(inst.record):
            inst.proc.poll()
            time.sleep(0.5)
    finally:
        inst.close()
    return 0


def cmd_py(a):
    import gt4_auto
    with one_game() as g:
        gt4_auto.run_python(g, a.code if a.code is not None else sys.stdin.read())
    return 0


def cmd_shot(a):
    with one_game() as g:
        png, w, h = g.screenshot(a.out)
    say(f"{Path(a.out).resolve()}: {w}x{h}")
    return 0


def cmd_sheet(a):
    try:
        from PIL import Image, ImageDraw
    except ImportError:
        if env.python() == sys.executable or os.environ.get("GT4_DEV_VENV"):
            die("pillow is needed: tools/dev setup")
        return subprocess.run([env.python(), "-B", __file__, *sys.argv[1:]], env={**os.environ, "GT4_DEV_VENV": "1"}).returncode
    columns = a.columns or (1 if len(a.pictures) == 1 else 2 if len(a.pictures) < 7 else 3)
    cells = []
    for p in a.pictures:
        with Image.open(p) as im:
            im = im.convert("RGB")
            cells.append((Path(p).name, im.resize((a.width, max(1, round(im.height * a.width / im.width))))))
    high = max(im.height for _, im in cells) + 16
    sheet = Image.new("RGB", (columns * a.width, -(-len(cells) // columns) * high))
    draw = ImageDraw.Draw(sheet)
    for i, (name, im) in enumerate(cells):
        x, y = i % columns * a.width, i // columns * high
        draw.text((x + 4, y + 2), name, fill="white")
        sheet.paste(im, (x, y + 16))
    sheet.save(a.out)
    say(f"{Path(a.out).resolve()}: {len(cells)} pictures, {sheet.width}x{sheet.height}")
    return 0


# ----------------------------------------------------------------------------------------------- fn

def cmd_fn(a):
    """Where a function is: src/ first (an override there is what the game runs), then the decompilation."""
    name = a.name
    table = [(int(m[2], 16), m[1]) for m in re.finditer(r"^(\w+) = 0x([0-9A-Fa-f]{8}); // type:func", (DECOMP / "config/symbol_addrs.txt").read_text(encoding="utf-8"), re.M)] if DECOMP.is_dir() else []
    files = {}
    for where, base in (("the port's", ROOT / "src/game/override"), ("the decompilation's", DECOMP / "src")):
        for p in base.rglob("*.c*"):
            files.setdefault(p.stem, []).append((where, p))
    m = re.fullmatch(r"(?:0x|func_)?([0-9A-Fa-f]{6,8})", name)
    if m:
        at = int(m[1], 16)
        starts = sorted({*table, *((int(s[5:], 16), s) for s in files if re.fullmatch(r"func_[0-9A-F]{8}", s))})
        i = bisect.bisect_right(starts, (at, "~")) - 1
        if i < 0:
            die(f"{at:08X} is before the first function")
        name = next((n for addr, n in starts if addr == starts[i][0] and n in files), starts[i][1])
        say(f"{at:08X} is {name}" + (f" + 0x{at - starts[i][0]:X} (or a function after it that has no source)" if at != starts[i][0] else ""))
    found = files.get(name, [])
    for where, p in found:
        lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
        say(f"\n--- {where}: {rel(p)} ({len(lines)} lines)")
        say("\n".join(lines[:a.lines]) + (f"\n... {len(lines) - a.lines} more (-n)" if len(lines) > a.lines else ""))
    if any(where == "the port's" for where, _ in found) and len(found) > 1:
        say("\n(the game runs the port's)")
    # the port's own code, where a function is one of many in a file: its definition whole
    defs = []
    if re.fullmatch(r"[\w:~]+", name):
        out = git("grep", "-n", "-W", "--heading", "--no-color", "-E", rf"^[A-Za-z_].*\b{re.escape(name)}\(", "--", "src/*.cpp", "src/*.c", "src/*.h",
                  ":!src/game/override", ":!src/game/runtime/recomp_gen*", ":!src/hal/vu1_gen.cpp", check=False)
        path = ""
        for part in re.split(r"(?m)^(?=--$|(?!\d+[-:=])\S+$)", out or ""):  # (a file's name on a line of its own, then its places)
            head, _, rest = part.partition("\n")
            path, body = (path if head == "--" else head), rest.splitlines()
            hit = next((line for line in body if re.match(r"\d+:", line)), "")
            if hit and not hit.rstrip().endswith(";"):  # (a declaration, or a call)
                defs.append((path, hit.split(":")[0], [re.sub(r"^\d+[-:=]", "", line) for line in body]))
        for path, line, lines in defs[:3]:
            found.append(("", None))
            say(f"\n--- {path}:{line} ({len(lines)} lines)")
            say("\n".join(lines[:a.lines]) + (f"\n... {len(lines) - a.lines} more (-n)" if len(lines) > a.lines else ""))
    if found:
        users = [rel(ROOT / f) for f in (git("grep", "-l", "-w", "-F", name, "--", "src", check=False) or "").splitlines()]
        theirs = [rel(DECOMP / f) for f in (git("grep", "-l", "-w", "-F", name, "--", "src", at=DECOMP, check=False) or "").splitlines()] if DECOMP.is_dir() else []
        own = {rel(p) for _, p in found if p} | {str(Path(path)) for path, *_ in defs}
        for whose, places in (("used in", [u for u in users if u not in own]), ("used in the decompilation's", [u for u in theirs if u not in own])):
            if places:
                say(f"\n{whose}: " + ", ".join(places[:12]) + (f" and {len(places) - 12} more" if len(places) > 12 else ""))
    if not found:
        like = sorted(n for n in {*files, *(n for _, n in table)} if name.lower() in n.lower())
        recomp = git("grep", "-l", "-w", name, "--", "src/game/runtime/recomp_gen*.c", check=False)
        say(f"no source called {name}" + (f"; the game runs it as recompiled MIPS: {recomp.splitlines()[0]}" if recomp else ""))
        if like:
            say("like it: " + ", ".join(like[:30]))
        return 1
    return 0


# ----------------------------------------------------------------------------------------------- main

def main(argv=None):
    for stream in (sys.stdout, sys.stderr):  # (a Windows console's code page can't say every name)
        with contextlib.suppress(AttributeError, ValueError):
            stream.reconfigure(errors="replace")
    ap = argparse.ArgumentParser(prog="tools/dev", description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter, usage="tools/dev <command> [...]")
    sub = ap.add_subparsers(dest="cmd", metavar="")

    def command(name, run, about):
        p = sub.add_parser(name, description=about)
        p.set_defaults(run=run)
        return p
    p = command("setup", cmd_setup, "Makes this checkout ready to build and test. In a git worktree it takes what it can from the main checkout. Safe to run again.")
    p.add_argument("--disc", help="your Gran Turismo 4 image (SCUS-97328), remembered for every worktree")
    p.add_argument("--specii", help="your Spec II 1.10 image, the same")
    p.add_argument("--no-packages", action="store_true", help="without the Python packages (tools/requirements.txt)")
    command("doctor", cmd_doctor, "What this checkout has and what it lacks; exit code 1 when it can't build or test.")
    p = command("build", cmd_build, "Builds the game and checks that all of the port's sources are in it. The log: build/logs/build.log.")
    p.add_argument("--rebuild", action="store_true", help="compile all the game code again (10 minutes)")
    p.add_argument("--no-check", action="store_true", help="without the check (a source that doesn't compile is left out of the game without an error)")
    p = command("play", cmd_play, "Starts the launcher on this checkout's build. The first time with your settings and a copy of your memory card.")
    command("ps", cmd_ps, "The test games open on this computer, whichever checkout opened them.")
    p = command("stop", cmd_stop, "Ends test games. A game somebody plays is never touched.")
    p.add_argument("id", nargs="*", help="as tools/dev ps shows (default: all of this checkout's)")
    p.add_argument("--all", action="store_true", help="every checkout's")
    p.add_argument("--gpu-ok", action="store_true", help="after a fault of the graphics driver: let test games start again")
    p = command("reproduce", cmd_reproduce, "Open an isolated hidden game from diagnostics.json, or export the preset only.")
    p.add_argument("file")
    p.add_argument("--export", metavar="FOLDER", help="write repro.ini and race.json without starting a game")
    p = command("game", cmd_game, "Opens a hidden game and leaves it open: one race looked into with many commands, without a start for each.")
    p.add_argument("--course", default="tsukuba")
    p.add_argument("--car", default="ka_01")
    p.add_argument("--cars", type=int, default=2, help="on the grid")
    p.add_argument("--race", metavar="JSON", help="the race whole, as GT4Instance.launch's direct_race")
    p.add_argument("--menus", action="store_true", help="no race: the game's own start")
    p.add_argument("--ini", action="append", default=[], metavar="LINE", help='a line of gt4.ini, e.g. "rygar = true"')
    p.add_argument("--speed", type=float, default=6.0, help="times real time until the race is there")
    p.add_argument("--size", type=lambda s: tuple(map(int, s.split("x"))), default=(640, 480), metavar="WxH")
    p.add_argument("--minutes", type=float, default=20, help="then it ends by itself (20)")
    p.add_argument("--show", action="store_true", help="in a window")
    p = command("py", cmd_py, "Runs Python on the open game: g is its GT4Client (tools/gt4_auto.py). Without code it reads it from the standard input.")
    p.add_argument("code", nargs="?")
    p = command("shot", cmd_shot, "Saves the open game's picture.")
    p.add_argument("out")
    p = command("sheet", cmd_sheet, "Puts pictures side by side in one, each under its name.")
    p.add_argument("out")
    p.add_argument("pictures", nargs="+")
    p.add_argument("--columns", type=int)
    p.add_argument("--width", type=int, default=640, help="of each picture")
    p = command("fn", cmd_fn, "Shows a function's source, by name (func_0043C310, CompatibleModel__tf, SaveShaderCache) or by address in GT4's own code.")
    p.add_argument("name")
    p.add_argument("-n", "--lines", type=int, default=120, help="at most, of each (120)")
    p = sub.add_parser("_keep")
    p.set_defaults(run=cmd_keep)
    p.add_argument("minutes", type=float)
    p.add_argument("how")
    import dev_test
    dev_test.arguments(command("test", dev_test.run, dev_test.__doc__))
    command("help", lambda _: ap.print_help() or 0, "This.")
    a = ap.parse_args(argv)
    if not a.cmd:
        ap.print_help()
        return 2
    return a.run(a)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
    except BrokenPipeError:  # (its reader had enough: | head)
        os.dup2(os.open(os.devnull, os.O_WRONLY), 1)
        sys.exit(1)
