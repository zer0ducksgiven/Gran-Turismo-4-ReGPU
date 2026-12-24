#!/usr/bin/env python3
"""Regression test: the launcher's garage is the garage of the save, taken from the game itself.

The launcher starts the game hidden with a copy of the memory card, goes Home, reads the career's figures and cuts the
garage and the menus' own pictures out of the page (launcher/GT4Launcher/Garage.cs). Each scenario makes a folder with
gt4pc.exe in it, as an installed one, and runs the launcher's --garage there:

  - a career under way (gtmode.existing_save_card()), on the original game and with Z-tune: its car, its credits and how
    many cars there are; the card itself unchanged; asked again, nothing to do;
  - no save: the empty garage, and no figures.

Usage:
  python3 tests/regression/test_launcher_garage.py -v
  GT4_LAUNCHER=<GT4Launcher> ...     # one already built (otherwise it is built here: needs .NET 10)
"""
from __future__ import annotations

import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import unittest
from pathlib import Path
from typing import Dict, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
import gt4_auto  # noqa: E402
import gt4_env  # noqa: E402

PIECES = ("card", "exit", "garage", "options", "wheel")


def launcher() -> Path:
    env = os.environ.get("GT4_LAUNCHER")
    if env:
        return Path(env)
    out = gtmode.ARTIFACTS / "_launcher"
    dotnet = gtmode.ROOT / "tools/dotnet/dotnet"
    cmd = str(dotnet) if dotnet.is_file() else shutil.which("dotnet")
    if not cmd:
        raise unittest.SkipTest("no .NET 10 here to build the launcher with (GT4_LAUNCHER=<GT4Launcher>)")
    rid = "win-x64" if os.name == "nt" else "linux-x64"
    subprocess.run([cmd, "build", str(gtmode.ROOT / "launcher/GT4Launcher"), "-c", "Release", "-r", rid, "--no-self-contained", "-o", str(out)],
                   check=True, stdout=subprocess.DEVNULL)
    return out / ("GT4Launcher.exe" if os.name == "nt" else "GT4Launcher")


def install(name: str, variant: str, card: Optional[Path]) -> Path:
    """A folder as the launcher installs one: the game, its settings, its memory card."""
    dest = gtmode.ARTIFACTS / name
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    exe = gt4_auto.find_default_exe()
    shutil.copy2(exe, dest / "gt4pc.exe")
    for beside in ("fonts", "openxr_loader.dll"):
        src = exe.parent / beside
        if src.is_dir():
            shutil.copytree(src, dest / beside)
        elif src.is_file():
            shutil.copy2(src, dest / beside)
    compiler = gt4_env.d3dcompiler()
    if compiler:
        shutil.copy2(compiler, dest / "d3dcompiler_47.dll")
    (dest / "gt4.ini").write_text("\n".join(["settings_version = 4", "profile = enhanced", f"disc = {gt4_auto.find_default_disc()}", *gtmode.variant_ini(variant), ""]))
    if card:
        shutil.copytree(card, dest / "memcard/port0")
    return dest


def run(folder: Path, **more: str) -> str:
    root = str(gtmode.ROOT / "tools/dotnet")
    env = {**os.environ, "GT4_LAUNCHER_EXE": str(folder / "gt4pc.exe"), "GT4_GARAGE_KEEP": str(folder), "GT4_AUDIO": "0", **more}
    if Path(root).is_dir():
        env.setdefault("DOTNET_ROOT", root)
    r = subprocess.run([str(launcher()), "--garage"], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=200)
    assert r.returncode == 0, r.stdout
    return r.stdout.strip().splitlines()[-1]


def size(png: Path) -> Tuple[int, int]:
    return struct.unpack(">II", png.read_bytes()[16:24])  # type: ignore[return-value]


def digest(folder: Path) -> Dict[str, str]:
    return {str(f.relative_to(folder)): hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(folder.rglob("*")) if f.is_file()}


class LauncherGarage(unittest.TestCase):
    def pictures(self, folder: Path) -> None:
        for name in PIECES:
            png = folder / "launcher_cache/art" / f"{name}.png"
            self.assertTrue(png.is_file(), f"no picture of {name}")
            self.assertGreater(png.stat().st_size, 3000, f"the picture of {name} looks empty")

    def career(self, variant: str) -> None:
        folder = install(f"launcher_garage_{variant}", variant, gtmode.existing_save_card())
        before = digest(folder / "memcard")
        self.assertEqual(run(folder), "made")
        self.assertEqual(digest(folder / "memcard"), before, "the player's card was changed")
        kept = list((folder / "launcher_cache/garage").glob("*.json"))
        self.assertEqual(len(kept), 1)
        words = json.loads(kept[0].read_text())["Words"]
        self.assertEqual(words.get("cars"), "1", words)
        self.assertRegex(words.get("money", ""), r"^[\d,]+$")
        self.assertRegex(words.get("car", ""), r"\w.* '\d\d$")
        self.assertRegex(words.get("power", ""), r"^\d+HP$")
        self.assertRegex(words.get("complete", ""), r"%$")
        self.assertRegex(words.get("colour", ""), r"^#[0-9a-f]{6}$")
        # what only Z-tune writes over the car: read there, and not made up on the original game
        self.assertEqual({"weight", "sale"} & set(words), {"weight", "sale"} if variant == "ztune" else set(), words)
        picture = kept[0].with_suffix(".png")
        self.assertGreater(size(picture)[0], 1300)
        self.assertGreater(picture.stat().st_size, 100_000, "the garage's picture looks empty")
        self.pictures(folder)
        self.assertEqual(run(folder), "nothing to do", "made again though the save is the same")

    def test_original_existing_save(self) -> None:
        self.career("original")

    def test_ztune_existing_save(self) -> None:
        self.career("ztune")

    def test_ztune_new_save(self) -> None:
        folder = install("launcher_garage_new", "ztune", None)
        # (the driver's first letter pressed too early to count, as happens on a busy computer: it is pressed again)
        self.assertEqual(run(folder, GT4_GARAGE_LOST="1"), "made")
        self.assertTrue((folder / "launcher_cache/garage/empty.png").is_file(), "no empty garage")
        words = json.loads((folder / "launcher_cache/garage/empty.json").read_text())["Words"]
        self.assertNotIn("car", words)
        self.pictures(folder)
        self.assertFalse(any((folder / "memcard").rglob("BASCUS*")) if (folder / "memcard").is_dir() else False, "a career was made on the player's card")


if __name__ == "__main__":
    unittest.main()
