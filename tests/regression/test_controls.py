#!/usr/bin/env python3
"""Regression test: what the controller's and the wheel's buttons do is the same in gt4.ini (where the launcher sets
it) and in the save (where GT4 keeps it, and its own Options pages set it).

Each scenario boots its own gt4pc.exe:

  - a new career with pad_layout = forza has those buttons, and a button changed on GT4's two pages (the controller's
    and the Driving Force Pro's) is in gt4.ini when OK is pressed, as GT4's own are after Default;
  - a career already under way gets the layout gt4.ini has since been given;
  - one under way, without a line in gt4.ini, keeps its own, and gt4.ini gets it;
  - the keyboard's W accelerates with the Forza layout (there Cross is the handbrake), and with a layout that has no
    button at all for it.

And without a game: the pull of the launcher's wheel setup, for a wheel that isn't there.

Usage:
  python3 tests/regression/test_controls.py -v
"""
from __future__ import annotations

import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from typing import Dict, List, Optional

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from gtmode import gt4_auto  # noqa: E402

GAME, CONTROLS = 0x622F4C, 0x38CB0 + 0x11D0 + 4  # the game; in it the options, their controls and player 1's
PAD, PAD_AXES = 0x18 + 0x11, 12
PAD_BUTTONS = "left right up down triangle circle cross square l1 r1 l2 r2 l3 r3 start select".split()
WHEEL, WHEEL_AXES = 0x8C + 0x11, 3
WHEEL_BUTTONS = "left right up down triangle circle cross square l2 r2 l3 r3 l1 r1 start select stick_up stick_down".split()
NONE, SHIFT_DOWN, SHIFT_UP, ACCELERATE, BRAKE, HANDBRAKE, GHOST = -1, 2, 3, 4, 5, 6, 16


def controls(c: gt4_auto.GT4Client, wheel: bool = False) -> Dict[str, int]:
    """The function each button has in the save that is loaded."""
    at, axes, names = (WHEEL, WHEEL_AXES, WHEEL_BUTTONS) if wheel else (PAD, PAD_AXES, PAD_BUTTONS)
    game, = struct.unpack("<I", c.read_mem(GAME, 4))
    raw = c.read_mem(game + CONTROLS + at + axes, len(names))
    return dict(zip(names, struct.unpack(f"{len(names)}b", raw)))


def launch(name: str, ini: List[str], card: Optional[Path] = None, variant: str = "original", mods: Optional[Path] = None) -> gtmode.GTModeSession:
    original = gtmode.variant_ini
    gtmode.variant_ini = lambda v: original(v) + ini
    try:
        return gtmode.GTModeSession.launch(name, variant, memcard=card, mods=mods)
    finally:
        gtmode.variant_ini = original


def ini_value(s: gtmode.GTModeSession, key: str) -> Optional[str]:
    for line in (s.inst.work_dir / "gt4.ini").read_text().splitlines():
        name, _, value = line.partition("=")
        if name.strip() == key:
            return value.strip()
    return None


class ControlsRegression(unittest.TestCase):
    def has(self, now: Dict[str, int], **want: int) -> None:
        self.assertEqual({k: now[k] for k in want}, want)

    def change_ghost(self, s: gtmode.GTModeSession, icons_right: int) -> None:
        """In GT4's options, on the page that many icons right of Vibration: the ghost from up to down on the d-pad."""
        focus = lambda: s.focus(s.ui())
        for _ in range(8):
            if focus() == "Item14":
                break
            s.press("down", settle=0.5)
        self.assertEqual(focus(), "Item14", "the first of the controllers' icons")
        for _ in range(icons_right):
            s.press("right", settle=0.5)
        s.press("cross", settle=1.5)
        s.wait_page("KeyconfigRoot")
        # Ghost is the last row, over the buttons Cancel, Default and OK
        for _ in range(14):
            s.press("down", settle=0.35)
            if focus() in ("Cancel", "Default", "OK"):
                break
        s.press("up", settle=0.5)
        s.press("cross", settle=0.8)
        s.press("down", settle=0.5)
        s.press("cross", settle=0.8)
        s.screenshot("ghost_changed")
        s.press("down", settle=0.5)
        s.move_focus_to("OK")
        s.press("cross", settle=1.5)
        s.wait_page("OptionRoot")

    def test_new_career_and_the_games_own_pages(self) -> None:
        s = launch("controls_new", ["pad_layout = forza"])
        focus = lambda: s.focus(s.ui())
        failed = True
        try:
            s.boot_to_map()
            self.has(controls(s.c), r2=ACCELERATE, l2=BRAKE, square=SHIFT_DOWN, circle=SHIFT_UP, cross=HANDBRAKE, up=GHOST)
            s.open_map_icon("Home", "HomeRoot")
            s.move_focus_to("Option")
            s.press("cross", settle=1.5)
            s.wait_page("OptionRoot")
            self.change_ghost(s, 1)
            s.wait(1.0)
            self.has(controls(s.c), up=NONE, down=GHOST, square=SHIFT_DOWN)
            self.assertEqual(ini_value(s, "pad_layout"), "custom")
            buttons = (ini_value(s, "pad_buttons") or "").split()
            for word in ("down:ghost", "up:none", "square:shift_down", "r2:accelerate"):
                self.assertIn(word, buttons)
            for _ in range(8):  # (back to the page's first icons)
                s.press("up", settle=0.35)
            s.move_focus_to("Item")
            self.change_ghost(s, 4)
            s.wait(1.0)
            self.has(controls(s.c, wheel=True), up=NONE, down=GHOST)
            buttons = (ini_value(s, "wheel_buttons") or "").split()
            for word in ("down:ghost", "up:none"):
                self.assertIn(word, buttons)
            # and the page's Default is GT4's own, not gt4.ini's
            s.move_focus_to("Item15")
            s.press("cross", settle=1.5)
            s.wait_page("KeyconfigRoot")
            for _ in range(14):
                s.press("down", settle=0.35)
                if focus() in ("Cancel", "Default", "OK"):
                    break
            s.move_focus_to("Default")
            s.press("cross", settle=1.0)
            s.wait_for(lambda ui: s.focus(ui) == "Yes", "Reset to default settings.")
            s.press("cross", settle=1.0)
            s.move_focus_to("OK")
            s.press("cross", settle=1.5)
            s.wait_page("OptionRoot")
            s.wait(1.0)
            self.has(controls(s.c), cross=ACCELERATE, square=BRAKE, l2=SHIFT_DOWN, r2=SHIFT_UP, up=GHOST)
            self.assertEqual(ini_value(s, "pad_layout"), "original")
            failed = False
        finally:
            s.close(failed)

    def test_career_under_way(self) -> None:
        card = gtmode.existing_save_card()
        s = launch("controls_existing", ["pad_layout = shoulder", "wheel_buttons = r2:handbrake"], card)
        failed = True
        try:
            s.boot_to_map()
            self.has(controls(s.c), r2=ACCELERATE, l2=BRAKE, l1=SHIFT_DOWN, r1=SHIFT_UP)
            self.has(controls(s.c, wheel=True), r2=HANDBRAKE, stick_down=SHIFT_DOWN)
            failed = False
        finally:
            s.close(failed)

    def test_career_keeps_its_own(self) -> None:
        card = gtmode.existing_save_card()
        s = launch("controls_kept", [], card)
        failed = True
        try:
            s.boot_to_map()
            self.has(controls(s.c), cross=ACCELERATE, square=BRAKE, l2=SHIFT_DOWN, r2=SHIFT_UP)
            self.assertEqual(ini_value(s, "pad_layout"), "auto")  # (nobody chose it)
            self.assertEqual(ini_value(s, "wheel_buttons"), "original")
            failed = False
        finally:
            s.close(failed)

    def modern_pad(self, name: str, ini: List[str], layout: str, **want: int) -> None:
        """The career under way with Z-tune, whose feature modern_pad is on unless it is turned off"""
        s = launch(name, ["vspec = true", *ini], gtmode.existing_save_card())
        failed = True
        try:
            s.boot_to_map()
            self.has(controls(s.c), **want)
            self.assertEqual(ini_value(s, "pad_layout"), layout)
            failed = False
        finally:
            s.close(failed)

    def test_ztunes_modern_layout(self) -> None:
        self.modern_pad("controls_modern", [], "auto", r2=ACCELERATE, l2=BRAKE, cross=SHIFT_UP, square=SHIFT_DOWN)

    def test_ztunes_modern_layout_off(self) -> None:
        self.modern_pad("controls_modern_off", ["evo_off = modern_pad", "pad_layout = auto"], "auto", cross=ACCELERATE, square=BRAKE, l2=SHIFT_DOWN, r2=SHIFT_UP)

    def test_a_layout_chosen_goes_before_ztunes(self) -> None:
        self.modern_pad("controls_chosen", ["pad_layout = original"], "original", cross=ACCELERATE, square=BRAKE, l2=SHIFT_DOWN, r2=SHIFT_UP)

    def drive_with_w(self, ini: List[str]) -> float:
        """How fast (m/s) the car gets with W held"""
        inst = gt4_auto.GT4Instance.launch(
            hidden=True, clock_seed=4, ini_extra=ini, extra_env={"GT4_INPUT": "0:#W*100000"},
            direct_race={"course": "tsukuba", "car": "lancer_evo6_gsr_99", "opponents": ["nsx_r_92"], "grid_cars": 2,
                         "skip_countdown": True},
            startup_timeout=120.0)
        with inst as c:
            c.wait_for_race(timeout=60.0, min_cars=2)
            top = 0.0
            end = time.monotonic() + 12
            while time.monotonic() < end and top < 20:
                time.sleep(0.5)
                top = max(top, abs(float(c.get_race_state()["cars"][0]["speed"])))
            return top

    def test_keyboard_forza(self) -> None:
        self.assertGreater(self.drive_with_w(["pad_layout = forza"]), 12)

    def test_keyboard_modern(self) -> None:
        self.assertGreater(self.drive_with_w(["pad_layout = modern"]), 12)

    def test_keyboard_without_a_button(self) -> None:
        self.assertGreater(self.drive_with_w(["pad_layout = custom", "pad_buttons = cross:none r2:none l1:none"]), 12)

    def test_wheel_pull_without_the_wheel(self) -> None:
        """gt4pc --wheel-pull, the launcher's wheel setup: a wheel that isn't there is said to be missing, and no game opens."""
        exe = gt4_auto.find_default_exe()
        env, cmd = dict(os.environ, GT4_LOG_DIR=gt4_auto.to_wine_path(gtmode.ARTIFACTS)), [str(exe)]
        gtmode.ARTIFACTS.mkdir(parents=True, exist_ok=True)
        if os.name != "nt":
            proton = gt4_auto.find_proton()
            if not proton:
                self.skipTest("no Proton here")
            prefix = Path(env.get("GT4_COMPATDATA", str(Path.home() / ".gt4-linux/compatdata")))  # (as GT4Instance)
            prefix.mkdir(parents=True, exist_ok=True)
            env.setdefault("STEAM_COMPAT_CLIENT_INSTALL_PATH", str(Path.home() / ".steam/steam"))
            env["STEAM_COMPAT_DATA_PATH"] = str(prefix)
            cmd = [str(proton), "run", str(exe)]
        r = subprocess.run([*cmd, "--wheel-pull", "no such wheel"], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=90)
        self.assertEqual(r.returncode, 2)

    def check_ffb_strength_5_steps(self, s: gtmode.GTModeSession, start_gain: str, next_gain: str) -> None:
        """Open ReGPU Wheel from GT Mode map, verify start_gain is shown, step Strength down once, and verify next_gain."""
        s.open_map_icon("Home", "HomeRoot")
        s.move_focus_to("Option")
        s.press("cross", settle=1.5)
        s.wait_page("OptionRoot")
        ui = s.ui()
        at = next(w for w in ui["words"] if w["words"].strip() == "Wheel")
        item = next(w["text"] for w in ui["widgets"] if w["addr"] == at["parent"])
        s.move_focus_to(item)
        s.press("cross", settle=0.8)
        s.wait_page("RegpuWheel")
        self.assertIn(start_gain, [t["words"].strip() for t in s.ui()["words"]], f"Strength should display {start_gain}")
        s.press("down", settle=0.25)   # Row 1: Strength
        s.press("cross", settle=0.4)   # open dropdown
        s.screenshot("ffb_strength_dropdown")
        s.press("down", settle=0.25)   # +5%
        s.press("cross", settle=0.4)   # select
        for _ in range(6):
            s.press("down", settle=0.2)
            if s.focus(s.ui()) in ("Cancel", "OK"):
                break
        if s.focus(s.ui()) != "OK":
            s.press("right", settle=0.25)
        self.assertEqual(s.focus(s.ui()), "OK")
        s.press("cross", settle=0.8)
        s.wait_page("OptionRoot")
        self.assertEqual(ini_value(s, "ffb_gain"), next_gain)
        # Reopen to confirm the 5% value stays exact
        s.move_focus_to(item)
        s.press("cross", settle=0.8)
        s.wait_page("RegpuWheel")
        self.assertIn(next_gain, [t["words"].strip() for t in s.ui()["words"]], f"Strength should display {next_gain}")

    def test_wheel_ffb_strength_steps_no_mods(self) -> None:
        """No mods: ReGPU Wheel Strength steps in 5% increments (matching the launcher)."""
        s = launch("wheel_ffb_no_mods", ["rygar = false", "ffb_gain = 50"], gtmode.existing_save_card(), variant="original")
        failed = True
        try:
            s.boot_to_map()
            self.check_ffb_strength_5_steps(s, "50", "55")
            failed = False
        finally:
            s.close(failed)

    def test_wheel_ffb_strength_steps_mods_and_gone(self) -> None:
        """With mods (Z-tune + Rygar + Spec II if present + sample mod), then reloading that card with mods gone."""
        sample_mod = gtmode.ROOT / "docs" / "sample-mod"
        variant = "ztune_specii" if gtmode.specii_image() else "ztune"
        tmp = Path(tempfile.mkdtemp(prefix="gt4_ffb_card_"))
        saved_card = tmp / "memcard"
        try:
            s = launch("wheel_ffb_mods", ["rygar = true", "ffb_gain = 35"], gtmode.existing_save_card(),
                       variant=variant, mods=sample_mod if sample_mod.is_dir() else None)
            failed = True
            try:
                s.boot_to_map()
                self.assertTrue([w for w in s.ui()["widgets"] if w.get("text") == "RygarCircuit"], "Rygar Edition active on map")
                self.check_ffb_strength_5_steps(s, "35", "40")
                shutil.copytree(s.inst.work_dir / "memcard", saved_card)
                failed = False
            finally:
                s.close(failed)

            s2 = launch("wheel_ffb_mods_gone", ["rygar = false", "ffb_gain = 35"], saved_card, variant="original")
            failed = True
            try:
                s2.boot_to_map()
                self.assertFalse([w for w in s2.ui()["widgets"] if w.get("text") == "RygarCircuit"], "Rygar Edition gone from map")
                self.check_ffb_strength_5_steps(s2, "35", "40")
                failed = False
            finally:
                s2.close(failed)
        finally:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    unittest.main()
