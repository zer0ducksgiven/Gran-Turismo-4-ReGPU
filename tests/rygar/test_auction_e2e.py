#!/usr/bin/env python3
"""Z-tune's Auction with Rygar Edition: the used car dealer's cards while the mod's dealer is on, Z-tune's own page without it.

  python3 tests/rygar/test_auction_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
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

CARS = [f"Car{i}" for i in range(1, 7)]


class Auction(Game):
    salt = "1ABC3FC3"  # (the card's own number: the same six cars each time)
    env = {"GT4_AUCTION_RIVALS": "0"}

    def card(self):
        new = gtmode.ROOT / "build" / ("rygar_card_" + type(self).__name__)
        shutil.rmtree(new, ignore_errors=True)
        shutil.copytree(rich(), new)
        (new / "auction.ini").write_text(f"[auction]\nseed={self.salt}\n")
        (new / "usedcars.ini").write_text("[used]\nseed=EE9B722B\n")  # (and the parts one of them comes with)
        return new

    def enter(self):
        self.s.open_map_icon("Auction", "AuctionMenu")
        self.s.look(0.8)

    def boxes(self):
        """The page's cars: name -> their box."""
        return {w["text"]: w for w in self.s.ui()["widgets"] if w.get("text") in CARS and w.get("visible")}

    def rows(self):
        """Each car's texts."""
        ui = self.s.ui()
        owner = {w["addr"]: w["text"] for w in ui["widgets"] if w.get("text") in CARS and w.get("visible")}
        rows = {}
        for t in ui["words"]:
            if t["parent"] in owner:
                rows.setdefault(owner[t["parent"]], {})[t["name"]] = t["words"].strip()
        return rows

    def cars(self):
        """What the week sells: (name, opening bid) in its order."""
        rows = self.rows()
        return [(rows[c]["Name"], int(re.sub(r"\D", "", rows[c]["Price"]))) for c in CARS]

    def own_page(self):
        """The page is as Z-tune made it: a row a car."""
        boxes = self.boxes()
        self.assertEqual({(b["x"], b["w"], b["h"]) for b in boxes.values()}, {(46, 536, 52)})
        self.assertIn("Spec2", self.rows()["Car1"])
        self.assertNotIn("Spec3", self.rows()["Car1"])


class TestCards(Auction):
    """The page, the cursor, last week, a car's own page, one left to a rival and one won."""

    def test_the_page(self):
        s = self.s
        self.enter()
        s.screenshot("page")
        # two a row where the dealer has them, each with the dealer's lines
        self.assertEqual([(b["x"], b["y"]) for _, b in sorted(self.boxes().items())], [(x, y) for y in (128, 229, 330) for x in (38, 333)])
        for car in self.rows().values():
            self.assertTrue(all(car.get(k) for k in ("Name", "Price", "Spec0", "Spec1", "Spec2", "Spec3")), car)
            self.assertRegex(car["Price"], r"^Cr\.[\d,]+$")
        week = self.cars()
        self.assertEqual(s.focus(s.ui()), "Car1")
        self.assertIn(week[0][0], s.tip())
        self.assertIn("Opening bid", s.tip())
        for button, at in (("right", "Car2"), ("down", "Car4"), ("left", "Car3"), ("down", "Car5"), ("down", "Car5"), ("up", "Car3"), ("up", "Car1")):
            s.press(button, settle=0.35)
            self.assertEqual(s.focus(s.ui()), at)
            self.assertIn(self.rows()[at]["Name"], s.tip())
        # the buttons over them; last week's sales and back
        s.press("up", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Sell")
        s.press("right", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Week")
        s.press("cross", settle=0.8)
        self.assertEqual((s.words("Title", "Pane"), self.rows()), (["No cars were sold last week."], {}))  # (a career's first week)
        s.press("cross", settle=0.8)
        self.assertEqual(self.cars(), week)
        # a car's own page and back: on its card
        s.press("down", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Car2")
        s.press("up", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Week")
        s.press("down", settle=0.4)
        s.press("down", settle=0.4)
        self.assertEqual(s.focus(s.ui()), "Car4")
        s.press("cross", settle=1.0)
        s.wait_page("AuctionBid", focus="Bid", timeout=20)
        s.press("triangle", settle=1.0)
        s.wait_page("AuctionMenu", timeout=20)
        s.look(0.6)
        self.assertEqual((s.focus(s.ui()), self.cars()), ("Car4", week))
        # bid on, with no rivals: won, and its card says so
        s.press("cross", settle=1.0)
        s.wait_page("AuctionBid", focus="Bid", timeout=20)
        s.press("cross", settle=1.0)
        s.wait_page("GetCarRoot", timeout=60)
        for _ in range(4):
            if s.page(s.ui()) == "AuctionMenu":
                break
            s.press("cross", settle=1.5)
        s.wait_page("AuctionMenu", timeout=30)
        s.look(0.8)
        s.screenshot("won")
        self.assertIn("Won", self.rows()["Car4"])
        self.assertEqual(s.focus(s.ui()), "Car4")
        s.wait_for(lambda ui: "You have won it" in s.tip(), "its line, after the card with the XP won", 20)
        s.press("cross", settle=0.8)
        self.assertEqual(s.page(s.ui()), "AuctionMenu")  # (nothing opens)
        self.assertEqual(self.status()["problems"] if "problems" in self.status() else [], [])


class TestRival(Auction):
    """A car bid on and left is a rival's: its card says so, and it can't be opened."""
    env = {"GT4_AUCTION_RIVALS": "2"}

    def test_it(self):
        s = self.s
        self.enter()
        s.press("cross", settle=1.0)
        s.wait_page("AuctionBid", focus="Bid", timeout=20)
        s.press("cross", settle=1.0)
        s.wait_for(lambda ui: "'s bid" in " ".join(s.words("lead", "Right", ui)), "a rival's bid", 30)
        s.press("triangle", settle=1.0)
        s.wait_page("ConfirmDialog")
        if s.focus(s.ui()) != "Yes":
            s.move_focus_to("Yes")
        s.press("cross", settle=1.0)
        s.wait_page("AuctionMenu", timeout=20)
        s.look(0.8)
        s.screenshot("sold")
        self.assertIn("Sold", self.rows()["Car1"])
        self.assertIn("A rival has bought it", s.tip())
        s.press("cross", settle=0.8)
        self.assertEqual(s.page(s.ui()), "AuctionMenu")


class TestLastWeek(Auction):
    """A week on: what the cars went for and to whom, on the same cards."""

    def test_it(self):
        s = self.s
        self.enter()
        before = self.cars()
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
        self.enter()
        now = self.cars()
        self.assertNotEqual([name for name, _ in now], [name for name, _ in before])
        s.press("up", settle=0.4)
        s.press("right", settle=0.4)
        s.press("cross", settle=1.0)
        s.screenshot("last_week")
        self.assertEqual(s.words("Title", "Pane"), ["Last week's sales"])
        self.assertEqual([name for name, _ in self.cars()], [name for name, _ in before])
        for car in self.rows().values():
            self.assertRegex(car["Spec0"], r"^Value ")
            self.assertRegex(car["Spec1"], r"^Sold to ")
        s.press("down", settle=0.4)
        self.assertIn("Sold last week", s.tip())
        s.press("cross", settle=0.6)
        self.assertEqual(s.page(s.ui()), "AuctionMenu")  # (nothing opens)
        s.press("triangle", settle=0.8)  # back: this week's
        self.assertEqual(self.cars(), now)


class TestSameCars(Auction):
    """The cards have the cars and the opening bids of Z-tune's own page, which is there with the dealer off."""

    def test_both(self):
        self.enter()
        ours = self.cars()
        self.s.close(False)
        self.s = Career.start("TestSameCars_ztune", self.variant, ini=("rygar = true", "rygar_off = dealer"), card=self.card(), env=self.env)
        self.s.boot_to_map()
        self.enter()
        self.own_page()
        self.assertEqual(self.cars(), ours)


class TestModOff(Auction):
    """Without the mod the page is Z-tune's own."""
    ini = ()

    def test_the_page(self):
        self.enter()
        self.s.screenshot("page")
        self.own_page()


class TestNoAuction(Auction):
    """Z-tune's Auction off: the dealer is there, and nothing is said to have gone wrong."""
    ini = ("rygar = true", "evo_off = auction")

    def test_the_dealer(self):
        s = self.s
        self.assertEqual([line for line in s.game_log() if "not as expected" in line], [])
        self.assertNotIn("Auction", [w.get("text") for w in s.ui()["widgets"]])
        s.open_map_icon("UsedCarAsia", "UsedCarRoot")
        s.wait_for(lambda ui: s.focus(ui) == "Card0", "the dealer's first card")  # (GT4 goes through a hundred cars first)


class TestCarPreviews(Auction):
    """Default shows static car pictures in the Auction; rygar_dealer_cars = real_car restores live rotating 3D cars."""

    def car1_crop(self, name):
        from PIL import Image
        path = self.s.screenshot(name)
        im = Image.open(path).convert("RGB")
        w, h = im.size
        return im.crop((int(w * 44 / 640), int(h * 156 / 480), int(w * 156 / 640), int(h * 222 / 480)))

    def test_static_default_and_real_car_option(self):
        from PIL import ImageChops, ImageStat
        self.enter()
        self.s.look(1.2)
        self.assertTrue(any("static picture" in l for l in self.s.logged("auction:")), "static picture should be the default in Auction")
        end = time.monotonic() + 30  # (without car_photos.pak the game takes the picture first)
        while max(ImageStat.Stat(a := self.car1_crop("pic_a")).stddev) <= 10 and time.monotonic() < end:
            self.s.look(0.5)
        self.s.look(1.0)
        a = self.car1_crop("pic_a")
        self.s.look(0.7)
        b = self.car1_crop("pic_b")
        self.assertGreater(max(ImageStat.Stat(a).stddev), 10.0, "static car picture should be visible on Car1")
        self.assertLess(sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3.0, 0.5, "static car picture must not rotate")
        self.s.close(False)
        self.s = Career.start("TestCarPreviews_auction_3d", self.variant, ini=("rygar = true", "rygar_dealer_cars = real_car"), card=self.card(), env=self.env)
        self.s.boot_to_map()
        self.enter()
        self.s.look(1.2)
        self.assertTrue(any("real car" in l for l in self.s.logged("auction:")), "real_car option should enable 3D cars in Auction")
        c = self.car1_crop("live_a")
        self.s.look(0.7)
        d = self.car1_crop("live_b")
        self.assertGreater(max(ImageStat.Stat(c).stddev), 10.0, "live 3D car should be visible on Car1")
        self.assertGreater(sum(ImageStat.Stat(ImageChops.difference(c, d)).mean) / 3.0, 1.5, "focused live 3D car should rotate")


if __name__ == "__main__":
    unittest.main(verbosity=2)
