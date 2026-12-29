#!/usr/bin/env python3
"""Free Qualify, the practice before a championship's round, on a grid of more than GT4's six cars: every car starts where its
lap puts it, and the page shows the laps. (The best lap of all gave the sixth place from the back: the cars past the sixth had
lost theirs by the time the grid was made.)

  python3 tests/rygar/test_free_qualify_e2e.py -v [Class…]      (side_by_side.sh runs the classes two at once)

Without mods, with them, and with mods that are gone since. Needs a build and the disc; Spec II's image for some.
"""
import struct
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_championship_grid_e2e as series  # noqa: E402
from test_career_e2e import ms  # noqa: E402

CARS = series.CARS
LAP, SLOT = 0x71C, 0x3444  # a car's best lap, ms; an entry's place on the grid, 0 first


class Practice(series.Left):
    """The World Compact Car Race's first round, with a practice before it in which the player has the best lap of all."""
    cars, button = CARS, "FreeQualify"
    shown = False  # the page has a column of lap times (Rygar Edition's)

    def word(self, addr):
        return struct.unpack("<I", self.s.c.read_mem(addr, 4))[0]

    def entries(self):
        """The race's entries, the player's first."""
        entries = self.word(self.s.c.get_race_state()["race_org_addr"] + 0x60)
        self.assertEqual(self.word(entries), self.cars)
        return [self.word(self.word(entries + 8) + 4 * i) for i in range(self.cars)]

    def begin(self):
        s = self.s
        s.move_focus_to(self.button)
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=self.cars)
        s.look(1.0)

    def opened(self):
        return (self.s.logged("event: page: ChampionshipRoot") or [""])[-1]

    def back(self, before):
        """The page again, not the one left for the session: that is what is seen until this one opens."""
        self.s.wait_for(lambda _ui: self.opened() not in ("", before), "the championship's page", 60)
        self.s.wait_page("ChampionshipRoot", timeout=60)
        self.s.look(1.5)

    def practice(self, best=True):
        """Until every car has a lap, the player's then the best (or the worst) of them all; the laps by entry."""
        s = self.s
        self.begin()
        best_laps = lambda: [c["best_lap_ms"] for c in s.c.get_race_state()["cars"]]  # noqa: E731
        s.c.set_speed(16.0)
        end = time.monotonic() + 200
        while not all(best_laps()):
            self.assertLess(time.monotonic(), end, best_laps())
            time.sleep(0.2)
        s.c.set_speed(s.speed)
        s.press("start", settle=0.6)
        others, mine = best_laps()[1:], self.word(self.entries()[0] + 0x18) + LAP
        s.c.write_mem(mine, u32=min(others) - 1 if best else max(others) + 1)
        laps = [self.word(mine), *others]
        s.press("down", settle=0.4)
        before = self.opened()
        s.press("cross", settle=1.0)
        self.back(before)
        print(type(self).__name__, "laps:", laps, flush=True)
        return laps

    def page(self):
        """Every row of the page's list, by its number: the lap it shows."""
        s, seen = self.s, {}
        for button, end in (("l1", 1), ("r1", self.cars)):
            for _ in range(self.cars):
                seen.update({number: lap for number, _, lap in s.rows()})
                if end in seen:
                    break
                s.press(button, settle=0.3)
        self.assertEqual(sorted(seen), list(range(1, self.cars + 1)))
        return [seen[k] for k in sorted(seen)]

    def check_page(self, laps):
        self.assertEqual([ms(t) for t in self.page()] if self.shown else set(self.page()), sorted(laps) if self.shown else {""})

    def check_grid(self, laps):
        """Start: they stand in the order of their laps, and the race runs to its end."""
        s = self.s
        order = sorted(range(self.cars), key=lambda i: (laps[i], i))
        s.move_focus_to("Start")
        s.press("cross", settle=1.0)
        s.c.wait_for_race(timeout=60, min_cars=self.cars)
        slots = [self.word(e + SLOT) for e in self.entries()]
        print(type(self).__name__, "places:", slots, flush=True)
        self.assertEqual(slots, [order.index(i) for i in range(self.cars)])
        s.screenshot("race")

    def finish(self):
        s = self.s
        s.c.set_speed(16)
        s.wait_for(lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"), "the race's end", 180)
        s.c.clear_inputs()
        s.c.set_speed(s.speed)
        for _ in range(5):
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)


class TestNoMods(Practice):
    """GT4 as it was: the best lap is the first place and the worst the last, and the next round knows nothing of them."""

    def test_it(self):
        s = self.s
        self.info()
        self.enter()
        self.assertEqual(set(self.page()), {""})
        laps = self.practice(best=False)
        self.assertEqual(s.rows()[-1][0], self.cars)  # (a long list opens where the player is)
        self.check_page(laps)
        laps = self.practice()
        s.screenshot("practised")
        self.check_page(laps)
        self.check_grid(laps)
        self.finish()
        s.move_focus_to("Next")
        before = self.opened()
        s.press("cross", settle=1.5)
        self.back(before)
        self.assertEqual(set(self.page()), {""})


class TestNoModsSix(TestNoMods):
    """GT4's own six."""
    cars, ini = 6, (*series.PLAIN, "grid_cars = 6")


class TestMods(TestNoMods, series.TestInstalledMod):
    """An installed mod's championship, for which Rygar Edition asks no qualifying, with Spec II's content: its page has the laps."""
    variant, shown, ini = "ztune_specii", True, ("rygar = true", f"grid_cars = {CARS}")


class TestModsSix(TestMods):
    cars, ini = 6, ("rygar = true", "grid_cars = 6")


class TestAsked(Practice):
    """Where Rygar Edition asks for the session, Start runs it: the cars stand as the page says."""
    variant, shown, ini = "ztune_specii", True, ("rygar = true", f"grid_cars = {CARS}")
    button = "Start"

    def test_it(self):
        self.info()
        self.enter()
        self.assertEqual(set(self.page()), {""})
        laps = self.practice()
        self.check_page(laps)
        self.check_grid(laps)
        self.finish()


class TestModsGone(Practice, series.TestModsGone):
    """Gran Turismo All Stars, begun with Spec II's cars and gone on with when no mod is there: a practice before either round."""

    def test_it(self):
        self.info()
        self.enter()
        self.check_grid(self.practice())
        first = self.field()
        self.finish()
        self.another_day(self.leave("card"))
        laps = self.practice()
        self.check_page(laps)
        self.check_grid(laps)
        self.same(first, self.field())  # (and that some of those cars are gone)
        self.finish()


if __name__ == "__main__":
    unittest.main(verbosity=2)
