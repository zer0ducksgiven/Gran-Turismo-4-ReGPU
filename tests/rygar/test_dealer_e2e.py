#!/usr/bin/env python3
"""Rygar Edition's used car dealer and what it adds to an event's page, through the game's menus.

  python3 tests/rygar/test_dealer_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import re
import shutil
import sys
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gtmode, rich  # noqa: E402
from test_career_e2e import Game  # noqa: E402

CAR = ("Name", "Price", "Spec1", "Spec2", "Spec3")  # name, price, power, torque, miles


class Page(Game):
    """The dealer's page, read from the screen."""
    card = staticmethod(rich)

    def lot(self, icon="UsedCarAsia"):
        self.s.open_map_icon(icon, "UsedCarRoot")
        self.s.look(0.6)

    def widgets(self, ui=None):
        return {w["text"]: w for w in (ui or self.s.ui())["widgets"] if w.get("text") and w.get("visible")}

    def cards(self, ui=None):
        """The cards from the top left: (card, its texts)."""
        ui = ui or self.s.ui()
        shown = [w for w in ui["widgets"] if re.fullmatch(r"Card\d", w.get("text") or "") and w.get("visible")]
        words = {}
        for t in ui["words"]:
            words.setdefault(t["parent"], {})[t["name"]] = t["words"].strip()
        cards = [(w["text"], words.get(w["addr"], {})) for w in sorted(shown, key=lambda w: (w["y"], w["x"]))]
        return [(card, car) for card, car in cards if car]  # (a card without a car is not drawn)

    def at(self, ui=None):
        """The car the cursor is on; None: on something else."""
        ui = ui or self.s.ui()
        return dict(self.cards(ui)).get(self.s.focus(ui), {}).get("Name")

    def names(self):
        return [car["Name"] for _, car in self.cards()]

    def number(self):
        """N cars, or n of N cars."""
        n = [int(x) for x in re.findall(r"\d+", self.s.words("Count")[0])]
        return n[0], n[-1]

    def keys(self, *buttons, settle=0.15):
        for b in buttons:
            self.s.press(b, settle=settle)

    def every_car(self):
        """All the list's cars, page by page."""
        cars = {}
        while True:
            now = [tuple(car.get(k) for k in CAR) for _, car in self.cards()]
            if all(car in cars for car in now):
                return list(cars)
            cars.update(dict.fromkeys(now))
            self.keys("r1", settle=0.35)

    def buy(self):
        """The car whose page is open: bought, and the player in it."""
        s = self.s
        s.press("cross", settle=0.6)
        s.wait_for(lambda ui: s.focus(ui) == "Cancel", "the purchase's window")
        self.keys("right", "cross", settle=0.6)
        s.wait_for(lambda ui: s.focus(ui) == "Yes", "Get in this car now?", 30)
        s.press("cross", settle=0.8)
        if s.page(s.ui()) == "GetCarRoot":
            s.press("cross", settle=0.8)

    def menu(self):
        """The filter the cursor is on."""
        ui = self.s.ui()
        x = [w for w in ui["widgets"] if w.get("focused") and w.get("visible")][-1]["x"]
        menus = {name: w["x"] for name, w in self.widgets(ui).items() if name in ("Country", "Maker", "Train", "Sort")}
        return max((at, name) for name, at in menus.items() if at <= x + 1)[1]

    def choose(self, menu, down):
        """An entry of a filter: the cursor goes up from the list's top to the first filter."""
        order = ["Country", "Maker", "Train", "Sort"]
        self.assertEqual(self.menu(), "Country")
        self.keys(*["right"] * order.index(menu), "cross", settle=0.35)
        self.keys(*(["down"] * down if down > 0 else ["up"] * -down))
        self.keys("cross", settle=0.6)
        self.keys(*["left"] * order.index(menu), settle=0.25)


class TestSameCars(Page):
    """The one page has the three lots' cars, each as GT4's own page has it."""
    variant = "original"

    def test_the_lots(self):
        self.lot()
        ours = self.every_car()
        self.assertEqual(len(ours), self.number()[1])
        prices = [int(re.sub(r"\D", "", car[1])) for car in ours]
        self.assertEqual(prices, sorted(prices))
        self.s.close(False)
        self.s = Career.start("TestSameCars_gt4", self.variant, ini=(*self.ini, "rygar_off = dealer"), card=self.card())
        self.s.boot_to_map()
        theirs = []
        for lot in ("UsedCarAsia", "UsedCarUSA", "UsedCarEU"):
            self.s.open_map_icon(lot, "UsedCarRoot")
            self.s.look(0.5)
            seen, still = [], 0
            while still < 6:
                ui, new = self.s.ui(), 0
                rows = {}
                for t in ui["words"]:
                    rows.setdefault(t["parent"], {})[t["name"]] = t["words"].strip()
                for row in rows.values():
                    if all(row.get(k) for k in CAR) and (car := tuple(re.sub(r"^(Power|Torque|Mileage):", "", row[k]) for k in CAR)) not in seen:
                        seen.append(car)
                        new = 1
                still = 0 if new else still + 1
                self.keys("down", settle=0.05)
            theirs += seen
            self.s.back_to_map()
        self.assertEqual(sorted(ours), sorted(theirs))


class TestDealer(Page):
    """Filters, sorting, the cursor, a purchase, leaving."""

    def test_the_page(self):
        s = self.s
        self.lot()
        shown, everything = self.number()
        self.assertEqual(shown, everything)
        self.assertGreater(everything, 60)
        first = self.names()
        self.assertEqual(len(first), 6)
        self.assertEqual(self.at(), first[0])
        self.assertIn(first[0], s.tip())
        self.keys("right")
        self.assertEqual(self.at(), first[1])
        self.keys("down", "down", "left", settle=0.3)
        self.assertEqual(self.at(), first[4])
        self.keys("down", settle=0.4)
        self.assertEqual(self.names()[:4], first[2:])
        self.keys("r1", settle=0.4)
        self.assertNotIn(self.at(), first)
        self.assertIn(self.at(), s.tip())  # (the same card, another car)
        self.keys("l1", "l1", settle=0.4)
        self.assertEqual(self.names(), first)
        # to the filters and back
        while self.at():
            self.keys("up", settle=0.25)
        self.choose("Country", 1)
        german, _ = self.number()
        self.assertLess(german, everything)
        self.choose("Sort", 1)
        prices = [int(re.sub(r"\D", "", car["Price"])) for _, car in self.cards()]
        self.assertEqual(prices, sorted(prices, reverse=True))
        self.assertEqual(self.number()[0], german)
        self.choose("Country", -1)
        self.assertEqual(self.number()[0], everything)
        self.choose("Sort", -1)
        self.assertEqual(self.names(), first)
        # the maker's list is long: its last entry is reached and drawn on the screen
        self.keys("right", "cross", *["down"] * 40, settle=0.12)
        s.look(0.4)
        s.screenshot("maker_menu")
        focused = [w for w in s.ui()["widgets"] if w.get("focused") and w.get("visible")][-1]
        self.assertTrue(0 < focused["y"] < 440, focused)
        self.keys("cross", settle=0.6)
        self.assertLess(self.number()[0], everything)

    def test_a_purchase(self):
        s = self.s
        self.lot()
        self.keys("down", "right", "down", "down", settle=0.3)
        car, page = self.at(), self.names()
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        s.press("triangle", settle=1.0)
        s.wait_page("UsedCarRoot", timeout=20)
        s.look(0.6)
        self.assertEqual((self.at(), self.names()), (car, page))  # where it was
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        self.buy()
        s.wait_page("UsedCarRoot", timeout=30)
        s.look(0.8)
        self.assertEqual(self.at(), car)
        self.assertIn("SoldOut", dict(self.cards())[s.focus(s.ui())])
        self.assertIn("Sold", s.tip())
        s.press("cross", settle=0.6)
        self.assertEqual(s.page(s.ui()), "UsedCarRoot")  # sold: nothing opens
        # the map again, on its icon; the dealer starts over
        s.press("triangle", settle=1.0)
        s.wait_for(s.on_map, "the map") if s.focus(s.ui()) == "BeginnerHall" else s.wait_page("TopRoot")
        self.assertEqual(s.focus(s.ui()), "UsedCarAsia")
        s.press("cross", settle=1.0)
        s.wait_page("UsedCarRoot")
        s.look(0.6)
        self.assertEqual(self.at(), self.names()[0])


class TestEveryWay(Page):
    """The map's three icons and the Quick Menu's lots open the same page."""

    def test_the_icons(self):
        pages = []
        for lot in ("UsedCarAsia", "UsedCarUSA", "UsedCarEU"):
            self.lot(lot)
            pages.append((self.number(), self.names()))
            self.s.press("triangle", settle=0.8)
            self.s.wait_for(lambda ui: self.s.focus(ui) == lot, lot + " on the map again")
        self.assertEqual(pages, [pages[0]] * 3)
        self.assertTrue(self.s.open_quick_menu())
        for lot in ("UsedJP", "UsedEU"):
            self.s.move_focus_to(lot)
            self.s.press("cross", settle=1.0)
            self.s.wait_page("UsedCarRoot")
            self.s.look(0.6)
            self.assertEqual((self.number(), self.names()), pages[0])
            if lot == "UsedJP":
                self.s.back_to_map()
                self.assertTrue(self.s.open_quick_menu())


class TestEventPage(Page):
    """MR Challenge in a front-wheel drive: its rules' icons, Buy Used, and the event again in the car bought."""
    variant = "original"

    def open(self, down):
        self.s.open_map_icon("BeginnerHall", "EventHallRoot")
        self.keys(*["down"] * down, settle=0.4)
        self.s.press("cross", settle=0.8)
        self.s.wait_page("EventInfoDialog", focus="OK")
        self.s.look(0.5)

    def test_buy_used(self):
        s = self.s
        self.open(4)
        title = s.words("label", "Title")[-1]
        self.assertEqual(title, "MR Challenge")
        self.assertEqual([s.words("words", f"Rule{i}")[0] for i in range(5)], ["Qualify", "Standing", "5 s", "6 g", "Weather"])
        event_tip = s.tip()
        self.keys("up", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Rule0")
        self.assertIn("Qualifying", s.tip())
        self.keys("right", "right", settle=0.3)
        self.assertIn("5 seconds", s.tip())
        self.keys("right", "right", "right", settle=0.3)
        self.assertEqual(s.focus(s.ui()), "Rule4")
        self.keys("down", settle=0.4)
        self.assertEqual((s.focus(s.ui()), s.tip()), ("OK", event_tip))
        self.keys("left", settle=0.3)
        self.assertEqual(s.focus(s.ui()), "BuyUsed")
        s.press("cross", settle=1.0)
        s.wait_page("UsedCarRoot")
        s.look(0.6)
        self.assertEqual(s.words("Event"), ["Cars for " + title])
        shown, everything = self.number()
        self.assertTrue(0 < shown < everything)
        self.assertEqual({car["Spec0"] for _, car in self.cards()}, {"MR"})
        car = self.at()
        # a look at one and back: still the event's; left: the event's window again
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        s.press("triangle", settle=1.0)
        s.wait_page("UsedCarRoot")
        s.look(0.5)
        self.assertEqual((self.number(), self.at()), ((shown, everything), car))
        s.press("triangle", settle=1.0)
        s.wait_page("EventInfoDialog", focus="OK")
        # and one bought
        self.keys("left", settle=0.3)
        s.press("cross", settle=1.0)
        s.wait_page("UsedCarRoot")
        s.look(0.5)
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        self.buy()
        s.wait_page("EventInfoDialog", focus="OK", timeout=30)
        self.assertEqual(s.words("label", "Title")[-1], title)
        s.press("cross", settle=1.2)
        s.wait_page("EventCourseRoot", focus="CourseItem")
        # from the map the dealer has every car again
        s.back_to_map()
        self.lot()
        self.assertEqual(s.words("Event"), [""] if s.words("Event") else [])
        self.assertEqual(self.number(), (everything, everything))


class TestEventRules(Page):
    """The icons follow the settings."""
    variant = "ztune"
    ini = ("rygar = true", "rygar_off = qualifying,weather,dealer", "rygar_penalty_s = 3", "rygar_dq_g = 8.5")
    open = TestEventPage.open

    def test_the_row(self):
        self.open(0)
        seen = self.widgets()
        self.assertEqual([self.s.words("words", f"Rule{i}") for i in range(5)], [["Standing"], ["3 s"], ["8.5 g"], [], []])
        self.assertNotIn("BuyUsed", seen)
        self.assertIn("Garage", seen)


class TestNewWeek(Page):
    """A week on: GT4's own word that the cars have changed, then the new ones, and the choices made before start afresh."""

    def test_it(self):
        s = self.s
        self.lot()
        before = self.every_car()
        s.back_to_map()
        s.open_map_icon("RygarCircuit", "RygarCircuitRoot")  # (each look at a trial's menu is a day)
        s.press("cross", settle=0.8)
        s.wait_page("RygarTrialRoot")
        for _ in range(8):
            s.press("cross", settle=1.5)
            s.wait_page("LicenseRoot", focus="Start", timeout=40)
            s.press("triangle", settle=1.0)
            s.wait_page("RygarTrialRoot", timeout=40)
        s.back_to_map()
        s.move_focus_to("UsedCarAsia")
        s.press("cross", settle=1.0)
        s.wait_page("ConfirmDialog", focus="OK")
        s.look(0.5)
        s.screenshot("new_week")
        s.press("cross", settle=0.8)
        s.wait_for(lambda ui: re.fullmatch(r"Card\d", s.focus(ui) or ""), "the cursor on a car")
        after = self.every_car()
        self.assertGreater(len(after), 20)
        self.assertNotEqual(set(before), set(after))
        s.back_to_map()
        self.lot()  # (said once)


class TestRandomLots(Page):
    """Z-tune's random used car lots on the one page: badges, the same price on a car's own page, its parts, and they come with it."""

    seed = "1B2C3D4E"  # (the card's own number)

    def card(self):
        new = gtmode.ROOT / "build" / ("rygar_card_" + type(self).__name__)
        shutil.rmtree(new, ignore_errors=True)
        shutil.copytree(rich(), new)
        (new / "usedcars.ini").write_text(f"[used]\nseed={self.seed}\n")
        return new

    def badged(self, word):
        """The cards that wear a badge: their widgets' names."""
        ui = self.s.ui()
        badge = {t["parent"] for t in ui["words"] if t["words"].strip() == word}
        cards = [w for w in ui["widgets"] if re.fullmatch(r"Card\d", w.get("text") or "")]
        at = [w for w in ui["widgets"] if w.get("addr") in badge]
        return [c["text"] for b in at for c in cards if 0 <= b["x"] - c["x"] < c["w"] and 0 <= b["y"] - c["y"] < c["h"]]

    def test_it(self):
        s = self.s
        self.lot()
        self.assertTrue(s.logged("used lots: week"))
        everything = self.number()[1]
        self.assertGreater(everything, 60)
        for step in range(everything * 2):  # card by card: a tuned one, its badge under it
            if "Tuned" in s.tip():
                break
            self.keys(*(("right",) if step % 2 == 0 else ("left", "down")), settle=0.25)
        want = s.focus(s.ui())
        self.assertIn("Tuned", s.tip())
        self.assertIn(want, self.badged("TUNED"))
        self.assertEqual("rare" in s.tip(), want in self.badged("RARE"))
        s.screenshot("tuned")
        car, price = self.at(), dict(self.cards())[want]["Price"]
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        s.look(0.5)
        s.screenshot("tuned_car")
        self.assertIn(re.sub(r"\D", "", price), [re.sub(r"\D", "", t["words"]) for t in s.ui()["words"]])
        s.move_focus_to("Parts")
        s.press("cross", settle=1.0)
        s.look(0.4)
        s.screenshot("parts")
        ticked = [n for n in range(16) if " ".join(s.words(f"line{n}")).strip()]  # the clipboard with its parts
        self.assertTrue(ticked)
        s.press("triangle", settle=0.8)  # puts it away, and stays on the car's page
        s.wait_page("BuyCarRoot")
        s.move_focus_to("Buy")
        self.buy()
        s.wait_page("UsedCarRoot", timeout=30)
        s.look(0.8)
        self.assertEqual(self.at(), car)
        self.assertIn("SoldOut", dict(self.cards())[s.focus(s.ui())])
        kept = int(re.search(r"with (\d+) parts", s.logged("used lots: bought into")[-1])[1])
        built = int(re.search(r"with its (\d+) parts", s.logged("used lots: garage slot")[-1])[1])
        self.assertEqual(kept, built)
        self.assertEqual(kept, len(ticked))


class TestRandomLots2(TestRandomLots):
    """Another card's."""
    seed = "00C0FFEE"


class TestDealerOff(Page):
    """With its features off the pages are GT4's own."""
    ini = ("rygar = true", "rygar_off = qualifying,start_types,penalties,disqualification,weather,dealer")
    open = TestEventPage.open

    def test_the_pages(self):
        s = self.s
        self.open(0)
        seen = self.widgets()
        self.assertNotIn("BuyUsed", seen)
        self.assertEqual([self.s.words("words", f"Rule{i}") for i in range(5)], [[]] * 5)
        self.assertEqual(seen["Regulation"]["h"], 220)
        s.press("triangle", settle=0.6)
        s.back_to_map()
        s.open_map_icon("UsedCarAsia", "UsedCarRoot")
        self.assertTrue((s.focus(s.ui()) or "").startswith("Item"))


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestSpecII(Page):
    """The page with Spec II's menus."""
    variant = "ztune_specii"

    def test_the_page(self):
        self.lot()
        self.assertEqual(len(self.names()), 6)
        self.keys("r1", "down", settle=0.4)
        self.s.press("cross", settle=1.0)
        self.s.wait_page("BuyCarRoot", focus="Buy", timeout=20)


if __name__ == "__main__":
    unittest.main(verbosity=2)
