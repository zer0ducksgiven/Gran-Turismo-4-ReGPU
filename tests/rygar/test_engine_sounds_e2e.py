#!/usr/bin/env python3
"""Z-tune's simulated engine (src/hal/engine_synth.cpp) is heard over the tyres, the wind and the rain as GT4's own is: a little louder, and with as
much over 2 kHz as Gran Turismo 7's cars have; on the car and from behind it, as sold and tuned. Switched off, or without Z-tune, GT4's recordings are what is heard.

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
BUMPER, BONNET, CHASE = 0, 1, 2
# Over 2 kHz, dB of the whole: 33 cars of Gran Turismo 7 have -20.2 (this Supra) to -9.7 as sold, from behind and under power
DULL, SHARP = -21, -8
# A V12, a small four, a turbocharged six and a race car: GT4's recordings are up to 10 dB apart from car to car, so it is their middle that counts
CARS = "zonda_c12s_gmv_02", "civic_sir2_95", "supra_rz_97", "impreza_wrc_03"
# The most that each may have of 420 to 1,000 Hz over what is under that, dB: between what they had before their families had a tone and after (the
# Camaro's: Gran Turismo 7's has -5.8)
FAMILY_CARS = {"supra_30gt_turbo_a_88": 0, "lancer_evo8_mr_gsr_04": 0, "camaro_z28_302_69": -4.5, "m3_04": 4.6, "zonda_c12s_gmv_02": 7.5, "civic_sir2_95": -2}


def drive(car, view, parts=None, seconds=18, dump=None, log=None, wav=None):
    """[(GT4's dB, what is played, the throttle, the eye's distance, what of it is over 2 kHz, dB)], a second each, without those with a bang in them"""
    env = {"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1", **({"GT4_ENGINE_PARTS": str(parts)} if parts is not None else {})}
    if dump:
        env.update(GT4_ENGINE_DUMP=gt4_auto.to_wine_path(dump), GT4_ENGINE_DUMP_EXTRAS="1")
    if wav:
        env.update(GT4_AUDIO_WAV=gt4_auto.to_wine_path(wav), GT4_NO_MUSIC="1")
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
            self.assertTrue(0 < apart[car] < 8.5, f"{car}: {apart[car]:.1f} dB louder than GT4's own")
            self.assertTrue(DULL < over[car] < SHARP, f"{car}: {over[car]:.1f} dB of it is over 2 kHz")
        self.assertTrue(2 < sum(apart.values()) / len(apart) < 6, f"dB louder than GT4's own, all cars together: {apart}")


class TestOnTheCar(Heard, unittest.TestCase):
    VIEW = BUMPER

    def test_over_the_rest(self):
        """The tyres and the wind are loud on the car: as loud as its engine (0 and 1 dB under it), it seemed far away"""
        import numpy as np

        def db(x):
            return 10 * np.log10((x.astype(np.float64) ** 2).mean() + 1e-9)

        with tempfile.TemporaryDirectory() as folder:
            for view in (BONNET, BUMPER):
                with self.subTest(view=view):
                    dump, wav = Path(folder) / f"{view}.raw", Path(folder) / f"{view}.wav"
                    drive("supra_rz_97", view, parts=0, seconds=25, dump=dump, wav=wav)
                    raw, mix = np.fromfile(dump, dtype="<i2"), np.frombuffer(wav.read_bytes()[44:], dtype="<i2")
                    raw, mix = raw[:len(raw) // 4 * 4].reshape(-1, 4), mix[:len(mix) // 2 * 2].reshape(-1, 2)[-18 * 48000:].mean(axis=1)
                    engine, power = raw[:, 2:].mean(axis=1), raw[:, 0] > 27000
                    # where in the engine's own the mix's middle is
                    piece, size = mix[8 * 48000:8 * 48000 + 65536], 1 << (len(engine) + 65536).bit_length()
                    at = int(np.fft.irfft(np.fft.rfft(engine, size) * np.conj(np.fft.rfft(piece, size)), size)[:len(engine)].argmax()) - 8 * 48000
                    self.assertGreaterEqual(at, 0, "the engine in the mix")
                    n = min(len(mix), len(engine) - at)
                    engine, power, mix = engine[at:at + n], power[at:at + n], mix[:n]
                    self.assertGreater(power.sum(), 4 * 48000, "seconds under power")
                    over = db(engine[power]) - db((mix - engine)[power])
                    print(f"view {view}: the engine is {over:.1f} dB over the rest", flush=True)
                    self.assertGreater(over, 3.5)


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


def jumps(sound):
    """How often 10 ms of it are 8 dB over the half second about them, and the most that any are"""
    import numpy as np

    level = 20 * np.log10(np.sqrt((sound[:len(sound) // 480 * 480].reshape(-1, 480) ** 2).mean(axis=1)) + 1)
    out = [level[i] - np.median(level[max(0, i - 25):i + 26]) for i in range(len(level))]
    over = [i for i, much in enumerate(out) if much > 8]
    return sum(1 for a, b in zip([-99] + over, over) if b - a > 15), max(out)


class TestStartAndPause(unittest.TestCase):
    def test_only_its_own(self):
        """GT4's engine is not heard while the simulated one is made (as the race loads), and both stop with the race and come back with it"""
        import numpy as np

        def db(x):
            return 20 * np.log10(np.sqrt((x.astype(np.float64) ** 2).mean()) / 32768 + 1e-5)

        with tempfile.TemporaryDirectory() as folder:
            dump, wav = Path(folder) / "both.raw", Path(folder) / "mix.wav"
            env = {"GT4_ENGINE_LOG": "1", "GT4_ENGINE_ANY": "1", "GT4_NO_MUSIC": "1", "GT4_ENGINE_DUMP": gt4_auto.to_wine_path(dump), "GT4_AUDIO_WAV": gt4_auto.to_wine_path(wav)}
            inst = race(course="tsukuba", car="viper_srt10_03", cars=1, ini=("rygar = true", "vspec = true", "evo_on = engine_sounds"), env=env, speed=1.0, camera=CHASE, laps=3)
            with inst as g:
                g.wait_for_race(timeout=60, min_cars=1)
                g.set_car_ai(0, mode="ai")
                time.sleep(9)
                at = wav.stat().st_size
                g.tap("start", wait=False)
                time.sleep(2)
                again = wav.stat().st_size
                g.tap("cross", wait=False)  # Continue
                time.sleep(2.5)
                log = inst.log_path.read_text(errors="replace")
            self.assertIn("made while the race loaded", log)
            both = np.fromfile(dump, dtype="<i2")
            both = both[:len(both) // 4 * 4].reshape(-1, 4)
            starts = np.flatnonzero(np.abs(both[:, 0]) > 300)[0]  # GT4's own begins; what is played may not be it
            played, own = both[starts:starts + 48000, 2].astype(np.float64), both[starts:starts + 48000, 0].astype(np.float64)
            alike = [abs(np.corrcoef(played[i:i + 2400], own[i:i + 2400])[0, 1]) for i in range(0, 48000 - 2400, 2400) if db(played[i:i + 2400]) > -60]
            print(f"like GT4's own: {max(alike):.2f} at most", flush=True)
            self.assertLess(max(alike), 0.7)
            mix = np.frombuffer(wav.read_bytes()[at // 4 * 4:], dtype="<i2")
            before, after = db(mix[:4800]), db(mix[int(0.35 * 96000):int(0.6 * 96000)])
            print(f"paused: {before:.0f} dB, then {after:.0f}", flush=True)
            self.assertLess(after, before - 35)
            back = db(np.frombuffer(wav.read_bytes()[again // 4 * 4:], dtype="<i2")[96000:192000])
            print(f"and back: {back:.0f} dB", flush=True)
            self.assertGreater(back, before - 12)


class TestThrottle(unittest.TestCase):
    def test_no_barks(self):
        """A tap of the throttle, the crackles of a silenced exhaust and the throttle opened again don't jump out of the sound"""
        import numpy as np

        with tempfile.TemporaryDirectory() as folder:
            for car in ("camaro_z28_302_69", "lancer_evo8_mr_gsr_04"):
                with self.subTest(car=car):
                    path = Path(folder) / (car + ".raw")
                    log = []
                    drive(car, CHASE, parts=0, seconds=30, dump=path, log=log)
                    # It tells of every second it is heard. (At Tsukuba's second corner the renderer may hold the whole game up for two: GT4's engine
                    # hung on one loop there, and the simulated one had stepped back for it)
                    told = [float(line[1:line.index("]")]) for line in log if SECOND.search(line)]
                    gaps = [round(b - a, 1) for a, b in zip(told, told[1:]) if b - a > 1.5]
                    self.assertEqual(gaps, [], "seconds without the simulated engine")
                    raw = np.fromfile(path, dtype="<i2")
                    sound = raw[:len(raw) // 4 * 4].reshape(-1, 4)[-25 * 48000:, 2:].mean(axis=1)
                    n, most = jumps(sound)
                    print(f"{car}: {n} jumps in 25 s, of {most:.1f} dB at most", flush=True)
                    self.assertLessEqual(n, 5)
                    self.assertLess(most, 15)  # (33 of Gran Turismo 7's cars: 11; a bang brought up with the coasting engine had 19)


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
    """How far the engine and its intake are over the exhaust near the top of the revs, dB, and the peaks of the seconds, the highest first"""
    log = []
    drive(car, CHASE, parts, log=log)
    s = [tuple(map(float, m.groups())) for m in map(PULLS.search, log) if m]
    top = max(rpm for _, rpm, _, _ in s)
    pulls = [engine - exhaust for _, rpm, exhaust, engine in s if rpm > .85 * top]
    print(f"{car} {parts}: engine {statistics.median(pulls):+.1f} dB to the exhaust, peaks {sorted((p for p, *_ in s), reverse=True)}", flush=True)
    return statistics.median(pulls), sorted((p for p, *_ in s), reverse=True)


class TestEngineOverExhaust(unittest.TestCase):
    """From behind, a car as sold is mostly its engine, whichever it has"""

    def test_as_sold(self):
        for car in ("supra_rz_97", "r34_skyline_gtr_00", "civic_sir2_95", "lancer_evo8_mr_gsr_04"):
            with self.subTest(car=car):
                db, peaks = balance(car)
                self.assertTrue(2.5 < db < 10, f"{db:.1f} dB")
                # (a gear change at full throttle may touch the limit for an instant: one second in 5 of 14 drives had 0.80 to 0.86, never two)
                self.assertLess(statistics.median(peaks), .75, "flattened by the limit")
                self.assertLess(peaks[1], .8, "flattened by the limit")


class TestExhaustOverEngine(unittest.TestCase):
    """... and with a racing exhaust, or as a race car or a tuner's, mostly its exhaust"""

    def test_open(self):
        # (the Zonda's engine is amidships and the CTR2's behind: nearer the eye than the others'. The CTR2's gains 7 dB on its exhaust in the last
        # 1,500 revs, and the two end up about even there: 3 dB over it before its place was known and its gain could go under 0)
        for car, parts, most in (("supra_rz_97", 3, 0), ("civic_sir2_95", 3, 0), ("zonda_c12s_gmv_02", 3, 0), ("ctr2_96", 0, 2.2), ("impreza_wrc_03", 0, 0), ("mugen_s2000_00", 0, 0)):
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
