#!/usr/bin/env python3
"""Regression test: a player's inputs come on time, every one of them (Linux: the controllers are virtual, tools/virtual_pads.py).

They came late and some never: GT4 took a new report from the port only every other frame; a press between two frames was not
seen at all, nor one in a report that no simulation step used; and on a busy computer a DualSense's reports queued up on
their way through Wine, up to half a second of them, behind a thread that also waited for its rumble to be sent.

Each scenario drives a race with the throttle held, throws the stick from side to side and taps a button for a few
milliseconds, and follows both to the simulation step that uses them (GT4_PADLOG):

  - without mods; with Z-tune, Spec II's image, Rygar Edition and an installed mod; and with that mod gone again;
  - with twice as many programs busy as the computer has threads, which is when it was bad;
  - a DualSense read through Wine as before (GT4_HIDRAW=0, and how Windows reads it), and an Xbox one, with its rumble.

Usage:
  python3 tests/regression/test_inputs_on_time.py -v
"""
from __future__ import annotations

import os
import random
import shutil
import subprocess
import sys
import tempfile
import time
import unittest
from pathlib import Path
from typing import Dict, List, Optional, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
import gtmode  # noqa: E402
from gtmode import gt4_auto  # noqa: E402
import virtual_pads  # noqa: E402

FRAME = 1000 / 59.94
L1 = 1 << 10
MOD = gtmode.ROOT / "docs/sample-mod/Longer Sundays"
Row = Tuple[int, str, int, int]  # when (us), what, the left stick, buttons


def presses(rows: List[Row], what: str, button: int) -> int:
    n, was = 0, False
    for _, kind, _, held in rows:
        if kind == what:
            n, was = n + (bool(held & button) and not was), bool(held & button)
    return n


def late(rows: List[Row], what: str, moves: List[Tuple[int, int]]) -> List[float]:
    """For each move of the stick, how long after it `what` first had it there (ms), shortest first."""
    seen = [r for r in rows if r[1] == what]
    out = []
    for at, x in moves:
        out.append(next(((t - at) / 1000 for t, _, lx, _ in seen if t >= at and abs(lx - x) < 40), 9999.0))
    return sorted(out)


@unittest.skipUnless(virtual_pads.available(), "needs Linux and access to /dev/uhid")
class InputsOnTime(unittest.TestCase):
    def play(self, name: str, ini: List[str], env: Optional[Dict[str, str]] = None, busy: int = 0, xbox: bool = False, seconds: float = 7) -> Dict[str, object]:
        folder = Path(tempfile.mkdtemp(prefix="gt4_pad_"))
        self.addCleanup(shutil.rmtree, folder, True)
        rng, moves, tapped = random.Random(4), [], 0
        with (virtual_pads.VirtualXbox() if xbox else virtual_pads.VirtualDualSense(hz=250)) as pad:
            time.sleep(1)  # (the kernel's driver, udev)
            inst = gt4_auto.GT4Instance.launch(
                label=name, hidden=True, physics_hz=360, startup_timeout=120, ini_extra=["pad_layout = forza", *ini],
                direct_race={"course": "autumn", "grid_cars": 6, "skip_countdown": True},
                extra_env={"GT4_PSPAD_TEST": "1", "GT4_PSPAD_PID": "0df2", "GT4_XINPUT": "1" if xbox else "0", "GT4_PADLOG": gt4_auto.to_wine_path(folder / "pad.txt"),
                           "PROTON_ENABLE_HIDRAW": "0x054C/0x0DF2", "GT4_SPECII_IMAGE": None, **(env or {})})
            hogs = []
            try:
                inst.client.wait_for_race(timeout=90)
                inst.client.set_speed(1.0)
                time.sleep(2)
                pad.set(**({"rt": 255} if xbox else {"r2": 255}))
                time.sleep(1)
                hogs = [subprocess.Popen(["nice", "-n", "19", sys.executable, "-c", "while True: pass"]) for _ in range(busy)]
                begin, end, side = virtual_pads.now_us(), time.monotonic() + seconds, 0
                while time.monotonic() < end:
                    side ^= 1
                    moves.append((pad.set(lx=(32767 if side else -32768) if xbox else 255 * side), 255 * side))
                    time.sleep(rng.uniform(0.08, 0.2))
                for _ in range(40):  # (shorter than a frame, at any moment of it)
                    pad.set(**{"lx": 0 if xbox else 128, "lb" if xbox else "l1": True})
                    time.sleep(rng.uniform(0.004, 0.008))
                    pad.set(**{"lb" if xbox else "l1": False})
                    tapped += 1
                    time.sleep(rng.uniform(0.07, 0.12))
                time.sleep(0.5)
                log = inst.log_path.read_text(errors="replace")
            finally:
                for h in hogs:
                    h.kill()
                inst.close()
        self.assertTrue((folder / "pad.txt").is_file(), "the game keeps no GT4_PADLOG: it is from before this test")
        rows = [(int(a), b, int(c), int(d, 16)) for a, b, c, d in (l.split() for l in (folder / "pad.txt").read_text().splitlines()[:-1])]
        rows = [r for r in rows if r[0] >= begin]
        out: Dict[str, object] = {"log": log, "taps": tapped, "pad": pad, "device": late(rows, "d", moves), "step": late(rows, "u", moves)}
        out["heard"], out["used"] = presses(rows, "w", L1), presses(rows, "u", L1)
        out["reports"], out["steps"] = (sum(r[1] == k for r in rows) for k in "wu")
        step: List[float] = out["step"]  # type: ignore[assignment]
        device: List[float] = out["device"]  # type: ignore[assignment]
        print(f"{name}: {len(moves)} moves of the stick, to the step: median {step[len(step) // 2]:.1f} ms, 95 % {step[len(step) * 95 // 100]:.1f}, longest {step[-1]:.1f}"
              f"{'' if xbox else f' (to the game: longest {device[-1]:.1f})'}; taps {tapped}, used {out['used']}; {out['reports']} reports in {out['steps']} steps", flush=True)
        return out

    def on_time(self, r: Dict[str, object]) -> None:
        """Every tap has its step, every step its own report, and a stick's move is in the next one."""
        step: List[float] = r["step"]  # type: ignore[assignment]
        self.assertEqual(r["used"], r["taps"], "presses the race never had")
        self.assertGreater(r["reports"], 0.95 * r["steps"], "steps with an old report")  # type: ignore[operator]
        self.assertLess(step[len(step) // 2], FRAME)
        self.assertLess(step[len(step) * 95 // 100], FRAME + 5)

    def test_no_mods(self) -> None:
        r = self.play("inputs, no mods", ["vspec = false", "rygar = false"])
        self.on_time(r)
        self.assertIn("reports are read from /dev/hidraw", r["log"])

    def with_mods(self, mods: Path) -> Dict[str, object]:
        return self.play("inputs, mods", [*gtmode.variant_ini("ztune_specii" if gtmode.specii_image() else "ztune"), "rygar = true"], {"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)})

    def test_mods_and_a_mod_that_is_gone(self) -> None:
        mods = Path(tempfile.mkdtemp(prefix="gt4_mods_"))
        self.addCleanup(shutil.rmtree, mods, True)
        shutil.copytree(MOD, mods / MOD.name)
        r = self.with_mods(mods)
        self.assertIn(MOD.name, r["log"])
        self.on_time(r)
        shutil.rmtree(mods / MOD.name)
        r = self.with_mods(mods)
        self.assertNotIn(MOD.name, r["log"])
        self.on_time(r)

    def test_busy_computer(self) -> None:
        r = self.play("inputs, busy computer", ["vspec = false", "rygar = false"], busy=2 * (os.cpu_count() or 8))
        device: List[float] = r["device"]  # type: ignore[assignment]
        self.assertLess(device[len(device) * 95 // 100], 10, "the controller's reports queue up")
        # (the race waits for the processor too, and its frames then have two steps or none: a press must have one all the same)
        self.assertEqual(r["used"], r["taps"], "presses the race never had")
        self.assertGreater(r["reports"], 0.75 * r["steps"], "steps with an old report")  # type: ignore[operator]

    def test_dualsense_through_wine(self) -> None:
        r = self.play("inputs, through Wine", ["vspec = false", "rygar = false"], {"GT4_HIDRAW": "0"})
        self.assertNotIn("reports are read from /dev/hidraw", r["log"])
        self.on_time(r)

    def test_gone_and_back(self) -> None:
        """The controller goes in the middle of a race with everything held, and comes back: let go meanwhile, then heard again.
        As the game ends its motors are off."""
        folder = Path(tempfile.mkdtemp(prefix="gt4_pad_"))
        self.addCleanup(shutil.rmtree, folder, True)

        def last(what: str, after: int) -> Row:
            return [r for r in ((int(a), b, int(c), int(d, 16)) for a, b, c, d in (l.split() for l in (folder / "pad.txt").read_text().splitlines()[:-1])) if r[1] == what and r[0] > after][-1]

        pad = virtual_pads.VirtualDualSense()
        try:
            time.sleep(1)
            inst = gt4_auto.GT4Instance.launch(
                label="inputs, unplugged", hidden=True, startup_timeout=120, ini_extra=["pad_layout = forza", "vspec = false"],
                direct_race={"course": "autumn", "grid_cars": 6, "skip_countdown": True},
                extra_env={"GT4_PSPAD_TEST": "1", "GT4_PSPAD_PID": "0df2", "GT4_PADLOG": gt4_auto.to_wine_path(folder / "pad.txt"), "PROTON_ENABLE_HIDRAW": "0x054C/0x0DF2", "GT4_SPECII_IMAGE": None})
            try:
                inst.client.wait_for_race(timeout=90)
                inst.client.set_speed(1.0)
                time.sleep(1)
                at = pad.set(lx=255, l1=True)
                time.sleep(0.5)
                self.assertEqual(last("u", at)[2:], (255, L1))
                pad.close()
                at = virtual_pads.now_us()
                time.sleep(1.5)
                self.assertEqual(last("u", at)[2:], (128, 0), "held by a controller that is gone")
                pad = virtual_pads.VirtualDualSense()
                time.sleep(5)  # (looked for every two seconds)
                at = pad.set(lx=0, l1=True, r2=255)
                time.sleep(3)
                x, held = last("u", at)[2:]
                self.assertEqual((x, held & L1), (0, L1), "not heard again")
                self.assertTrue(pad.outputs, "nothing is sent to it")
                inst.client.quit()
                inst.proc.wait(20)
                time.sleep(0.5)
                self.assertEqual(tuple(pad.outputs[-1][1][5:7]), (0, 0), "its motors run on after the game")
            finally:
                inst.close()
        finally:
            pad.close()

    @unittest.skipUnless(virtual_pads.available(virtual_pads.UINPUT), "needs access to /dev/uinput")
    def test_xbox_pad(self) -> None:
        r = self.play("inputs, Xbox", ["vspec = false", "rygar = false"], {"GT4_PSPAD": "0"}, xbox=True)
        self.assertIn("XInput controller 0 connected", r["log"])
        self.on_time(r)
        rumbles = r["pad"].rumbles  # type: ignore[attr-defined]
        self.assertTrue(any(a or b for _, a, b in rumbles), "it never rumbled")
        self.assertEqual(rumbles[-1][1:], (0, 0), "it rumbles on after the game")


if __name__ == "__main__":
    unittest.main()
