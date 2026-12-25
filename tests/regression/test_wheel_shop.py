#!/usr/bin/env python3
"""Regression test for GT Auto's wheel shop: reports issue 122, crashes among the wheels, "especially Honda's".

The bug (to 0.10.4): the menus' scripts keep what a name was found to be by the address of the widget that was asked. A
deleted widget only took the names of its own with it, not those of its template, such as onFocusEnter. The next tile to get
the same memory answered with them: a wheel in a list ran the script of the maker's tile that was there before it, and the
game crashed. GT4 forgets everything when a page opens or closes, which kept its own menus out of it; Z-tune's Maker Wheels
shows the makers and each one's wheels on one page (Honda has the longest list). The original game is here as the control.

The journeys, each on the game's own wheels, with a mod's rims in the shop, and with a rim on the car whose mod is gone:
  1. GT Auto, Wheel Shop. Z-tune: Maker Wheels, every maker's tile, then every one of Honda's wheels, back, and again;
     then a direction and a button at once, as quick fingers do.
  2. BBS's own page (where the mod's rims are sold) and Enkei's: every wheel.
  3. Buy the last BBS wheel, and walk its page again with the wheel on the car.
After every list nothing may be left in the cache for a tile that is gone: that shows the bug on every run, where the crash
came once in some hundred steps.

Usage:
  python3 tests/regression/test_wheel_shop.py -v
"""
from __future__ import annotations

import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from typing import Dict, Optional

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402

MAKERS, HONDAS, BBS = 77, 43, 20  # Z-tune's makers (src/hal/vspec_wheels.h), Honda's wheels there, and the disc's from BBS
MOD_RIMS = 12
PRICE = 500


def install_rims(folder: Path) -> None:
    """A mod with rims for BBS's page."""
    wheels = folder / "Test Rims" / "wheels"
    wheels.mkdir(parents=True)
    (wheels.parent / "mod.ini").write_text("name = Test Rims\n")
    for i in range(MOD_RIMS):
        (wheels / f"test_rim_{i:02}.ini").write_text(f"[wheel]\nlabel = test_rim_{i:02}\nbrand = BBS\nmodel = disc:ruf_0003\n")


class WheelShop:
    """The wheel shop, driven with the pad."""

    def __init__(self, test: unittest.TestCase, s: gtmode.GTModeSession):
        self.test, self.s = test, s

    def tile(self) -> tuple:
        """The tile in focus and the name the page shows for it (which follows the focus by up to seven pictures)."""
        ui = self.s.ui()
        return self.s.focus(ui) or "", next((t["words"].strip() for t in ui["words"] if t["name"] == "Name"), "")

    def step(self, *buttons: str) -> None:
        self.s.c.set_input(buttons=list(buttons), frames=2)
        self.s.wait(0.1)

    def walk(self, direction: str = "right", to: Optional[str] = None) -> Dict[str, str]:
        """Along the row to its end, or to the tile with that name: the name of each tile it stopped on. The makers all
        have a name of their own, so there each tile's is waited for."""
        seen: Dict[str, str] = {}
        tile, name = self.tile()
        while True:
            seen[tile] = name
            if to is not None and name == to:
                return seen
            self.step(direction)
            for again in (True, True, False):  # (a busy computer can miss a quick tap: the row's end is where presses do nothing)
                if self.tile()[0] != tile:
                    break
                if again:
                    self.s.press(direction, settle=0.2)
            else:
                break
            before = name
            self.s.wait(0.05)
            tile, name = self.tile()
            if tile.startswith("MakerItem") and name == before:
                self.s.wait_for(lambda ui: self.tile()[1] != before, f"{tile}'s own name, not {before}", 5.0)
                tile, name = self.tile()
        self.test.assertIsNone(to, f"no {to} in {list(seen.values())}")
        self.test.assertTrue(all(seen.values()), f"tiles without a name: {seen}")
        return seen

    @staticmethod
    def length(row: Dict[str, str]) -> int:
        """How many tiles a row has that was walked to its end: Item, Item0, Item1, ... (a busy computer may step over one)."""
        return max(int(re.sub(r"\D", "", tile) or -1) for tile in row) + 2

    def nothing_left(self, where: str) -> None:
        self.s.wait(0.5)
        left = self.s.dead_answers()
        self.test.assertEqual(left, [], f"{where}: the scripts' cache answers for {len(left)} widgets that are gone")

    def open(self) -> None:
        """From the map, or GT Auto, to the page of the rims' makers."""
        s = self.s
        if s.page(s.ui()) != "GTAutoRoot":
            s.open_map_icon("GTAuto", "GTAutoRoot")
        s.move_focus_to("Wheel")
        s.press("cross", settle=1.0)
        s.wait_page("WheelPopup")
        s.press("cross", settle=1.0)
        s.wait_page("WheelMakerRoot")

    def page(self, brand: str) -> Dict[str, str]:
        """A rim maker's page: all of its wheels."""
        self.s.move_focus_to(brand)
        self.s.press("cross", settle=1.5)
        self.s.wait_page("WheelShopRoot", focus="Item")
        return self.walk()

    def leave_page(self) -> None:
        self.s.press("triangle", settle=1.5)
        self.s.wait_page("WheelMakerRoot")
        self.nothing_left("back from a rim maker's page")

    def maker_wheels(self) -> None:
        """Z-tune's Maker Wheels."""
        s, test = self.s, self.test
        s.move_focus_to("makers")
        s.press("cross", settle=1.5)
        s.wait_page("WheelShopRoot")
        s.wait_for(lambda ui: (s.focus(ui) or "").startswith("MakerItem"), "the makers' tiles")
        for _ in range(2):
            self.walk("left")
            makers = self.walk()
            test.assertEqual(self.length(makers), MAKERS)
            test.assertEqual(len(set(makers.values())), len(makers), f"each tile shows its own maker: {makers}")
            self.walk("left", to="Honda")
            s.press("cross", settle=0.8)
            s.wait_for(lambda ui: s.focus(ui) == "Item", "Honda's wheels")
            self.nothing_left("the makers' tiles are gone")
            wheels = self.walk()
            test.assertEqual(self.length(wheels), HONDAS)
            test.assertFalse(set(wheels.values()) & set(makers.values()), f"a wheel shows a maker's name: {wheels}")
            s.press("triangle", settle=0.8)
            s.wait_for(lambda ui: (s.focus(ui) or "").startswith("MakerItem"), "the makers again")
            test.assertEqual(self.tile()[1], "Honda")
            self.nothing_left("Honda's wheels are gone")
        s.screenshot("makers")
        s.log("a direction and a button at once")
        for i in range(60):
            self.step("right" if i % 4 < 2 else "left", "triangle" if self.tile()[0].startswith("Item") else "cross")
            s.wait(0.3)
        self.nothing_left("quick steps")
        for _ in range(3):  # the wheels, the makers, out
            s.wait(1.0)
            if s.page(s.ui()) == "WheelMakerRoot":
                break
            s.press("triangle", settle=0.5)
        s.wait_page("WheelMakerRoot")
        self.nothing_left("back from Maker Wheels")

    def credits(self) -> int:
        return max(int(t["words"].strip().replace(",", "")) for t in self.s.ui()["words"] if re.fullmatch(r"\d{1,3}(,\d{3})+", t["words"].strip()))

    def buy(self) -> None:
        """The wheel in focus, onto the car. Leaves GT Auto's page open."""
        s, had = self.s, self.credits()
        s.screenshot("wheel")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=1.5)
        s.wait_page("ConfirmDialog", focus="OK")
        s.press("cross", settle=1.5)
        s.wait_for(lambda ui: s.focus(ui) == "Wheel", "GT Auto after the purchase")
        self.test.assertEqual(self.credits(), had - PRICE)

    def visit(self, variant: str, bbs: int) -> None:
        """All of it."""
        s, test = self.s, self.test
        self.open()
        if variant != "original":
            self.maker_wheels()
        test.assertTrue(self.page("enkei"))
        self.leave_page()
        test.assertEqual(self.length(self.page("bbs")), bbs, "the wheels on BBS's page")
        self.buy()
        self.open()
        test.assertEqual(self.length(self.page("bbs")), bbs, "the wheels on BBS's page, one of them on the car")
        self.leave_page()
        s.back_to_map()
        self.nothing_left("the map")


def wheel_shop_scenario(test: unittest.TestCase, variant: str, save: str, wheels: str) -> None:
    """wheels: "own" (no mods), "modded" (a mod's rims in the shop) or "gone" (a mod's rim on the car, its mod removed)."""
    if variant == "ztune_specii" and gtmode.specii_image() is None:
        test.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
    card = gtmode.existing_save_card() if save == "existing" else None
    folder = Path(tempfile.mkdtemp(prefix="gt4_wheels."))
    test.addCleanup(shutil.rmtree, folder, True)
    mods = folder / "mods"
    mods.mkdir()
    if wheels != "own":
        install_rims(mods)

    def play(name: str, journey) -> None:
        s = gtmode.GTModeSession.launch(f"wheel_shop_{wheels}_{variant}_{save}_save{name}", variant, memcard=card, mods=mods)
        failed = True
        try:
            s.boot_to_map()
            if save == "new":
                s.buy_used_car(first_row=2)
                s.back_to_map()
            journey(s, WheelShop(test, s))
            test.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II's content")
            failed = False
        finally:
            s.close(failed)
            if failed:
                print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)

    def logged(s: gtmode.GTModeSession, what: str) -> int:
        return sum(what in line for line in s.game_log())

    if wheels != "gone":
        def visit(s, shop):
            test.assertEqual(logged(s, "mods: new rim: test_rim_"), MOD_RIMS if wheels == "modded" else 0)
            shop.visit(variant, BBS + (MOD_RIMS if wheels == "modded" else 0))
        return play("", visit)

    left = []

    def fit(s, shop):  # the mod's last rim, onto the car
        shop.open()
        test.assertEqual(shop.length(shop.page("bbs")), BBS + MOD_RIMS)
        shop.buy()
        left.append(shop.credits())
        s.back_to_map()
        s.look(3.0)
        s.save_card(folder / "card")

    def without(s, shop):
        test.assertEqual(logged(s, "a stand-in keeps the saves that have it working"), MOD_RIMS)
        s.open_map_icon("GTAuto", "GTAutoRoot")
        test.assertEqual(shop.credits(), left[0], "the save is the one with the mod's rim bought")
        s.screenshot("gone_rim")
        shop.visit(variant, BBS)

    play("_with_the_mod", fit)
    card = folder / "card"
    shutil.rmtree(mods / "Test Rims")
    save = "existing"
    play("", without)


class OwnWheels(unittest.TestCase):
    """The game's own wheels, no mods."""

    def test_original_new_save(self) -> None:
        wheel_shop_scenario(self, "original", "new", "own")

    def test_original_existing_save(self) -> None:
        wheel_shop_scenario(self, "original", "existing", "own")

    def test_ztune_new_save(self) -> None:
        wheel_shop_scenario(self, "ztune", "new", "own")

    def test_ztune_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune", "existing", "own")

    def test_ztune_specii_new_save(self) -> None:
        wheel_shop_scenario(self, "ztune_specii", "new", "own")

    def test_ztune_specii_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune_specii", "existing", "own")


class ModdedWheels(unittest.TestCase):
    """A mod's rims in the shop, and one bought."""

    def test_original_existing_save(self) -> None:
        wheel_shop_scenario(self, "original", "existing", "modded")

    def test_ztune_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune", "existing", "modded")

    def test_ztune_specii_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune_specii", "existing", "modded")


class RemovedModWheels(unittest.TestCase):
    """The car has a rim of a mod that isn't there any more."""

    def test_original_existing_save(self) -> None:
        wheel_shop_scenario(self, "original", "existing", "gone")

    def test_ztune_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune", "existing", "gone")

    def test_ztune_specii_existing_save(self) -> None:
        wheel_shop_scenario(self, "ztune_specii", "existing", "gone")


if __name__ == "__main__":
    unittest.main(verbosity=2)
