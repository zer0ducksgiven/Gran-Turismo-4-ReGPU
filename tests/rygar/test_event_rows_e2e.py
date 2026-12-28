#!/usr/bin/env python3
"""The rules' row on every event's page, in every hall of the map and at every maker's: what it says of the start is what the
disc's own tables make of the event's races.

  python3 tests/rygar/test_event_rows_e2e.py -v [Class…]      (tests/rygar/side_by_side.sh runs the classes two at once)
"""
import re
import shutil
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from career import Career, gone_wrong, gtmode, rich  # noqa: E402
import gt4_auto  # noqa: E402
import gt4_env  # noqa: E402

STANDING = ("am_4wd", "am_ff", "am_fourcyl", "am_fr", "am_kcar", "am_mr", "am_pickup", "am_sunday")  # (docs/RYGAR-EDITION-PLAN.md, 6.3)
ROLLING = ("am_spider", "am_wagon", "am_sixcyl")
# The halls on the map, and what the codes of the events in one begin with (a nation's makers: its own events)
HALLS = {"BeginnerHall": "am_", "ProfessionalHall": "pr_", "ExtremeHall": "ex_", "Endurance": "en_", "Rally": "rh_",
         "RaceJapanese": "jpr", "RaceAmerican": "usr", "RaceEuropean": "eur"}
NO_PAGE = {"ex_roadgoing"}  # (in the tables, but on no list of GT4's)


def disc_starts():
    """Every race of the disc: whether it rolls by itself, and whether another start could be asked of it."""
    sys.path.insert(0, str(gtmode.ROOT / "tools"))
    import specdb
    db = specdb.DB(str(gt4_env.disc()[0]))
    texts, course = db.raw("UnistrDB.sdb"), db.table("COURSE").rows
    count = struct.unpack_from("<I", texts, 4)[0]
    found = {}
    for name, key in db.ids("RACE").items():
        row = db.table("RACE").rows.get(key)
        its = course.get(struct.unpack_from("<Q", row, 0)[0]) or course.get(struct.unpack_from("<I", row, 0)[0]) if row else None
        if not its:
            continue
        at = 16 + 4 * count + struct.unpack_from("<I", texts, 16 + 4 * struct.unpack_from("<I", its, 8)[0])[0]
        own = any(row[0x8C:0x92]) or any(row[0x80:0x85]) or any(row[0x2E:0x38]) or any(row[0x14:0x16]) or row[0x42]
        found[str(name)] = (texts[at + 2:at + 3] not in (b"0", b"\0") and not own, row[0x40] == 2 and row[0x3E] >= 2 and its[18] != 1 and not own)
    return found


class EveryPage(unittest.TestCase):
    halls, makers = (), {}  # (of a nation, by its dealers' icon: those with events)
    variant, ini, env, asked = "original", ("rygar = true",), None, None

    @classmethod
    def setUpClass(cls):
        cls.disc = disc_starts()

    def setUp(self):
        self.s = Career.start(type(self).__name__, self.variant, ini=self.ini, card=rich(), env=self.env)
        self.addCleanup(lambda: self.s.close(gone_wrong(self)))
        self.s.boot_to_map()
        self.seen, self.modded = {}, 0

    def start(self, race):
        """1 it rolls, 0 it stands."""
        series = race[:-5]
        rolls, free = self.disc[race]
        want = self.asked or ("standing" if series in STANDING else "rolling" if series in ROLLING else None)
        return int(rolls if not free or want is None else want == "rolling")

    def page(self):
        """The page of the event looked at: its races and its row."""
        s = self.s
        before = len(s.logged("event page:"))
        s.press("cross", settle=0.6)
        s.wait_for(lambda ui: s.page(ui) in ("EventInfoDialog", "ConfirmDialog") and s.focus(ui) == "OK", "the event's page")
        if s.page(s.ui()) == "ConfirmDialog":  # (its licence is there, but not the event to win before it)
            s.press("cross", settle=0.6)
            return None
        said = s.wait_for(lambda ui: s.logged("event page:")[before:], "the page's row") and s.logged("event page:")[-1]
        rolls, stands, races = re.search(r"event page: (\d+) roll, (\d+) stand: (.*?)$", said).groups()
        ui = s.ui()
        row = [t for i in range(5) for t in s.words("words", f"Rule{i}", ui)]
        title = s.words("label", "Title", ui)[-1]
        s.press("triangle", settle=0.4)
        return title, races.split(), (int(rolls), int(stands)), row

    def check(self, title, races, counted, row):
        hall = races[0][:3]
        ours = self.variant != "ztune_specii" and all(r in self.disc for r in races)  # (the disc's tables don't have a mod's events, nor Spec II's changes)
        rolls = sum(self.start(r) for r in races) if ours else counted[0]
        print(f"{type(self).__name__} {title}: {races[0]} and {len(races) - 1} more, {rolls} roll: {row}", flush=True)
        with self.subTest(event=title, races=races):
            self.assertEqual(counted, (rolls, len(races) - rolls))
            self.modded += "_zz" in races[0]
            chip = "Rolling" if rolls == len(races) else "Mixed" if rolls else "Standing"
            weekend = hall in ("am_", "pr_", "ex_", "en_", "jpr", "usr", "eur") and "_zz" not in races[0] or "_zzs2" in races[0]
            want = (["Qualify"] if weekend else []) + [chip] + ([] if hall == "rh_" else ["5 s", "6 g"])
            self.assertEqual([w for w in row if w != "Weather"], want)

    def list(self):
        """Every event of the list on screen, from its first to its last."""
        last, s = (), self.s
        while True:
            page = self.page()
            if page == last:
                return
            last = page
            if page:
                self.seen[page[1][0][:-5]] = page[1:3]
                self.check(*page)
            else:
                self.shut += 1
            s.press("down", settle=0.25)

    def all_seen(self, *prefixes):
        """Without a mod that adds or takes away: each of the disc's events was on a page, none passed over."""
        there = {r[:-5] for r in self.disc if r.startswith(prefixes) and r[-5] == "_" and r[-4:].isdigit()}
        missing = sorted(there - set(self.seen) - NO_PAGE)
        print(f"{type(self).__name__}: {len(there)} events of {', '.join(prefixes)}, shut {self.shut}: {missing}", flush=True)
        if self.variant != "ztune_specii":
            self.assertEqual(len(missing), self.shut, missing)

    def test_every_page(self):
        s = self.s
        for icon in self.halls:
            self.shut = 0
            if icon == "Endurance":
                self.open_endurance()
            s.open_map_icon(icon, "EventHallRoot")
            self.list()
            s.back_to_map()
            self.all_seen(HALLS[icon])
        self.shut = 0
        for nation, makers in self.makers.items():
            s.move_focus_to(nation)
            s.press("cross", settle=0.8)
            s.wait_page("NationRoot")
            s.look(0.5)
            for maker in makers:
                s.move_focus_to(maker)
                s.press("cross", settle=0.8)
                s.wait_page("DealerRoot")
                s.look(0.3)
                s.move_focus_to("Event")
                s.press("cross", settle=0.8)
                s.wait_page("EventHallRoot")
                s.look(0.3)
                self.list()
                s.press("triangle", settle=0.6)
                s.wait_page("DealerRoot")
                s.press("triangle", settle=0.6)
                s.wait_page("NationRoot")
            s.back_to_map()
        if self.makers:
            self.all_seen(*self.prefixes)

    def open_endurance(self):
        """Its door is shut until a fifth of the game is won: the number it asks for (a constant of the page's script) is made 0."""
        limit = struct.pack("<If", 0x675E90, 200.0 if self.variant != "original" else 250.0)
        found = []
        for at in range(0x800000, 0x2800000, 0x10000):
            data = self.s.c.read_mem(at, 0x10000)
            i = data.find(limit)
            while i >= 0:
                found.append(at + i + 4)
                i = data.find(limit, i + 1)
        self.assertEqual(len(found), 1, "the Endurance hall's door")
        self.s.c.write_mem(found[0], f32=0.0)


class TestBeginner(EveryPage):
    halls = ("BeginnerHall", "ProfessionalHall")


class TestNations(EveryPage):
    halls = ("RaceJapanese", "RaceAmerican", "RaceEuropean")


class TestExtreme(EveryPage):
    """(with Z-tune, where every licence opens the hall)"""
    halls, variant = ("ExtremeHall", "Endurance", "Rally"), "ztune"


class TestMakersJapan(EveryPage):
    makers, prefixes = {"DealerJapan": ("honda", "isuzu", "mazda", "mitsubishi", "nissan", "subaru", "suzuki", "toyota", "daihatsu")}, ("jp_",)


class TestMakersAmerica(EveryPage):
    makers, prefixes = {"DealerUSA": ("chevrolet", "chrysler", "saleen", "shelby")}, ("us_",)


class TestMakersEurope(EveryPage):
    makers = {"DealerGerman": ("audi", "bmw", "mercedes", "opel", "volkswagen"), "DealerUK": ("astonmartin", "lotus", "mg_mini", "mini", "triumph", "tvr")}
    prefixes = ("de_", "uk_")


class TestMakersElsewhere(EveryPage):
    makers, prefixes = {"DealerFrance": ("citroen", "peugeot", "alpine", "renault"), "DealerItaly": ("alfaromeo",), "DealerKorea": ("hyundai",)}, ("fr_", "it_", "kr_")


class AllMods(EveryPage):
    """Rygar Edition, Z-tune with Spec II's events, and an installed mod with one of its own."""
    variant = "ztune_specii"
    MOD = {"mod.ini": "name = Grid Cup\nformat = 2\n[feature:cup]\nname = A cup\nevents = events\n",
           "events/gridcup.ini": "[event]\ntitle = Grid Cup\nleague = beginner\n[field]\nopponents = civic_r_97, civic_sir2_95\n"
                                 "[race1]\ncourse = tsukuba\nlaps = 1\n[race2]\ncourse = trialmt\nlaps = 1\n"}

    def setUp(self):
        mods = Path(tempfile.mkdtemp(prefix="gt4_rygar_rows."))
        self.addCleanup(shutil.rmtree, mods, True)
        for path, text in self.MOD.items():
            file = mods / "Grid Cup" / path
            file.parent.mkdir(parents=True, exist_ok=True)
            file.write_text(text)
        self.env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)}
        super().setUp()

    def test_every_page(self):
        super().test_every_page()
        self.assertGreater(self.modded, 0, "no event of a mod's on the lists")


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestAllMods(AllMods):
    halls = ("BeginnerHall", "ProfessionalHall")

    def test_every_page(self):
        super().test_every_page()
        self.assertEqual(self.seen["am_zzgridcupx"], (["am_zzgridcupx_0001", "am_zzgridcupx_0002"], (1, 1)))


@unittest.skipUnless(gtmode.specii_image(), "no Spec II image: set GT4_SPECII_IMAGE")
class TestAllMods2(AllMods):
    halls = ("ExtremeHall", "RaceJapanese", "RaceAmerican", "RaceEuropean")


class TestAskedToRoll(EveryPage):
    """The player's own choice for every race (start_type, the launcher's Enhancements) comes before the cups'."""
    halls, variant, ini, asked = ("BeginnerHall", "Rally"), "ztune", ("rygar = true", "start_type = rolling"), "rolling"


class TestAskedToStand(EveryPage):
    halls, ini, asked = ("ProfessionalHall",), ("rygar = true", "start_type = standing"), "standing"


class TestNoMods(EveryPage):
    """GT4's page has no such row."""
    ini, row = ("rygar = false",), []

    def test_every_page(self):
        s = self.s
        s.open_map_icon("ProfessionalHall", "EventHallRoot")
        s.press("cross", settle=0.6)
        s.wait_page("EventInfoDialog", focus="OK")
        s.look(0.5)
        self.assertEqual([t for i in range(5) for t in s.words("words", f"Rule{i}")], self.row)
        self.assertEqual(s.logged("event page:"), [])


class TestStartTypesOff(TestNoMods):
    """GT4's own starts: the row says nothing of them."""
    ini, row = ("rygar = true", "rygar_off = start_types"), ["Qualify", "5 s", "6 g", "Weather"]


del EveryPage, AllMods
if __name__ == "__main__":
    unittest.main(verbosity=2)
