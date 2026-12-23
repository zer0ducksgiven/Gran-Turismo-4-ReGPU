#!/usr/bin/env python3
"""Regression test: the driving aids option (gt4.ini's driving_aids, the launcher's Racing panel) is what a race
really starts with, in Arcade and in GT Mode, on a new save and on one under way.

A new save has every aid on. Each scenario boots its own gt4pc.exe on an empty memory card, starts a race and reads
ASM and TCS from the player's entry in it and the car's physics:

  - an Arcade race with driving_aids = off, tcs and original;
  - the Sunday Cup's first race in GT Mode, off; the car's own Driving Aids page says off too;
  - a career under way: every car owned gets the option when it is next driven, a car the player has since given aids
    of its own keeps them, and back at original the cars have GT4's own again.

Bugs it has caught: with the aids off in the launcher, Arcade races still started with all of them on, as only
GT Mode looked at the option; and there each car's page went on saying they were on, and could not turn one back on.

Usage:
  python3 tests/regression/test_driving_aids.py -v
"""
from __future__ import annotations

import struct
import sys
import unittest
from pathlib import Path
from typing import List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from gtmode import gt4_auto  # noqa: E402

RAM_FIRST, BLOCK = 0x600000, 0x10000
# RaceEntryCar: the car's index in the race, its Automobile, then the ASM and TCS switches
ENTRY_INDEX, ENTRY_CAR, ENTRY_ASM = 0x14, 0x18, 0x3450


def player_aids(c: gt4_auto.GT4Client) -> Tuple[int, int]:
    """(ASM, TCS) of the player's entry in the running race: 1 on, 0 off. The entry is found by its pointer to the
    player's car, which other objects have too, but with something else than an entry's pairs around it."""
    car = c.get_race_state()["cars"][0]["addr"]
    want = struct.pack("<I", car)
    found = []
    addr = RAM_FIRST
    while True:
        try:
            block = c.read_mem(addr, BLOCK)
        except gt4_auto.GT4AutoError:
            break  # the end of the game's memory
        at = block.find(want)
        while at >= 0:
            entry = addr + at - ENTRY_CAR
            if at % 4 == 0 and entry >= RAM_FIRST:
                found.append(entry)
            at = block.find(want, at + 1)
        addr += BLOCK
    entries = []
    for entry in found:
        # An entry's car carries the same index 0 and, at +0x198, 0x100 plus it (RaceEntryCar__setPlayerSpec).
        index, = struct.unpack("<i", c.read_mem(entry + ENTRY_INDEX, 4))
        slot, = struct.unpack("<i", c.read_mem(entry + 0x198, 4))
        if index == 0 and slot == 0x100:
            entries.append(entry)
    if len(entries) != 1:
        raise AssertionError(f"the player's entry was not found: {[hex(e) for e in entries]} of {len(found)} pointers")
    return struct.unpack("<2i", c.read_mem(entries[0] + ENTRY_ASM, 8))


# A car's physics: the strengths of its ASM (its two parts), its TCS and its ABS (front, rear)
CAR_DATA, ASM_STRENGTHS, TCS_STRENGTH, ABS_STRENGTHS = 0x10, (0x1098, 0x10A8), 0x10B8, (0x1024, 0x1028)


def player_strengths(c: gt4_auto.GT4Client) -> Tuple[List[float], float, List[float]]:
    """(ASM, TCS, ABS) the player's car drives with in the running race."""
    data, = struct.unpack("<I", c.read_mem(c.get_race_state()["cars"][0]["addr"] + CAR_DATA, 4))
    value = lambda at: struct.unpack("<f", c.read_mem(data + at, 4))[0]
    return [value(at) for at in ASM_STRENGTHS], value(TCS_STRENGTH), [value(at) for at in ABS_STRENGTHS]


# The game, its garage in it, in that the car you are in: its record's number, and its three setup sheets, where the TCS
# and the two pairs of ASM values are what the car's Driving Aids page shows
GAME, GARAGE, RIDING, RIDDEN_CAR, SHEET, SHEET_TCS = 0x622F4C, 0x348 + 0xB8E8, 0x81C8, 0x7D08, 0x178, 0x15E
OFF = [bytes(5)] * 3


def garage(c: gt4_auto.GT4Client) -> int:
    return struct.unpack("<I", c.read_mem(GAME, 4))[0] + GARAGE


def car_sheets(c: gt4_auto.GT4Client) -> List[bytes]:
    """TCS and the four ASM values in each setup of the car you are in."""
    return [c.read_mem(garage(c) + RIDDEN_CAR + i * SHEET + SHEET_TCS, 5) for i in range(3)]


def riding(c: gt4_auto.GT4Client) -> int:
    return struct.unpack("<i", c.read_mem(garage(c) + RIDING, 4))[0]


def notes(c: gt4_auto.GT4Client, index: int) -> Tuple[int, int, int]:
    """What the port keeps in the garage record of a car: the mark and the option of the driving aids (car_aids.c), and the
    mark of the oil Z-tune's garage list shows (vspec_car.c)."""
    record = c.read_mem(garage(c) + 8 + index * 0x20, 0x20)
    aids, oil = struct.unpack("<Q", record[8:16])[0] >> 45, struct.unpack("<I", record[0x18:0x1C])[0] >> 24
    return aids >> 2, aids & 3, oil


def launch(name: str, option: str, card: Optional[Path] = None, variant: str = "original") -> gtmode.GTModeSession:
    original = gtmode.variant_ini
    gtmode.variant_ini = lambda variant: original(variant) + [f"driving_aids = {option}"]
    try:
        return gtmode.GTModeSession.launch(name, variant, memcard=card)
    finally:
        gtmode.variant_ini = original


class DrivingAidsRegression(unittest.TestCase):
    """What the option says is what the race has."""

    def arcade(self, option: str) -> Tuple[int, int]:
        inst = gt4_auto.GT4Instance.launch(
            hidden=True, clock_seed=4, ini_extra=[f"driving_aids = {option}"], autodrive=True,
            direct_race={"course": "tsukuba", "car": "lancer_evo6_gsr_99", "opponents": ["nsx_r_92"], "grid_cars": 2,
                         "skip_countdown": True},
            startup_timeout=120.0)
        with inst as c:
            c.wait_for_race(timeout=60.0, min_cars=2)
            return player_aids(c)

    def test_arcade_off(self) -> None:
        self.assertEqual(self.arcade("off"), (0, 0))

    def test_arcade_tcs(self) -> None:
        self.assertEqual(self.arcade("tcs"), (0, 1))

    def test_arcade_original(self) -> None:
        self.assertEqual(self.arcade("original"), (1, 1), "a new save's own aids are all on")

    def test_gt_mode_off(self) -> None:
        s = launch("driving_aids_gt_mode_off", "off")
        failed = True
        try:
            s.boot_to_map()
            s.buy_used_car()
            s.back_to_map()
            s.enter_sunday_cup()
            s.press("cross", settle=1.0)
            s.c.wait_for_race(timeout=90.0, min_cars=2)
            # (GT Mode's own switches stay on: each car's setup decides, so one can be given aids of its own)
            asm, tcs, abs_ = player_strengths(s.c)
            self.assertEqual((asm, tcs), ([0.0, 0.0], 0.0), "the car in the race")
            self.assertTrue(all(x > 0 for x in abs_), "the ABS is no such aid")
            self.assertEqual(car_sheets(s.c), OFF, "the car's own page")
            failed = False
        finally:
            s.close(failed)

    def save(self, s: gtmode.GTModeSession, dest: Path) -> Path:
        """Home's Save, and a copy of the card. Leaves the map up."""
        s.open_map_icon("Home", "HomeRoot")
        s.move_focus_to("Save")
        s.press("cross", settle=1.0)
        s.wait_for(lambda ui: s.focus(ui) == "Yes", "Do you wish to save?")
        s.press("cross", settle=1.0)
        s.wait_for(lambda ui: s.focus(ui) == "OK", "saved")
        s.press("cross", settle=1.0)
        s.wait_for(lambda ui: s.focus(ui) == "Save", "Home again")
        s.back_to_map()
        return s.save_card(dest)

    def get_in_the_other(self, s: gtmode.GTModeSession) -> None:
        """Into the car driven last before this one (the garage lists them by that)."""
        before = riding(s.c)
        s.open_map_icon("Home", "HomeRoot")
        s.move_focus_to("Garage")
        s.press("cross", settle=1.0)
        s.wait_page("GarageRoot")
        for _ in range(6):
            if s.focus(s.ui()) == "Line1":
                break
            s.press("down", settle=0.5)
        s.press("cross", settle=1.0)
        s.wait_page("CarViewRoot", focus="Change")
        s.look(1.0)
        s.press("cross", settle=1.0)
        s.wait_page("GarageRoot")
        s.back_to_map()
        self.assertNotEqual(riding(s.c), before, "in another car")

    def test_career_under_way(self) -> None:
        cards = gtmode.ARTIFACTS
        state = {}

        def session(name: str, option: str, card: Path, steps, variant: str = "original") -> None:
            s = launch(name, option, card, variant)
            failed = True
            try:
                s.boot_to_map()
                steps(s)
                failed = False
            finally:
                s.close(failed)

        def two_cars(s: gtmode.GTModeSession) -> None:  # both with GT4's own aids
            state["first"] = car_sheets(s.c)
            s.buy_used_car(first_row=1)
            s.back_to_map()
            state["second"] = car_sheets(s.c)
            for own in state.values():
                self.assertTrue(all(any(sheet) for sheet in own), "GT4's own aids are on")
            self.save(s, cards / "_aids_two_cars")

        def off(s: gtmode.GTModeSession) -> None:
            self.assertEqual(car_sheets(s.c), OFF, "the car the save opens with")
            left = riding(s.c)
            self.get_in_the_other(s)
            self.assertEqual(car_sheets(s.c), OFF, "a car owned before")
            self.assertEqual(notes(s.c, left), (0x1A5C3, 2, 0xA6), "the car left behind: its aids and its oil, both kept")
            # The player gives this one some TCS, as its Driving Aids page does
            s.c.write_mem(garage(s.c) + RIDDEN_CAR + SHEET_TCS, bytes([3]))
            self.save(s, cards / "_aids_one_set")

        def kept(s: gtmode.GTModeSession) -> None:
            self.assertEqual(car_sheets(s.c)[0][0], 3, "the player's own choice for the car")

        def back(s: gtmode.GTModeSession) -> None:
            self.assertEqual(car_sheets(s.c), state["first"])
            self.get_in_the_other(s)
            self.assertEqual(car_sheets(s.c), state["second"])

        session("driving_aids_two_cars", "original", gtmode.existing_save_card(), two_cars)
        session("driving_aids_off_later", "off", cards / "_aids_two_cars", off, "ztune")  # (Z-tune keeps the oil too)
        session("driving_aids_kept", "off", cards / "_aids_one_set", kept)
        session("driving_aids_back", "original", cards / "_aids_one_set", back)


if __name__ == "__main__":
    unittest.main()
