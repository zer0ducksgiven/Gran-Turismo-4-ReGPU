#!/usr/bin/env python3
"""A texture pack's names (src/hal/texpack.cpp) are PCSX2's, whenever the look through the pack is done (gt4-reports issue 120: a part of
Route 5's sky stayed GT4's own beside the pack's sunset).

The game has decoded a course's textures before it knows the pack: it knows them again by their content, without reading them. Their names
were then made from what lay in the GS' memory instead, and kept.

  python3 tests/rygar/test_texture_names_e2e.py -v      (no pack is needed: the names are only told, GT4_PACK_NAMES)
"""
import re
import sys
import time
import unittest
from pathlib import Path

from common import race, still
from gt4_auto import to_wine_path  # noqa: E402

LATE = Path(__file__).resolve().parents[2] / "build" / "rygar" / "names"


class TestNames(unittest.TestCase):
    def names(self, late):
        """Those of the start, told from the first picture on or only once the race stands there."""
        LATE.mkdir(parents=True, exist_ok=True)
        file = LATE / "late.txt"
        file.unlink(missing_ok=True)
        env = {"GT4_PACK_NAMES": "1", "GT4_PACK_DIR": to_wine_path(LATE / "none")}
        inst = race(course="r_route5_club", cars=1, env={**env, "GT4_PACK_LATE": to_wine_path(file)} if late else env)
        try:
            g = inst.client
            still(g, 1)
            g.step(30)
            if late:
                self.assertFalse(self.told(inst))
                file.touch()
                time.sleep(.5)
                g.step(30)
            return self.told(inst)
        finally:
            inst.close()

    @staticmethod
    def told(inst):
        return set(re.findall(r"texname: (\S+)", Path(inst.log_path).read_text(errors="replace")))

    def test_early_and_late(self):
        early, late = self.names(False), self.names(True)
        self.assertGreater(len(late), 60)
        texels = {}  # palette, part and format: the textures early
        for n in early:
            texels.setdefault(n.split("-", 1)[1], set()).add(n)
        wrong = sorted(n for n in late if n not in early and n.split("-", 1)[1] in texels and "-r" not in n)
        self.assertFalse(wrong)  # (64 of them)


if __name__ == "__main__":
    unittest.main(verbosity=2)
