#!/usr/bin/env python3
"""The last build took every override of ours: a source that does not compile is left out without an error (the function falls back
to its recompiled code, or an old object), and a float in another place than the definition's lands in the wrong register.

  python3 tests/rygar/check_build.py
"""
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
triage = json.loads((ROOT / "build/game/triage.json").read_text())
overrides = ROOT / "src/game/override"
KNOWN = {"func_0054D070", "func_005AB038", "func_005ACFC0", "func_005F89C0", "func_00614068", "func_00614D10", "func_00615DD8", "func_00616150"}  # the port's own, native elsewhere
bad = [f"does not compile: {f}" for f in triage["failures"] if (overrides / f).exists() and Path(f).stem not in KNOWN]
bad += [f"a PS2 instruction left in it (the import rewrites only the decomp's own sources): {f.relative_to(overrides)}"
        for f in overrides.rglob("*.c*") if re.search(r'__asm__\s*(?:volatile\s*)?\("\s*(?:sqrt|rsqrt|min|max|abs)\.s', f.read_text(errors="replace"))]
order = subprocess.run([sys.executable, str(ROOT / "tools/check_float_order.py")], capture_output=True, text=True).stdout.splitlines()
bad += order[1:]
print("\n".join(bad) or f"{len(list(overrides.rglob('*.c*')))} overrides, all in the build")
sys.exit(bool(bad))
