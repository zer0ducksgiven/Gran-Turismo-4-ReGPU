#!/usr/bin/env python3
"""Regression test for changing a car's paint in Arcade mode's car select (CarRoot): report 175.

The bug (1.0.0): commit 90c3137e deferred menu car paint changes from func_00156700 to gt4_paint_due in
mCarModelPS2__virtual_57, after the early return for action_type "advanced" (offset 0x94, drawn through
func_00157378). Arcade's CarRoot uses that path, so cycling colours left the car stuck on its first paint.

The journeys, driven with the pad:
  1. No mods (vspec = false, rygar = false, no mods): Honda Z ACT `70 in Arcade changes between Pack White,
     Caroline Yellow and Light Scarlet.
  2. Mods as reported (Z-tune, Rygar Edition, old_renderer = true) on an existing save: both Arcade CarRoot
     and GT Mode's dealer showroom (BuyCarRoot) change the car's paint.
  3. Mods (Z-tune, Spec II's content, Rygar Edition and an installed car mod) and then with those mods gone:
     the mod's car is present and favorited, Arcade paints change, the card is saved, and when opened again
     without any of those mods the mod's car and favorite are gone while Arcade paints still change.

Usage:
  python3 tests/regression/test_arcade_color.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from typing import Dict, Optional, Sequence, Tuple

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from test_arcade_added import Arcade, card_of  # noqa: E402

CAR_BOX = (150, 130, 490, 295)  # car body only: below the NORMAL badge and maker logo, above the paint chips
TARGET_CAR = "Honda Z ACT `70"
MOD_CAR = "Color Test Car"
MOD = {
    "mod.ini": "name = Color Test Mod\n",
    "cars/test_color.ini": (
        f"[car]\nlabel = test_color\nname = {MOD_CAR}\nmaker = honda\nyear = 2024\n"
        "price = 20000\ndonor = r34_gtr_v2_nur_02\n[dealer]\nfor_sale = yes\n"
    ),
}


def paint_pixels(path: Path) -> Tuple[int, int]:
    """Count yellow (R,G >> B) and red (R >> G,B) car-body pixels in CAR_BOX.

    The studio backdrop and Pack White are neutral grey/white, so yellow and red counts stay near zero on
    Pack White and climb into the thousands on Caroline Yellow and Light Scarlet regardless of turntable angle.
    """
    im = Image.open(path).convert("RGB").crop(CAR_BOX)
    yellow = red = 0
    for r, g, b in im.getdata():
        if r > b + 25 and g > b + 20:
            yellow += 1
        elif r > g + 25 and r > b + 25:
            red += 1
    return yellow, red


def check_arcade_paints(test: unittest.TestCase, s: gtmode.GTModeSession, arcade: Arcade) -> None:
    """In CarRoot on Honda, pick Honda Z ACT `70 and verify the 3D car changes through White, Yellow, Scarlet."""
    for _ in range(80):
        if arcade.words()[0] == TARGET_CAR:
            break
        if not arcade.step(lambda: arcade.words()[0]):
            break
    test.assertEqual(arcade.words()[0], TARGET_CAR, f"could not find {TARGET_CAR} in Honda's list")
    s.press("cross", settle=1.5)
    s.wait_page("CarRoot", focus="ColItem")

    seen: Dict[str, Tuple[int, int]] = {}
    for idx, expected in enumerate(("Pack White", "Caroline Yellow", "Light Scarlet")):
        s.look(1.2)
        name = arcade.words()[0]
        test.assertEqual(name, expected, f"unexpected paint at index {idx}: {arcade.words()}")
        shot = s.screenshot(f"arcade_color_{idx}")
        seen[name] = paint_pixels(shot)
        s.log(f"{name}: yellow={seen[name][0]}, red={seen[name][1]}")
        if idx < 2:
            s.press("right", settle=0.8)

    white_y, white_r = seen["Pack White"]
    yellow_y, yellow_r = seen["Caroline Yellow"]
    red_y, red_r = seen["Light Scarlet"]

    test.assertLess(white_y, 500, f"Pack White unexpectedly yellow: {seen}")
    test.assertLess(white_r, 500, f"Pack White unexpectedly red: {seen}")
    test.assertGreater(yellow_y, 1500, f"Caroline Yellow did not apply to the car model: {seen}")
    test.assertLess(yellow_r, 500, f"Caroline Yellow unexpectedly red: {seen}")
    test.assertGreater(red_r, 1500, f"Light Scarlet did not apply to the car model: {seen}")
    test.assertLess(red_y, 500, f"Light Scarlet unexpectedly yellow: {seen}")

    # Leave the colour picker back to SelectBox
    s.press("triangle", settle=1.0)
    s.wait_page("CarRoot", focus="SelectBox")


def check_dealer_paints(test: unittest.TestCase, s: gtmode.GTModeSession) -> None:
    """In GT Mode's Japanese Honda showroom (BuyCarRoot), verify the 3D car changes from white to red."""
    s.open_map_icon("DealerJapan", "NationRoot")
    s.move_focus_to("honda")
    s.press("cross", settle=1.5)
    s.wait_page("DealerRoot", focus="New")
    s.press("cross", settle=1.5)
    s.wait_page("BuyCarRoot", focus="CarItem")
    s.press("cross", settle=1.5)
    s.wait_page("BuyCarRoot", focus="ColItem")

    s.look(1.2)
    white_shot = s.screenshot("dealer_color_0")
    _, white_red = paint_pixels(white_shot)
    for _ in range(4):
        s.press("right", settle=0.8)
    s.look(1.2)
    red_shot = s.screenshot("dealer_color_4")
    _, red_cnt = paint_pixels(red_shot)
    s.log(f"dealer white red_px={white_red}, red_px={red_cnt}")
    test.assertLess(white_red, 800, f"dealer initial white had too many red pixels: {white_red}")
    test.assertGreater(red_cnt, 3000, f"dealer red paint did not apply: {red_cnt}")


class ArcadeColor(unittest.TestCase):
    def run_session(self, name: str, variant: str, card: Optional[Path], mods: Optional[Path], ini: Sequence[str], journey) -> None:
        s = gtmode.GTModeSession.launch(f"arcade_color_{name}", variant, memcard=card, mods=mods, ini=ini)
        failed = True
        try:
            arcade = Arcade(self, s)
            arcade.open()
            journey(s, arcade)
            failed = False
        finally:
            s.close(failed)
            if failed:
                print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)

    def test_no_mods(self) -> None:
        """GT4 as it was: vspec = false, rygar = false, no mods."""
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_color."))
        self.addCleanup(shutil.rmtree, folder, True)
        card = card_of(folder, None, False)

        def journey(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            arcade.makers()
            arcade.cars("honda")
            check_arcade_paints(self, s, arcade)

        self.run_session("no_mods", "original", card, None, ("rygar = false",), journey)

    def test_mods_old_renderer_existing_save(self) -> None:
        """Report 175's configuration: Z-tune, Rygar Edition and old_renderer = true on an existing save."""
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_color."))
        self.addCleanup(shutil.rmtree, folder, True)
        card = card_of(folder, gtmode.existing_save_card(), False)

        def journey(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            self.assertIn("old_renderer = true", "\n".join(s.game_log()), "old_renderer should be active")
            arcade.makers()
            arcade.cars("honda")
            check_arcade_paints(self, s, arcade)
            for _ in range(7):
                if s.focus(s.ui()) in gtmode.TITLE_ITEMS:
                    break
                s.press("triangle", settle=1.2)
            s.boot_to_map()
            check_dealer_paints(self, s)

        self.run_session("mods_old_renderer", "ztune", card, None, ("rygar = true", "old_renderer = true"), journey)

    def test_mods_and_gone(self) -> None:
        """With Z-tune, Spec II, Rygar Edition and an installed car mod; then on that saved card without any of them."""
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_color."))
        self.addCleanup(shutil.rmtree, folder, True)
        mods_dir = folder / "mods"
        for rel, text in MOD.items():
            p = mods_dir / "Color Test Mod" / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)

        def with_mods(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            self.assertTrue(gtmode.specii_was_read(s), "Spec II content should be read")
            arcade.makers()
            arcade.cars("honda")
            check_arcade_paints(self, s, arcade)
            # Find and favorite the mod car so the save genuinely holds modded state.
            found = False
            while True:
                if arcade.words()[0] == MOD_CAR:
                    found = True
                    break
                if not arcade.step(lambda: arcade.words()[0]):
                    break
            self.assertTrue(found, f"{MOD_CAR} not found in Honda's Arcade list")
            arcade.favorite()
            arcade.save(folder / "saved_with_mods")

        def without_mods(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            self.assertFalse(gtmode.specii_was_read(s), "Spec II content must be off")
            s.press("cross", settle=1.5)
            # Verify the modded favorite is genuinely gone.
            arcade.favorites([])
            arcade.makers()
            arcade.cars("honda")
            check_arcade_paints(self, s, arcade)
            # Verify the mod car is genuinely gone from Honda's list.
            seen_mod = False
            while True:
                if arcade.words()[0] == MOD_CAR:
                    seen_mod = True
                    break
                if not arcade.step(lambda: arcade.words()[0]):
                    break
            self.assertFalse(seen_mod, f"{MOD_CAR} should be gone without mods")

        card = card_of(folder, gtmode.existing_save_card(), True)
        self.run_session("with_mods", "ztune_specii", card, mods_dir, ("rygar = true",), with_mods)
        self.run_session(
            "mods_gone",
            "original",
            card_of(folder, folder / "saved_with_mods", True),
            None,
            ("rygar = false",),
            without_mods,
        )


if __name__ == "__main__":
    unittest.main()
