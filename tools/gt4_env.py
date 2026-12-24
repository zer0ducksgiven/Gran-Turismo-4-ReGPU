"""Where this computer has what the tools and tests need, in the main checkout and in every git worktree of it, on Windows
and on Linux: the disc images, a built gt4pc.exe, the shader cache, d3dcompiler_47.dll, bash and Python.

A setting is looked for in this order:
  1. its environment variable (GT4_DISC, GT4_SPECII_IMAGE)
  2. git's configuration of this repository, which all its worktrees share: git config gt4.disc /path/to/GT4.iso
     (gt4.specii for the Spec II 1.10 image; `tools/dev setup --disc ... --specii ...` writes them)
  3. the gt4.ini of a game played from this checkout, or from the main one
"""
import functools
import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
WINDOWS = os.name == "nt"
BUILT = "Release" if WINDOWS else "linux"  # where CMake builds gt4pc.exe, in build/
PLAY = "Release" if WINDOWS else "linux-game"  # the folder to play it from, in build/


@functools.lru_cache(maxsize=None)
def main_checkout(root=ROOT):
    """The checkout root is a git worktree of, or root itself."""
    dot = Path(root) / ".git"
    if dot.is_file():  # "gitdir: <main>/.git/worktrees/<name>"
        m = re.match(r"gitdir:\s*(.+)", dot.read_text(encoding="utf-8", errors="replace"))
        if m:
            git = (Path(root) / m[1].strip()).resolve()
            if git.parent.name == "worktrees" and git.parent.parent.name == ".git":
                return git.parent.parent.parent
    return Path(root)


def checkouts():
    """This checkout, then the main one when this is a worktree."""
    return [ROOT] if main_checkout() == ROOT else [ROOT, main_checkout()]


def git_config(key):
    try:
        r = subprocess.run(["git", "-C", str(ROOT), "config", "--get", key], capture_output=True, text=True, encoding="utf-8", errors="replace")
    except OSError:
        return None
    return r.stdout.strip() or None if r.returncode == 0 else None


def host_path(value):
    """A path as gt4.ini has it (Wine's Z:\\ on Linux) as this system's."""
    value = value.strip()
    if not WINDOWS and re.match(r"^[Zz]:", value):
        value = value[2:].replace("\\", "/")
    return Path(value)


def ini_files():
    for c in checkouts():
        for rel in (f"build/{PLAY}/gt4.ini", "../app/gt4.ini"):
            p = Path(os.path.normpath(c / rel))
            if p.is_file():
                yield p


def ini_value(path, key):
    found = None  # (the game takes the last one)
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        m = re.match(rf"^\s*{key}\s*=\s*([^#]*?)\s*(?:#.*)?$", line)
        if m and m[1]:
            found = m[1]
    return found


def image(env, key, ini_key):
    """(path, where it was named) of a disc image, or (None, why not)."""
    named = [(os.environ.get(env), f"${env}"), (git_config(key), f"git config {key}")]
    for value, where in named:
        if value:  # (named outright: another one instead would test something else than was asked for)
            p = host_path(value)
            return (p, where) if p.is_file() else (None, f"{where} names {value}, which isn't there")
    for ini in ini_files():
        value = ini_value(ini, ini_key)
        if value and host_path(value).is_file():
            return host_path(value), str(ini)
    return None, f"not set (tools/dev setup, git config {key}, or {env})"


def disc():
    p, where = image("GT4_DISC", "gt4.disc", "disc")
    if p is None and not os.environ.get("GT4_DISC"):
        for c in checkouts():
            for cand in (c.parent / "game/Gran Turismo 4.iso", c / "SCUS-97328 (1.01).iso"):
                if cand.is_file():
                    return cand, str(cand)
    return p, where


def specii():
    return image("GT4_SPECII_IMAGE", "gt4.specii", "specii_image")


def exe():
    """The gt4pc.exe to test: GT4_EXE, else the one built here (never another checkout's: it would be other code)."""
    env = os.environ.get("GT4_EXE")
    if env:
        return Path(env) if Path(env).is_file() else None
    for cand in (ROOT / f"build/{BUILT}/gt4pc.exe", ROOT / f"build/{PLAY}/gt4pc.exe", ROOT.parent / "app/gt4pc.exe"):
        if cand.is_file():
            return cand
    return None


def copy_folders(exe, to):
    """The folders the build puts beside gt4pc.exe (CMakeLists.txt), for a copy of the game elsewhere: its font, the courses' photos."""
    for name in ("fonts", "courses"):
        if (exe.parent / name).is_dir():
            shutil.copytree(exe.parent / name, to / name)


def shader_cache():
    """The newest shader cache of a game played or tested here. The game takes from it what fits its own shaders."""
    found = []
    for c in checkouts():
        for rel in (f"build/{PLAY}/gt4_shaders64.cache", "build/test_shaders64.cache", "../app/gt4_shaders64.cache"):
            p = Path(os.path.normpath(c / rel))
            if p.is_file():
                found.append((p.stat().st_mtime, p))
    return max(found)[1] if found else None


def d3dcompiler():
    """Microsoft's 64-bit d3dcompiler_47.dll, which the game needs beside it under Wine."""
    for c in checkouts():
        for rel in ("tools/d3dcompiler/x64/d3dcompiler_47.dll", "../app/d3dcompiler_47.dll", "../toolchain/d3dcompiler/x64/d3dcompiler_47.dll"):
            if (c / rel).is_file():
                return c / rel
    return None


def bash():
    """bash for the .sh tests. On Windows Git's: the bash.exe in System32 is WSL's, another computer in effect."""
    if not WINDOWS:
        return shutil.which("bash")
    git = shutil.which("git")
    if git:
        for up in Path(git).resolve().parents:
            if (up / "bin/bash.exe").is_file():
                return str(up / "bin/bash.exe")
    return None


def python():
    """The Python with the tools' packages (tools/requirements.txt), which tools/dev setup makes in build/venv; else this one."""
    for c in checkouts():
        p = c / "build/venv" / ("Scripts/python.exe" if WINDOWS else "bin/python3")
        if p.is_file():
            return str(p)
    return sys.executable
