#!/usr/bin/env python3
"""Regression test for 0.9.1: the used car lots, and the Quick Menu before and after the first car.

The 0.9.1 bugs:
  - Used car lots: every visit crashed the 64-bit build in getRow_2. Working out a used car's mileage from
    its model year, func_00440FB8 passed only the low half of the car's 64-bit database id (`long` is 32
    bits on Windows), with the spec's address as the table.
  - Quick Menu (Z-tune, Select on GT Mode's pages; reports issue 80): before the first car the riding car
    is an empty car, its maker's name null, and Select crashed in strcmp (MCarGarage__getTunerList).
    Fixed: the Dealer button then says "Please get in a car.".

The journey, on each game and save:
  1. Select on the map: Z-tune's Quick Menu opens (the original game has none: Select changes nothing).
     Its Dealer button: "Please get in a car." on a new save; the riding car's maker's dealer on an
     existing one. Back to the map.
  2. The three used car lots (America, Europe, Japan): each one's list and its first car's page.
  3. Buy a used car (the Japanese lot) and get in it.
  4. Z-tune: Select again; Dealer now opens the new car's maker's dealer. Back to the map.

Usage:
  python3 tests/regression/test_used_cars_and_quick_menu.py -v
"""
from __future__ import annotations

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

LOTS = ("UsedCarUSA", "UsedCarEU", "UsedCarAsia")


def used_cars_and_quick_menu_scenario(test: unittest.TestCase, variant: str, save: str) -> None:
    if variant == "ztune_specii" and gtmode.specii_image() is None:
        test.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
    card = gtmode.existing_save_card() if save == "existing" else None
    s = gtmode.GTModeSession.launch(f"used_cars_quick_menu_{variant}_{save}_save", variant, memcard=card)
    failed = True
    try:
        s.boot_to_map()

        # 1. The Quick Menu before buying (a new save has no car yet; the existing one rides a Honda).
        quick_menu = s.open_quick_menu()
        test.assertEqual(quick_menu, variant != "original",
                         f"Quick Menu {'opened' if quick_menu else 'did not open'} on Select in a {variant} run")
        if quick_menu:
            got = s.quick_menu_dealer()
            test.assertEqual(got, "no car" if save == "new" else "dealer", "the Quick Menu's Dealer button")
            if got == "dealer":
                s.back_to_map()
            else:
                s.close_quick_menu()

        # 2. Every used car lot, and a car's page in each.
        for lot in LOTS:
            s.visit_used_car_lot(lot)

        # 3. A car of our own.
        s.buy_used_car()
        s.back_to_map()

        # 4. The Quick Menu with a car.
        if quick_menu:
            test.assertTrue(s.open_quick_menu(), "the Quick Menu did not open with a car")
            test.assertEqual(s.quick_menu_dealer(), "dealer", "the Quick Menu's Dealer button with a car")
            s.back_to_map()

        specii = gtmode.specii_was_read(s)
        test.assertEqual(specii, variant == "ztune_specii",
                         f"Spec II content {'read' if specii else 'not read'} in a {variant} run")
        failed = False
    finally:
        s.close(failed)
        if failed:
            print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)


class UsedCarsAndQuickMenuRegression(unittest.TestCase):
    """Quick Menu without a car → the three used car lots → buy → Quick Menu with a car."""

    def test_original_new_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "original", "new")

    def test_original_existing_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "original", "existing")

    def test_ztune_new_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "ztune", "new")

    def test_ztune_existing_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "ztune", "existing")

    def test_ztune_specii_new_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "ztune_specii", "new")

    def test_ztune_specii_existing_save(self) -> None:
        used_cars_and_quick_menu_scenario(self, "ztune_specii", "existing")


if __name__ == "__main__":
    unittest.main(verbosity=2)
