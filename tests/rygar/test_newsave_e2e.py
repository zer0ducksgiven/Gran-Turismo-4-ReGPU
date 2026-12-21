#!/usr/bin/env python3
"""The first hour of a new career with Rygar Edition on: an empty memory card, no car, no licence, its one-time tips shown.

  python3 tests/rygar/test_newsave_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import os
import re
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gtmode  # noqa: E402
from test_circuit_e2e import NAMED, Pages, ms  # noqa: E402
from test_dealer_e2e import Page  # noqa: E402


class FirstHour(Pages, Page):
    """The Circuit Experience without a car, its first cups' money, a used car bought with it, an event entered, and all of
    that there after the next start."""
    env = {"GT4_RYGAR_TIPS": "1"}

    def card(self):
        return None

    def ok(self, words):
        """A tip, once."""
        s = self.s
        ui = s.wait_page("ConfirmDialog", focus="OK", timeout=20)
        self.assertIn(words, " ".join(t["words"].replace("\n", " ") for t in ui["words"]))
        s.press("cross", settle=0.8)
        s.look(0.6)

    def first_car(self, money):
        """The first car on the page that the money is enough for: what it costs."""
        s = self.s
        for _ in range(60):
            car = dict(self.cards())[s.focus(s.ui())]
            price = int(re.sub(r"\D", "", car["Price"]))
            if price <= money:
                break
            self.keys("right", settle=0.3)
        else:
            self.fail(f"no car for {money}")
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        self.buy()
        return price

    def test_it(self):
        s = self.s
        if self.variant != "original":
            self.assertTrue(s.open_quick_menu())  # (it crashed once without a car)
            self.assertEqual(s.quick_menu_dealer(), "no car")
            s.close_quick_menu()
        s.move_focus_to("RygarCircuit")
        s.press("cross", settle=1.0)
        self.ok("Win a cup in every sector")
        self.assertEqual(s.words("Count"), ["Cups 0 of 97"])
        self.circuit("20r60r")
        first, second, lap = NAMED["20r60r"].trials
        money = self.credits()
        self.assertEqual(money, 10000)
        for t in (first, second):
            self.trial(t.n)
            self.menu()
            self.drive(t)
            self.leave()
            self.assertEqual(self.result(), (3, 875, False))
            self.back()
            s.look(0.4)
        self.trial(2)
        self.menu()
        self.drive(lap, sum(lap.times[:2]) // 2 - 270)
        self.leave()
        self.assertEqual(self.result(), (3, 3500, False))
        self.back()
        s.look(0.4)
        self.assertEqual(self.credits(), money + 5250)
        s.back_to_map()

        # GT4 shows an event only to a player with a car: the first one is bought at the dealer's
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=0.8)
        s.wait_page("ConfirmDialog", focus="OK")
        s.press("cross", settle=0.8)
        s.back_to_map()
        s.open_map_icon("UsedCarAsia", "ConfirmDialog")
        self.ok("All used cars are on this one page")
        price = self.first_car(money + 5250)
        s.back_to_map()
        self.assertEqual(self.credits(), money + 5250 - price)

        # with it, the event's page: Buy Used, and back
        s.open_map_icon("BeginnerHall", "EventHallRoot")
        s.press("cross", settle=0.8)
        s.wait_page("EventInfoDialog", focus="OK")
        self.assertEqual(s.words("label", "Title")[-1], "Sunday Cup")
        s.look(0.5)
        self.keys("left", settle=0.3)
        self.assertEqual(s.focus(s.ui()), "BuyUsed")
        s.press("cross", settle=1.0)
        s.wait_page("UsedCarRoot")  # (the tip was shown)
        self.assertEqual(s.words("Event"), ["Cars for Sunday Cup"])
        s.press("triangle", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK", timeout=30)
        s.press("cross", settle=1.2)
        self.ok("Your best lap sets your place")
        s.wait_page("EventCourseRoot", focus="CourseItem")
        s.press("cross", settle=1.0)
        s.wait_page("EventCourseRoot", focus="ModeItem")
        s.press("cross", settle=2.0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        self.assertIn("Qualifying", s.tip())
        self.session(0)
        s.wait_page("RaceEventRoot", focus="Start", timeout=40)
        s.look(1.0)
        self.assertEqual(len(s.logged("rygar: tip")), 3)
        s.move_focus_to("Exit")
        s.press("cross", settle=1.0)
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross", settle=2.0)
        s.wait_for(lambda ui: s.page(ui) in ("EventHallRoot", "EventCourseRoot", "TopRoot"), "GT Mode again", 60)
        s.back_to_map()
        self.assertEqual(self.credits(), money + 5250 - price)
        s.look(3.0)  # GT4 saves by itself
        kept = gtmode.ROOT / "build" / f"rygar_card_first_{self.variant}"
        s.save_card(kept)
        s.close(False)

        self.s = s = Career.start(type(self).__name__ + "_again", self.variant, ini=self.ini, card=kept, env=self.env)
        s.boot_to_map()
        self.assertEqual(self.credits(), money + 5250 - price)
        self.hall()  # (no tip again)
        self.assertEqual(s.words("Count"), ["Cups 3 of 97"])
        self.circuit("20r60r")
        self.assertTrue(all(ms(best) for _, best, _ in self.shown()), self.shown())
        self.assertFalse(s.logged("rygar: tip"))


class TestOriginal(FirstHour):
    variant = "original"


class TestZtune(FirstHour):
    variant = "ztune"


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestSpecII(FirstHour):
    variant = "ztune_specii"

    def setUp(self):
        type(self).env = {**FirstHour.env, "GT4_SPECII_IMAGE": os.environ["GT4_SPECII_IMAGE"]}
        super().setUp()


if __name__ == "__main__":
    unittest.main(verbosity=2)
