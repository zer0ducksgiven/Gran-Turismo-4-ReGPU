#!/usr/bin/env python3
"""Regression test for wheel force feedback in GT Mode co-op races:
report 167 (no FFB in co-op) and report 178 (P1 receives P2's FFB in co-op).

The bug (1.0.0): gt4_coop_event_field (src/game/runtime/coop_menu.c) copied each car's entry +0x198 between the
players. That is where the car's input comes from: 0x100 for this copy's wheel and pad, 0 for a car nobody here
drives. With 0x100 the other player's car had the local wheel too, and as the last car of the field it gave the wheel
its forces after the player's own: P1 felt P2's steering, and nothing of their own car.

The journey: two games joined in co-op, each with a virtual Driving Force Pro, in the Sunday Cup's race at Autumn Ring
Mini. Once the rolling start lets go of the cars (GT4 gives the wheel no forces before) both stop. Then P1 alone
steers and drives: P1's wheel gets forces and P2's doesn't change with them. Then P2 alone, the other way round.
  1. No mods.
  2. Z-tune, Spec II's image (if there is one), Rygar Edition and an installed mod that gives the race 4 laps; saved.
  3. That save when all of them are gone: the race has its 2 laps again.

Usage:
  python3 tests/regression/test_coop_ffb.py -v
"""
from __future__ import annotations

import re
import shutil
import socket
import sys
import tempfile
import time
import unittest
from pathlib import Path
from typing import List, Optional, Sequence, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from gtmode import gt4_auto  # noqa: E402

SAMPLE_MOD = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"
HOLD = 0x104 + 0x467  # in a car: 1 until the rolling start lets go of it
CONST_RE = re.compile(r"wheel: effect 0 \(type 0\) updated: duration -1, delay 0, params (-?\d+) 90 0 0 0 0")


def free_udp_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return int(s.getsockname()[1])


def launch_coop_player(
    name: str,
    variant: str,
    card: Path,
    role: str,
    port: int,
    mods: Optional[Path] = None,
    ini: Sequence[str] = (),
    extra_env: Optional[dict] = None,
) -> gtmode.GTModeSession:
    env = {
        "GT4_SPECII_IMAGE": None,
        "GT4_COOP": f"{role}:127.0.0.1:{port}",
        "GT4_COOP_LOG": "1",
        "GT4_AUTO_WHEEL": "1",
        "GT4_WHEEL_TRACE": "1",
    }
    if role == "join":
        env["GT4_COOP_JOIN"] = "1"
    if mods:
        env["GT4_MODS_DIR"] = gt4_auto.to_wine_path(mods)
    if extra_env:
        env.update(extra_env)
    inst = gt4_auto.GT4Instance.launch(
        hidden=True,
        speed=gtmode.SPEED,
        movie_cut=1.0,
        autodrive=False,
        clock_seed=4,
        memcard_template=card,
        ini_extra=[*gtmode.variant_ini(variant), "coop = true", *ini],
        extra_env=env,
        keep_dir=True,
        startup_timeout=120.0,
    )
    return gtmode.GTModeSession(inst, name)


def wait_coop_linked(host: gtmode.GTModeSession, guest: gtmode.GTModeSession, timeout: float = 45.0) -> None:
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        host.alive()
        guest.alive()
        hlog = "\n".join(host.game_log())
        glog = "\n".join(guest.game_log())
        if "co-op: the copy at seat " in hlog and "co-op: the copy at seat " in glog:
            return
        time.sleep(0.2)
    raise AssertionError("co-op host and guest never linked")


def press_until(s: gtmode.GTModeSession, page: str, focus: str, tries: int = 4) -> None:
    """Cross until `focus` has the focus on `page`: with two games open, a page may still be loading and lose the press."""
    for left in reversed(range(tries)):
        s.press("cross", settle=1.5)
        try:
            s.wait_page(page, focus=focus, timeout=8.0)
            return
        except AssertionError:
            if not left:
                raise


def enter_sunday_cup_race1(s: gtmode.GTModeSession) -> None:
    """Navigate Beginner Hall -> Sunday Cup -> Race 1 (Autumn Ring Mini) -> RaceEventRoot."""
    s.open_map_icon("BeginnerHall", "EventHallRoot")
    s.assertEqual_(s.focus(s.ui()), "EventItem", "Sunday Cup focused in Beginner Hall")
    s.press("cross", settle=1.0)
    s.wait_page("EventInfoDialog", focus="OK")
    s.press("cross", settle=1.5)
    ui = s.wait_for(
        lambda u: s.page(u) in ("EventCourseRoot", "ConfirmDialog"),
        "Sunday Cup course list or Rygar qualifying dialog",
        timeout=30.0,
    )
    if s.page(ui) == "ConfirmDialog":
        s.press("cross", settle=1.5)
    s.wait_page("EventCourseRoot", focus="CourseItem")
    press_until(s, "EventCourseRoot", "ModeItem")
    s.press("cross", settle=2.0)
    s.wait_page("RaceEventRoot", focus="Start", timeout=60.0)


def save_at_home(s: gtmode.GTModeSession) -> None:
    """Save the game from the GT Mode map via Home -> Save, then return to the map."""
    s.open_map_icon("Home", "HomeRoot")
    s.move_focus_to("Save")
    s.press("cross", settle=1.0)
    s.wait_for(lambda u: s.focus(u) in ("Yes", "OK"), "Save confirmation dialog", timeout=20.0)
    s.press("cross", settle=2.0)
    s.wait_for(lambda u: s.focus(u) == "OK", "Save complete dialog", timeout=30.0)
    s.press("cross", settle=1.5)
    s.wait_for(lambda u: s.focus(u) == "Save", "Home again after saving")
    s.back_to_map()


def const_forces(lines: Sequence[str]) -> List[int]:
    out: List[int] = []
    for line in lines:
        m = CONST_RE.search(line)
        if m:
            out.append(int(m.group(1)))
    return out


def wait_released(s: gtmode.GTModeSession, timeout: float = 90.0) -> None:
    """The rolling start drives the car to the line; until then GT4 gives the wheel no forces."""
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        s.alive()
        if s.c.read_mem(s.c.get_car(0)["addr"] + HOLD, 1)[0] == 0:
            return
        time.sleep(0.2)
    raise AssertionError(f"{s.name}: the rolling start never let go of the player's car")


def stop_car(s: gtmode.GTModeSession, timeout: float = 20.0) -> None:
    """Brakes to a halt with the wheel straight, and waits until its forces are still."""
    s.c.set_wheel(steer=0.0, throttle=0.0, brake=1.0)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        s.alive()
        if abs(float(s.c.get_car(0)["speed"])) < 0.5:
            time.sleep(1.5)
            return
        time.sleep(0.15)
    raise AssertionError(f"{s.name}: the player's car never stopped")


def forces_while_steering(driver: gtmode.GTModeSession, other: gtmode.GTModeSession) -> Tuple[List[int], List[int]]:
    """The forces each wheel gets while only `driver` drives, steering from side to side for four seconds."""
    stop_car(driver)
    stop_car(other)
    start = len(driver.game_log()), len(other.game_log())
    for i in range(8):
        driver.c.set_wheel(steer=0.4 if i % 2 else -0.4, throttle=0.5, brake=0.0)
        time.sleep(0.5)
        driver.alive()
        other.alive()
    return const_forces(driver.game_log()[start[0]:]), const_forces(other.game_log()[start[1]:])


class CoopWheelFFB(unittest.TestCase):
    def run_coop_ffb_check(
        self,
        label: str,
        variant: str,
        host_card: Path,
        guest_card: Path,
        mods: Optional[Path] = None,
        ini: Sequence[str] = (),
        expect_laps: int = 2,
        expect_rygar: bool = False,
        expect_mod: bool = False,
        save_host_to: Optional[Path] = None,
    ) -> None:
        port = free_udp_port()
        host = launch_coop_player(f"coop_ffb_{label}_host", variant, host_card, "host", port, mods=mods, ini=ini)
        guest: Optional[gtmode.GTModeSession] = None
        failed = True
        try:
            guest = launch_coop_player(f"coop_ffb_{label}_guest", variant, guest_card, "join", port, mods=mods, ini=ini)
            host.boot_to_map()
            guest.boot_to_map()

            self.assertEqual(gtmode.specii_was_read(host), variant == "ztune_specii", "host Spec II state")
            self.assertEqual(bool(host.widget(host.ui(), "RygarCircuit")), expect_rygar, "host RygarCircuit on map")
            self.assertEqual(
                any(f"events: {SAMPLE_MOD.name}/" in line for line in host.game_log()),
                expect_mod,
                "host Longer Sundays mod loaded",
            )

            if save_host_to is not None:
                save_at_home(host)
                host.save_card(save_host_to)

            wait_coop_linked(host, guest)

            # Host opens Sunday Cup Race 1 (Autumn Ring Mini); guest joins via GT4_COOP_JOIN=1
            enter_sunday_cup_race1(host)
            guest.wait_page("RaceEventRoot", focus="Start", timeout=90.0)

            # Co-op races run on wall-clock sync: switch both to 1x before pressing Start
            host.c.set_speed(1.0)
            guest.c.set_speed(1.0)
            host.press("cross", settle=0.3)
            guest.press("cross", settle=0.3)

            hst = host.c.wait_for_race(timeout=90.0, min_cars=7)
            gst = guest.c.wait_for_race(timeout=90.0, min_cars=7)
            self.assertEqual(int(hst.get("total_laps") or 0), expect_laps, f"{label}: host total_laps")
            self.assertEqual(int(gst.get("total_laps") or 0), expect_laps, f"{label}: guest total_laps")

            for s in (host, guest):
                s.c.set_wheel(steer=0.0, throttle=0.5, brake=0.0)
            for s in (host, guest):
                wait_released(s)

            for name, driver, other in (("P1", host, guest), ("P2", guest, host)):
                own, others = forces_while_steering(driver, other)
                said = f"{label}, only {name} drives: {len(own)} forces on their wheel {own[:12]}, {len(others)} on the other {others[:12]}"
                print(said, file=sys.stderr, flush=True)
                self.assertGreater(len(own), 20, said)
                self.assertGreater(max(map(abs, own)), 20, said)
                # (a car at rest may hold its wheel with a force of its own, which settles; the driver's changes 45 times a second)
                self.assertLess(len(others), len(own) / 10, said)

            failed = False
        finally:
            if guest is not None:
                guest.close(failed)
            host.close(failed)

    def test_no_mods_existing_save(self) -> None:
        """No mods (vspec = false, rygar = false, no mods): both host and guest get only their own wheel FFB."""
        card = gtmode.existing_save_card()
        self.run_coop_ffb_check(
            "no_mods",
            "original",
            card,
            card,
            mods=None,
            ini=("rygar = false",),
            expect_laps=2,
            expect_rygar=False,
            expect_mod=False,
        )

    def test_mods_and_gone_existing_save(self) -> None:
        """With mods (Z-tune + Rygar + Spec II if present + Longer Sundays), then reloading that saved card without mods."""
        tmp = Path(tempfile.mkdtemp(prefix="gt4_coop_ffb."))
        self.addCleanup(shutil.rmtree, tmp, True)
        mods_dir = tmp / "mods"
        shutil.copytree(SAMPLE_MOD, mods_dir / SAMPLE_MOD.name)
        empty_mods = tmp / "empty_mods"
        empty_mods.mkdir()
        saved_card = tmp / "saved_card"

        variant = "ztune_specii" if gtmode.specii_image() else "ztune"
        base_card = gtmode.existing_save_card()

        self.run_coop_ffb_check(
            "mods",
            variant,
            base_card,
            base_card,
            mods=mods_dir,
            ini=("rygar = true",),
            expect_laps=4,
            expect_rygar=True,
            expect_mod=True,
            save_host_to=saved_card,
        )

        self.run_coop_ffb_check(
            "mods_gone",
            "original",
            saved_card,
            saved_card,
            mods=empty_mods,
            ini=("rygar = false",),
            expect_laps=2,
            expect_rygar=False,
            expect_mod=False,
        )


if __name__ == "__main__":
    unittest.main()
