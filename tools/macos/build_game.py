#!/usr/bin/env python3
"""Compile the game sources (build/game/src) as native arm64 macOS objects, on the Mac.

Each source goes the 64-bit Windows build's way up to its x32 IR (tools/port_build.py: i686 front
end, EE-exact literal and float rewrite, arguments as 4-byte slots, packed variable arguments, the
inline EE float operations), so the game's own type disagreements between files land the same way.
Then GuestPtr (tools/macos/guestptr) turns that 32-bit-pointer IR into arm64-apple-macosx IR
(pointers in memory stay 4-byte guest offsets), -O2, and llc makes an arm64 Mach-O object.
Results go to build/game/macos/triage.json, failures bucketed by stage and first error.

Usage (on the Mac, from the repo root):
  GT4_LLVM=/opt/homebrew/opt/llvm/bin python3 tools/macos/build_game.py [--jobs N] [--only SUBSTR] [--force]
"""
import argparse
import functools
import json
import os
import re
import subprocess
import sys
import time
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(ROOT / "tools"))
os.environ.setdefault("GT4_LLVM", "/opt/homebrew/opt/llvm/bin")
os.environ["GT4_ARCH"] = "x64"
os.environ.setdefault("GT4_WINSDK", str(Path.home() / "gt4test" / "winsdk"))  # Windows SDK headers, xwin layout
import port_build as pb  # noqa: E402

LLVM = Path(os.environ["GT4_LLVM"])
CLANG, OPT, LLC, LINK, LLVM_AS = (str(LLVM / t) for t in ("clang", "opt", "llc", "llvm-link", "llvm-as"))
OUT = pb.GAME / "macos"
PLUGIN = ROOT / "tools" / "macos" / "guestptr" / ("GuestPtr.dylib" if sys.platform == "darwin" else "GuestPtr.so")  # (Linux: tools/macos/build_wsl.sh)
HOST = ROOT / "tools" / "macos" / "host_syms.txt"
ABS = ROOT / "tools" / "macos" / "abs_syms.txt"
# What each object depends on past its source: the address step and its lists. When only these changed,
# the IR kept from before the step (<obj>.pre.bc: frontend + rewrites + ee-link) is reused, so a change
# to the step reruns just opt + llc. --force redoes everything; --frontend redoes the IR too.
def _mtime(*paths):
    return max(p.stat().st_mtime for p in paths if p.exists())


PASS_MTIME = 0.0  # set in main()
FRONT_MTIME = 0.0
RT_MTIME = 0.0
PIPE = "function(sroa,instcombine<no-verify-fixpoint>,simplifycfg),guestptr,default<O2>"
# the host functions the game calls keep their types (x64_slots): the list made on Windows, where
# the host sources are (tools/port_link.py host_names)
pb.host_functions = lambda: set(HOST.read_text().split())


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, errors="replace")
    return r.returncode, r.stdout + r.stderr


COMDAT_DEF = re.compile(r'^\$(?:"[^"]*"|[-\w.$]+) = comdat \w+\n', re.M)
COMDAT_USE = re.compile(r',? comdat(?:\(\$(?:"[^"]*"|[-\w.$]+)\))?(?=[ ,{\n])')


LOCALIZE = OUT / "localize.txt"  # "<object, relative to OUT> <symbol>": that object's copy kept to itself (tools/macos/link_mac.py)
_localize = None


def localized(obj):
    """the names an object keeps private: game names it defines that another object defines too and wins (as lld-link's
    /FORCE:MULTIPLE took the first on Windows)"""
    global _localize
    if _localize is None:
        _localize = {}
        if LOCALIZE.exists():
            for line in LOCALIZE.read_text().splitlines():
                if line.strip():
                    rel, name = line.split()
                    _localize.setdefault(rel, set()).add(name)
    try:
        return _localize.get(Path(obj).resolve().relative_to(OUT.resolve()).as_posix(), set())
    except ValueError:
        return set()


def localize(text, names):
    for n in names:
        q = re.escape(n)
        ref = rf'@(?:{q}|"{q}"|"\\01_{q}")'  # (a name given with __asm__("_x") is @"\01_x")
        text = re.sub(rf'^define\s+(?:(?:dso_local|external|weak_odr|weak|linkonce_odr|linkonce)\s+)*(?=[^\n]*{ref}\()', "define internal ", text, flags=re.M)
        text = re.sub(rf'^({ref}\s*=\s*)(?:(?:dso_local|external|weak_odr|weak|linkonce_odr|linkonce)\s+)*', r"\1internal ", text, flags=re.M)
    return text


def for_arm(text, obj=None):
    """x32 IR without its x86 function attributes, and without COMDATs (Mach-O has none: linkonce_odr
    and weak_odr definitions still merge by name at the link)"""
    text = re.sub(r' ?"target-(?:cpu|features)"="[^"]*"', "", text)
    text = re.sub(r' ?"tune-cpu"="[^"]*"', "", text)
    text = re.sub(r'^\s*(?:tail )?call void asm sideeffect "", "[^"]*"\(\)[^\n]*\n', "", text, flags=re.M)  # (an empty compiler barrier)
    x86 = re.search(r"@llvm\.x86\.[\w.]+|x86_\w+cc |asm (?:sideeffect )?\"[^\"]*\"", text)
    if x86:
        raise ValueError("x86-only IR left: " + x86.group(0)[:80])
    text = COMDAT_USE.sub("", COMDAT_DEF.sub("", text))
    text = sjlj(text)
    names = localized(obj) if obj is not None else set()
    return localize(text, names) if names else text


SJLJ_SET = re.compile(r"^(\s*)(%[\w.]+) = call i32 @llvm\.eh\.sjlj\.setjmp\(ptr (%[\w.]+)\)[^\n]*$", re.M)
SJLJ_LONG = re.compile(r"^(\s*)call void @llvm\.eh\.sjlj\.longjmp\(ptr (%[\w.]+)\)[^\n]*$", re.M)


def sjlj(text):
    """__builtin_setjmp/__builtin_longjmp: the AArch64 back end has no lowering for their intrinsics
    (a longjmp came out as nothing and ran into the next function). They become the system's
    _setjmp/_longjmp on a full-size Mac jmp_buf that the host keeps for each game buffer
    (gt4_jmpbuf, src/hal/game.cpp), called as gt4_setjmp/gt4_longjmp: the game defines its own
    _setjmp, which the Mac link renames gt4g__setjmp, and game calls follow it: the game's buffers only hold the 5 words of the built-in one."""
    if "@llvm.eh.sjlj." not in text:
        return text
    n = [0]
    def jb(indent, buf):
        n[0] += 1
        name = f"%gt4.jb{n[0]}"
        return name, f"{indent}{name} = call ptr @gt4_jmpbuf(ptr {buf})\n"
    def set_(m):
        name, line = jb(m.group(1), m.group(3))
        return f"{line}{m.group(1)}{m.group(2)} = call i32 @gt4_setjmp(ptr {name}) returns_twice"
    def long_(m):
        name, line = jb(m.group(1), m.group(2))
        return f"{line}{m.group(1)}call void @gt4_longjmp(ptr {name}, i32 1) noreturn"
    text = SJLJ_LONG.sub(long_, SJLJ_SET.sub(set_, text))
    decls = []
    for d, sig in (("gt4_jmpbuf", "declare ptr @gt4_jmpbuf(ptr)"), ("gt4_setjmp", "declare i32 @gt4_setjmp(ptr) returns_twice"),
                   ("gt4_longjmp", "declare void @gt4_longjmp(ptr, i32) noreturn")):
        if not re.search(rf"^declare [^\n]*@{d}\(", text, re.M):
            decls.append(sig)
    text = re.sub(r"^declare [^\n]*@llvm\.eh\.sjlj\.(?:setjmp|longjmp)\([^\n]*\n", "", text, flags=re.M)
    if re.search(r"@llvm\.eh\.sjlj\.(?:setjmp|longjmp)\b", text):
        raise ValueError("sjlj intrinsic left after the rewrite")
    return text + "\n" + "\n".join(decls) + "\n"


def first_error(text):
    for line in text.splitlines():
        if "error" in line.lower() or "PROBLEM" in line or "LLVM ERROR" in line:
            return line.strip()[:300]
    return text.strip().splitlines()[-1][:300] if text.strip() else "?"


INCLUDES = re.compile(r'^[ \t]*#[ \t]*include[ \t]*[<"]([^">\n]+)', re.M)


@functools.lru_cache(None)
def headers():
    """the game's headers by file name: a source is as new as the newest of those it includes, by whatever way"""
    by_name = {}
    for h in (ROOT / "build" / "game" / "include").rglob("*.*"):
        by_name.setdefault(h.name, []).append((h.stat().st_mtime, INCLUDES.findall(h.read_text(errors="replace"))))
    return by_name


def header_mtime(src):
    newest, seen, todo = 0.0, set(), INCLUDES.findall(src.read_text(errors="replace"))
    while todo:
        name = todo.pop().rsplit("/", 1)[-1]
        if name not in seen:
            seen.add(name)
            for mtime, more in headers().get(name, ()):
                newest = max(newest, mtime)
                todo += more
    return newest


def compile_one(src, force, bc):
    rel = src.relative_to(pb.SRC).as_posix()
    obj = OUT / "obj" / (rel.rsplit(".", 1)[0] + ".o")  # as port_build names them (port_link reads the paths)
    smt = max(src.stat().st_mtime, header_mtime(src))
    ll, gbc, pre = obj.with_suffix(".ll"), obj.with_suffix(".bc"), obj.with_suffix(".pre.bc")
    old = pre.exists() and pre.stat().st_mtime < smt  # (an object made since from IR that is older than its source)
    if not force and not old and obj.exists() and obj.stat().st_mtime >= max(smt, PASS_MTIME):
        return rel, None, ""
    obj.parent.mkdir(parents=True, exist_ok=True)
    if force != "frontend" and pre.exists() and pre.stat().st_mtime >= max(smt, FRONT_MTIME):
        return run_pass(rel, pre, gbc, obj)
    lang = pb.CXX_FLAGS if src.suffix == ".cpp" else pb.C_FLAGS
    ee = rel.startswith(pb.EE_FLOAT_DIRS) and rel not in pb.EE_FLOAT_HOST
    try:
        if ee:
            tsrc = obj.with_name(obj.stem + ".ee" + src.suffix)
            tsrc.write_text(pb.LITERALS(src, src.read_text(errors="replace")), errors="replace")
            rc, out = run([CLANG, *pb.COMMON, *lang, *pb.EE_FLAGS, "-iquote", str(src.parent), "-S", "-emit-llvm", str(tsrc), "-o", str(ll)])
            tsrc.unlink()
        else:
            rc, out = run([CLANG, *pb.COMMON, *lang, "-Xclang", "-disable-llvm-passes", "-S", "-emit-llvm", str(src), "-o", str(ll)])
        if rc:
            return rel, ("frontend", first_error(out)), ""
        try:
            text = ll.read_text(errors="replace")
            ll.write_text(for_arm(pb.to_x64(pb.ee_rewrite(text) if ee else text), obj))
        except (ValueError, KeyError) as e:
            return rel, ("ee-rewrite" if ee else "x32", str(e)[:300]), ""
        if ee and bc:
            rc, out = run([LINK, str(ll), "--only-needed", "--internalize", str(bc), "-o", str(pre)])
            if rc:
                return rel, ("ee-link", first_error(out)), ""
        else:
            rc, out = run([LLVM_AS, str(ll), "-o", str(pre)])
            if rc:
                return rel, ("x32", first_error(out)), ""
        return run_pass(rel, pre, gbc, obj)
    finally:
        for f in (ll, gbc):
            if f.exists():
                f.unlink()


def run_pass(rel, pre, gbc, obj):
    """the address step, then code generation, from the kept pre-step IR"""
    try:
        rc, out = run([OPT, f"-load-pass-plugin={PLUGIN}", f"-passes={PIPE}", "-guestptr-nullbase", f"-guestptr-host={HOST}",
                       f"-guestptr-abs={ABS}", str(pre), "-o", str(gbc)])
        notes = "\n".join(l for l in out.splitlines() if l.startswith("guestptr: PROBLEM"))
        if rc:
            return rel, ("pass", first_error(out)), notes
        rc, out = run([LLC, "-O2", "-filetype=obj", str(gbc), "-o", str(obj)])
        if rc:
            return rel, ("backend", first_error(out)), notes
        return rel, None, notes
    finally:
        if gbc.exists():
            gbc.unlink()


def compile_runtime(src, force, bc):
    """src/game/runtime/*.c: the 64-bit build's runtime path (tools/port_link.py compile_x64) up to its IR"""
    import port_link
    rel = "runtime/" + src.name
    obj = OUT / "gen" / ("rt_" + src.stem + ".o")  # where port_link keeps the runtime's objects
    if obj.exists() and obj.stat().st_mtime >= max(src.stat().st_mtime, PASS_MTIME, RT_MTIME) and not force:
        return rel, None, ""
    obj.parent.mkdir(parents=True, exist_ok=True)
    ll, gbc = obj.with_suffix(".ll"), obj.with_suffix(".bc")
    ee = src.stem.startswith(port_link.EE_RT)
    args = [*port_link.rt_args(src), "-DGT4_MACOS=1"]
    tmp = None
    try:
        if src.stem.startswith("recomp_gen"):
            import x64_recomp
            tmp = obj.with_suffix(".x64.c")
            tmp.write_text(x64_recomp.apply(src.read_text(errors="replace")))
            args, src = [*args, f"-I{src.parent}"], tmp
        rc, out = run([CLANG, *args, *(pb.EE_FLAGS if ee else ["-Xclang", "-disable-llvm-passes"]), "-S", "-emit-llvm", str(src), "-o", str(ll)])
        if rc:
            return rel, ("frontend", first_error(out)), ""
        try:
            text = ll.read_text(errors="replace")
            ll.write_text(for_arm(pb.to_x64(pb.ee_rewrite(text) if ee else text), obj))
        except (ValueError, KeyError) as e:
            return rel, ("ee-rewrite" if ee else "x32", str(e)[:300]), ""
        src_ir = ll
        if ee and bc:
            rc, out = run([LINK, str(ll), "--only-needed", "--internalize", str(bc), "-o", str(gbc)])
            if rc:
                return rel, ("ee-link", first_error(out)), ""
            src_ir = gbc
        rc, out = run([OPT, f"-load-pass-plugin={PLUGIN}", f"-passes={PIPE}", "-guestptr-nullbase", f"-guestptr-host={HOST}",
                       f"-guestptr-abs={ABS}", str(src_ir), "-o", str(gbc)])
        notes = "\n".join(l for l in out.splitlines() if l.startswith("guestptr: PROBLEM"))
        if rc:
            return rel, ("pass", first_error(out)), notes
        rc, out = run([LLC, "-O2", "-filetype=obj", str(gbc), "-o", str(obj)])
        if rc:
            return rel, ("backend", first_error(out)), notes
        return rel, None, notes
    finally:
        for f in (ll, gbc, tmp):
            if f is not None and f.exists():
                f.unlink()


def bucket(stage, msg):
    m = re.sub(r"^.*?error: ", "", msg)
    m = re.sub(r"'[^']*'", "'X'", m)
    m = re.sub(r"\b0x[0-9A-Fa-f]+\b|\b\d+\b", "N", m)
    return f"{stage}: {m[:120]}"


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    p.add_argument("--only", default="")
    p.add_argument("--force", action="store_true", help="redo every object (reusing the kept pre-step IR)")
    p.add_argument("--frontend", action="store_true", help="with --force: redo the frontend and rewrites too")
    p.add_argument("--runtime", action="store_true", help="the port's runtime sources (src/game/runtime) instead")
    args = p.parse_args()
    if args.runtime:
        srcs = sorted(s for s in (ROOT / "src" / "game" / "runtime").glob("*.c") if args.only in s.as_posix())
    else:
        srcs = sorted(s for s in pb.SRC.rglob("*") if s.suffix in (".c", ".cpp") and args.only in s.as_posix())
    global PASS_MTIME, FRONT_MTIME, RT_MTIME
    PASS_MTIME = _mtime(PLUGIN, HOST, ABS)
    # (this script's own front-end code, for_arm and localizing, isn't counted: use --force --frontend after changing it)
    FRONT_MTIME = _mtime(ROOT / "tools" / "port_build.py", ROOT / "tools" / "port_link.py")
    RT_MTIME = _mtime(*(ROOT / "src" / "game" / "runtime").glob("*.h"), *(ROOT / "src" / "game" / "include").rglob("*.h*"))  # any of the runtime's headers
    force = "frontend" if args.frontend else args.force
    one = compile_runtime if args.runtime else compile_one
    headers()  # (read once, before the threads ask for them)
    bc = pb.ee_inline_bitcode()  # ee_float.c's inline operations as x32 bitcode, as for the 64-bit build
    t0, done, results, problems = time.time(), 0, {}, {}
    with ThreadPoolExecutor(args.jobs) as pool:
        for rel, err, notes in pool.map(lambda s: one(s, force, bc), srcs):
            done += 1
            results[rel] = err
            if notes:
                problems[rel] = notes
            if done % 500 == 0:
                bad = sum(1 for v in results.values() if v)
                print(f"{done}/{len(srcs)} {time.time() - t0:.0f}s, {bad} failed", flush=True)
    fails = {k: v for k, v in results.items() if v}
    buckets = Counter(bucket(*v) for v in fails.values())
    kinds = Counter(l.split("PROBLEM ", 1)[1] for v in problems.values() for l in v.splitlines())
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / ("triage_runtime.json" if args.runtime else "triage.json")).write_text(json.dumps({"failed": fails, "problems": problems}, indent=1, sort_keys=True))
    print(f"{len(srcs) - len(fails)}/{len(srcs)} compiled in {time.time() - t0:.0f}s; {len(problems)} with pass problems")
    for b, n in buckets.most_common(25):
        print(f"{n:6d}  {b}")
    for b, n in kinds.most_common(10):
        print(f"{n:6d}  problem: {b}")


if __name__ == "__main__":
    main()
