#!/usr/bin/env python3
"""Regression test for the game's start: report 137, it closed (exit code 0xDEAD) some seconds after it was opened again.

The bug (to 0.10.12): ARCADEINFO_TUNED.dbt is an empty table, of which the game reads 488 bytes too many. The first files go to
the last megabyte of the game's heap, whose end was the end of the memory too, so with the sizes of some mods and settings
that table came to lie last, and reading past it crashed. The table itself: tests/tables. Here: whatever lies last has the
PS2's 32 KB behind it, below another program's memory too, and the report's steps work.

The journey: a new game to the title screen, Quit and yes, the game ends by itself; opened again on that card, to GT Mode's map.
  1. No mods.
  2. Z-tune, Spec II's image, Rygar Edition, an installed mod and a grid of 24, as in the report.
  3. That card again when all of those are gone.

Usage:
  python3 tests/regression/test_start_again.py -v
"""
from __future__ import annotations

import os
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from typing import Sequence

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

SAMPLE = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"
HEAP = 0x008744D0      # the game heap: its start, its end, its first block
PAST_HEAP = 0x8000     # as on the PS2, whose main thread's stack comes after it
HOLE = 0x01FE0000      # where Kaspersky has a block of its own in every new process


class StartAgain(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_start_again."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        shutil.copytree(SAMPLE, self.dir / "mods" / SAMPLE.name)
        (self.dir / "none").mkdir()
        self.card = self.dir / "card"
        self.card.mkdir()

    def memory_behind_the_heap(self, s: gtmode.GTModeSession) -> None:
        end = struct.unpack("<3I", s.c.read_mem(HEAP, 12))[1]
        try:
            s.c.read_mem(end, PAST_HEAP)
        except gtmode.gt4_auto.GT4AutoError as e:
            self.fail(f"the heap ends at {end:08X}, with no memory behind it: {e}")

    def start(self, name: str, variant: str, ini: Sequence[str], mods: bool, quit_it: bool) -> None:
        s = gtmode.GTModeSession.launch(f"start_again_{name}", variant, memcard=self.card, mods=self.dir / ("mods" if mods else "none"), ini=ini)
        failed = True
        try:
            s.boot_to_map(title=quit_it)
            self.memory_behind_the_heap(s)
            log = s.game_log()
            self.assertEqual(any("events: Longer Sundays/" in line for line in log), mods, "the installed mod's events")
            self.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II's content")
            self.assertEqual(any("rygar: Rygar Edition is on" in line for line in log), "rygar = true" in ini, "Rygar Edition")
            if quit_it:
                self.quit(s)
            else:
                s.look()
            s.save_card(self.card)
            failed = False
        finally:
            s.close(failed)

    def quit(self, s: gtmode.GTModeSession) -> None:
        """The title menu's Quit, and yes."""
        for _ in range(40):  # (the list's last, out of sight at first; drawn by the CPU, a game misses many presses)
            if s.focus(s.ui()) == "Quit":
                break
            s.press("down", settle=0.5)
        self.assertEqual(s.focus(s.ui()), "Quit")
        s.press("cross", settle=1.0)
        s.move_focus_to("Yes")
        if os.environ.get("GT4_TEST_HEADLESS") == "1":  # (Quit closes the window, and then there is none)
            s.press("cross", settle=1.0)
            s.c.quit()
        for _ in range(10):
            try:
                s.c.tap("cross", duration=0.08, wait=False)
            except (OSError, gtmode.gt4_auto.GT4AutoError):  # (it is gone)
                pass
            try:
                s.inst.proc.wait(timeout=5)
                break
            except subprocess.TimeoutExpired:
                pass
        self.assertEqual(s.inst.proc.poll(), 0, "the game ends by itself")

    def twice(self, name: str, variant: str, ini: Sequence[str] = (), mods: bool = False) -> None:
        self.start(f"{name}_1", variant, ini, mods, quit_it=True)
        self.start(f"{name}_2", variant, ini, mods, quit_it=False)

    def test_no_mods(self) -> None:
        self.twice("no_mods", "original")

    def test_mods_and_then_without(self) -> None:
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        self.twice("mods", "ztune_specii", ["rygar = true", "grid_cars = 24"], mods=True)
        self.start("mods_gone", "original", (), False, quit_it=False)

    def test_beside_another_programs_memory(self) -> None:
        """An antivirus' block in the heap: the heap goes around it, and stops as far below it."""
        s = gtmode.gt4_auto.GT4Instance.launch(speed=gtmode.SPEED, movie_cut=1.0, ini_extra=gtmode.variant_ini("original"), startup_timeout=60,
                                               extra_env={"GT4_SPECII_IMAGE": None, "GT4_TEST_HOLES": f"{HOLE:X}"})
        try:
            s.client.wait_for_ui(timeout=60)
            self.assertIn(f"heap: {HOLE:08X}-{HOLE + 0x10000:08X} fenced off", s.log_path.read_text(errors="replace"))
            fence = struct.unpack("<4I", s.client.read_mem(HOLE - PAST_HEAP - 0x10, 16))
            self.assertEqual(fence[1:], (HOLE + 0x10000, 0xFFFFFFFF, 0xFFFFFFFF), "the last block below it, in use")
        finally:
            s.close()


if __name__ == "__main__":
    unittest.main()
