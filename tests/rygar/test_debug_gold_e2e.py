#!/usr/bin/env python3
"""End-to-end tests for the F8 Debug Panel gold cheats (single race, championship, whole event,
single license test, whole license), verifying immediate credits and prizes (prize cars & license
certificates) in all three ways:
  1. No mods (original game, debug_panel = true)
  2. With mods (Z-tune + Rygar Edition, debug_panel = true)
  3. Mods that are gone (save created with mods + gold cheats, loaded without mods and debug_panel = false)

Usage:
  python3 tests/rygar/test_debug_gold_e2e.py -v
"""
from __future__ import annotations

import shutil
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gtmode, saved  # noqa: E402

# Button indices in src/hal/debug_panel.cpp
BTN_GOLD_RACE = 10
BTN_GOLD_CHAMP = 11
BTN_GOLD_EVENT = 12
BTN_GOLD_LICENSE_TEST = 13
BTN_GOLD_LICENSE_ALL = 14


def press_debug(s: Career, button: int) -> dict:
    return s.c.call("debug_panel", button=button)


def debug_state(s: Career, toggle: bool = False) -> dict:
    return s.c.call("debug_panel", toggle=True) if toggle else s.c.call("debug_panel")


def garage_cars(s: Career) -> int:
    """Open Home -> Garage, read car count, and return to the GT Mode world map."""
    s.open_map_icon("Home", "HomeRoot")
    s.move_focus_to("Garage")
    s.press("cross", settle=0.5)
    s.wait_for(lambda ui: s.page(ui) == "GarageRoot" and any(w["name"] == "cars" for w in ui["words"]), "GarageRoot", 30)
    cars_word = next(w["words"].strip() for w in s.ui()["words"] if w["name"] == "cars")
    count = int(cars_word.split(" ")[0].split("/")[-1])
    s.back_to_map()
    return count


def collect_presents(s: Career, return_page: str, timeout: float = 35.0) -> int:
    """Wait for PresentRoot to appear and step through every awarded prize (car or license)
    until the game returns to return_page. Returns how many PresentRoot screens were accepted."""
    s.wait_for(lambda ui: s.page(ui) == "PresentRoot", "PresentRoot after gold cheat", 20)
    accepted = 0
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        ui = s.ui()
        page = s.page(ui)
        if page == return_page:
            return accepted
        if page == "PresentRoot":
            s.press("cross", settle=0.45)
            accepted += 1
        else:
            time.sleep(0.15)
    raise AssertionError(f"Did not return to {return_page} from PresentRoot (at {s.page(s.ui())})")


def wait_note_result(s: Career, timeout: float = 10.0) -> str:
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        note = debug_state(s).get("note", "")
        if note and note != "Applying...":
            return note
        time.sleep(0.05)
    return debug_state(s).get("note", "")


class TestDebugGoldNoMods(unittest.TestCase):
    """All 5 cursor gold cheats on vanilla GT4 (no mods: vspec=false, rygar=false)."""

    def test_all_five_gold_cheats_no_mods(self) -> None:
        s = Career.start("debug_gold_nomods", variant="original", ini=("debug_panel = true",), card=saved())
        failed = True
        try:
            s.boot_to_map()
            st = debug_state(s)
            self.assertTrue(st["enabled"], st)
            self.assertEqual(len(st["labels"]), 16, st)
            self.assertIn("Gold race (cursor)", st["labels"])
            self.assertIn("Gold championship (cursor)", st["labels"])
            self.assertIn("Gold event (cursor)", st["labels"])
            self.assertIn("Gold license test (cursor)", st["labels"])
            self.assertIn("Gold whole license (cursor)", st["labels"])

            # Open the F8 panel briefly and capture a screenshot so its layout can be checked visually.
            debug_state(s, toggle=True)
            s.look(0.3)
            shot_dir = gtmode.ARTIFACTS / "debug_gold_nomods"
            shot_dir.mkdir(parents=True, exist_ok=True)
            s.c.call("screenshot", path=gtmode.gt4_auto.to_wine_path(shot_dir / "debug_panel.png"), source="window", include_data=False)
            debug_state(s, toggle=True)

            cars0 = garage_cars(s)
            self.assertEqual(cars0, 1)

            # 1. Single race (cursor) in BeginnerHall -> Sunday Cup (Race 1: 600 Cr)
            s.open_map_icon("BeginnerHall", "EventHallRoot")
            s.press("cross", settle=0.6)
            if s.page(s.ui()) == "EventInfoDialog":
                s.press("cross", settle=0.6)
            s.wait_page("EventCourseRoot")
            cr0 = s.credits()
            press_debug(s, BTN_GOLD_RACE)
            note = wait_note_result(s)
            self.assertIn("Golded race", note)
            self.assertIn("600", note)
            s.look(0.6)
            s.wait_page("EventCourseRoot")
            self.assertEqual(s.credits(), cr0 + 600, "single race prize not awarded immediately")

            # 2. Whole event (cursor) on Sunday Cup from EventHallRoot (5 races * 600 Cr = 3,000 Cr + prize car)
            s.press("triangle", settle=0.6)
            s.wait_page("EventHallRoot")
            cr1 = s.credits()
            press_debug(s, BTN_GOLD_EVENT)
            note = wait_note_result(s)
            self.assertIn("Golded event", note)
            # PresentRoot awards Sunday Cup prize car (Autobianchi A112 Abarth '79) immediately
            presents = collect_presents(s, "EventHallRoot")
            self.assertGreaterEqual(presents, 1)
            self.assertEqual(s.credits(), cr1 + 3000, "whole event race credits not awarded immediately")

            # 3. Single license test (cursor) in National B (l0b0001) + Whole license (cursor) on l0b
            s.back_to_map()
            s.open_map_icon("License", "LicenseRoot")
            # Enter National B (default focus is l0b)
            s.press("cross", settle=0.6)
            s.wait_page("LicenseDetailRoot")
            press_debug(s, BTN_GOLD_LICENSE_TEST)
            note = wait_note_result(s)
            self.assertIn("Golded license test l0b", note)
            s.look(0.6)
            s.wait_page("LicenseDetailRoot")

            # Now gold whole National B license from LicenseRoot (awards license + bronze/silver/gold prize cars!)
            s.press("triangle", settle=0.6)
            s.wait_page("LicenseRoot")
            press_debug(s, BTN_GOLD_LICENSE_ALL)
            note = wait_note_result(s)
            self.assertIn("Golded whole license (l0b)", note)
            presents = collect_presents(s, "LicenseRoot", timeout=45.0)
            self.assertGreaterEqual(presents, 3, "National B certificate + bronze/silver/gold prize cars should appear")

            # 4. Whole championship (cursor) in ProfessionalHall -> Tuning Car Grand Prix (pr_tuning_0500)
            # First verify non-championship (Clubman Cup) cleanly reports not a championship,
            # then move down to Tuning Car Grand Prix (5 races * 7,500 Cr + 30,000 Cr bonus + prize car).
            s.back_to_map()
            s.open_map_icon("ProfessionalHall", "EventHallRoot")
            press_debug(s, BTN_GOLD_CHAMP)
            self.assertIn("not on a championship", wait_note_result(s))
            s.press("down", settle=0.4)
            cr2 = s.credits()
            press_debug(s, BTN_GOLD_CHAMP)
            note = wait_note_result(s)
            self.assertIn("Golded championship", note)
            presents = collect_presents(s, "EventHallRoot", timeout=40.0)
            self.assertGreaterEqual(presents, 1, "championship prize car should be awarded immediately")
            self.assertGreater(s.credits(), cr2 + 30000, "championship race + bonus credits should be awarded")

            # Verify garage now has 1 (starting) + 1 (Sunday Cup) + 3 (National B) + 1 (Tuning Car GP) = 6 cars
            # and game completion % increased from 0.0%!
            s.back_to_map()
            s.open_map_icon("Home", "HomeRoot")
            comp_vals = [w["words"].strip() for w in s.ui()["words"] if w["name"] == "value" and "%" in w["words"]]
            self.assertTrue(comp_vals and comp_vals[0] != "0.0%%" and comp_vals[0] != "0.0 %", f"completion did not increase: {comp_vals}")
            s.back_to_map()
            cars1 = garage_cars(s)
            self.assertEqual(cars1, 6, f"expected 6 cars (1 start + 5 prizes), got {cars1}")
            failed = False
        finally:
            s.close(failed)


class TestDebugGoldWithModsAndGone(unittest.TestCase):
    """Gold cheats with mods (Z-tune + Rygar Edition), then reload save with mods gone and debug_panel off."""

    def test_with_mods_then_mods_gone(self) -> None:
        save_out = gtmode.ARTIFACTS / "debug_gold_mods_card"
        shutil.rmtree(save_out, ignore_errors=True)

        # Phase A: With mods (Z-tune + Rygar Edition) + debug_panel = true
        s = Career.start("debug_gold_mods", variant="ztune", ini=("rygar = true", "debug_panel = true"), card=saved())
        failed = True
        try:
            s.boot_to_map()
            # Gold Sunday Cup whole event from EventHallRoot
            s.open_map_icon("BeginnerHall", "EventHallRoot")
            cr0 = s.credits()
            press_debug(s, BTN_GOLD_EVENT)
            note = wait_note_result(s)
            self.assertIn("Golded event", note)
            collect_presents(s, "EventHallRoot")
            cr_after_event = s.credits()
            self.assertGreater(cr_after_event, cr0)

            # Gold whole National B license
            s.back_to_map()
            s.open_map_icon("License", "LicenseRoot")
            press_debug(s, BTN_GOLD_LICENSE_ALL)
            note = wait_note_result(s)
            self.assertIn("Golded whole license (l0b)", note)
            collect_presents(s, "LicenseRoot", timeout=45.0)

            # Save the career to save_out
            s.back_to_map()
            cr_saved = s.credits()
            self.assertEqual(garage_cars(s), 5)  # 1 start + 1 Sunday Cup + 3 National B
            s.save_card(save_out)
            failed = False
        finally:
            s.close(failed)

        # Phase B: Mods gone (vspec=false, rygar=false, debug_panel=false) on the saved card
        s2 = Career.start("debug_gold_mods_gone", variant="original", ini=(), card=save_out)
        failed2 = True
        try:
            s2.boot_to_map()
            # Assert debug panel is off when debug_panel=false
            st = debug_state(s2)
            self.assertFalse(st["enabled"], "debug panel must stay disabled when debug_panel=false")
            # Assert credits and all 5 cars (including awarded prizes) persisted cleanly
            self.assertEqual(s2.credits(), cr_saved, "credits did not persist after mods removed")
            self.assertEqual(garage_cars(s2), 5, "prize cars did not persist after mods removed")
            # Assert HomeRoot doesn't have Z-tune's CarSpec or Sale lines (mods truly gone)
            s2.open_map_icon("Home", "HomeRoot")
            word_names = {w["name"] for w in s2.ui()["words"]}
            self.assertNotIn("CarSpec", word_names, "Z-tune CarSpec should be gone without mods")
            self.assertNotIn("Sale", word_names, "Z-tune Sale should be gone without mods")
            failed2 = False
        finally:
            s2.close(failed2)


if __name__ == "__main__":
    unittest.main()
