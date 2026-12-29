#!/usr/bin/env python3
"""Resolve and link the macOS game objects (tools/macos/build_game.py's output), on the Mac.

tools/port_link.py does the symbol work unchanged (Mach-O and the 32-bit COFF objects spell game
symbols alike: a C name with one leading underscore, Itanium C++ names with two): stubs for PS2
functions without a source, the PS2-address -> function table, and redirections. Here its outputs
become Mac pieces:
- stubs.c and functable.c go through the same arm64 pipeline as the game (GuestPtr);
- /alternatename redirections become an ld64 alias list (-alias_list);
- absolute.s is not needed: GuestPtr turns every absolute PS2 data symbol into base + address.
Then a link check: every object plus a stand-in host (tools/macos/host_stub.c) into one Mach-O,
listing what the host still has to provide (build/game/macos/host_needs.txt).

Usage (on the Mac, from the repo root): python3 tools/macos/link_game.py
"""
import os
import re
import subprocess
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_game as bg  # noqa: E402  (sets GT4_ARCH, GT4_LLVM, GT4_WINSDK and the host list)
import port_link  # noqa: E402

OUT = bg.OUT
port_link.OBJ = OUT / "obj"
port_link.GEN = OUT / "gen"
port_link.GAME = OUT  # link.json / link.md land beside the Mac objects
port_link.host_names = lambda: set(bg.HOST.read_text().split())
_run = port_link.run
FAILED = []  # generated files that did not compile


def mac_compile(clang, src, obj, args, ee=False):
    """port_link.compile_x64's stand-in: a generated C file -> an arm64 object through GuestPtr"""
    obj.unlink(missing_ok=True)  # (a failure must not leave the last build's)
    rc, out = compile_steps(src, obj, args)
    if rc:
        FAILED.append(src.name)
    return rc, out


def compile_steps(src, obj, args):
    ll, gbc = obj.with_suffix(".ll"), obj.with_suffix(".bc")
    rc, out = bg.run([bg.CLANG, *args, "-Xclang", "-disable-llvm-passes", "-S", "-emit-llvm", str(src), "-o", str(ll)])
    if rc:
        return rc, out
    try:
        ll.write_text(bg.for_arm(bg.pb.to_x64(ll.read_text(errors="replace")), obj))
    except ValueError as e:
        return 1, str(e)
    rc, out = bg.run([bg.OPT, f"-load-pass-plugin={bg.PLUGIN}", f"-passes={bg.PIPE}", "-guestptr-nullbase", f"-guestptr-host={bg.HOST}",
                      f"-guestptr-abs={bg.ABS}", str(ll), "-o", str(gbc)])
    if rc == 0:
        rc, out = bg.run([bg.LLC, "-O2", "-filetype=obj", str(gbc), "-o", str(obj)])
    for f in (ll, gbc):
        if f.exists():
            f.unlink()
    return rc, out


def mac_run(cmd, **kw):
    """the Windows-only steps (absolute.s and alternates.c as COFF, llvm-lib) do nothing here"""
    text = " ".join(map(str, cmd))
    if "absolute.s" in text or "alternates.c" in text or "llvm-lib" in text:
        return 0, ""
    return _run(cmd, **kw)


port_link.compile_x64 = mac_compile
port_link.run = mac_run


def main():
    gen = OUT / "gen"
    # build_game.py --runtime makes the runtime's objects, here or in WSL (build_wsl.sh), with switches port_link doesn't have:
    # sources unpacked here since then are newer than theirs, and are no reason to make them again
    for src in (bg.ROOT / "src" / "game" / "runtime").glob("*.c"):
        if not (gen / f"rt_{src.stem}.o").exists():
            sys.exit(f"link_game: no object of {src.name}: run build_game.py --runtime")
        os.utime(gen / f"rt_{src.stem}.o")
    port_link.main()
    # ld64: "-alias_list file" lines are "<existing symbol> <alias>"
    aliases = []
    for line in (gen / "link.rsp").read_text().splitlines():
        m = re.match(r'"/alternatename:(\S+)=(\S+)"', line)
        if m:
            aliases.append(f"{m.group(2)} {m.group(1)}")
    for line in (gen / "alternates.c").read_text().splitlines():  # the host-name redirections (64-bit build)
        m = re.match(r'#pragma comment\(linker, "/alternatename:(\S+)=(\S+)"\)', line)
        if not m:
            continue
        line = f"_{m.group(2)} {m.group(1)}" if not m.group(2).startswith("_") else f"{m.group(2)} {m.group(1)}"
        old, new = line.split()
        # (Windows' x86 name decorations, "_x" for "x": on the Mac a C name is "_x" already, so the pair names one symbol)
        if old != new and not m.group(2).startswith("_" + m.group(1)) and line not in aliases:
            aliases.append(line)
    (gen / "aliases.txt").write_text("\n".join(aliases) + "\n")
    # port_link's own list: game objects a native runtime file replaces are left out
    objs = [Path(l.strip().strip('"')) for l in (gen / "objects.rsp").read_text().splitlines() if l.strip()]
    objs = [o for o in objs if o.exists() and o.name not in ("absolute.o", "alternates.o", "rt_unimplemented.o")]
    (gen / "macos_objects.txt").write_text("\n".join(map(str, objs)) + "\n")
    print(f"{len(objs)} objects, {len(aliases)} aliases")
    # the link check: undefined symbols are what the host has to provide
    stub = Path(__file__).resolve().parent / "host_stub.c"
    exe = OUT / "gt4game_linkcheck"
    r = subprocess.run(["clang", "-arch", "arm64", "-o", str(exe), str(stub), f"-Wl,-filelist,{gen / 'macos_objects.txt'}",
                        f"-Wl,-alias_list,{gen / 'aliases.txt'}", "-Wl,-undefined,error", "-Wl,-dead_strip_dylibs"],
                       capture_output=True, text=True, errors="replace")
    undefined = sorted(set(re.findall(r'^\s+"([^"]+)", referenced from:', r.stderr, re.M)))
    dupes = sorted(set(re.findall(r"duplicate symbol '([^']+)'", r.stderr)))
    (OUT / "host_needs.txt").write_text("\n".join(undefined) + "\n")
    (OUT / "duplicates.txt").write_text("\n".join(dupes) + "\n")
    print(f"link: {'OK' if r.returncode == 0 else 'failed'}; {len(undefined)} undefined (host_needs.txt), {len(dupes)} duplicates")
    if r.returncode and not undefined and not dupes:
        print(r.stderr[-3000:])
    if FAILED:
        sys.exit("link_game: did not compile: " + " ".join(FAILED))


if __name__ == "__main__":
    main()
