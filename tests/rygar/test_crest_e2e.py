#!/usr/bin/env python3
"""Reverse Deep Forest in GT Mode, whose rolling start runs up over a crest: every car is on the road, not under the hill
(test_start_e2e.py, TestCrest, has the start alone).

  python3 tests/rygar/test_crest_e2e.py -v [Class…]      (side_by_side.sh runs the classes two at once)

Without mods, with them, and with mods that are gone since; and the race's replay. Needs a build and the disc; Spec II's image for some.
"""
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_career_e2e as career  # noqa: E402
from test_start_e2e import run_up_on_the_road  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode, patches  # noqa: E402

COURSE = patches("[event:am_sunday]\nlaps = 1\ncourse = r_deepforest\n[event:pr_clubman]\nlaps = 1\ncourse = r_deepforest\n")
PLAIN = ("rygar = false", "vspec = false", "start_type = rolling")
RYGAR = ("rygar = true", "rygar_off = qualifying", "start_type = rolling")


class TestNoMods(career.Game):
    """GT4 as it was: the Sunday Cup there, in GT4's one file."""
    variant, ini, env = "original", PLAIN, COURSE

    def start(self, files):
        """From the page before a race into it, and up to the line."""
        s = self.s
        for _ in range(4):  # (a press can be missed while the page comes in)
            s.press("cross", settle=0.5)
            try:
                s.c.wait_for_race(timeout=12, min_cars=6)
                break
            except gt4_auto.GT4AutoError:
                pass
        s.c.wait_for_race(timeout=5, min_cars=6)
        at = run_up_on_the_road(self, s.c)
        self.assertEqual(s.c.get_race_state()["course_code"], "r_deepforest")
        self.assertEqual(bool(s.logged("rolling start in two files")), files)
        self.assertEqual(bool([d for d in at if -164 <= d <= -136]), files, at)

    def test_it(self):
        self.sunday_cup()
        self.start(False)


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestMods(TestNoMods):
    """Z-tune with Spec II's content, Rygar Edition and an installed mod, whose own event is there. Then another day without any of them, on the
    same card: that event is gone, and the Sunday Cup starts as GT4 has it."""
    variant, ini = "ztune_specii", RYGAR
    MOD = {"mod.ini": "name = Crest Cup\nformat = 2\n[feature:cup]\nname = A cup\nevents = events\n",
           "events/crestcup.ini": "[event]\ntitle = Crest Cup\nleague = beginner\n[field]\nopponents = civic_r_97, civic_sir2_95, "
                                  "_206cc_20_01, megane_20_ide_00, _106_s16_03\n[race1]\ncourse = r_deepforest\nlaps = 1\n"}

    def setUp(self):
        self.mods = Path(tempfile.mkdtemp(prefix="gt4_rygar_crest."))
        self.addCleanup(shutil.rmtree, self.mods, True)
        for path, text in self.MOD.items():
            file = self.mods / "Crest Cup" / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text)
        self.env = {**COURSE, "GT4_MODS_DIR": gt4_auto.to_wine_path(self.mods)}
        super().setUp()

    def find(self):
        """The Beginner hall at the mod's event (the line at the bottom begins with its name): whether it is there."""
        s = self.s
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        for _ in range(30):
            if any(t["words"].startswith("Crest Cup:") for t in s.ui()["words"]):
                return True
            s.press("down", settle=0.35)
        return False

    def test_it(self):
        s = self.s
        self.assertTrue(self.find(), "the mod's event is not in the hall")
        s.press("cross", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.look(1.0)
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        s.look(1.0)
        self.start(True)
        before = s.logged("race: over")
        s.c.resume()
        s.c.set_speed(16)
        s.wait_page("PrizeRoot", focus="OK", timeout=150)
        s.c.set_speed(s.speed)
        self.assertGreater(len(s.logged("race: over")), len(before))
        s.leave_event_to_map()
        s.look(3.0)
        credits, card = s.credits(), s.save_card(s.artifacts / "card")
        s.close(False)

        shutil.rmtree(self.mods / "Crest Cup")
        self.s = s = Career.start(type(self).__name__ + "Gone", "original", ini=PLAIN, card=card, env=self.env)
        s.boot_to_map()
        self.assertEqual(s.credits(), credits)
        self.assertFalse(self.find(), "the event of a mod that is gone")
        s.back_to_map()
        self.sunday_cup()
        self.start(False)


class TestReplay(career.TestReplayOfTheClubmanCup):
    """The race's replay has every car on the crest too: from memory, from the card, and from the card with the mods gone."""
    env = {**career.TestReplayOfTheClubmanCup.env, **COURSE}

    def watch(self, mode, until=10 ** 9):
        seen = super().watch(mode, until)
        print(f"  run mode {mode}: {len(seen)} moments, {len(self.s.logged('the line has no road at'))} cars put on the crest so far", flush=True)
        self.assertTrue(self.s.logged("the line has no road at"))
        return seen

    def test_after_demo_and_saved_replay(self):  # (named here too: tools/dev test finds only what is in the file)
        super().test_after_demo_and_saved_replay()


if __name__ == "__main__":
    unittest.main(verbosity=2)
