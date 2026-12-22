#!/usr/bin/env python3
"""Regression test: buy a used car, race the Sunday Cup's first race, see the prize screen, back to the map.

Each scenario boots its own gt4pc.exe and plays GT Mode with the pad (tests/regression/gtmode.py):

  1. on the GT Mode map, the Japanese used car lot (UsedCarAsia): buy the first car the credits allow and
     get in it (every car may enter the Sunday Cup: "All cars permitted");
  2. the Beginner Hall's Sunday Cup: its info dialog, its first race, Entry, Start;
  3. the race, fast-forwarded with the B-spec driver at the wheel, to the prize screen;
  4. OK, Exit, and back out to the GT Mode map.

It runs on the six combinations of game and save (tests/regression/README.md):

  original      / ztune        / ztune_specii   (vspec = false; vspec = true; vspec with a Spec II image)
  x new save (an empty memory card: GT4's game data is created on the way in)
  x existing save (a card with GT Mode already under way; see gtmode.existing_save_card())

Bugs it has caught: used car lots crashed on every visit on the 64-bit build (0.9.1, func_00440FB8); the
Sunday Cup's info dialog crashed the automated game (the UI hook in func_00231508, fixed with these tests).
test_sunday_cup_win.py is this journey with a win (0.9.2).

Usage:
  python3 tests/regression/test_sunday_cup.py -v                       # all six
  python3 tests/regression/test_sunday_cup.py -v -k ztune_new          # one
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402


def sunday_cup_scenario(test: unittest.TestCase, variant: str, save: str, win: bool = False) -> None:
    """The journey on one game and save. win: the opponents are held so the player wins race 1."""
    if variant == "ztune_specii" and gtmode.specii_image() is None:
        test.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
    card = gtmode.existing_save_card() if save == "existing" else None
    name = f"sunday_cup{'_win' if win else ''}_{variant}_{save}_save"
    s = gtmode.GTModeSession.launch(name, variant, memcard=card)
    failed = True
    try:
        s.boot_to_map()
        s.buy_used_car()
        s.back_to_map()
        s.enter_sunday_cup()
        car = s.run_race(win=win)
        # The player's car (entrant 0) went past the finish line on its last lap.
        test.assertGreater(car.get("lap", 0), car["total_laps"], f"the player's car did not finish the race: {car}")
        if win:
            test.assertEqual(car.get("rank"), 1, f"the player did not win: {car}")
        shot = s.prize_screen()
        s.leave_event_to_map()
        events = s.events()
        test.assertTrue(any(e.startswith("race: over") for e in events), f"no 'race: over' event: {events}")
        test.assertTrue(any(e == "page: PrizeRoot" for e in events), f"no prize screen in {events}")
        if shot.is_file():
            test.assertGreater(shot.stat().st_size, 5000, "the prize screen's screenshot looks empty")
        # The game that ran was the one asked for, by what it showed and logged, not by its gt4.ini:
        # Z-tune gives an event's info dialog a Garage button beside Cancel and OK.
        ztune = "Garage" in s.info_dialog_widgets
        test.assertEqual(ztune, variant != "original",
                         f"Z-tune {'on' if ztune else 'off'} in a {variant} run (dialog: {sorted(s.info_dialog_widgets)})")
        specii = gtmode.specii_was_read(s)
        test.assertEqual(specii, variant == "ztune_specii",
                         f"Spec II content {'read' if specii else 'not read'} in a {variant} run")
        failed = False
    finally:
        s.close(failed)
        if failed:
            print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)


class SundayCupRegression(unittest.TestCase):
    """Used car → Sunday Cup race 1 → prize screen → GT Mode map, on each game and save."""

    def test_original_new_save(self) -> None:
        sunday_cup_scenario(self, "original", "new")

    def test_original_existing_save(self) -> None:
        sunday_cup_scenario(self, "original", "existing")

    def test_ztune_new_save(self) -> None:
        sunday_cup_scenario(self, "ztune", "new")

    def test_ztune_existing_save(self) -> None:
        sunday_cup_scenario(self, "ztune", "existing")

    def test_ztune_specii_new_save(self) -> None:
        sunday_cup_scenario(self, "ztune_specii", "new")

    def test_ztune_specii_existing_save(self) -> None:
        sunday_cup_scenario(self, "ztune_specii", "existing")


if __name__ == "__main__":
    unittest.main(verbosity=2)
