#!/usr/bin/env python3
"""What the GPU uses is there, and in the state it is said to be in, for as long as a picture in flight uses it.

GT4_GPU_LIFETIME=1 (src/host/gpu_lifetime.cpp) follows every texture, buffer, pipeline and view, and the log says what goes too
soon. A player's GPU hung on memory that had been freed (Tsukuba by night, 24 cars, the third race of the session).

  python3 tests/rygar/test_gpu_memory_e2e.py -v [Class…]
"""
import os
import re
import shutil
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import career  # noqa: E402
import common  # noqa: E402
import gt4_env  # noqa: E402

FOLLOWED = {"GT4_GPU_LIFETIME": "1", "GT4_MSAA_MIN_W": "256"}  # (MSAA in small pictures too)
if os.environ.get("GT4_TEST_CPU") == "1":
    FOLLOWED["GT4_SHAPE_INDIRECT"] = "0"  # (the CPU's driver reads a shape's number from the wrong place, and ends)
GRAPHICS = ("msaa = 4", "ss_lighting = true", "sharp_textures = true", "clarity = true")
NIGHT = {"GT4_RYGAR_SEED": "5", "GT4_RYGAR_TIME": "5", "GT4_RYGAR_SKY": "1"}
MOD = {"GT4_MODS_DIR": common.gt4_auto.to_wine_path(common.ROOT / "docs" / "sample-mod")}


def told(inst):
    return [l for l in inst.log_path.read_text(errors="replace").splitlines() if "gpu lifetime:" in l]


class Followed(unittest.TestCase):
    def lines_changed(self, g):
        """The scene's lines changed as the race goes on (F5 in the game): its picture is made again, drawn from the old one."""
        for lines in (2, 1, 2, 1):
            g.set_setting("scene_lines", lines)
            time.sleep(1.0)

    def sound(self, inst, rescaled=True):
        lines = told(inst)
        self.assertTrue(any("following" in l for l in lines), "the check was not on")
        self.assertEqual([l for l in lines if " (at +" in l], [])
        if not rescaled:
            return
        # (it was a picture with an MSAA copy that was made again: without one nothing is tested)
        log = inst.log_path.read_text(errors="replace")
        copy = re.search(r"MSAA copy of a (\d+)x\d+ target", log)
        self.assertTrue(copy, "no MSAA")
        self.assertRegex(log[copy.end():], r"a target of \d+x\d+: [\d.]+ x [\d.]+ samples a GS pixel from here on")


class TestNoMods(Followed):
    """GT4 as it was."""
    cars, ini, env, spec = 6, ("vspec = false", "rygar = false"), {}, {"race": "am_sunday_0001"}

    def test_a_race(self):
        inst = common.race("tsukuba", cars=self.cars, ini=(*self.ini, *GRAPHICS), env={**FOLLOWED, **self.env}, speed=1.0, scale=2.0, **self.spec)
        self.addCleanup(inst.close)
        g = inst.client
        g.wait_for_race(timeout=90, min_cars=self.cars)
        self.on(g, inst)
        time.sleep(2)
        self.lines_changed(g)
        # another in the same session, after the first's targets
        g.launch_race(course="autumn", car="ka_01", opponents=["today_g_85"], grid_cars=2, skip_countdown=True, wait=True, timeout=90)
        time.sleep(3)
        self.sound(inst)

    def on(self, g, inst):
        self.assertNotIn("mods: Longer Sundays", inst.log_path.read_text(errors="replace"))
        self.assertFalse(g.get_race_state()["weather"]["on"])


class TestMods(TestNoMods):
    """The player's race: a night with 24 cars, with Z-tune, Spec II's content where its image is, Rygar Edition and an installed mod."""
    cars, spec, env = 24, {"race": "jp_isuzu_0001"}, {**NIGHT, **MOD}
    ini = ("vspec = true", "specii_image = " + (common.gt4_auto.to_wine_path(gt4_env.specii()[0]) if gt4_env.specii()[0] else ""), "rygar = true", "grid_cars = 24",
           "rygar_off = penalties,disqualification")

    def on(self, g, inst):
        self.assertEqual(g.get_race_state()["weather"]["on"], 1)
        self.assertIn("mods: Longer Sundays: on", inst.log_path.read_text(errors="replace"))


class TestGpuModsGone(Followed):
    """A card made with Rygar Edition, Z-tune and a mod, gone on with when they are not there."""

    def race(self, name, variant, ini, env, card=True):
        s = career.Career.start(name, variant, ini=(*ini, *GRAPHICS), env={**FOLLOWED, **env}, card=card)
        self.addCleanup(lambda: s.close(career.gone_wrong(self)))
        s.boot_to_map()
        had = s.credits()
        s.enter_sunday_cup()
        s.press("cross", settle=1.0)
        laps = s.c.wait_for_race(timeout=90, min_cars=2)["total_laps"]
        s.c.set_speed(1.0)
        time.sleep(2)
        self.lines_changed(s.c)
        return s, had, laps

    def finish(self, s):
        """To the end and back to the map: GT4 writes the card."""
        s.c.set_speed(16)
        s.wait_for(lambda ui: s.page(ui) in ("PrizeRoot", "AfterRoot"), "the race's end", 240)
        s.c.set_speed(2)
        if s.page(s.ui()) == "PrizeRoot":
            s.prize_screen()
            s.press("cross", settle=1.5)
            s.wait_page("AfterRoot", timeout=60)
        s.look(1.0)
        s.press("triangle", settle=1.5)
        s.back_to_map()
        return s.credits()

    def test_a_card(self):
        there = Path(tempfile.mkdtemp(prefix="gt4_gpu_memory."))
        self.addCleanup(shutil.rmtree, there, True)
        mod = there / "mods" / "One Lap Sundays"
        mod.mkdir(parents=True)
        (mod / "mod.ini").write_text("name = One Lap Sundays\nformat = 2\n[feature:laps]\npatches = laps.ini\n")
        (mod / "laps.ini").write_text("[event:am_sunday]\nlaps = 1\n")
        s, _, laps = self.race("TestGpuModsGone", "ztune", ("rygar = true", "rygar_off = qualifying,penalties,disqualification"), {**NIGHT, "GT4_MODS_DIR": common.gt4_auto.to_wine_path(there / "mods")})
        self.assertEqual(laps, 1)  # (the mod's: GT4 has 2)
        self.assertEqual(s.c.get_race_state()["weather"]["on"], 1)
        had = self.finish(s)
        card = s.save_card(there / "card")
        self.sound(s.inst)
        s.close(False)
        s, still, laps = self.race("TestGpuModsGone2", "original", ("rygar = false",), {}, card=card)
        self.assertEqual((still, laps), (had, 2))
        self.assertNotIn("One Lap Sundays", s.inst.log_path.read_text(errors="replace"))
        self.assertFalse(s.c.get_race_state()["weather"]["on"])
        self.sound(s.inst)


class TestCheckTells(Followed):
    """The check itself: what a picture lets go said to have gone at once, with the GPU still at that picture."""

    def test_it(self):
        inst = common.race("tsukuba", cars=2, ini=("rygar = true", *GRAPHICS), env={**FOLLOWED, "GT4_TEST_FREE_EARLY": "1"}, speed=1.0, scale=2.0)
        self.addCleanup(inst.close)
        inst.client.wait_for_race(timeout=90, min_cars=2)
        time.sleep(2)
        self.lines_changed(inst.client)
        self.assertTrue(any("let go while a picture uses it" in l for l in told(inst)), told(inst))


if __name__ == "__main__":
    unittest.main(verbosity=2)
