"""Add the class tables (__ZTV<n><Class>) the Mac link reports undefined to abs_syms.txt, as the
Windows link does (tools/port_link.py vtable_address: the game's vtable - 8, the Itanium address
point). Prints the game sources that use them, to rebuild with build_game.py --only."""
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
from port_link import vtable_address  # noqa: E402

ABS = ROOT / "tools" / "macos" / "abs_syms.txt"
named = {}
for line in ABS.read_text().splitlines():  # the game's named data (HFrame__vtable ...), as the Windows link sees it
    p = line.split()
    if len(p) == 2 and not p[0].startswith("_"):
        named[p[0]] = (int(p[1], 16), "data")
have = {l.split()[0] for l in ABS.read_text().splitlines() if l.strip()}
undef = []
for line in (ROOT / "build" / "host_macos" / "undefined.txt").read_text().splitlines():
    m = re.match(r"vtable for (\w+)$", line.strip())  # (ld prints names demangled)
    undef.append(f"__ZTV{len(m.group(1))}{m.group(1)}" if m else line.strip())
need = sorted({s for s in undef if s.startswith("__ZTV") and s not in have})
added = []
for sym in need:
    vt = vtable_address(sym, named)
    if vt is None:
        print("no address for", sym)
        continue
    added += [f"{sym} {vt - 8:08X}", f"{sym[1:]} {vt - 8:08X}"]
if added:
    with ABS.open("a") as f:
        f.write("\n".join(added) + "\n")
print(f"{len(added) // 2} class tables added")
obj = ROOT / "build" / "game" / "macos" / "obj"
users = set()
nm = "/opt/homebrew/opt/llvm/bin/llvm-nm"
for o in obj.rglob("*.o"):
    out = subprocess.run([nm, "-u", str(o)], capture_output=True, text=True).stdout
    if any(s in out for s in need):
        users.add(str(o.relative_to(obj))[:-2])
print("\n".join(sorted(users)))
