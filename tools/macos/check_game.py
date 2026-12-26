#!/usr/bin/env python3
"""Is the game code in WSL (tools/macos/build_wsl.sh) whole and this checkout's? For release_mac.sh; run on the PC.
A source that doesn't compile keeps its older object, which would link and ship without a word: so every source Windows
could compile must have compiled for the Mac, and no object may be left from a source that is gone."""
import json
import subprocess
import sys
from pathlib import Path

GAME = Path(__file__).resolve().parents[2] / "build/game"
wsl = lambda c: subprocess.run(["wsl.exe", "-e", "bash", "-c", "cd ~/gt4mac/repo/build/game/macos && " + c], capture_output=True, text=True, check=True).stdout
windows = json.loads((GAME / "triage.json").read_text())["failures"]
windows = {f if isinstance(f, str) else f.get("file") or f.get("src") for f in windows}
bad = sorted(set(json.loads(wsl("cat triage.json"))["failed"]) - windows) + sorted(json.loads(wsl("cat triage_runtime.json"))["failed"])
sources = {p.relative_to(GAME / "src").with_suffix("").as_posix() for p in (GAME / "src").rglob("*") if p.suffix in (".c", ".cpp")}
objects = {o[2:-2] for o in wsl("cd obj && find . -name '*.o'").split()}
gone = sorted(objects - sources)
if bad:
    print("check_game: compiled on Windows, not for the Mac:", *bad[:20], sep="\n  ")
if gone:
    print("check_game: objects whose source is gone (delete them in WSL and on the Mac):", *gone[:20], sep="\n  ")
print(f"check_game: {len(objects)} objects, {len(sources)} sources")
sys.exit(bool(bad or gone))
