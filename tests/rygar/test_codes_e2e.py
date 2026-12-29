#!/usr/bin/env python3
"""GT4's cheat codes at any time (Z-tune's "Cheat codes at any time"), typed on GT Mode's map as people type them (gt4-reports issue 119).

  - The code for money: straight through; with the Quick Menu, which its first Select opens, shut on the way; with every button held
    so long that it repeats. Each pays 10,000,000 and says so.
  - A wrong button in the middle: nothing.
  - The licences' code on the licence page, which changes nothing one sees there: it says so too.

Usage: python3 tests/rygar/test_codes_e2e.py -v
"""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong  # noqa: E402

MONEY = "select left right right down up up left down up right left down l1 r1 select".split()
LICENCES = "select r1 select r1 select l2 l2 r2 r2 l1 select l1 select".split()


class TestCodes(unittest.TestCase):
    def setUp(self):
        self.s = Career.start(type(self).__name__, "ztune", card=None)

    def tearDown(self):
        self.s.close(gone_wrong(self))

    def type_(self, keys, hold=.1):
        """The money it brought, and whether the game said that it took the code."""
        s = self.s
        money = s.credits()
        for k in keys:
            s.c.tap(k, duration=hold, wait=True)
            s.wait(.2)
        s.wait(1)
        said = "code has been accepted" in " ".join(t["words"] for t in s.ui()["words"]).replace("\n", " ")
        if said:
            s.press("cross", settle=.8)
        s.wait(.5)
        return s.credits() - money, said

    def test_they_work(self):
        s, paid = self.s, (10_000_000, True)
        s.boot_to_map()
        s.c.set_speed(1)  # (a button is held for as long as a hand holds it)
        s.speed = 1
        s.wait(1)
        for name, keys, hold in (("straight through", MONEY, .1), ("the menu shut", MONEY[:1] + ["triangle"] + MONEY[1:], .1),
                                 ("the menu shut with Select", MONEY[:1] + ["select"] + MONEY[1:], .1), ("held", MONEY, .55)):
            with self.subTest(name):
                self.assertEqual(self.type_(keys, hold), paid)
            s.move_focus_to("Home")
        self.assertEqual(self.type_(MONEY[:5] + ["r2"] + MONEY[6:]), (0, False))
        if not s.on_map(s.ui()):
            s.press("circle", settle=.8)
        s.move_focus_to("License")
        s.press("cross", settle=1.2)
        self.assertEqual(self.type_(LICENCES), (0, True))


if __name__ == "__main__":
    unittest.main(verbosity=2)
