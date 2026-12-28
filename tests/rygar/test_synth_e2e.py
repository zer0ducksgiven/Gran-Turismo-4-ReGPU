#!/usr/bin/env python3
"""Z-tune's Event Synthesizer and Championship Builder with Rygar Edition on: the port's own journeys through them
(tests/regression/test_synthesizers.py), on a card with a car.

  python3 tests/rygar/test_synth_e2e.py -v [Class…]
"""
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gtmode, saved  # noqa: E402
import test_synthesizers  # noqa: E402


RUN_RACE = gtmode.GTModeSession.run_race


def weekend(s, win=False, **more):
    """run_race under Rygar Edition's rules: Start opens the session first, left here without a lap."""
    assert "Qualifying" in s.tip(), s.tip()
    s.press("cross", settle=1.0)
    s.c.wait_for_race(timeout=60, min_cars=2)
    s.leave_session()
    s.wait_for(lambda ui: s.page(ui) in ("RaceEventRoot", "ChampionshipRoot") and s.focus(ui) == "Start", "the menu after the session", 40)
    s.look(1.0)
    assert "start last" in s.tip(), s.tip()
    return RUN_RACE(s, win=win, **more)


class Synth(unittest.TestCase):
    variant = ""

    def rules(self, s, code):
        """All of the mod's race rules are on for it, and it rolls to the line in two files."""
        self.assertRegex(s.logged(f"rygar: {code}")[-1], r"penalties [1-9]\d* s, disqualification [\d.]+ g, start the course's, in two files if it rolls, qualifying on")
        self.assertTrue(s.logged("rolling start in two files"))
        self.assertTrue(s.logged("rygar: weather of am_zz"))

    def test_it(self):
        env = {"GT4_RYGAR": "1", "GT4_RYGAR_TIPS": "0", "GT4_REGRESSION_SAVE": str(saved())}
        with mock.patch.dict(os.environ, env), mock.patch.object(gtmode, "_existing_card", None), \
                mock.patch.object(Career, "run_race", weekend, create=True), mock.patch.object(gtmode, "GTModeSession", Career):
            test_synthesizers.SynthesizerRegression.play(self, self.variant, "existing")

    def single_race(self, s):
        test_synthesizers.SynthesizerRegression.single_race(self, s)
        self.rules(s, "am_zzsynthx_0001")

    championship = test_synthesizers.SynthesizerRegression.championship

    def finish_season(self, s):
        test_synthesizers.SynthesizerRegression.finish_season(self, s)
        self.rules(s, "am_zzcb02x_0202")


class TestSynthZtune(Synth):
    variant = "ztune"


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestSynthSpecII(Synth):
    variant = "ztune_specii"


class TestDragStrip(unittest.TestCase):
    """A race down the drag strip has neither the session nor the two files; nor has one on dirt or snow (the same question of the
    course, vspec_synth.cpp gt4_rygar_qualify_on), which this save has no tyres for."""

    def test_it(self):
        with tempfile.TemporaryDirectory() as tmp:
            shutil.copytree(saved(), tmp, dirs_exist_ok=True)
            (Path(tmp) / "synth.ini").write_text("course=lasvegas\nlaps=1\nlevel=3\n")
            s = Career.start("TestDragStrip", card=Path(tmp))
        try:
            s.boot_to_map()
            s.open_map_icon("Synthesizer", "SynthMenu")
            s.wait_page("SynthMenu", focus="Start")
            s.press("cross", settle=0.8)
            s.wait_page("RaceEventRoot", focus="Start", timeout=30)
            s.look(1.0)
            self.assertNotIn("Qualifying", s.tip())
            s.press("cross", settle=1.0)
            self.assertEqual(len(s.c.wait_for_race(timeout=60, min_cars=2)["cars"]), 2)
            self.assertFalse(s.logged("rolling start in two files"))
        finally:
            s.close(gone_wrong(self))


del Synth
if __name__ == "__main__":
    unittest.main(verbosity=2)
