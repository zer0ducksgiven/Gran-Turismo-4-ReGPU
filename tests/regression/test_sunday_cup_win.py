#!/usr/bin/env python3
"""Regression test for 0.9.2: win the Sunday Cup's first race, and its prize screen loads.

The 0.9.2 bug: with Z-tune on, the hidden cars' paint table (VARIATIONamerican) was written unpacked, 84 KB
more of the game's heap for good. After the Sunday Cup's first race the prize screen could not get memory
for its model (199,742 bytes asked, 175 KB the largest free block) and the loading screen stayed up for
ever (func_00578CF0). Fixed in src/hal/vspec.cpp (PackTable packs list tables too).

Only a win shows it: a win's prize screen shows the gold trophy, the bigger model (6th place's key ring
still loaded on 0.9.1). So this is test_sunday_cup.py's journey with the opponents held on the grid (the
automation's car control: brakes on) while the B-spec driver takes the player's car round; the menus are
played as ever.
On 0.9.1 the Z-tune rows fail with "the prize screen never finished loading" and the game heap's state.

Usage:
  python3 tests/regression/test_sunday_cup_win.py -v
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from test_sunday_cup import sunday_cup_scenario  # noqa: E402


class SundayCupWinRegression(unittest.TestCase):
    """Used car → win Sunday Cup race 1 → the prize screen loads → GT Mode map, on each game and save."""

    def test_original_new_save(self) -> None:
        sunday_cup_scenario(self, "original", "new", win=True)

    def test_original_existing_save(self) -> None:
        sunday_cup_scenario(self, "original", "existing", win=True)

    def test_ztune_new_save(self) -> None:
        sunday_cup_scenario(self, "ztune", "new", win=True)

    def test_ztune_existing_save(self) -> None:
        sunday_cup_scenario(self, "ztune", "existing", win=True)

    def test_ztune_specii_new_save(self) -> None:
        sunday_cup_scenario(self, "ztune_specii", "new", win=True)

    def test_ztune_specii_existing_save(self) -> None:
        sunday_cup_scenario(self, "ztune_specii", "existing", win=True)


if __name__ == "__main__":
    unittest.main(verbosity=2)
