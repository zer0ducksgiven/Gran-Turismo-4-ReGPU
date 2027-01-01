#!/usr/bin/env python3
"""Regression test: the launcher's garage is the garage of the save, taken from the game itself.

The launcher starts the game hidden with a copy of the memory card, goes Home, reads the career's figures and cuts the
garage out of the page (launcher/GT4Launcher/Garage.cs). Each scenario makes a folder with
gt4pc.exe in it, as an installed one, and runs the launcher's --garage there:

  - a career under way (gtmode.existing_save_card()), on the original game and with Z-tune: its car, its credits and how
    many cars there are; the card itself unchanged; asked again, nothing to do;
  - no save: the empty garage, and no figures;
  - the graphics driver was reset a moment ago, and the game started now stands still (it is stopped here): it is ended,
    and another one makes the garage, instead of three minutes of "Opening the garage" and nothing.

Usage:
  python3 tests/regression/test_launcher_garage.py -v
  GT4_LAUNCHER=<GT4Launcher> ...     # one already built (otherwise it is built here: needs .NET 10)
"""
from __future__ import annotations

import atexit
import functools
import hashlib
import json
import os
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import threading
import time
import unittest
import uuid
from pathlib import Path
from typing import IO, Dict, List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
import gt4_auto  # noqa: E402
import gt4_env  # noqa: E402
import gt4_games  # noqa: E402


@functools.lru_cache(None)
def launcher() -> Path:
    env = os.environ.get("GT4_LAUNCHER")
    if env:
        return Path(env)
    made = Path(tempfile.mkdtemp(prefix="gt4_launcher_"))  # (one of our own: tools/dev test runs these tests side by side)
    atexit.register(shutil.rmtree, made, ignore_errors=True)
    out = made / "out"
    dotnet = gtmode.ROOT / "tools/dotnet/dotnet"
    cmd = str(dotnet) if dotnet.is_file() else shutil.which("dotnet")
    if not cmd:
        raise unittest.SkipTest("no .NET 10 here to build the launcher with (GT4_LAUNCHER=<GT4Launcher>)")
    rid = "win-x64" if os.name == "nt" else "linux-x64"
    subprocess.run([cmd, "build", str(gtmode.ROOT / "launcher/GT4Launcher"), "-c", "Release", "-r", rid, "--no-self-contained", "--artifacts-path", str(made / "obj"), "-o", str(out)],
                   check=True, stdout=subprocess.DEVNULL)
    return out / ("GT4Launcher.exe" if os.name == "nt" else "GT4Launcher")


def install(name: str, variant: str, card: Optional[Path]) -> Path:
    """A folder as the launcher installs one: the game, its settings, its memory card."""
    dest = gtmode.ARTIFACTS / name
    shutil.rmtree(dest, ignore_errors=True)
    dest.mkdir(parents=True)
    exe = gt4_auto.find_default_exe()
    shutil.copy2(exe, dest / "gt4pc.exe")
    gt4_env.copy_folders(exe, dest)
    if (exe.parent / "openxr_loader.dll").is_file():
        shutil.copy2(exe.parent / "openxr_loader.dll", dest)
    compiler = gt4_env.d3dcompiler()
    if compiler:
        shutil.copy2(compiler, dest / "d3dcompiler_47.dll")
    (dest / "gt4.ini").write_text("\n".join(["settings_version = 4", "profile = enhanced", f"disc = {gt4_auto.find_default_disc()}", *gtmode.variant_ini(variant), ""]))
    if card:
        shutil.copytree(card, dest / "memcard/port0")
    return dest


def one_at_a_time() -> IO[str]:
    """Waits until no other of these runs is under way on this computer, until the file is closed: a launcher that is
    done ends every game that was started with --garage (Game.EndStray)."""
    f = open(gt4_games.state(make=True) / "launcher_garage", "a+")
    while True:
        try:
            gt4_games._lock(f)
            return f
        except OSError:
            time.sleep(0.5)


def run(folder: Path, **more: str) -> str:
    root = str(gtmode.ROOT / "tools/dotnet")
    env = {**os.environ, "GT4_LAUNCHER_EXE": str(folder / "gt4pc.exe"), "GT4_GARAGE_KEEP": str(folder), "GT4_AUDIO": "0", **more}
    env.pop("GT4_SPECII_IMAGE", None)  # exercise the launcher settings, even under tools/dev test
    if Path(root).is_dir():
        env.setdefault("DOTNET_ROOT", root)
    # the launcher opens the game, not gt4_auto: it has a place, a watcher and the tests' own Wine folder all the same
    env.setdefault("GT4_COMPATDATA", str(gtmode.ROOT / "build/test-compatdata"))
    record = {"run": uuid.uuid4().hex[:12]}
    env["GT4_TEST_RUN"] = record["run"]
    exe = launcher()
    alone = one_at_a_time()
    place = gt4_games.Place()
    try:
        p = subprocess.Popen([str(exe), "--garage"], env=env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True,
                             creationflags=subprocess.CREATE_NO_WINDOW if gt4_env.WINDOWS else 0)
        try:
            record = gt4_games.opened(record["run"], p, "gt4pc.exe", gtmode.ROOT, "test_launcher_garage", folder)
            out, _ = p.communicate(timeout=200)
        finally:
            if "pid" in record:
                gt4_games.kill(record)  # (what is left of the game, when it didn't end by itself)
            if p.poll() is None:
                p.kill()
                p.wait()
            gt4_games.forget(record["run"])
    finally:
        place.release()
        alone.close()
    assert p.returncode == 0, out + (gt4_games.fault() or "")
    return out.strip().splitlines()[-1]


def freeze_first(folder: Path, frozen: List[int]) -> None:
    """Linux: stops the first game the launcher starts in the folder, as one stands that waits for a driver being reset."""
    until = time.monotonic() + 60
    while not frozen and time.monotonic() < until:
        for d in Path("/proc").glob("[0-9]*"):
            try:
                args = (d / "cmdline").read_bytes().decode(errors="ignore").split("\0")
            except OSError:
                continue
            if args[0].endswith("\\gt4pc.exe") and f"{folder.name}\\" in args[0] and "--garage" in args:
                os.kill(int(d.name), signal.SIGSTOP)
                frozen.append(int(d.name))
                break
        time.sleep(0.02)


def size(png: Path) -> Tuple[int, int]:
    return struct.unpack(">II", png.read_bytes()[16:24])  # type: ignore[return-value]


def digest(folder: Path) -> Dict[str, str]:
    return {str(f.relative_to(folder)): hashlib.sha256(f.read_bytes()).hexdigest() for f in sorted(folder.rglob("*")) if f.is_file()}


class LauncherGarage(unittest.TestCase):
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
        self.assertEqual(run(folder), "nothing to do", "made again though the save is the same")

    def test_original_existing_save(self) -> None:
        self.career("original")

    def test_ztune_existing_save(self) -> None:
        self.career("ztune")

    def test_existing_save_specii_paints(self) -> None:
        image = gtmode.specii_image()
        if image is None:
            self.skipTest("no Spec II image")
        folder = install("launcher_garage_paints", "ztune", gtmode.existing_save_card())
        before = digest(folder / "memcard")
        ini = folder / "gt4.ini"
        settings = ini.read_text() + "rygar = true\n"
        log = folder / "gt4.log"
        # Only the image changes. Its extra paints need the matching menu models, even for stock cars.
        ini.write_text(settings.replace("specii_image =", f"specii_image = {image}"))
        self.assertEqual(run(folder), "made")
        self.assertTrue("more paints for" in log.read_text(errors="replace"), "Spec II paints missing from the snapshot")
        self.assertEqual(run(folder), "nothing to do")
        ini.write_text(settings)
        log.unlink()
        self.assertEqual(run(folder), "made")
        self.assertFalse("more paints for" in log.read_text(errors="replace"), "snapshot still uses Spec II paints")
        self.assertEqual(digest(folder / "memcard"), before)

    def test_ztune_new_save(self) -> None:
        folder = install("launcher_garage_new", "ztune", None)
        # (the driver's first letter pressed too early to count, as happens on a busy computer: it is pressed again)
        self.assertEqual(run(folder, GT4_GARAGE_LOST="1"), "made")
        self.assertTrue((folder / "launcher_cache/garage/empty.png").is_file(), "no empty garage")
        words = json.loads((folder / "launcher_cache/garage/empty.json").read_text())["Words"]
        self.assertNotIn("car", words)
        self.assertFalse(any((folder / "memcard").rglob("BASCUS*")) if (folder / "memcard").is_dir() else False, "a career was made on the player's card")

    @unittest.skipIf(gt4_env.WINDOWS, "a process can't be stopped from here on Windows")
    def test_after_a_driver_reset(self) -> None:
        folder = install("launcher_garage_reset", "original", gtmode.existing_save_card())
        (folder / "gt4_gpu_hang").touch()  # (the game's own mark: src/host/presenter.cpp, MarkHang)
        frozen: List[int] = []
        watch = threading.Thread(target=freeze_first, args=(folder, frozen))
        watch.start()
        try:
            said = run(folder)
        finally:
            watch.join()
        self.assertEqual(len(frozen), 1, "no game was stopped, so this tested nothing")
        self.assertEqual(said, "made", "the launcher waited for a game that stands still")
        self.assertEqual((folder / "launcher.log").read_text().count("started again"), 1)
        self.assertFalse(Path(f"/proc/{frozen[0]}").exists(), "the game that stood still is still there")


if __name__ == "__main__":
    unittest.main()
