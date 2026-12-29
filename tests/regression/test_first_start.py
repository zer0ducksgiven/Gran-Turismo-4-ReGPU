#!/usr/bin/env python3
"""Regression test for the memory below 2 GB, which the game's threads need for their stacks, as the game starts.

The bug (to 0.11.3, on Linux): Proton hands out addresses from the bottom up, so the renderer's memory, vkd3d's and the shader
compiler's went where only game code has to be. At the end of the start 4 to 11 MB of 1.6 GB were left, three threads found no
room, and a page opened then could be left without its thread: the game stood still, and nothing said why.

The journey: a game that has no shaders kept from before (as after an update; it takes the most memory), to GT Mode's map and
into the used car lot, looking at the room below 2 GB all the way.
  1. No mods.
  2. Z-tune, Spec II's image, Rygar Edition, an installed mod and a grid of 24.
  3. That card again when all of those are gone.
And a game with no room there at all: it stops and says so.

Usage:
  python3 tests/regression/test_first_start.py -v
"""
from __future__ import annotations

import contextlib
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from typing import List, Optional, Sequence
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

SAMPLE = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"
ROOM = 768  # MB below 2 GB that the game keeps at the least (1.6 GB are free before it starts)


class Room:
    """What is left below 2 GB, asked for on a connection of its own while the test plays."""

    def __init__(self, port: int):
        self.least: Optional[int] = None
        self.stopped = threading.Event()
        self.client = gtmode.gt4_auto.GT4Client(port=port)
        self.client.connect(timeout=10)
        self.thread = threading.Thread(target=self.watch, daemon=True)
        self.thread.start()

    def watch(self) -> None:
        while not self.stopped.wait(0.2):
            try:
                free = self.client.get_perf_stats().get("low_free_mb")
            except (OSError, gtmode.gt4_auto.GT4AutoError):
                return
            if free is not None:
                self.least = free if self.least is None else min(self.least, free)

    def stop(self) -> None:
        self.stopped.set()
        self.thread.join(10)
        self.client.close()


class FirstStart(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_first_start."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        shutil.copytree(SAMPLE, self.dir / "mods" / SAMPLE.name)
        (self.dir / "none").mkdir()
        self.card = self.dir / "card"
        self.card.mkdir()

    def start(self, name: str, variant: str, ini: Sequence[str] = (), mods: bool = False) -> None:
        # (without Rygar Edition's tips, one of which opens over the used car lot)
        with mock.patch.object(gtmode.gt4_auto.gt4_env, "shader_cache", lambda: None), mock.patch.dict(os.environ, {"GT4_RYGAR_TIPS": "0"}):
            s = gtmode.GTModeSession.launch(f"first_start_{name}", variant, memcard=self.card, mods=self.dir / ("mods" if mods else "none"), ini=ini)
        failed, room = True, None
        try:
            room = Room(s.c.port)
            s.boot_to_map()
            s.open_map_icon("UsedCarAsia", "UsedCarRoot")
            room.stop()
            log = s.inst.log_path.read_text(errors="replace")
            self.assertIn("no shader cache yet", log, "a start without shaders kept from before")
            self.assertEqual("events: Longer Sundays/" in log, mods, "the installed mod's events")
            self.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II's content")
            self.assertEqual("rygar: Rygar Edition is on" in log, "rygar = true" in ini, "Rygar Edition")
            self.assertEqual(self.no_room(log), [], "threads without room for their stack")
            self.assertIsNotNone(room.least, "the room below 2 GB, from the game")
            self.assertGreater(room.least, ROOM, "MB left below 2 GB")
            s.save_card(self.card)
            failed = False
        finally:
            if room:
                room.stop()
            s.close(failed)

    @staticmethod
    def no_room(log: str) -> List[str]:
        return [line for line in log.splitlines() if "no thread with a stack below 2 GB" in line]

    def test_no_mods(self) -> None:
        self.start("no_mods", "original")

    def test_mods_and_then_without(self) -> None:
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        self.start("mods", "ztune_specii", ["rygar = true", "grid_cars = 24"], mods=True)
        self.start("mods_gone", "original")

    def test_no_room_is_said(self) -> None:
        """With 8 MB the main thread can't be started, whose stack is 16; with 48 it is one that the game starts itself."""
        for left, whose in ((8, "main"), (48, "the game's own")):
            with self.subTest(left=left):
                inst = gtmode.gt4_auto.GT4Instance
                log = ""
                try:
                    g = inst.launch(speed=gtmode.SPEED, headless=True, movie_cut=1.0, ini_extra=gtmode.variant_ini("original"), startup_timeout=40,
                                    extra_env={"GT4_SPECII_IMAGE": None, "GT4_TEST_LOW_LEFT": str(left)}, keep_dir=True)
                except gtmode.gt4_auto.GT4AutoError as e:  # (it ended before it answered)
                    log = str(e)
                else:
                    try:
                        with contextlib.suppress(subprocess.TimeoutExpired):
                            g.proc.wait(timeout=40)
                        self.assertEqual(g.proc.poll(), 1, "the game stops")
                        log = g.log_path.read_text(errors="replace")
                    finally:
                        g.close()
                        shutil.rmtree(g.work_dir, ignore_errors=True)
                self.assertIn(f"FATAL: no memory for a thread the game needs ({whose})", log)


if __name__ == "__main__":
    unittest.main()
