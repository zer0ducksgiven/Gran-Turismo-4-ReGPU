#!/usr/bin/env python3
"""Compile the host (src/hal, src/host, src/native, src/disc, src/main.cpp) for macOS arm64, on the Mac.

Windows headers resolve to src/platform/macos/include (stand-ins over src/platform/macos/win32.h),
x86 SIMD headers to sse2neon. Files that are Windows-only by nature (Direct3D, DirectInput, WASAPI,
...) are listed in MAC_EXCLUDE: the Mac has its own versions under src/platform/macos.

Writes build/host_macos/obj/<file>.o and build/host_macos/triage.json, and prints the identifiers
the files miss most (what win32.h has to grow next).

Usage: python3 tools/macos/build_host.py [--only substr] [--jobs N] [--force]
"""
import argparse
import json
import os
import re
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "build" / "host_macos"
def _headers_mtime():
    newest = 0.0
    for d in ("src", "build/gen"):
        for h in (ROOT / d).rglob("*"):
            if h.suffix in (".h", ".inl") and "/game/" not in h.as_posix():
                newest = max(newest, h.stat().st_mtime)
    return newest


SRC_DIRS = ["src/hal", "src/hal/gt4r", "src/hal/rygar", "src/hal/campaign", "src/hal/campaign/core", "src/hal/campaign/editor", "src/host", "src/host/renderer", "src/native", "src/disc", "src/platform/macos"]
# Windows-only by nature: replaced by src/platform/macos versions (or not on the Mac yet)
MAC_EXCLUDE = {
    "src/host/presenter.cpp",
    "src/host/xr.cpp", "src/host/wheel.cpp", "src/host/audio.cpp",
    "src/host/texpack_load.cpp", "src/host/ui_font.cpp", "src/host/boot_screen.cpp",
    "src/host/old_renderer.cpp", "src/hal/vu1_gen.cpp", "src/host/gpu_warm.cpp", "src/host/discord_relay.cpp",
}
VERSION = re.search(r"project\(gt4pc VERSION ([0-9.]+)", (ROOT / "CMakeLists.txt").read_text()).group(1)
# SDL3, glslang and SPIRV-Cross built for macOS 14 (build_deps.sh), else Homebrew's (then the game runs on this macOS only)
DEPS = Path(os.environ.get("GT4_MAC_DEPS", Path.home() / "gt4deps"))
CXX = ["/opt/homebrew/opt/llvm/bin/clang++", "-std=c++20"]  # the CLT SDK on this Mac has no usable libc++ headers
CC = ["/opt/homebrew/opt/llvm/bin/clang", "-std=c17"]
FLAGS = ["-arch", "arm64", "-mmacosx-version-min=14.0", "-O2", "-g", "-fno-strict-aliasing", "-w", "-ferror-limit=200",
         "-DGT4_MACOS=1", "-D_M_X64=100", "-fdeclspec", "-D__forceinline=inline __attribute__((always_inline))", "-DNOMINMAX", "-DGT4_HAVE_GAME=1", f'-DGT4PC_VERSION="{VERSION}"',
         f"-I{ROOT / 'src'}", f"-I{ROOT / 'src/platform/macos/include'}", f"-I{ROOT / 'build/gen'}",
         f"-ffile-prefix-map={ROOT}=.", f"-ffile-prefix-map={Path.home()}=~", # (no home folder in a released program)
         f"-I{DEPS / 'include'}", "-I/opt/homebrew/include", "-I/opt/homebrew/opt/zlib/include", f"-I{ROOT / 'build/libchdr-src/include'}",
         f"-I{ROOT / 'build/libchdr-src/deps/lzma-26.02/include'}"]  # (cabins.pak: src/host/cabin_pack.cpp)


def sources():
    out = [ROOT / "src/main.cpp"]
    for d in SRC_DIRS:
        p = ROOT / d
        if p.exists():
            out += sorted(x for x in p.iterdir() if x.suffix in (".cpp", ".c", ".mm"))
    return [s for s in out if s.relative_to(ROOT).as_posix() not in MAC_EXCLUDE]


def compile_one(src, force):
    rel = src.relative_to(ROOT).as_posix()
    obj = OUT / "obj" / (rel.replace("/", "__") + ".o")
    stamp = OUT / "version.txt"  # (written when CMakeLists.txt's version changes: the files that use it are compiled again)
    versioned = stamp.stat().st_mtime if "GT4PC_VERSION" in src.read_text(errors="replace") else 0.0
    if not force and obj.exists() and obj.stat().st_mtime > max(src.stat().st_mtime, HEADERS_MTIME, versioned):
        return rel, 0, ""
    obj.parent.mkdir(parents=True, exist_ok=True)
    cmd = [*(CC if src.suffix == ".c" else CXX), *FLAGS, *(["-fobjc-arc", "-fno-objc-msgsend-selector-stubs", "-fno-objc-msgsend-class-selector-stubs"] if src.suffix == ".mm" else []), "-c", str(src), "-o", str(obj)]
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    return rel, r.returncode, r.stderr


HEADERS_MTIME = 0.0


def shader_text():
    """build/gen/gs_shader_text.h, as CMakeLists.txt makes it on Windows: gs.hlsl with bilinear.inl and shape_math.inl put in, as raw literals."""
    text = (ROOT / "src/host/renderer/gs.hlsl").read_text()
    text = text.replace('#include "bilinear.inl"', (ROOT / "src/host/renderer/bilinear.inl").read_text())
    text = text.replace('#include "native/shape_math.inl"', (ROOT / "src/native/shape_math.inl").read_text())
    out = "".join(f'R"GS({text[i:i + 12000]})GS"\n' for i in range(0, len(text), 12000))
    p = ROOT / "build/gen/gs_shader_text.h"
    p.parent.mkdir(parents=True, exist_ok=True)
    if not p.exists() or p.read_text() != out:
        p.write_text(out)


def main():
    shader_text()
    ap = argparse.ArgumentParser()
    ap.add_argument("--only")
    ap.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 4) - 2))
    ap.add_argument("--force", action="store_true")
    a = ap.parse_args()
    global HEADERS_MTIME
    HEADERS_MTIME = _headers_mtime()
    OUT.mkdir(parents=True, exist_ok=True)
    stamp = OUT / "version.txt"
    if not stamp.exists() or stamp.read_text() != VERSION:
        stamp.write_text(VERSION)
    # objects whose source is gone (another branch's) would be linked all the same
    there = {s.relative_to(ROOT).as_posix().replace("/", "__") + ".o" for s in sources()}
    for o in (OUT / "obj").glob("*.o"):
        if o.name not in there:
            print("removed", o.name)
            o.unlink()
    srcs = [s for s in sources() if not a.only or a.only in s.as_posix()]
    missing, failed = Counter(), {}
    with ThreadPoolExecutor(a.jobs) as ex:
        for rel, rc, err in ex.map(lambda s: compile_one(s, a.force or bool(a.only)), srcs):
            if rc:
                errs = [l for l in err.splitlines() if " error: " in l]
                failed[rel] = errs[:40]
                for l in errs:
                    m = re.search(r"(?:undeclared identifier|unknown type name|no member named) '([^']+)'(?: in namespace '([^']+)')?", l)
                    if m:
                        missing[(m.group(2) + "::" if m.group(2) else "") + m.group(1)] += 1
                    elif "file not found" in l:
                        missing["#include " + re.search(r"'([^']+)' file not found", l).group(1)] += 1
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / "triage.json").write_text(json.dumps(failed, indent=1))
    print(f"{len(srcs) - len(failed)}/{len(srcs)} compiled")
    for rel, errs in sorted(failed.items(), key=lambda kv: -len(kv[1])):
        print(f"  {len(errs):3} {rel}")
    print("most missed:", ", ".join(f"{k}({n})" for k, n in missing.most_common(150)))


if __name__ == "__main__":
    main()
