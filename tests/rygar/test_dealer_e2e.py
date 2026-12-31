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
        """The cars shown and all there are."""
        end = time.monotonic() + 10  # (the page may be on its way in)
        while not (n := [m for line in self.s.logged("dealer: ") if (m := re.search(r"dealer: (\d+) of (\d+) cars", line))]) and time.monotonic() < end:
            self.s.look(0.2)
        n = n[-1]
        return int(n[1]), int(n[2])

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

    PLACES = {"Country": (0, 0), "Maker": (1, 0), "Train": (2, 0), "Least": (0, 1), "Most": (1, 1), "Sort": (2, 1)}

    def menu(self):
        """The filter the cursor is on."""
        ui = self.s.ui()
        at = [w for w in ui["widgets"] if w.get("focused") and w.get("visible")][-1]
        menus = {name: w for name, w in self.widgets(ui).items() if name in self.PLACES}
        return next(name for name, w in menus.items() if w["x"] <= at["x"] + 1 < w["x"] + w["w"] and w["y"] <= at["y"] + 1 < w["y"] + w["h"])

    def go(self, menu):
        """From one filter to another."""
        (x, y), (to, row) = self.PLACES[self.menu()], self.PLACES[menu]
        self.keys(*["down" if row > y else "up"] * abs(row - y), *["right" if to > x else "left"] * abs(to - x), settle=0.3)
        self.assertEqual(self.menu(), menu)

    def choose(self, menu, down):
        """An entry of a list, so many down (or up) from the one it is on."""
        self.go(menu)
        self.keys("cross", settle=0.35)
        self.keys(*(["down"] * down if down > 0 else ["up"] * -down))
        self.keys("cross", settle=0.6)

    KEYS = {**{d: ((int(d) - 1) % 3, (int(d) - 1) // 3) for d in "123456789"}, "0": (3, 1)}

    def type(self, menu, digits, delete=0):
        """A price typed on the game's own keyboard, whose cursor begins on the 5."""
        self.go(menu)
        self.keys("cross", settle=0.35)
        self.keys(*["square"] * delete)
        x, y = 1, 1
        for d in digits:
            to, row = self.KEYS[d]
            self.keys(*["down" if row > y else "up"] * abs(row - y), *["right" if to > x else "left"] * abs(to - x), "cross")
            x, y = to, row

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


class TestCarsComeLast(Page):
    """The page fades in first, its cars' models just after it: they stood on it before it was there."""

    def test_the_order(self):
        import io

        from PIL import Image, ImageChops, ImageStat
        self.s.move_focus_to("UsedCarAsia")
        g, slow, frames = self.s.c, 0.12, []
        g.set_speed(slow)
        g.set_input(buttons=["cross"])
        time.sleep(0.1 / slow)  # (six pictures)
        g.clear_inputs()
        start = time.monotonic()
        while (t := (time.monotonic() - start) * slow) < 1.5:
            frames.append((t, Image.open(io.BytesIO(g.screenshot()[0])).convert("RGB").resize((320, 224), Image.BOX)))
        g.set_speed(1)
        last = frames[-1][1]

        def there(box):  # when three quarters of it are there, from then on
            far = [ImageStat.Stat(ImageChops.difference(f.crop(box), last.crop(box))).sum[0] for _, f in frames]
            return max((t for (t, _), d in zip(frames, far) if d > max(far) * .25), default=0)
        words = max(there(box) for box in ((19, 108, 110, 117), (167, 155, 260, 164)))
        cars = [there(box) for box in ((30, 123, 78, 150), (178, 120, 230, 152), (178, 168, 230, 198))]
        self.assertGreater(min(cars), words - .05, (words, cars))  # (three pictures before it at most: 0.55 and 0.56; it was 0.51 and 0.16)
        self.assertLess(max(cars), words + .4, (words, cars))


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
        self.go("Maker")
        self.keys("cross", *["down"] * 40, settle=0.12)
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


class TestPrices(Page):
    """The least and the most a car may cost, typed on GT4's own keyboard."""

    def prices(self):
        return [int(re.sub(r"\D", "", car["Price"])) for _, car in self.cards()]

    def line(self, menu):
        return self.s.words("value", menu)

    def test_typed(self):
        s = self.s
        self.lot()
        everything = self.number()[1]
        self.assertEqual((self.line("Least"), self.line("Most")), (["Any"], ["Any"]))
        self.keys("up", settle=0.4)
        self.assertEqual(self.menu(), "Least")  # over the left column
        s.press("down", settle=0.4)
        self.keys("right", "up", settle=0.4)
        self.assertEqual(self.menu(), "Sort")  # over the right one
        # typed, one digit too many taken back, done with triangle
        self.type("Least", "120003")
        self.assertEqual(self.line("Least"), ["120,003_"])
        s.look(0.3)
        s.screenshot("keyboard")
        self.assertEqual(self.number(), (everything, everything))  # (not before it is done)
        self.keys("square")
        self.assertEqual(self.line("Least"), ["12,000_"])
        self.keys("triangle", settle=0.8)
        self.assertEqual((s.page(s.ui()), self.line("Least"), self.menu()), ("UsedCarRoot", ["12,000"], "Least"))
        dear = self.number()[0]
        self.assertTrue(0 < dear < everything)
        self.assertGreaterEqual(min(self.prices()), 12000)
        # the other end, done with Start; then both hold
        self.type("Most", "30000")
        self.keys("start", settle=0.8)
        self.assertEqual((self.line("Least"), self.line("Most")), (["12,000"], ["30,000"]))
        some = self.number()[0]
        self.assertTrue(0 < some < dear)
        self.choose("Sort", 1)
        self.assertLessEqual(max(self.prices()), 30000)
        self.assertGreaterEqual(min(self.prices()), 12000)
        self.choose("Sort", -1)
        s.screenshot("both")
        # a look at one and back: still so
        s.press("down", settle=0.4)
        self.assertIsNotNone(self.at())
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="Buy", timeout=20)
        s.press("triangle", settle=1.0)
        s.wait_page("UsedCarRoot", timeout=20)
        s.look(0.6)
        self.assertEqual((self.number()[0], self.line("Least"), self.line("Most")), (some, ["12,000"], ["30,000"]))
        # a most below the least: that one goes; the keyboard's own return key
        while self.at():
            self.keys("up", settle=0.3)
        self.type("Most", "5000", delete=5)
        self.keys("down", "cross", settle=0.6)
        self.assertEqual((self.line("Least"), self.line("Most")), (["Any"], ["5,000"]))
        self.assertLessEqual(max(self.prices()), 5000)
        # nothing so cheap: it is said, and the page still works
        self.type("Most", "1", delete=4)
        self.keys("triangle", settle=0.8)
        self.assertEqual((self.number()[0], self.names()), (0, []))
        self.assertEqual(s.words("Empty"), ["No car matches these filters."])
        s.press("down", settle=0.3)
        self.type("Most", "", delete=1)
        self.keys("triangle", settle=0.8)
        self.assertEqual((self.number(), self.line("Most")), ((everything, everything), ["Any"]))


class TestCursor(Page):
    """The cursor's arrow is on the paint at the left of its car's card, in both columns, and a card's car is soon there."""

    def test_it(self):
        s = self.s
        self.lot()
        s.look(1)
        for button in ("left", "right"):
            s.press(button, settle=0.8)
            card = next(w for w in s.ui()["widgets"] if w["text"] == s.focus(s.ui()))
            s.screenshot(button)
            self.assertEqual(card["x"], {"left": 22, "right": 317}[button] + 16)  # (its tip is at the left of what has it)
        self.assertEqual(self.menu_after_up(), "Sort")

    def menu_after_up(self):
        self.keys("up", settle=0.4)
        return self.menu()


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
        self.assertEqual(s.words("Event"), ["For " + title])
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
        shown = dict(self.cards())[want]
        car, price = self.at(), shown["Price"]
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
        # the card's power is the car's as sold, not the model's
        stock, sold = (int(re.match(r"\d+", s.words(p, "PartsSheet")[0])[0]) for p in ("p0", "p1"))
        self.assertGreater(sold, stock)
        self.assertEqual(int(re.match(r"\d+", shown["Spec1"])[0]), sold)
        for spec in ("Spec1", "Spec2"):
            self.assertRegex(shown[spec], r"^[\d.]+[^/\d]+/\d+rpm$")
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


class TestCarPreviews(Page):
    """Default shows static car pictures; rygar_dealer_cars = real_car restores live rotating 3D cars."""

    def card0_crop(self, name):
        from PIL import Image
        path = self.s.screenshot(name)
        im = Image.open(path).convert("RGB")
        # Card0 car slot excluding cursor arrow on the left (logical 640x480: x=44..156, y=156..222)
        w, h = im.size
        return im.crop((int(w * 44 / 640), int(h * 156 / 480), int(w * 156 / 640), int(h * 222 / 480)))

    def test_static_default_and_real_car_option(self):
        from PIL import ImageChops, ImageStat
        self.lot()
        self.number()
        self.s.look(1.2)
        self.assertTrue(any("(static picture)" in l for l in self.s.logged("dealer:")), "static picture should be the default")
        end = time.monotonic() + 30  # (without car_photos.pak the game takes the picture first)
        while max(ImageStat.Stat(a := self.card0_crop("pic_a")).stddev) <= 10 and time.monotonic() < end:
            self.s.look(0.5)
        self.s.look(1.0)
        a = self.card0_crop("pic_a")
        self.s.look(0.7)
        b = self.card0_crop("pic_b")
        # A car picture is rendered (high contrast) and stays static (no 3D turntable rotation)
        self.assertGreater(max(ImageStat.Stat(a).stddev), 10.0, "static car picture should be visible on Card0")
        self.assertLess(sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0, 0.5, "static car picture must not rotate")
        self.s.close(False)
        self.s = Career.start("TestCarPreviews_3d", self.variant, ini=("rygar = true", "rygar_dealer_cars = real_car"), card=self.card())
        self.s.boot_to_map()
        self.lot()
        self.number()
        self.s.look(1.2)
        self.assertTrue(any("(real car)" in l for l in self.s.logged("dealer:")), "real_car option should enable 3D cars")
        c = self.card0_crop("live_a")
        self.s.look(0.7)
        d = self.card0_crop("live_b")
        self.assertGreater(max(ImageStat.Stat(c).stddev), 10.0, "live 3D car should be visible on Card0")
        self.assertGreater(sum(ImageStat.Stat(ImageChops.difference(c, d)).mean) / 3.0, 1.5, "focused live 3D car should rotate")


if __name__ == "__main__":
    unittest.main(verbosity=2)
