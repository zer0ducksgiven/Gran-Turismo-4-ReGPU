#!/usr/bin/env python3
"""Z-tune's simulated engine (src/hal/engine_synth.cpp) is heard over the tyres, the wind and the rain as GT4's own is: a little louder, and with as
much over 2 kHz, where those are; on the car and from behind it, as sold and tuned. Switched off, or without Z-tune, GT4's recordings are what is heard.

  python3 tests/rygar/test_engine_sounds_e2e.py -v

The game measures it itself (GT4_ENGINE_LOG): its recording of the car's engine, which the simulated one takes the place of, and what is
played there, every second and weighted as the ear hears. So these games run at the speed of time.
"""
import re
import statistics
import tempfile
import time
import unittest
from pathlib import Path

from common import gt4_auto, race

SECOND = re.compile(r"GT4's (-[\d.]+) dB peak.*?played (-[\d.]+) dB.* turned down (\d+),.* gas ([\d.]+) rpm (\d+), bangs (\d+), pops (\d+).* eye ([\d.]+) m(?:.* played (-[\d.]+) dB of the whole)?")
BUMPER, CHASE = 0, 2
# A V12, a small four, a turbocharged six and a race car: GT4's recordings are up to 10 dB apart from car to car, so it is their middle that counts
CARS = "zonda_c12s_gmv_02", "civic_sir2_95", "supra_rz_97", "impreza_wrc_03"
# The most that each may have of 420 to 1,000 Hz over what is under that, dB: between what they had before their families had a tone and after
FAMILY_CARS = {"supra_30gt_turbo_a_88": 0, "lancer_evo8_mr_gsr_04": 0, "camaro_z28_302_69": -7, "m3_04": 4.6, "zonda_c12s_gmv_02": 7.5, "civic_sir2_95": -2}


def drive(car, view, parts=None, seconds=18, dump=None, log=None):
    """[(GT4's dB, what is played, the throttle, the eye's distance, what of it is over 2 kHz, dB)], a second each, without those with a bang in them"""
    env = {"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1", **({"GT4_ENGINE_PARTS": str(parts)} if parts is not None else {})}
    if dump:
        env.update(GT4_ENGINE_DUMP=gt4_auto.to_wine_path(dump), GT4_ENGINE_DUMP_EXTRAS="1")
    inst = race(course="tsukuba", car=car, cars=1, ini=("rygar = true", "vspec = true", "evo_on = engine_sounds"), env=env, speed=1.0, camera=view, laps=3)
    with inst as g:
        g.wait_for_race(timeout=60, min_cars=1)
        g.set_car_ai(0, mode="ai")
        time.sleep(seconds)
        lines = inst.log_path.read_text(errors="replace").splitlines()
    if log is not None:
        log += lines
    found = [tuple(float(x or -99) for x in m.groups()) for m in map(SECOND.search, lines) if m]
    return [(gt4, played, gas, eye, over) for gt4, played, _, gas, rpm, bangs, pops, eye, over in found[1:] if not bangs + pops and rpm > 2500]


class Heard:
    VIEW = CHASE

    def test_heard_as_gt4s_is(self):
        apart, over = {}, {}
        for car in CARS:
            with self.subTest(car=car):
                s = drive(car, self.VIEW)
                self.assertGreater(len(s), 5, "seconds of the engine heard")
                self.assertTrue(all((eye < 3) == (self.VIEW == BUMPER) for *_, eye, _ in s), "the view asked for")
                apart[car] = sum(played - gt4 for gt4, played, *_ in s) / len(s)
                power = [o for _, _, gas, _, o in s[3:] if gas > .5]  # (its first seconds are to find out what it is short of)
                self.assertGreater(len(power), 2, "seconds under power")
                over[car] = sum(power) / len(power)
        print("louder, dB:", {k: round(v, 1) for k, v in apart.items()}, "over 2 kHz, dB:", {k: round(v, 1) for k, v in over.items()}, flush=True)
        self.assertEqual(len(apart), len(CARS))
        for car in CARS:
            self.assertTrue(-2 < apart[car] < 6, f"{car}: {apart[car]:.1f} dB louder than GT4's own")
            self.assertTrue(-16 < over[car] < -8, f"{car}: {over[car]:.1f} dB of it is over 2 kHz")
        self.assertTrue(0.5 < sum(apart.values()) / len(apart) < 4, f"dB louder than GT4's own, all cars together: {apart}")


class TestOnTheCar(Heard, unittest.TestCase):
    VIEW = BUMPER


class TestFromBehind(Heard, unittest.TestCase):
    VIEW = CHASE


def spectra(car, folder):
    """What is heard of a car as sold from behind it, under power: its power by frequency, 200 ms (so 5 Hz a bin) at a time"""
    import numpy as np

    path = Path(folder) / (car + ".raw")
    if not drive(car, CHASE, parts=0, dump=path):
        raise AssertionError(f"{car}: nothing heard")
    # Interleaved throttle, extras, left and right at 48 kHz.
    raw = np.fromfile(path, dtype="<i2").reshape(-1, 4)
    blocks = raw[:len(raw) // 9600 * 9600].reshape(-1, 9600, 4)
    pulls = blocks[blocks[:, :, 0].min(axis=1) > 27000, :, 2:]
    if len(pulls) <= 5:
        raise AssertionError(f"{car}: {len(pulls)} blocks under power")
    return (abs(np.fft.rfft(pulls * np.hanning(9600)[None, :, None], axis=1)) ** 2).sum(axis=2)


class TestFamilyTone(unittest.TestCase):
    def test_as_sold(self):
        """An engine's family gives it deep notes, and no ring over them around 600 Hz"""
        import numpy as np

        with tempfile.TemporaryDirectory() as folder:
            for car, most in FAMILY_CARS.items():
                with self.subTest(car=car):
                    power = spectra(car, folder)
                    db = 10 * np.log10(np.median(power[:, 84:200].sum(axis=1) / power[:, 16:84].sum(axis=1)))
                    print(f"{car}: 420–1000 Hz relative to 80–420 Hz {db:.1f} dB", flush=True)
                    self.assertLess(db, most)


class TestSixTone(unittest.TestCase):
    def test_stock_sixes_under_power(self):
        """In chase view the upper harmonics should leave room for the firing note."""
        import numpy as np

        with tempfile.TemporaryDirectory() as folder:
            for car in ("supra_rz_97", "r34_gtr_v2_nur_02"):
                with self.subTest(car=car):
                    power = spectra(car, folder)
                    ratio = power[:, 90:200].sum(axis=1) / power[:, 36:90].sum(axis=1)
                    db = 10 * np.log10(np.median(ratio))
                    print(f"{car}: 450–1000 Hz relative to 180–450 Hz {db:.1f} dB", flush=True)
                    self.assertLess(db, -4)
                    # The stock compressor tops out at 2066 Hz. Follow its strongest 15 Hz
                    # as it spools, and check the octave separately in the actual stereo mix.
                    total = power[:, 9:1200].sum(axis=1)
                    for low, high, limit in ((1600, 2120, -25), (3500, 4250, -33)):
                        band = power[:, low // 5:high // 5]
                        peak = (band[:, :-2] + band[:, 1:-1] + band[:, 2:]).max(axis=1)
                        level = 10 * np.log10(np.median(peak / total))
                        print(f"{car}: {low}–{high} Hz peak {level:.1f} dB", flush=True)
                        self.assertLess(level, limit)


class TestTuned(unittest.TestCase):
    def test_no_quieter_than_as_sold(self):
        """A racing exhaust's sharp pulses must not have it turned down below the car as sold"""
        level = {}
        for parts in (0, 3):
            s = drive("supra_rz_97", BUMPER, parts)
            self.assertGreater(len(s), 5)
            level[parts] = sum(played - gt4 for gt4, played, *_ in s) / len(s)
        print({k: round(v, 1) for k, v in level.items()}, flush=True)
        self.assertGreater(level[3], level[0] - 0.5)


PULLS = re.compile(r"played -[\d.]+ dB peak ([\d.]+).* gas 1.00 rpm (\d+).* exhaust (-[\d.]+) engine (-[\d.]+) turbo")


def balance(car, parts=0):
    """How far the engine and its intake are over the exhaust near the top of the revs, dB, and the highest peak"""
    log = []
    drive(car, CHASE, parts, log=log)
    s = [tuple(map(float, m.groups())) for m in map(PULLS.search, log) if m]
    top = max(rpm for _, rpm, _, _ in s)
    pulls = [engine - exhaust for _, rpm, exhaust, engine in s if rpm > .85 * top]
    print(f"{car} {parts}: engine {statistics.median(pulls):+.1f} dB to the exhaust, peak {max(p for p, *_ in s)}", flush=True)
    return statistics.median(pulls), max(p for p, *_ in s)


class TestEngineOverExhaust(unittest.TestCase):
    """From behind, a car as sold is mostly its engine, whichever it has"""

    def test_as_sold(self):
        for car in ("supra_rz_97", "r34_skyline_gtr_00", "civic_sir2_95", "lancer_evo8_mr_gsr_04"):
            with self.subTest(car=car):
                db, peak = balance(car)
                self.assertTrue(2.5 < db < 10, f"{db:.1f} dB")
                self.assertLess(peak, .8, "flattened by the limit")


class TestExhaustOverEngine(unittest.TestCase):
    """... and with a racing exhaust, or as a race car or a tuner's, mostly its exhaust"""

    def test_open(self):
        # (the Zonda's two end up about even: what sets its balance measures it 3 dB lower than this does)
        for car, parts, most in (("supra_rz_97", 3, 0), ("civic_sir2_95", 3, 0), ("zonda_c12s_gmv_02", 3, 1.7), ("impreza_wrc_03", 0, 0), ("mugen_s2000_00", 0, 0)):
            with self.subTest(car=car):
                self.assertTrue(-7 < balance(car, parts)[0] < most)


class TestSwitchedOff(unittest.TestCase):
    def test_gt4s_own(self):
        for ini in (("rygar = false", "vspec = false"), ("rygar = true", "vspec = true"),
                    ("rygar = true", "vspec = true", "evo_on = engine_sounds", "evo_off = engine_sounds")):
            with self.subTest(ini=ini):
                inst = race(course="tsukuba", car="civic_sir2_95", cars=1, ini=ini, env={"GT4_ENGINE_LOG": "1"}, speed=4.0)
                with inst as g:
                    g.wait_for_race(timeout=60, min_cars=1)
                    time.sleep(3)
                    log = inst.log_path.read_text(errors="replace")
                self.assertIn("sound: a car's engine is", log)
                self.assertNotIn("engine synth", log)


if __name__ == "__main__":
    unittest.main()
