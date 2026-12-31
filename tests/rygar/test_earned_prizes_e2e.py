#!/usr/bin/env python3
"""Z-tune's "Prize cars on sale once earned", for the hundred prize cars that stand at their maker's from the start but that GT4 never sells:
once the prize is earned they have a price and can be bought, also when the randomizer gave another car for it. Through GT Mode's menus.

  python3 tests/rygar/test_earned_prizes_e2e.py -v [Class…]
"""
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gt4_auto, gtmode, rich  # noqa: E402
from test_car_mods_e2e import NAME as MOD_CAR, make  # noqa: E402
from test_debug_gold_e2e import BTN_GOLD_EVENT, collect_presents, press_debug, wait_note_result  # noqa: E402

PRIZE, OTHER = "CONCEPT-S2", "GSX-R/4"  # the Suzuki K-Car Cup's car, and the Suzuki Concept cup's: both have no price on the disc
K_CUP = "jp_suzuki_k_0000"
RANDOM = ("random_prizes = true", "random_seed = rygar")


class Shop(unittest.TestCase):
    def start(self, variant="ztune", ini=(), card=None, env=None, name=""):
        s = Career.start(type(self).__name__ + name, variant, ini=("debug_panel = true", *ini), card=card or rich(), env=env)
        self.addCleanup(lambda: s.close(gone_wrong(self)))
        s.boot_to_map()
        self.s = s
        return s

    def maker(self, nation, maker):
        s = self.s
        s.open_map_icon(nation, "NationRoot")
        s.move_focus_to(maker)
        s.press("cross", settle=1.0)
        s.wait_page("DealerRoot")
        s.look(0.3)

    def shown(self):
        """The car of the showroom's page: its name, and its price (0: not for sale)."""
        ui = self.s.ui()
        price = re.match(r"Cr\. ?(--|[\d,]+)", self.s.words("Price", ui=ui)[0])[1]
        name = self.s.words("Name", ui=ui)[0].split(" (owned)")[0]
        return re.sub(r" \(\d+ owned\)$", "", name), 0 if price == "--" else int(price.replace(",", ""))

    def showroom(self, door="New", upto=None):
        """Into a showroom of the maker's: {car: price}, all of them, or up to the car with this in its name, which the page is then at."""
        s = self.s
        s.move_focus_to(door)
        s.press("cross", settle=1.0)
        s.wait_page("BuyCarRoot", focus="CarItem")
        cars = {}
        for _ in range(80):
            name, price = self.shown()
            if name in cars:
                break
            cars[name] = price
            if upto and upto in name:
                return cars
            s.press("right", settle=0.35)
        if upto:
            self.fail(f"no {upto} here: {cars}")
        return cars

    def price(self, cars, car):
        return next(price for name, price in cars.items() if car in name)

    def back(self, page="DealerRoot"):
        self.s.press("triangle", settle=0.8)
        self.s.wait_page(page)

    def buy(self):
        """The car the showroom's page is at."""
        s = self.s
        for button, page, focus in (("cross", "BuyCarRoot", "ColItem"), ("cross", "BuyCarRoot", "Buy"), ("cross", "BuyCarDialog", "Cancel"), ("right", "BuyCarDialog", "Buy"),
                                    ("cross", "GetCarRoot", "Yes"), ("cross", "GetCarRoot", "OK"), ("cross", "BuyCarRoot", None)):
            s.press(button, settle=1.0)
            s.wait_page(page, focus=focus, timeout=20)

    def win_k_cup(self):
        """The Suzuki K-Car Cup won, and its prize taken; from Suzuki's page and back to it."""
        s = self.s
        s.move_focus_to("Event")
        s.press("cross", settle=1.0)
        s.wait_page("EventHallRoot")
        s.look(0.3)
        press_debug(s, BTN_GOLD_EVENT)
        self.assertIn("Golded event", wait_note_result(s))
        self.assertGreaterEqual(collect_presents(s, "EventHallRoot"), 1)
        self.back()

    def riding(self):
        """The car the player is in, as Home says it."""
        s = self.s
        s.back_to_map()
        s.open_map_icon("Home", "HomeRoot")
        said = " | ".join(w["words"].strip() for w in s.ui()["words"])
        s.back_to_map()
        return said


class TestRandomizer(Shop):
    """The journey of the report: the randomizer on, the cup won, its own car bought at Suzuki's. Then the save without the mods."""
    variant = "ztune"

    def test_it(self):
        if self.variant == "ztune_specii" and gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        folder = Path(tempfile.mkdtemp(prefix="gt4_earned."))
        self.addCleanup(shutil.rmtree, folder, True)
        make(folder / "mods")
        env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(folder / "mods")}
        s = self.start(self.variant, ("rygar = true", *RANDOM), env=env)
        dealt = [m[1] for line in s.logged(f"prize win {K_CUP}") if (m := re.search(r": (\S+), was concept_s2_03", line))]
        self.assertTrue(dealt and dealt[-1] != "concept_s2_03", s.logged(K_CUP))

        self.maker("DealerJapan", "suzuki")
        before = self.showroom()
        self.assertEqual((self.price(before, PRIZE), self.price(before, OTHER)), (0, 0), "nothing is earned yet")
        self.back()
        self.win_k_cup()
        s.back_to_map()
        self.maker("DealerJapan", "suzuki")
        now = self.showroom()
        self.assertGreater(self.price(now, PRIZE), 0, f"won, and not for sale: {now}")
        self.assertEqual(self.price(now, OTHER), 0, "its cup is not won")
        self.assertEqual({c: p for c, p in now.items() if PRIZE not in c}, {c: p for c, p in before.items() if PRIZE not in c})
        self.back()
        self.showroom(upto=PRIZE)
        s.screenshot("for_sale")
        self.buy()
        self.assertIn(PRIZE, self.riding())

        # a mod's car in the garage too, for the save to lose
        self.maker("DealerGerman", "bmw")
        self.showroom(upto=MOD_CAR)
        self.buy()
        self.assertIn(MOD_CAR, self.riding())
        self.maker("DealerJapan", "suzuki")
        self.showroom(upto=PRIZE)
        self.buy()
        s.back_to_map()
        card = s.save_card(folder / "card")
        s.close(False)
        shutil.rmtree(folder / "mods" / "Big Engines")

        # Z-tune without the randomizer and the mod: the cup is still won, so its car is still for sale
        s = self.start(self.variant, ("rygar = true",), card, env, "_randomizer_off")
        self.assertTrue(s.logged("mods: car test_big: its mod isn't there"), s.logged("mods: "))
        self.assertIn(PRIZE, self.riding())
        self.maker("DealerJapan", "suzuki")
        self.assertEqual(self.showroom(), now)
        s.close(False)

        # GT4 as it was: the car stays the player's, and Suzuki's doesn't sell it
        s = self.start("original", ("rygar = false",), card, name="_gone")
        self.assertEqual(s.logged("vspec: prize cars"), [])
        self.assertIn(PRIZE, self.riding())
        self.maker("DealerJapan", "suzuki")
        self.assertEqual(self.price(self.showroom(), PRIZE), 0)


class TestRandomizerSpecII(TestRandomizer):
    """The same with Spec II's content."""
    variant = "ztune_specii"


class TestNoMods(Shop):
    """GT4 as it was: the cup gives its car, and Suzuki's never sells it."""

    def test_it(self):
        s = self.start("original", ("rygar = false",))
        self.maker("DealerJapan", "suzuki")
        before = self.showroom()
        self.assertEqual((self.price(before, PRIZE), self.price(before, OTHER)), (0, 0))
        self.back()
        self.win_k_cup()
        s.back_to_map()
        self.maker("DealerJapan", "suzuki")
        self.assertEqual(self.showroom(), before)


class TestOff(Shop):
    """Z-tune with the rule switched off: the won car stays not for sale."""

    def test_it(self):
        s = self.start("ztune", ("rygar = true", "evo_off = earned_prizes", *RANDOM))
        self.maker("DealerJapan", "suzuki")
        self.win_k_cup()
        s.back_to_map()
        self.maker("DealerJapan", "suzuki")
        self.assertEqual(self.price(self.showroom(), PRIZE), 0)


class TestEvery(Shop):
    """Every prize car earned: none stands at its maker's without a price, Nike's dealership is there, and so are the RX-8 prototypes."""
    MAKERS = (("DealerJapan", "suzuki", "New"), ("DealerJapan", "mazda", "New"), ("DealerGerman", "mercedes", "Legend"), ("DealerGerman", "audi", "New"),
              ("DealerUSA", "ford", "Legend"), ("DealerUSA", "nike", "New"))

    def test_it(self):
        s = self.start("ztune", ("rygar = true",), env={"GT4_VSPEC_EARNED": "1"})
        cars = {}
        for nation, maker, door in self.MAKERS:
            self.maker(nation, maker)
            cars[maker] = self.showroom(door)
            s.back_to_map()
        self.assertEqual([c for shop in cars.values() for c, price in shop.items() if price <= 0], [])
        self.assertEqual(len([c for c in cars["mazda"] if "RX-8 Concept (Type-" in c]), 2, cars["mazda"])
        self.assertGreater(self.price(cars["audi"], "Le Mans quattro"), 100000)  # (610 PS: a car like that costs more than a carriage)
        self.assertEqual(len(cars["nike"]), 1)


if __name__ == "__main__":
    unittest.main(verbosity=2)
