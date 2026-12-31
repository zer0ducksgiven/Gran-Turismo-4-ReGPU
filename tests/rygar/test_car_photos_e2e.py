#!/usr/bin/env python3
"""The used car dealer's and the Auction's static pictures (src/hal/rygar/car_photos.h): photos of each car in its own paint, those that came
with the game (car_photos.pak) or the game's own.

  python3 tests/rygar/test_car_photos_e2e.py -v [Class…]
"""
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests/rygar")]
import specdb  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode, rich  # noqa: E402
from test_dealer_e2e import Page  # noqa: E402

SPYDER, MR2, MIATA = "mr2_spyder_us_99", "mr2_1600_g_86", "miata_j_lim2_93"
RED, BLUE = f"{MR2}_2", f"{MR2}_3"


class Photos(Page):
    """The dealer with cars of the test's choice (GT4_PHOTO_LIST; None: the week's own), and photos in a folder of the test's."""
    variant, cars = "original", None

    def setUp(self):  # (each test starts its games itself)
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_car_photos."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.s = None
        self.addCleanup(lambda: self.s and self.s.close(gone_wrong(self)))
        (self.dir / "list.txt").write_text("".join(f"{label} {paint}\n" for label, paint in self.cars or ()))

    def play(self, name, photos, pack="none.pak", ini=(), env=None):
        """The game on the dealer's page."""
        if self.s:
            self.s.close(False)
        wine = gt4_auto.to_wine_path
        self.s = Career.start(f"{type(self).__name__}_{name}", self.variant, ini=("rygar = true", *ini), card=rich(), env={
            "GT4_CAR_PHOTOS": wine(self.dir / photos), "GT4_CAR_PHOTOS_PAK": wine(self.dir / pack), "GT4_PHOTO_LIST": wine(self.dir / "list.txt"), **(env or {})})
        self.s.boot_to_map()
        self.lot()
        if self.cars:
            self.assertEqual(self.number()[1], len(self.cars))

    def taken(self, least=0):
        """The photos this game took, <label>_<paint>; waits until there are that many."""
        self.s.look(1.0)
        end = time.monotonic() + 60
        while True:
            keys = [m[1] for line in self.s.game_log() if (m := re.search(r"car photos: (\w+)_\w{8}, .* taken", line))]
            if len(keys) >= least or time.monotonic() > end:
                return keys
            self.s.look(0.2)

    def pack(self, photos):
        subprocess.run([sys.executable, str(ROOT / "tools/car_photos.py"), "pack", str(self.dir / photos), str(self.dir / "car_photos.pak")], check=True, capture_output=True)

    def picture(self, name):
        """The first card's car on the screen, beside the cursor: once the page stands still and the car is there."""
        from PIL import Image, ImageStat
        end, was = time.monotonic() + 30, None
        while True:
            self.s.look(1.0)
            im = Image.open(self.s.screenshot(name)).convert("RGB")
            w, h = im.size
            now = im.crop((w * 60 // 640, h * 156 // 480, w * 156 // 640, h * 222 // 480))
            if was and self.differ(was, now) < 0.5 and max(ImageStat.Stat(now).stddev) > 10 or time.monotonic() > end:
                return now
            was = now

    @staticmethod
    def differ(a, b):
        from PIL import ImageChops, ImageStat
        return sum(ImageStat.Stat(ImageChops.difference(a, b)).mean) / 3


class TestPhotos(Photos):
    cars = [(SPYDER, p) for p in range(7)] + [(MR2, p) for p in range(5)]

    def test_taken_kept_and_shipped(self):
        from PIL import Image, ImageChops, ImageFilter, ImageStat
        # none there: taken of the first page's cars, and of the next one's. As fine at the lowest detail there is
        self.play("taken", "own", ini=("render_scale = 1", "msaa = 0"))
        self.assertEqual(len(self.taken(6)), 6)
        mine = self.picture("taken")
        self.s.press("r1", settle=0.3)
        self.assertEqual(sorted(self.taken(12)), sorted(f"{label}_{paint}" for label, paint in self.cars))
        files = {p.stem.rsplit("_", 1)[0]: p for p in (self.dir / "own").glob("*.png")}
        self.assertEqual(len(files), 12)
        for key, file in files.items():
            im = Image.open(file)
            self.assertEqual((im.mode, im.size, im.getpixel((0, 0))[3]), ("RGBA", (800, 500), 0), key)
            solid = im.getchannel("A").point([255 * (a > 120) for a in range(256)])
            left, _, right, _ = solid.getbbox()
            self.assertGreater(right - left, 500, f"{key}: a car as large as the picture")
            grey = im.convert("L")  # (a picture that was made larger loses next to nothing when it is blurred: here 0.6)
            self.assertGreater(ImageStat.Stat(ImageChops.difference(grey, grey.filter(ImageFilter.GaussianBlur(1.5))), solid).mean[0], 1.5, f"{key}: sharp")
        paint = {key: ImageStat.Stat(Image.open(files[key]).convert("RGB").crop((420, 230, 620, 300))).mean for key in (RED, BLUE)}
        self.assertGreater(paint[RED][0], paint[RED][2] * 1.5, "red")
        self.assertGreater(paint[BLUE][2], paint[BLUE][0] * 1.5, "blue")

        # there: shown, and none taken
        self.play("kept", "own")
        self.assertTrue(self.s.logged("car photos: 0 that came with the game, 12 of its own"))
        self.assertLess(self.differ(mine, self.picture("kept")), 1.5)
        self.assertEqual(self.taken(), [])

        # as they are shipped, but for one: the game takes that one
        files[BLUE].unlink()
        self.pack("own")
        self.play("shipped", "none", "car_photos.pak")
        self.assertTrue(self.s.logged("car photos: 11 that came with the game, 0 of its own"))
        self.assertLess(self.differ(mine, self.picture("shipped")), 1.5)
        self.assertEqual(self.taken(1), [BLUE])


class TestModsCar(Photos):
    """A mod's model in place of the disc's is another car: not the shipped picture, and the shipped one again without the mod."""
    cars = [(SPYDER, 0)]

    def test_it(self):
        db = specdb.DB(str(gt4_auto.find_default_disc()))
        names, rows, ids = {i: n for n, i in db.ids("VARIATIONamerican").items()}, db.table("CAR_VARIATION_american").rows, db.ids("CAR_VARIATION_american")
        model = lambda label: "car/menu/" + names[struct.unpack_from("<I", rows[ids[label]])[0]].rsplit("_", 1)[0]
        file = self.dir / "mods/Other Spyder/files" / model(SPYDER)
        file.parent.mkdir(parents=True)
        file.write_bytes(db.vol.get(db.vol.ls()[model(MIATA)]))
        (self.dir / "mods/Other Spyder/mod.ini").write_text("name = Other Spyder\n")

        self.play("disc", "own")
        self.assertEqual(self.taken(1), [f"{SPYDER}_0"])
        disc = self.picture("disc")
        self.pack("own")
        self.play("mod", "mods own", "car_photos.pak", env={"GT4_MODS_DIR": gt4_auto.to_wine_path(self.dir / "mods")})
        self.assertEqual(self.taken(1), [f"{SPYDER}_0"], "the mod's car, by the game")
        self.assertGreater(self.differ(disc, self.picture("mod")), 5)
        self.play("gone", "mods own", "car_photos.pak")
        self.assertLess(self.differ(disc, self.picture("gone")), 1.5)
        self.assertEqual(self.taken(), [])


class TestMods(Photos):
    """With all the mods, Spec II's content too: a week's own lots."""
    variant, cars = "ztune_specii", None

    def setUp(self):
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        super().setUp()

    def test_a_week(self):
        # (without the random lots: the same cars at both starts)
        self.play("taken", "own", ini=("evo_off = random_lots",))
        self.assertEqual(len(self.taken(6)), 6)
        mine = self.picture("taken")
        self.play("kept", "own", ini=("evo_off = random_lots",))
        self.assertEqual(self.taken(), [])
        self.assertLess(self.differ(mine, self.picture("kept")), 1.5)


if __name__ == "__main__":
    unittest.main(verbosity=2)
