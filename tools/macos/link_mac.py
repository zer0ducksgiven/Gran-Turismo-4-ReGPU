"""Links the macOS game: the game objects (tools/macos/link_game.py's list and aliases) with the host
objects (tools/macos/build_host.py) into build/host_macos/gt4pc.

    python3 tools/macos/link_mac.py            link; on failure, list what is undefined (build/host_macos/undefined.txt)

Run on the Mac after link_game.py and build_host.py.
"""
import os
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GEN = ROOT / "build/game/macos/gen"
HOST = ROOT / "build/host_macos"
CHDR = ROOT / "build/libchdr-mac"
DEPS = Path(os.environ.get("GT4_MAC_DEPS", Path.home() / "gt4deps"))  # build_deps.sh
CLANGXX = "/opt/homebrew/opt/llvm/bin/clang++"
OBJCOPY = "/opt/homebrew/opt/llvm/bin/llvm-objcopy"
# The system libraries whose names the game side's own C runtime (src/game/runtime/x64_crt.c) may share
SYSTEM_DYLIBS = ["libsystem_c", "libsystem_kernel", "libsystem_malloc", "libsystem_m", "libsystem_platform", "libsystem_pthread",
                 "libsystem_info", "libsystem_blocks", "libsystem_darwin"]
# names dyld_info doesn't list as plain exports (resolver-picked string and memory routines)
LIBC_EXTRA = {"_memcpy", "_memmove", "_memset", "_memcmp", "_memchr", "_bzero", "_strlen", "_strcmp", "_strncmp", "_strchr",
              "_strrchr", "_strcpy", "_strncpy", "_strnlen", "_strstr", "_ffs", "_bcopy", "_bcmp"}


def system_names():
    names = set(LIBC_EXTRA)
    libs = [f"/usr/lib/system/{l}.dylib" for l in SYSTEM_DYLIBS] + ["/usr/lib/libc++abi.dylib", "/usr/lib/libc++.1.dylib", "/usr/lib/libz.1.dylib"]
    for lib in libs:
        r = subprocess.run(["dyld_info", "-exports", lib], capture_output=True, text=True, errors="replace")
        names.update(p[1] for p in (l.split() for l in r.stdout.splitlines()) if len(p) >= 2 and p[0].startswith("0x"))
    return names


def defined(paths):
    r = subprocess.run(["nm", "-gU", *map(str, paths)], capture_output=True, text=True, errors="replace")
    return {l.split()[-1] for l in r.stdout.splitlines() if l and not l.endswith(":") and len(l.split()) >= 3}


def apart(direct, lib, aliases):
    """In the Windows 64-bit build the game side's C names carry the 32-bit leading underscore, so its own C runtime
    (x64_crt.c: malloc, getenv, memcpy, ...) never meets the host's. On the Mac both sides' C names look alike, and the
    host's calls would bind to the game's copies. The game's copies of system names get a gt4g_ prefix in copies of
    its objects (calls from game code follow them), and the host keeps the system's."""
    # (an alias defines its name too: "_func_005C1648 __ZdaPv" made the program's operator delete[] the one the system's C++
    # library binds to)
    alias_names = {l.split()[1] for l in aliases}
    # A system name the game defines only as a stub for a PS2 function nobody implemented (stubs.c: bzero, ...) stays the
    # system's for game code too: the back end itself writes calls to some of them (a zeroing memset becomes bzero on
    # Darwin), and the stub would have made those do nothing. Only the stub's own definition moves aside.
    stubs = [o for o in direct if Path(o).name == "stubs.o"]
    others = [o for o in direct if o not in stubs]
    system = system_names()
    clash = sorted((defined(others) | defined([lib]) | alias_names) & system)
    stub_only = sorted((defined(stubs) & system) - set(clash))
    (HOST / "renamed.txt").write_text("\n".join(f"{n} _gt4g_{n[1:]}" for n in clash) + "\n")
    (HOST / "renamed_stubs.txt").write_text("\n".join(f"{n} _gt4g_{n[1:]}" for n in clash + stub_only) + "\n")
    out = HOST / "game_rt"
    out.mkdir(exist_ok=True)
    moved = []
    for o in direct:
        to = out / Path(o).name
        table = HOST / ("renamed_stubs.txt" if o in stubs else "renamed.txt")
        subprocess.run([OBJCOPY, f"--redefine-syms={table}", str(o), str(to)], check=True)
        moved.append(str(to))
    rlib = HOST / "libgt4game_apart.a"
    subprocess.run([OBJCOPY, f"--redefine-syms={HOST / 'renamed.txt'}", str(lib), str(rlib)], check=True)
    (HOST / "game_direct_apart.txt").write_text("\n".join(moved) + "\n")
    print(f"{len(clash)} system names the game side defines kept apart: {' '.join(clash)}")
    print(f"{len(stub_only)} system names the game has only as stubs left to the system: {' '.join(stub_only)}")
    return rlib, {n: f"_gt4g_{n[1:]}" for n in clash}


def make_lib(members):
    lib = HOST / "libgt4game.a"
    lib.unlink(missing_ok=True)
    r = subprocess.run(["libtool", "-static", "-no_warning_for_no_symbols", "-o", str(lib), "-filelist", str(HOST / "game_members.txt")],
                       capture_output=True, text=True, errors="replace")
    if r.returncode:
        sys.exit("libtool: " + r.stderr[-2000:])
    return lib


def localize_losers(stderr, direct, members):
    """lld-link's /FORCE:MULTIPLE kept the first definition of a name on Windows. Here the other copy is made private to its
    object (tools/macos/build_game.py localize.txt) and that object rebuilt: runtime objects (gen/rt_*.o) beat library
    members, an earlier runtime object a later one, and among members the file named for the function, else the earlier."""
    order = {o: i for i, o in enumerate(direct)}
    by_name = {Path(o).name: o for o in direct}  # (the link saw the renamed copies in game_rt/)
    by_base = {}
    for i, m in enumerate(members):
        by_base.setdefault(Path(m).name, []).append(i)

    def place(path):  # (is a member, order, object path)
        m = re.match(r"(.*libgt4game(?:_apart)?\.a)\[(\d+)\]\((.+)\)$", path)
        if m:
            near = sorted(by_base.get(m.group(3), []), key=lambda i: abs(i - int(m.group(2))))
            return (1, near[0], members[near[0]]) if near else None
        path = by_name.get(Path(path).name, path)
        return (0, order.get(path, 1 << 30), path)

    losers = []
    for sym, a, b in re.findall(r"duplicate symbol '([^']+)' in:\n\s+(\S+)\n\s+(\S+)", stderr):
        pa, pb_ = place(a), place(b)
        if not pa or not pb_:
            continue
        name = sym[1:] if sym.startswith("_") else sym
        if pa[0] == pb_[0] == 1:
            own_a, own_b = Path(pa[2]).stem == name, Path(pb_[2]).stem == name
            lose = pb_ if own_a and not own_b else pa if own_b and not own_a else max(pa, pb_)
        else:
            lose = max(pa, pb_)
        losers.append((lose[2], name))
    if not losers:
        return False
    out = ROOT / "build/game/macos"
    with open(out / "localize.txt", "a") as f:
        for obj, name in losers:
            f.write(f"{Path(obj).resolve().relative_to(out.resolve()).as_posix()} {name}\n")
            Path(obj).unlink(missing_ok=True)
            Path(obj).with_suffix(".pre.bc").unlink(missing_ok=True)  # (localizing happens before the kept IR)
    print(f"{len(losers)} duplicate copies kept private to their objects; rebuilding them")
    py = sys.executable
    subprocess.run([py, str(ROOT / "tools/macos/build_game.py")], capture_output=True)
    subprocess.run([py, str(ROOT / "tools/macos/build_game.py"), "--runtime"], capture_output=True)
    missing = [o for o, _ in losers if not Path(o).exists()]
    if missing:
        sys.exit("not rebuilt: " + " ".join(missing[:5]))
    return True


def main():
    host = sorted((HOST / "obj").rglob("*.o"))
    if not host:
        sys.exit("no host objects: run tools/macos/build_host.py")
    (HOST / "host_objects.txt").write_text("\n".join(map(str, host)) + "\n")
    exe = HOST / "gt4pc"
    libs = [str(CHDR / "libchdr-static.a"), str(CHDR / "deps/lzma-26.02/libchdr-lzma.a"), str(CHDR / "deps/zstd-1.6.0/libzstd.a"),
            str(CHDR / "deps/miniz-3.1.2/libminiz.a"), *([f"-L{DEPS / 'lib'}"] if (DEPS / "version.txt").exists() else []), "-L/opt/homebrew/lib", "-lSDL3", "-lz",
            # the GS renderer's shaders, HLSL to Metal at run time (d3d12_sdl.cpp's D3DCompile)
            "-lglslang", "-lglslang-default-resource-limits", "-lSPIRV", *(["-lMachineIndependent", "-lGenericCodeGen", "-lOSDependent"] if (DEPS / "version.txt").exists() else []), "-lspirv-cross-c", "-lspirv-cross-msl", "-lspirv-cross-hlsl",
            "-lspirv-cross-cpp", "-lspirv-cross-reflect", "-lspirv-cross-glsl", "-lspirv-cross-util", "-lspirv-cross-core",
            "-framework", "AppKit", "-framework", "CoreFoundation", "-framework", "Foundation", "-framework", "CoreGraphics", "-framework", "CoreText", "-framework", "ImageIO", "-framework", "CoreVideo"]
    # As on Windows, the game objects go in as a library (gt4game.lib there): a member comes in only for a name
    # still undefined, so the runtime's own versions (gen/rt_*.o, linked as objects) and the host's win, and a
    # member nothing needs never meets its duplicates. The library is rebuilt when the object list is newer.
    objs = [l for l in (GEN / "macos_objects.txt").read_text().splitlines() if l.strip()]
    direct = [o for o in objs if Path(o).parent == GEN]
    members = [o for o in objs if Path(o).parent != GEN]
    (HOST / "game_direct.txt").write_text("\n".join(direct) + "\n")
    (HOST / "game_members.txt").write_text("\n".join(members) + "\n")
    lib = HOST / "libgt4game.a"
    if not lib.exists() or lib.stat().st_mtime < (GEN / "macos_objects.txt").stat().st_mtime:
        lib = make_lib(members)
        print(f"{lib.name}: {len(members)} members; {len(direct)} runtime objects linked directly")
    # /alternatename on Windows only fills a name nothing defines; an ld64 alias is a definition of its own. Aliases
    # whose name an object defines too are dropped (then the link is tried again).
    aliases = [l for l in (GEN / "aliases.txt").read_text().splitlines() if l.strip()]
    for attempt in range(12):
        rlib, renamed = apart(direct, lib, aliases)
        (HOST / "aliases.txt").write_text("\n".join(" ".join(renamed.get(w, w) for w in l.split()) for l in aliases) + "\n")
        cmd = [CLANGXX, "-arch", "arm64", "-mmacosx-version-min=14.0", "-o", str(exe),
               f"-Wl,-filelist,{HOST / 'host_objects.txt'}", f"-Wl,-filelist,{HOST / 'game_direct_apart.txt'}", str(rlib),
               f"-Wl,-alias_list,{HOST / 'aliases.txt'}", "-Wl,-dead_strip_dylibs", "-Wl,-no_warn_duplicate_libraries",
               f"-Wl,-map,{HOST / 'gt4pc.map'}",
               # (the system's C++ library, not Homebrew LLVM's: the program runs on Macs without Homebrew)
               "-nostdlib++", "-lc++", *libs]
        r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
        undefined = sorted(set(re.findall(r'^\s+"([^"]+)", referenced from:', r.stderr, re.M)))
        dupes = sorted(set(re.findall(r"duplicate symbol '([^']+)'", r.stderr)))
        named = {l.split()[1] for l in aliases}
        clash = [d for d in dupes if d in named]
        print(f"link: {'OK' if r.returncode == 0 else 'failed'}; {len(undefined)} undefined, {len(dupes)} duplicates"
              + (f", {len(clash)} of them aliases (dropped)" if clash else ""))
        if clash:
            aliases = [l for l in aliases if l.split()[1] not in set(clash)]
            continue
        if not dupes or undefined or not localize_losers(r.stderr, direct, members):
            break
        lib.unlink(missing_ok=True)
        lib = make_lib(members)
    (HOST / "undefined.txt").write_text("\n".join(undefined) + "\n")
    (HOST / "duplicates.txt").write_text("\n".join(dupes) + "\n")
    if r.returncode and not undefined and not dupes:
        print(r.stderr[-4000:])
    if r.returncode == 0:
        host_pages(HOST / "gt4pc.map", HOST / "host_pages.txt")
        print(exe)
    return r.returncode


def host_pages(mapfile, out):
    """The image's writable 16 KB pages that hold only the host's own data (host_objects.txt), as offsets from the
    image's start: with GT4_GUARD_HOST=1 the image mirror maps them read-only, so a game write that lands on the
    host's data through a bad guest address faults where it happens (src/platform/macos/guest_memory.cpp)."""
    host = {str(Path(l.strip()).resolve()) for l in (HOST / "host_objects.txt").read_text().splitlines() if l.strip()}
    files, sections, syms, part = {}, [], [], None
    for line in mapfile.read_text(errors="replace").splitlines():
        if line.startswith("# Object files:"): part = "files"; continue
        if line.startswith("# Sections:"): part = "sections"; continue
        if line.startswith("# Symbols:"): part = "symbols"; continue
        if line.startswith("# Dead Stripped") or line.startswith("# Literal"): part = None; continue
        if not line or line.startswith("#"): continue
        if part == "files":
            m = re.match(r"\[\s*(\d+)\]\s+(.*)", line)
            if m: files[int(m.group(1))] = m.group(2).strip()
        elif part == "sections":
            p = line.split()
            if len(p) >= 4: sections.append((int(p[0], 16), int(p[1], 16), p[2], p[3]))
        elif part == "symbols":
            m = re.match(r"(0x[0-9A-Fa-f]+)\s+(0x[0-9A-Fa-f]+)\s+\[\s*(\d+)\]", line)
            if m: syms.append((int(m.group(1), 16), int(m.group(2), 16), int(m.group(3))))
    base = 0x100000000  # the image's start (its Mach-O header): arm64's default load address
    writable = [(a, a + n) for a, n, seg, _ in sections if seg == "__DATA" and n]
    PAGE = 0x4000
    game_pages, host_pages_ = set(), set()
    for a, n, f in syms:
        if not any(lo <= a < hi for lo, hi in writable):
            continue
        name = files.get(f, "")
        is_host = str(Path(name.split("(")[0]).resolve()) in host if name else False
        for pg in range(a // PAGE, (a + max(n, 1) - 1) // PAGE + 1):
            (host_pages_ if is_host else game_pages).add(pg)
    only = sorted(host_pages_ - game_pages)
    ranges = []
    for pg in only:
        if ranges and ranges[-1][1] == pg:
            ranges[-1][1] = pg + 1
        else:
            ranges.append([pg, pg + 1])
    out.write_text("".join(f"{lo * PAGE - base:X} {hi * PAGE - base:X}\n" for lo, hi in ranges))
    print(f"host_pages: {len(only)} host-only data pages of {len(host_pages_ | game_pages)} ({len(ranges)} ranges)")


if __name__ == "__main__":
    sys.exit(main())
