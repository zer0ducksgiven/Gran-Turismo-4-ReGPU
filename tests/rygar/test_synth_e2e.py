#!/usr/bin/env python3
"""Z-tune's Event Synthesizer and Championship Builder with Rygar Edition on: the port's own journeys through them
(tests/regression/test_synthesizers.py), on a card with a car.

  python3 tests/rygar/test_synth_e2e.py -v [Class…]
"""
import os
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import gtmode, saved  # noqa: E402
import test_synthesizers  # noqa: E402


class Synth(unittest.TestCase):
    variant = ""

    def test_it(self):
        env = {"GT4_RYGAR": "1", "GT4_RYGAR_TIPS": "0", "GT4_REGRESSION_SAVE": str(saved())}
        with mock.patch.dict(os.environ, env), mock.patch.object(gtmode, "_existing_card", None):
            test_synthesizers.SynthesizerRegression.play(self, self.variant, "existing")

    single_race = test_synthesizers.SynthesizerRegression.single_race
    championship = test_synthesizers.SynthesizerRegression.championship
    finish_season = test_synthesizers.SynthesizerRegression.finish_season


class TestSynthZtune(Synth):
    variant = "ztune"


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestSynthSpecII(Synth):
    variant = "ztune_specii"


del Synth
if __name__ == "__main__":
    unittest.main(verbosity=2)
