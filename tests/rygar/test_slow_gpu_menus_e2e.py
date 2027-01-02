#!/usr/bin/env python3
"""The menus on a GPU that can't draw 60 of their frames a second: report 156, under 10 pictures a second wherever a car is shown.

GT4 draws the garage's and the showrooms' car four times a frame. Graphics in a processor took 18 ms for that, and the frames that
came in meanwhile were drawn all together as the next picture: four in each, 12 pictures a second and not 54 (src/hal/merge_most.h).

Here the GPU is only taken to be slow (set_setting test_menu_slow), 25 ms a frame on the player's Home page: without mods, with
them and a mod's car in the garage, and on that save once all of them are gone.

  python3 tests/rygar/test_slow_gpu_menus_e2e.py -v [Class…]
"""
import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_car_mods_e2e as car_mods  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode, rich  # noqa: E402

SLOW = 25  # ms


class SlowMenus(unittest.TestCase):
    def start(self, name, variant, ini, card=True, mods=None):
        env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)} if mods else {}
        s = Career.start(name, variant, ini=ini, card=card, env=env)
        self.addCleanup(lambda: s.close(gone_wrong(self)))
        s.boot_to_map()
        return s

    def shown(self, s, seconds=3.0):
        """Pictures a second, and the most of the game's frames in one."""
        first, since, most = s.c.get_perf_stats(), time.monotonic(), 0
        while time.monotonic() - since < seconds:
            most = max(most, s.c.get_perf_stats()["last_merged"])
            time.sleep(0.02)
        return (s.c.get_perf_stats()["pictures"] - first["pictures"]) / (time.monotonic() - since), most

    def home(self, s):
        """The Home page with the car: as fast as this GPU has it, slow, and as before."""
        s.open_map_icon("Home", "HomeRoot")
        s.look()
        s.c.set_speed(1.0)
        time.sleep(1.0)
        before, _ = self.shown(s)
        s.c.set_setting("test_menu_slow", SLOW)
        time.sleep(1.5)
        slow, merged = self.shown(s)
        s.screenshot("home")
        s.c.set_setting("test_menu_slow", 0)
        time.sleep(1.5)
        after, _ = self.shown(s)
        print(f"\n  {s.name}: {before:.0f} pictures a second, {slow:.0f} at {SLOW} ms a frame ({merged} frames in one at most), {after:.0f} after it", file=sys.stderr)
        self.assertLess(slow, 1000 / SLOW + 5, "the GPU was not slow")
        self.assertEqual(merged, 1, "frames drawn together though the GPU is what is slow")
        self.assertGreater(slow, 1000 / SLOW * 0.75)
        self.assertGreater(after, before * 0.8, "it stays slow")
        s.c.set_speed(s.speed)
        s.press("triangle", settle=1.5)
        s.wait_for(s.on_map, "the map")


class TestMenuWarmup(unittest.TestCase):
    def test_frame_cap(self):
        # The shared-memory guard logs the first request and prevents actual compute work on any adapter.
        for cap in (120, 60):
            with self.subTest(cap=cap):
                s = Career.start(f"MenuWarmup_{cap}", "original", ini=("rygar = true", "menu_fps = 120", f"max_fps = {cap}"),
                                 env={"GT4_GPU_WARM_AS": "shared", "GT4_GPU_WARM": None})
                try:
                    s.boot_to_map()
                    s.open_map_icon("Home", "HomeRoot")
                    s.look()
                    self.assertEqual(bool(s.logged("gpu warm: off, the graphics share")), cap > 60)
                finally:
                    s.close(gone_wrong(self))


class TestNoMods(SlowMenus):
    def test_it(self):
        self.home(self.start("SlowMenus_none", "original", ("rygar = false",)))


class TestModsAndGone(SlowMenus):
    """Z-tune, Spec II's content, Rygar Edition and a mod with a car, which is bought; then none of them."""

    def test_it(self):
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        folder = Path(tempfile.mkdtemp(prefix="gt4_slow_menus."))
        self.addCleanup(shutil.rmtree, folder, True)
        self.dir = folder  # TestGone.buy checks the model's paint in a dealer screenshot here.
        car_mods.make(folder / "mods", model=True)
        s = self.start("SlowMenus_mods", "ztune_specii", ("rygar = true",), rich(), folder / "mods")
        car_mods.TestGone.buy(self, s)
        self.assertTrue(s.logged(f"mods: new car: {car_mods.NAME}"))
        self.home(s)
        card = s.save_card(folder / "card")
        s.close(False)

        (folder / "none").mkdir()
        s = self.start("SlowMenus_gone", "original", ("rygar = false",), card, folder / "none")
        self.assertEqual(s.logged("mods: new car"), [])
        self.assertTrue(s.logged("mods: car test_big: its mod isn't there"), s.logged("mods: "))
        self.home(s)


if __name__ == "__main__":
    unittest.main(verbosity=2)
