#!/usr/bin/env python3
"""Cars that a mod adds (docs/MODS.md, "New cars, makers and rims") in the game: engine sounds bigger than the disc's, and `[raw.…]`
sections, and a detailed model with a livery. The mod is made here: no file of anybody's is in it. What is made of models: tests/mods.

  python3 tests/rygar/test_car_mods_e2e.py -v [Class…]
"""
import math
import re
import shutil
import struct
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import common  # noqa: E402
import made_car  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode, rich  # noqa: E402

BIG, BROKEN = 61990, 61991  # the numbers of its engine sounds: none of the disc's
NAME = "Big Engine Test"
PORT_RAM = 0x200000  # the sound memory past the PS2's
CAR = """[car]
label = {label}
name = {name}
maker = bmw
year = 2024
price = 20000
donor = {donor}
[powertrain]
sound_id = {sound}
[dealer]
for_sale = yes
"""
CARS = {
    "test_big": CAR.format(label="test_big", name=NAME, donor="ka_01", sound=BIG),
    "test_raw": CAR.format(label="test_raw", name="Raw Test", donor="ka_01", sound=BIG) + "[raw.LSD]\n0x08 = 7\n[raw.BRAKECONTROLLER.all]\n0x08 = 1\n",
    "test_broken": CAR.format(label="test_broken", name="Broken Engine Test", donor="ka_01", sound=BROKEN),
    "test_disc": CAR.format(label="test_disc", name="Disc Engine Test", donor="ka_01", sound=1),  # (sound/engine/00001)
}


def engine(recordings=18, blocks=1000):
    """An engine sound like a mod's: more recordings than the disc's have, and more than the PS2 has room for. Each is a square wave that
    goes round, in the PlayStation's ADPCM."""
    one = bytes(16) + b"".join(bytes((2, 6 if i == 0 else 3 if i == blocks - 2 else 2)) + bytes([0x55] * 7 + [0xBB] * 7) for i in range(blocks - 1))
    table = 0x30 + recordings * 16
    head = b"ENGN" + struct.pack("<11I", 0, table, 0, recordings * len(one), table, recordings, 0x30, 0, 0, 0x7F, 0x7F)
    rows = b""
    for i in range(recordings):
        at = 1000 + 350 * i  # (rpm)
        rows += struct.pack("<HHHHII", at, at if i else 0, 0x7FFF if i == recordings - 1 else at, 16000, 3000, i * len(one))
    return head + rows + one * recordings


def make(mods, model=False):
    """The mod, in a folder of mods. model: its first car has one of its own (made_car.py)."""
    root = mods / "Big Engines"
    good = engine()
    assert struct.unpack_from("<I", good, 0x14)[0] > 0x100 and struct.unpack_from("<I", good, 0x10)[0] * 2 > 0x25800
    bad = bytearray(good)
    struct.pack_into("<I", bad, 0x18, 5000)  # more recordings than there are
    files = {"mod.ini": "name = Big Engines\n", **{f"cars/{label}.ini": text for label, text in CARS.items()}}
    if model:
        files["models/made.glb"] = made_car.glb()
        files["cars/test_big.ini"] += "[model]\nfile = models/made.glb\n"
    for folder in ("engine", "normal0", "normal1", "normal2", "normal3"):
        files[f"files/sound/{folder}/{BIG}"], files[f"files/sound/{folder}/{BROKEN}"] = good, bytes(bad)
    for name, data in files.items():
        file = root / name
        file.parent.mkdir(parents=True, exist_ok=True)
        file.write_bytes(data.encode() if isinstance(data, str) else data)


def livery(png):
    """How many of a picture's pixels are of the made car's paint, and how many between them are of the green that is between its pieces: there
    where the livery is torn."""
    from PIL import Image
    paint = torn = 0
    with Image.open(png) as im:
        width, pixels = im.width, list(im.convert("RGB").getdata())
    for at in range(0, len(pixels), width):
        row = pixels[at:at + width]
        car = [x for x, (r, g, b) in enumerate(row) if r > 1.5 * g and b > 1.5 * g and r > 40]
        if car:
            paint += len(car)
            torn += sum(g > 1.25 * max(r, b) and g > 40 for r, g, b in row[car[0]:car[-1]])
    return paint, torn


def voices(lines):
    """The recordings that sounded: (where in sound memory, how loud)."""
    return [(int(m[2], 16), int(m[1])) for l in lines if (m := re.search(r"spu2: c\d v\d+ peak +(\d+) .* ssa ([0-9A-F]+)", l))]


class Race(unittest.TestCase):
    """Six cars on the grid, raced for a while."""
    variant, ini, mods, model, cars = "ztune", (), False, False, ()

    def install(self, mods):
        make(mods, self.model)

    def setUp(self):
        if self.variant == "ztune_specii" and gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_car_mods."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        env = {"GT4_SPECII_IMAGE": None, "GT4_SPU_LOG": "1"}
        if self.mods:
            self.install(self.dir / "mods")
            env["GT4_MODS_DIR"] = gt4_auto.to_wine_path(self.dir / "mods")
        spec = {"course": "autumn", "race": "am_sunday_0001", "car": self.cars[0], "opponents": list(self.cars[1:]), "grid_cars": len(self.cars), "skip_countdown": True}
        self.inst = common.launch(direct_race=spec, hidden=True, speed=common.FAST, physics_hz=60, clock_seed=42, ini_extra=[*gtmode.variant_ini(self.variant), *self.ini],
                                  extra_env=env, startup_timeout=120, keep_dir=True)
        self.addCleanup(self.inst.close)

    def race(self):
        """The game's log after some seconds of the race, with every car in it."""
        c = self.inst.client
        st = common.ready(c, len(self.cars))
        self.assertEqual(st["car_count"], len(self.cars))
        c.set_car_ai(0, mode="ai")
        c.set_speed(4.0)
        end = time.monotonic() + 60
        while (st := c.get_race_state())["cars"][0]["course_v"] < 100 and time.monotonic() < end:
            time.sleep(0.1)
        time.sleep(4.5)  # (the sound's log is of two seconds each)
        self.assertGreaterEqual(st["cars"][0]["course_v"], 100)
        self.assertIsNone(self.inst.proc.poll())
        return self.inst.log_path.read_text(errors="replace").splitlines()


class TestRace(Race):
    """The mod's cars with one of the disc's among them: each big engine in sound memory of its own, and heard."""
    ini, mods, cars = ("rygar = true",), True, ("test_big", "test_raw", "today_g_85", "test_broken", "test_disc", "test_big")

    def test_it(self):
        log = self.race()

        def said(what):
            return [l for l in log if what in l]
        for name in (NAME, "Raw Test", "Broken Engine Test", "Disc Engine Test"):  # (a car with a section nobody knew was left out)
            self.assertTrue(said(f"mods: new car: {name}"), said("mods: car"))
        for folder in ("engine", "normal0", "normal3"):
            self.assertTrue(said(f"sound/{folder}/{BROKEN} is left out: it is not an engine sound the game can play"), said("left out"))
        self.assertTrue(said(f"car test_broken: [powertrain] sound_id {BROKEN}: there is no such engine sound"), said("test_broken"))
        self.assertEqual(said("car test_disc: [powertrain]"), [])
        placed = {int(m[1], 16) for l in log if (m := re.search(rf"engine {BIG} is a big one: in sound RAM at ([0-9A-F]+)", l))}
        self.assertGreaterEqual(len(placed), 2, said("sound: "))
        self.assertGreaterEqual(min(placed), PORT_RAM)
        heard = {at >> 20 for at, peak in voices(log) if peak > 100 and at >= PORT_RAM}
        self.assertIn(min(placed) >> 20, heard, "the player's engine")


class TestRaceSpecII(TestRace):
    """The same with Spec II's content."""
    variant = "ztune_specii"


class TestModel(Race):
    """A detailed model, close by: 200,000 triangles, most of them inside, where nobody sees them. The livery is whole (report 161)."""
    ini, mods, model, cars = ("rygar = true",), True, True, ("ka_01", "test_big", "test_big")

    def test_it(self):
        c = self.inst.client
        common.ready(c, min(len(self.cars), 32))  # (as many as it tells of)
        c.pause()
        for name, side, ahead, up in (("left", 4.6, -0.6, 1.0), ("behind", -4.0, -4.0, 1.5), ("before", 3.5, 4.5, 1.5), ("above", 1.0, -3.0, 5.0)):
            for _ in range(2):  # (the camera settles)
                car = c.get_race_state()["cars"][1]
                (x, y, z), turn = car["pos"], car.get("heading", car.get("yaw", 0))
                c.set_camera([x + side * math.cos(turn) + ahead * math.sin(turn), y + up, z - side * math.sin(turn) + ahead * math.cos(turn)], [x, y + 0.4, z], fov=50)
                c.step(4)
            c.screenshot(self.dir / f"{name}.png")
            paint, torn = livery(self.dir / f"{name}.png")
            print(f"{name}: {paint} pixels of the livery, {torn} torn")
            with self.subTest(name):
                self.assertGreater(paint, 5000)
                self.assertLess(torn, paint / 100)
        log = self.inst.log_path.read_text(errors="replace")
        self.assertIn(f"mods: new car: {NAME}", log)
        self.assertNotIn("its own model can't be used", log)


class TestModelHeight(Race):
    """The same ground-referenced body with an inherited and an explicit stock ride height."""
    ini, mods, model, cars = ("rygar = true",), True, True, ("ka_01", "test_big", "test_raw")

    def install(self, mods):
        super().install(mods)
        folder = mods / "Big Engines" / "cars"
        # Set the default independently of the donor and disc version.
        for label in ("test_big", "test_raw"):
            text = CARS[label] + "[model]\nfile = models/made.glb\n[raw.SUSPENSION]\n0x04:u16 = 120\n"
            if label == "test_raw":
                text += "[body]\nride_height_mm = 120\n"
            (folder / f"{label}.ini").write_text(text)

    def test_it(self):
        common.ready(self.inst.client, len(self.cars))
        models = list((self.dir / "mod_cache").glob("*.bin"))
        self.assertEqual(len(models), 2)
        self.assertTrue(models[0].read_bytes() == models[1].read_bytes(),
                        "inheriting 120 mm must give the same race and menu geometry as requesting 120 mm")


class TestModelSpecII(TestModel):
    """The same with Spec II's content."""
    variant = "ztune_specii"


class TestModelBigGrid(TestModel):
    """A grid of them, of 64 cars: the race loads."""
    ini, cars = ("rygar = true", "grid_cars = 64"), ("ka_01",) + ("test_big",) * 63


class TestModelBiggestGrid(TestModelBigGrid):
    """128 cars asked for, more than there is memory for with models like that: as many as fit, and the race loads."""
    ini, cars = ("rygar = true", "grid_cars = 128"), ("ka_01",) + ("test_big",) * 127


class TestNoMods(Race):
    """GT4 as it was: its engines are where they always were."""
    variant, ini, cars = "original", ("rygar = false",), ("ka_01", "today_g_85") * 3

    def test_it(self):
        log = self.race()
        self.assertEqual([l for l in log if "new car" in l or "is a big one" in l or "not an engine sound" in l], [])
        self.assertTrue([at for at, peak in voices(log) if peak > 100 and 0xAC000 <= at < 0xAC000 + 0x25800], "the player's engine")
        self.assertEqual([hex(at) for at, _ in voices(log) if at >= PORT_RAM], [])


class TestGone(unittest.TestCase):
    """A career with the mod's car, bought and raced; then the mod is taken out."""

    def start(self, name, card):
        s = Career.start(name, "ztune", card=card, env={"GT4_MODS_DIR": gt4_auto.to_wine_path(self.dir / "mods")})
        self.addCleanup(lambda: s.close(gone_wrong(self)))
        s.boot_to_map()
        return s

    def buy(self, s):
        s.open_map_icon("DealerGerman", "NationRoot")
        s.move_focus_to("bmw")
        s.press("cross", settle=2.0)
        s.wait_page("DealerRoot", focus="New")
        s.press("cross", settle=2.0)
        s.wait_page("BuyCarRoot", focus="CarItem")
        for _ in range(40):
            if NAME in " ".join(s.words("Name")):
                break
            s.press("right", settle=0.6)
        self.assertIn(NAME, " ".join(s.words("Name")))
        s.look(3.0)
        s.c.screenshot(self.dir / "dealer.png")
        paint, torn = livery(self.dir / "dealer.png")
        self.assertGreater(paint, 5000)
        self.assertLess(torn, paint / 100)
        for button, page, focus in (("cross", "BuyCarRoot", "ColItem"), ("cross", "BuyCarRoot", "Buy"), ("cross", "BuyCarDialog", "Cancel"), ("right", "BuyCarDialog", None),
                                    ("cross", "GetCarRoot", "Yes"), ("cross", "GetCarRoot", "OK"), ("cross", "BuyCarRoot", None)):
            s.press(button, settle=1.5)
            s.wait_page(page, focus=focus, timeout=20)
        s.back_to_map()

    def race(self, s):
        """The Sunday Cup's first race, in that car."""
        s.enter_sunday_cup()
        s.press("cross", settle=1.0)
        st = s.c.wait_for_race(timeout=90.0, min_cars=2)
        s.c.set_speed(8.0)
        end = time.monotonic() + 60
        while (st := s.c.get_race_state())["cars"][0]["course_v"] < 200 and time.monotonic() < end:
            time.sleep(0.1)
        self.assertGreaterEqual(st["cars"][0]["course_v"], 200)
        s.alive()

    def test_it(self):
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_car_mods."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        make(self.dir / "mods", model=True)
        s = self.start("TestGone_with", rich())
        self.buy(s)
        card = s.save_card(self.dir / "card")
        self.race(s)
        self.assertTrue(s.logged(f"engine {BIG} is a big one"))
        s.close(False)

        shutil.rmtree(self.dir / "mods" / "Big Engines")
        s = self.start("TestGone_without", card)
        self.assertEqual(s.logged("mods: new car") + s.logged("Big Engines/"), [])
        self.assertTrue(s.logged("mods: car test_big: its mod isn't there"), s.logged("mods: "))
        self.race(s)
        self.assertEqual(s.logged("is a big one"), [])


if __name__ == "__main__":
    unittest.main(verbosity=2)
