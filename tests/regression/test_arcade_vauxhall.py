#!/usr/bin/env python3
"""Regression test for Vauxhall as its own brand in Arcade mode: report 174 (Vauxhall missing in Arcade mode).

The bug (to 1.0.0): GT4's US disc already puts Vauxhall in Arcade's UK maker list (MakerData::uk_makers),
keeps its logo in MakerRoot.gpb and CarRoot.gpb, and ships an empty 16-byte projects/arcade/US/vauxhall.gpb.
Z-tune's ArcadeVauxhall and ArcadeSpecII put Vauxhall's cars under Opel instead of defining vauxhall_carnum
and vauxhall_carlist, and ArcadeCarPictures skipped empty gpb2 packs. A car mod with maker = vauxhall also
inherited its donor's brand because GENERIC_CAR on the US disc has no Vauxhall rows.

The journeys, driven with the pad:
  1. No mods (vspec = false, rygar = false, no mods): Vauxhall is absent from Arcade's makers and Opel has
     only its 7 Opel cars.
  2. Z-tune only (vspec = true, no Spec II, no mods): Vauxhall appears under UK with its 6 cars, each with
     its thumbnail and nameplate; Opel has only its 7 Opel cars.
  3. Mods (Z-tune, Spec II, Rygar Edition, plus a car mod with maker = vauxhall): Vauxhall appears under UK
     with all 7 Vauxhalls (including Spec II's Astra Super Touring Car) plus the mod car, each with its
     thumbnail and nameplate; Opel has only its 7 Opel cars; Vauxhall's Astra and mod car are favorited and
     saved. Then on that card without any mods: Vauxhall and the mod car and favorites are genuinely gone,
     and the game loads cleanly. Restored with all mods back: Vauxhall and both favorites are back.

Usage:
  python3 tests/regression/test_arcade_vauxhall.py -v
"""
from __future__ import annotations

import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from typing import List, Optional, Sequence

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from test_arcade_added import Arcade, card_of  # noqa: E402

ZTUNE_VAUXHALLS = [
    "Vauxhall Corsa Comfort 1.4 `01",
    "Vauxhall Tigra 1.6i `99",
    "Vauxhall Vectra 3.2 V6 `03",
    "Vauxhall VX220 `00",
    "Vauxhall VX220 Turbo `00",
    "Vauxhall Calibra Touring Car `94",
]
SPECII_VAUXHALL = "Vauxhall Astra Super Touring Car `00"
MOD_CAR = "Vauxhall Mod Coupe"
MOD = {
    "mod.ini": "name = Vauxhall Arcade Test\n",
    "cars/test_vauxhall_arcade.ini": (
        f"[car]\nlabel = test_vauxhall_arcade\nname = {MOD_CAR}\nmaker = vauxhall\nyear = 2004\n"
        "price = 25000\ndonor = opel_speedster_00\n[dealer]\nfor_sale = yes\n"
    ),
}


def list_maker_cars(arcade: Arcade) -> List[str]:
    names: List[str] = []
    while True:
        names.append(arcade.words()[0])
        if not arcade.step(lambda: arcade.words()[0]):
            break
    return names


def open_vauxhall(s: gtmode.GTModeSession, arcade: Arcade) -> None:
    """From MakerRoot's maker grid, step via Lotus (UK row) onto Vauxhall and open its cars."""
    s.move_focus_to("lotus")
    s.move_focus_to("vauxhall")
    s.look(0.5)
    s.screenshot("maker_vauxhall")
    s.press("cross", settle=2.0)
    s.wait_page("CarRoot")
    s.look(1.5)


class ArcadeVauxhall(unittest.TestCase):
    def run_session(
        self,
        name: str,
        variant: str,
        card: Path,
        mods: Optional[Path],
        ini: Sequence[str],
        journey,
    ) -> None:
        s = gtmode.GTModeSession.launch(f"arcade_vauxhall_{name}", variant, memcard=card, mods=mods, ini=ini)
        failed = True
        try:
            arcade = Arcade(self, s)
            arcade.open()
            journey(s, arcade)
            self.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii", "Spec II content state")
            failed = False
        finally:
            s.close(failed)
            if failed:
                print(f"\n  artifacts: {s.artifacts}", file=sys.stderr)

    def test_no_mods(self) -> None:
        """GT4 as it was: Vauxhall is absent from Arcade and Opel has only Opels."""
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_vauxhall."))
        self.addCleanup(shutil.rmtree, folder, True)
        card = card_of(folder, gtmode.existing_save_card(), True)

        def journey(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            arcade.makers()
            s.look(0.5)
            self.assertIsNone(s.widget(s.ui(), "vauxhall"), "Vauxhall should not appear without mods")
            arcade.cars("opel")
            opels = list_maker_cars(arcade)
            self.assertEqual(len(opels), 7, f"expected 7 Opels, got {opels}")
            self.assertFalse(any("Vauxhall" in c for c in opels), f"Vauxhall found under Opel: {opels}")

        self.run_session("no_mods", "original", card, None, ("rygar = false",), journey)

    def test_ztune_only(self) -> None:
        """Z-tune without Spec II: Vauxhall appears under UK with its 6 cars and their pictures."""
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_vauxhall."))
        self.addCleanup(shutil.rmtree, folder, True)
        card = card_of(folder, gtmode.existing_save_card(), True)

        def journey(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            arcade.makers()
            s.look(0.5)
            self.assertIsNotNone(s.widget(s.ui(), "vauxhall"), "Vauxhall missing from Arcade MakerRoot")
            open_vauxhall(s, arcade)
            cars = arcade.look_at()
            self.assertEqual(cars, ZTUNE_VAUXHALLS)
            s.press("triangle", settle=1.5)
            s.wait_page("MakerRoot")
            arcade.cars("opel")
            opels = list_maker_cars(arcade)
            self.assertEqual(len(opels), 7, f"expected 7 Opels, got {opels}")
            self.assertFalse(any("Vauxhall" in c for c in opels), f"Vauxhall still under Opel: {opels}")

        self.run_session("ztune", "ztune", card, None, ("rygar = false",), journey)

    def test_mods_and_gone(self) -> None:
        """With Z-tune, Spec II, Rygar Edition and a Vauxhall car mod; then without mods; then restored."""
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        folder = Path(tempfile.mkdtemp(prefix="gt4_arcade_vauxhall."))
        self.addCleanup(shutil.rmtree, folder, True)
        mods_dir = folder / "mods"
        for rel, text in MOD.items():
            p = mods_dir / "Vauxhall Arcade Test" / rel
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)

        expected = ZTUNE_VAUXHALLS[:5] + [SPECII_VAUXHALL] + ZTUNE_VAUXHALLS[5:] + [MOD_CAR]

        def with_mods(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            arcade.makers()
            s.look(0.5)
            self.assertIsNotNone(s.widget(s.ui(), "vauxhall"), "Vauxhall missing from Arcade MakerRoot")
            open_vauxhall(s, arcade)
            cars = arcade.look_at()
            self.assertEqual(sorted(cars), sorted(expected), f"Vauxhall list mismatch: {cars}")
            self.assertIn(SPECII_VAUXHALL, cars)
            self.assertIn(MOD_CAR, cars)
            arcade.go_to(SPECII_VAUXHALL)
            arcade.favorite()
            for _ in cars:
                s.press("right", settle=0.35)
            arcade.go_to(MOD_CAR)
            arcade.favorite()
            s.press("triangle", settle=1.5)
            s.wait_page("MakerRoot")
            arcade.cars("opel")
            opels = list_maker_cars(arcade)
            self.assertEqual(len(opels), 7, f"expected 7 Opels, got {opels}")
            self.assertFalse(any("Vauxhall" in c for c in opels), f"Vauxhall leaked into Opel: {opels}")
            arcade.save(folder / "saved_with_mods")

        def without_mods(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            s.press("cross", settle=1.5)
            arcade.favorites([])
            arcade.makers()
            s.look(0.5)
            self.assertIsNone(s.widget(s.ui(), "vauxhall"), "Vauxhall should be gone without mods")
            arcade.cars("opel")
            opels = list_maker_cars(arcade)
            self.assertEqual(len(opels), 7, f"expected 7 Opels, got {opels}")
            arcade.save(folder / "saved_without_mods")

        def restored(s: gtmode.GTModeSession, arcade: Arcade) -> None:
            s.press("cross", settle=1.5)
            arcade.favorites([SPECII_VAUXHALL, MOD_CAR])
            arcade.makers()
            s.look(0.5)
            self.assertIsNotNone(s.widget(s.ui(), "vauxhall"), "Vauxhall should return with mods back")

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
        self.run_session(
            "restored",
            "ztune_specii",
            card_of(folder, folder / "saved_without_mods", True),
            mods_dir,
            ("rygar = true",),
            restored,
        )


if __name__ == "__main__":
    unittest.main()
