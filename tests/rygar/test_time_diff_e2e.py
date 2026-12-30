#!/usr/bin/env python3
"""Time to first/second on grids larger than six cars (report 152): cars past the sixth get split
times, time-to-first / time-to-second HUD popups, car icons beside them, and RaceEntry gaps.

  python3 tests/rygar/test_time_diff_e2e.py -v [Class...]

Covers no mods (6 and 20 cars), mods (Rygar Edition + Z-tune + Spec II + installed mod, 20 cars,
length x3), and mods removed from a saved championship card.
"""
import re
import shutil
import struct
import sys
import tempfile
import time
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import test_championship_grid_e2e as grids  # noqa: E402
from career import gt4_auto, gtmode, patches  # noqa: E402
from common import Track, race, ready  # noqa: E402

NO_TIME = 0x157529FF
CARS = 20


def read_u32(g, addr):
    return struct.unpack("<I", g.read_mem(addr, 4))[0]


def entry_diffs(g, st):
    """(time_diff_ms, lap_diff) from each car's RaceEntry (+0x11E8, +0x11EC)."""
    org = st["race_org_addr"]
    count = st["car_count"]
    lst = read_u32(g, org + 0x60)
    items = read_u32(g, lst + 0x08)
    ptrs = struct.unpack(f"<{count}I", g.read_mem(items, count * 4))
    out = []
    for p in ptrs:
        t, lap = struct.unpack("<ii", g.read_mem(p + 0x11E8, 8))
        out.append((t, lap))
    return out


def hud_events(g, st):
    """Active texts in RaceEventDisplay (RaceDisplay + 0x17BC) and the split icon slot pointer."""
    disp = st["race_base_addr"] + 0xE440
    entries_ptr = read_u32(g, disp + 0x08)
    icon_vis = g.read_mem(disp + 0x2D14, 1)[0]
    icon_ptr = read_u32(g, disp + 0x2D14 + 0x18)
    ev_base = disp + 0x17BC + 0x50
    texts = []
    for i in range(8):
        raw = g.read_mem(ev_base + i * 0x150, 0xD0)
        fade = struct.unpack_from("<f", raw, 0x34)[0]
        fade2 = struct.unpack_from("<f", raw, 0x54)[0]
        s = raw[0x90:].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        if s and (fade > 0.0 or fade2 > 0.0):
            texts.append(s)
    return texts, entries_ptr, icon_vis, icon_ptr


def has_nonzero_diff_popup(texts, sign):
    """Whether RaceEventDisplay holds a non-zero '+ 0\'...' or '- 0\'...' time-diff string (0x7F is minus)."""
    prefix = "+ " if sign > 0 else "\x7f "
    return any(t.startswith(prefix) and "'" in t and not t.endswith("0'00.000") for t in texts)


class TestDirectTimeDiff(unittest.TestCase):
    """No mods, 20-car grid: time to first/second works for rank > 6 and for car slots 6..19."""

    @classmethod
    def setUpClass(cls):
        cls.inst = race(
            course="tsukuba",
            race="am_sunday_0001",
            car="ka_01",
            cars=CARS,
            ini=("rygar = false", "vspec = false", f"grid_cars = {CARS}"),
            hz=60,
        )
        cls.g = cls.inst.client
        cls.start = ready(cls.g, CARS)
        cls.track = Track(cls.g)

    @classmethod
    def tearDownClass(cls):
        cls.inst.close()

    def test_1_player_last_behind_19_cars(self):
        """Player (car 0) drives naturally from 20th past T1 behind cars 1..19 (slots 6..19 included)."""
        g = self.g
        g.set_car_ai(0, mode="ai")
        g.set_speed(12.0)
        seen_hud = []
        icon_cars = []
        st = g.get_race_state()
        for _ in range(300):
            st = g.get_race_state()
            texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
            for t in texts:
                if t not in seen_hud:
                    seen_hud.append(t)
            if icon_vis and icon_ptr and entries_ptr:
                icon_cars.append((icon_ptr - entries_ptr) // 8)
            if all(c["lap"] >= 1 and c["sector"] >= 1 for c in st["cars"]):
                time.sleep(0.15)
                st = g.get_race_state()
                texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
                for t in texts:
                    if t not in seen_hud:
                        seen_hud.append(t)
                if icon_vis and icon_ptr and entries_ptr:
                    icon_cars.append((icon_ptr - entries_ptr) // 8)
                break
            time.sleep(0.1)
        g.pause()
        self.assertTrue(all(c["lap"] >= 1 and c["sector"] >= 1 for c in st["cars"]),
                        [(c["lap"], c["sector"]) for c in st["cars"]])
        diffs = entry_diffs(g, st)
        ranks = [c["rank"] for c in st["cars"]]
        leader = ranks.index(1)
        print("  test_1 ranks:", ranks, "diffs:", [d[0] for d in diffs],
              "hud:", seen_hud, "icons:", sorted(set(icon_cars)), flush=True)
        # Player (car 0) starts past 6th and MUST get a real positive time-to-first diff and HUD popup!
        self.assertGreater(ranks[0], 6, ranks)
        self.assertGreater(diffs[0][0], 0, diffs[0])
        self.assertLess(diffs[0][0], NO_TIME, diffs[0])
        self.assertTrue(has_nonzero_diff_popup(seen_hud, +1), seen_hud)
        # Leader gets negative diff to 2nd; cars in slots 6..19 (including 16..19!) get valid positive diffs.
        self.assertLess(diffs[leader][0], 0, (leader, diffs[leader]))
        for idx in range(6, CARS):
            if idx != leader:
                self.assertGreater(diffs[idx][0], 0, (idx, ranks[idx], diffs[idx]))
                self.assertLess(diffs[idx][0], NO_TIME, (idx, ranks[idx], diffs[idx]))

    def test_2_player_first_vs_car_19_second_and_reversed(self):
        """Player (car 0) vs car 19 (slot 19, > 6th and > 16th) in 1st/2nd and 2nd/1st across checkpoints."""
        g = self.g
        # All cars are on lap 1 now. Place cars 1..18 well back (1200..1500m), car 0 at 1960m, car 19 at 1900m,
        # so car 0 crosses start/finish (lap 2) 1st and car 19 crosses 2nd!
        for pos, car in enumerate(range(1, 19)):
            self.track.put(1500.0 - pos * 15.0, -2.0 if pos % 2 == 0 else 2.0, 20.0, car=car)
        self.track.put(1960.0, -2.0, 35.0, car=0)
        self.track.put(1900.0, 2.0, 35.0, car=19)
        seen_hud = []
        icon_cars = []
        st = g.get_race_state()
        for _ in range(0, 400, 2):
            g.step(2)
            st = g.get_race_state()
            texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
            for t in texts:
                if t not in seen_hud:
                    seen_hud.append(t)
            if icon_vis and icon_ptr and entries_ptr:
                icon_cars.append((icon_ptr - entries_ptr) // 8)
            if st["cars"][0]["lap"] >= 2 and st["cars"][19]["lap"] >= 2:
                g.step(4)
                st = g.get_race_state()
                texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
                for t in texts:
                    if t not in seen_hud:
                        seen_hud.append(t)
                if icon_vis and icon_ptr and entries_ptr:
                    icon_cars.append((icon_ptr - entries_ptr) // 8)
                break
        diffs = entry_diffs(g, st)
        print("  test_2a(P1 vs 19) car0:", st["cars"][0]["rank"], diffs[0],
              "car19:", st["cars"][19]["rank"], diffs[19], "hud:", seen_hud, "icons:", sorted(set(icon_cars)), flush=True)
        self.assertEqual(st["cars"][0]["rank"], 1)
        self.assertEqual(st["cars"][19]["rank"], 2)
        self.assertLess(diffs[0][0], 0, diffs[0])
        self.assertGreater(diffs[19][0], 0, diffs[19])
        self.assertLess(diffs[19][0], NO_TIME, diffs[19])
        self.assertTrue(has_nonzero_diff_popup(seen_hud, -1), seen_hud)
        self.assertIn(19, icon_cars, icon_cars)

        # Now reverse: car 19 leads (P1) and car 0 trails (P2) crossing lap 2 T1 (~520m)!
        self.track.put(440.0, -2.0, 35.0, car=19)
        self.track.put(380.0, 2.0, 35.0, car=0)
        seen_hud2 = []
        icon_cars2 = []
        for _ in range(0, 400, 2):
            g.step(2)
            st = g.get_race_state()
            texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
            for t in texts:
                if t not in seen_hud2:
                    seen_hud2.append(t)
            if icon_vis and icon_ptr and entries_ptr:
                icon_cars2.append((icon_ptr - entries_ptr) // 8)
            if st["cars"][19]["sector"] >= 1 and st["cars"][0]["sector"] >= 1:
                g.step(4)
                st = g.get_race_state()
                texts, entries_ptr, icon_vis, icon_ptr = hud_events(g, st)
                for t in texts:
                    if t not in seen_hud2:
                        seen_hud2.append(t)
                if icon_vis and icon_ptr and entries_ptr:
                    icon_cars2.append((icon_ptr - entries_ptr) // 8)
                break
        diffs = entry_diffs(g, st)
        print("  test_2b(19 vs P2) car19:", st["cars"][19]["rank"], diffs[19],
              "car0:", st["cars"][0]["rank"], diffs[0], "hud:", seen_hud2, "icons:", sorted(set(icon_cars2)), flush=True)
        self.assertEqual(st["cars"][19]["rank"], 1)
        self.assertEqual(st["cars"][0]["rank"], 2)
        self.assertLess(diffs[19][0], 0, diffs[19])
        self.assertGreater(diffs[0][0], 0, diffs[0])
        self.assertLess(diffs[0][0], NO_TIME, diffs[0])
        self.assertTrue(has_nonzero_diff_popup(seen_hud2, +1), seen_hud2)
        self.assertIn(19, icon_cars2, icon_cars2)


class TestSixCarNoMods(unittest.TestCase):
    """No mods, standard 6-car grid: retail passing-gate path remains intact."""

    @classmethod
    def setUpClass(cls):
        cls.inst = race(
            course="tsukuba",
            race="am_sunday_0001",
            car="ka_01",
            cars=6,
            ini=("rygar = false", "vspec = false", "grid_cars = 6"),
            hz=60,
        )
        cls.g = cls.inst.client
        cls.start = ready(cls.g, 6)

    @classmethod
    def tearDownClass(cls):
        cls.inst.close()

    def test_six_cars_time_diff(self):
        g = self.g
        g.set_car_ai(0, mode="ai")
        g.set_speed(12.0)
        seen_hud = []
        st = g.get_race_state()
        for _ in range(300):
            st = g.get_race_state()
            texts, _, _, _ = hud_events(g, st)
            for t in texts:
                if t not in seen_hud:
                    seen_hud.append(t)
            if all(c["lap"] >= 1 and c["sector"] >= 1 for c in st["cars"]):
                time.sleep(0.15)
                st = g.get_race_state()
                texts, _, _, _ = hud_events(g, st)
                for t in texts:
                    if t not in seen_hud:
                        seen_hud.append(t)
                break
            time.sleep(0.1)
        g.pause()
        diffs = entry_diffs(g, st)
        ranks = [c["rank"] for c in st["cars"]]
        leader = ranks.index(1)
        print("  test_six ranks:", ranks, "diffs:", [d[0] for d in diffs], "hud:", seen_hud, flush=True)
        self.assertGreater(diffs[0][0], 0, diffs[0])
        self.assertLess(diffs[0][0], NO_TIME, diffs[0])
        self.assertLess(diffs[leader][0], 0, (leader, diffs[leader]))
        self.assertTrue(has_nonzero_diff_popup(seen_hud, +1), seen_hud)


def make_test_mod():
    """A minimal format-2 installed mod (a Beginner Hall event) so the Mods test exercises GT4_MODS_DIR too."""
    root = Path(tempfile.mkdtemp(prefix="gt4_timediff_mod."))
    mod = root / "TimeDiff Cup"
    (mod / "events").mkdir(parents=True)
    (mod / "mod.ini").write_text(
        "name = TimeDiff Cup\nformat = 2\n[feature:cup]\nname = A cup\nevents = events\n"
    )
    (mod / "events" / "timediffcup.ini").write_text(
        "[event]\ntitle = TimeDiff Cup\nleague = beginner\nchampionship = yes\n"
        "[field]\nopponents = civic_r_97, civic_sir2_95, _206cc_20_01, megane_20_ide_00, _106_s16_03\n"
        "[race1]\ncourse = tsukuba\nlaps = 1\n[race2]\ncourse = tsukuba\nlaps = 1\n"
    )
    return root


class TestCareerModsAndGone(grids.Left):
    """GT Mode championship with Rygar Edition, Z-tune, Spec II, an installed mod, 20-car grid and
    length x3: player starts 20th and sees time-to-first; then the same card with all mods gone."""
    hall, down, item = "ExtremeHall", 0, "EventItem"  # Gran Turismo All Stars (Spec II rivals!)
    variant = "ztune_specii"
    later = "original"
    env = patches("[event:ex_gtallstar]\nlaps = 1\ncourse = tsukuba\n")
    ini = ("rygar = true", "rygar_off = qualifying", f"grid_cars = {CARS}", "lap_multiplier = 3")
    later_ini = ("rygar = false", "vspec = false", f"grid_cars = {CARS}", "lap_multiplier = 1")
    later_cars = CARS

    def setUp(self):
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II image")
        self.mod_root = make_test_mod()
        self.addCleanup(shutil.rmtree, self.mod_root, True)
        self.env = {**self.env, "GT4_MODS_DIR": gt4_auto.to_wine_path(self.mod_root)}
        super().setUp()

    def _run_past_t1_and_check(self, expect_laps):
        s, g = self.s, self.s.c
        s.press("cross", settle=1.0)
        st = g.wait_for_race(timeout=90, min_cars=CARS)
        self.assertEqual(st["car_count"], CARS)
        self.assertEqual(st["total_laps"], expect_laps)
        self.assertGreater(st["cars"][0]["rank"], 6, "player should start past 6th")
        g.set_speed(8.0)
        seen_hud = []
        for _ in range(400):
            st = g.get_race_state()
            texts, _, _, _ = hud_events(g, st)
            for t in texts:
                if t not in seen_hud:
                    seen_hud.append(t)
            if st["cars"][0]["lap"] >= 1 and st["cars"][0]["sector"] >= 1 and has_nonzero_diff_popup(seen_hud, +1):
                break
            if st["cars"][0]["lap"] >= 1 and st["cars"][0]["sector"] >= 2:
                break
            time.sleep(0.05)
        g.pause()
        st = g.get_race_state()
        diffs = entry_diffs(g, st)
        ranks = [c["rank"] for c in st["cars"]]
        print(f"  career({expect_laps} laps) player rank={ranks[0]} diff={diffs[0]} hud={seen_hud}", flush=True)
        self.assertGreater(ranks[0], 6, ranks)
        self.assertGreater(diffs[0][0], 0, diffs[0])
        self.assertLess(diffs[0][0], NO_TIME, diffs[0])
        self.assertTrue(has_nonzero_diff_popup(seen_hud, +1), seen_hud)
        passed_tail = [i for i in range(6, CARS) if st["cars"][i]["sector"] >= 1 and ranks[i] != 1]
        self.assertTrue(passed_tail, "expected cars 6..19 to cross T1")
        for idx in passed_tail:
            self.assertGreater(diffs[idx][0], 0, (idx, ranks[idx], diffs[idx]))
            self.assertLess(diffs[idx][0], NO_TIME, (idx, ranks[idx], diffs[idx]))
        g.resume()
        g.set_speed(16.0)
        s.wait_for(
            lambda ui: s.page(ui) == "AfterRoot" or (s.page(ui), s.focus(ui)) == ("PrizeRoot", "OK"),
            "the race's end",
            180,
        )
        g.clear_inputs()
        g.set_speed(s.speed)
        for _ in range(5):
            if s.page(s.ui()) == "AfterRoot":
                break
            s.press("cross", settle=1.0)
        s.wait_page("AfterRoot")
        s.look(1.0)

    def test_mods_then_mods_gone(self):
        # 1. Mods on (Rygar + Z-tune + Spec II + installed mod + 20 cars + length x3)
        self.assertTrue(any("TimeDiff Cup" in l or "timediffcup" in l for l in self.s.game_log()),
                        "installed mod did not load")
        self.info()
        self.enter()
        self._run_past_t1_and_check(expect_laps=3)  # 1 lap * 3 = 3 laps
        card = self.leave("card_mods")

        # 2. Mods gone: reopen the same card with vspec=false, rygar=false, no Spec II, no GT4_MODS_DIR
        self.env = patches("[event:ex_gtallstar]\nlaps = 1\ncourse = tsukuba\n")
        self.another_day(card, "gone")
        self.assertFalse(any("TimeDiff Cup" in l or "timediffcup" in l for l in self.s.game_log()),
                         "mod should be gone")
        gone_lines = self.s.logged("championship: goes on")
        self.assertTrue(gone_lines, "expected championship resume log")
        gone = int(re.search(r"(\d+) of them in another car", gone_lines[-1])[1])
        self.assertGreater(gone, 0, gone_lines)  # proves Spec II rivals really were gone and replaced
        self._run_past_t1_and_check(expect_laps=1)  # length back to x1 (1 lap)


if __name__ == "__main__":
    unittest.main()
