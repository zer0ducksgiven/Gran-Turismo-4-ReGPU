"""Capture step-aligned race frames and verify simulation agreement between two renderers."""
import argparse
import json
import math
import re
from pathlib import Path
import shutil
import time

from gt4_auto import GT4Instance, to_wine_path
import phys_trace
from render_compare import compare


def check_original_timing(frames):
    # Renderer agreement alone cannot detect a change to both presets' defaults.
    for frame, cars, _ in frames:
        for index, car in enumerate(cars):
            dt = phys_trace.f32(car, 0x54C)
            rate = phys_trace.f32(car, 0x550)
            if not (math.isclose(dt, 1 / 60, rel_tol=1e-6) and math.isclose(rate, 60, rel_tol=1e-6)):
                raise ValueError(f"expected 60 Hz at frame {frame}, car {index}, got dt={dt}, rate={rate}")


def capture(args, name, exe, native):
    root = args.out / name
    (root / "rgb").mkdir(parents=True)
    (root / "alpha").mkdir()
    trace = root / "race.bin"
    env = {"GT4_NATIVE": str(native), "GT4_DISCORD": "0", "GT4_SHARP_HUD": "0",
           "GT4_CAR_DETAIL": "0", "GT4_NATIVE_LOG": "1", "GT4_PHYS_TRACE": to_wine_path(trace),
           "GT4_PHYS_TRACE_FRAMES": str(args.steps[-1])}
    if args.profile:
        del env["GT4_SHARP_HUD"], env["GT4_CAR_DETAIL"]
    if args.arch_opt:
        env["GT4_ARCH_OPT"] = "1" if name == "candidate" else "0"
        if name == "reference":
            for feature in ("VIF", "STATE", "BORROW", "GEOMETRY", "DEPS", "SCHED", "WORKERS", "WAKE", "EEWAIT", "PACE"):
                env[f"GT4_ARCH_{feature}"] = "0"
        # Give both boots time to draw the same startup fields. Masked
        # display alpha can retain the logo for the rest of the race.
        env["GT4_SPEED"] = "0.1"
        env["GT4_SPEED_UNTIL"] = "0.35"
        # Capture the same simulation phase. Uncapped timing is tested separately.
        env["GT4_RACE_FREE"] = "0"
        if not args.profile:
            env["GT4_PHYS_DIV"] = str(args.physics_hz // 60)
    if args.weather_clock:
        env["GT4_ENV_STEP_CLOCK"] = "1"
    if name == "candidate" and args.replay_at:
        env["GT4_COMMAND_REPLAY"] = str(args.replay_at)
    instance = GT4Instance.launch(exe=exe, disc=args.disc, direct_race={"course": args.track, "skip_countdown": True}, autodrive=True,
                                  clock_seed=42, physics_hz=args.physics_hz, extra_env=env, profile=args.profile,
                                  ini_extra=args.ini, width=args.size[0], height=args.size[1])
    try:
        game = instance.client
        game.wait_for_race()
        current = game.pause()["race_step"]
        if args.weather_clock:
            # Compilation runs on a worker. A comparison of two unlit frames would say nothing about weather.
            deadline = time.monotonic() + 60
            while "envlight: shaders ready" not in instance.log_path.read_text(errors="replace"):
                if time.monotonic() >= deadline:
                    raise RuntimeError(f"weather shaders never became ready in {name}")
                time.sleep(0.1)
        for step in args.steps:
            if not 0 < step - current <= 6000:
                raise ValueError(f"cannot step from {current} to {step}")
            # The RPC's own deadline defaults to 15 s, independent of the client socket timeout.
            current = game.call("step", frames=step - current, timeout_ms=120000, timeout=125)["race_step"]
            if current != step or not game.pause()["in_gate"]:
                raise RuntimeError(f"race did not pause at {step}")
            # The simulation gate precedes presentation. Let queued frames finish first.
            game.screenshot()
            if args.weather_clock and step == args.steps[0]:
                log = instance.log_path.read_text(errors="replace")
                if "envlight: race step clock" not in log or "envlight: view " not in log:
                    raise RuntimeError(f"{name} needs Rygar weather and a build with GT4_ENV_STEP_CLOCK")
            view = game.get_camera()
            if not view["has_view"] or not view["has_proj"]:
                raise RuntimeError(f"no camera at {step}")
            (root / f"{step:06}.json").write_text(json.dumps([view["view"], view["proj"]]))
            for channel in ("rgb", "alpha"):
                game.screenshot(root / channel / f"{step:06}.png", alpha=channel == "alpha")
            print(f"{name} captured at race step {current}", flush=True)
    finally:
        try:
            if instance.log_path.exists():
                shutil.copyfile(instance.log_path, root / "gt4.log")
        finally:
            instance.close()
    if args.arch_opt or (name == "candidate" and args.replay_at):
        log = (root / "gt4.log").read_text(errors="replace")
        if args.arch_opt:
            if name == "candidate" and "arch-opt: VIF " not in log:
                raise ValueError(f"candidate lacks architecture switches in {root}")
            if args.physics_hz == 360 and "physics: 6 ticks a frame (360 Hz)" not in log:
                raise ValueError(f"missing 360 Hz simulation in {root}")
            if "rbfast: DIFFERS" in log or "UnpackRows differs" in log:
                raise ValueError(f"reference check failed in {root}")
        if name == "candidate" and args.replay_at and ("command replay: PASS" not in log or "command replay: FAIL" in log):
            raise ValueError(f"GPU replay missing or mismatched in {root}")
    frames = phys_trace.load(trace, strict=args.arch_opt)
    if (len(frames) != args.steps[-1] or not all(cars for _, cars, _ in frames)
            or sum(16 + len(clock) + sum(map(len, cars)) for _, cars, clock in frames) != trace.stat().st_size
            or any(len(car) != 0x10A0 for _, cars, _ in frames for car in cars)):
        raise ValueError(f"incomplete trace in {root}")
    if args.profile:
        check_original_timing(frames)
    return trace


def guest_ram(trace):
    # The port can allocate more than the retail 32 MiB for larger grids and mods (hal/memory.cpp).
    log = (trace.parent / "gt4.log").read_text(errors="replace")
    match = re.search(r"\((\d+) MB of guest RAM\)", log)
    return (min(240, int(match[1])) if match else 32) << 20


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path, help="new directory for captures and differences")
    parser.add_argument("--exe", type=Path)
    parser.add_argument("--disc", type=Path)
    parser.add_argument("--track", default="tsukuba")
    parser.add_argument("--profile", choices=["original", "original_hd"], help="use the profile's timing and graphics defaults")
    parser.add_argument("--size", type=int, nargs=2, default=[640, 480], metavar=("WIDTH", "HEIGHT"))
    parser.add_argument("--steps", type=int, nargs="+", default=[180, 181, 360])
    parser.add_argument("--arch-opt", action="store_true", help="compare native reference and architecture paths with exact RGB, alpha and retail traces")
    parser.add_argument("--physics-hz", type=int, choices=[60, 360], default=60)
    parser.add_argument("--baseline", type=Path, help="compare two native builds instead of CPU and native")
    parser.add_argument("--replay-at", type=int, help="require an exact GPU replay of the Nth eligible native picture")
    parser.add_argument("--weather-clock", action="store_true", help="wait for lighting and advance grain and weather by race step (both builds must support GT4_ENV_STEP_CLOCK)")
    parser.add_argument("--check-alpha", action="store_true", help="also gate display alpha, which can retain boot art")
    parser.add_argument("--tolerance", type=int, default=0)
    parser.add_argument("--fraction", type=float, default=0)
    parser.add_argument("--ini", action="append", default=[], metavar="LINE",
                        help='a line of gt4.ini for both runs, e.g. "rygar = true" (repeatable)')
    args = parser.parse_args()
    if not (320 <= args.size[0] <= 16384 and 240 <= args.size[1] <= 16384):
        parser.error("size must be between 320x240 and 16384x16384")
    if args.weather_clock and not (args.baseline or args.arch_opt):
        parser.error("--weather-clock requires two native runs (--baseline or --arch-opt)")
    if args.replay_at is not None and args.replay_at < 1:
        parser.error("--replay-at must be positive")
    if args.physics_hz != 60 and (args.profile or not args.arch_opt):
        parser.error("360 Hz requires --arch-opt without an Original profile")
    if args.arch_opt:
        if args.tolerance or args.fraction:
            parser.error("--arch-opt requires zero tolerance")
        args.check_alpha = True
    args.out.mkdir(parents=True)
    a = capture(args, "reference", args.baseline or args.exe, int(bool(args.baseline or args.arch_opt)))
    b = capture(args, "candidate", args.exe, 1)
    if args.arch_opt:
        failed = phys_trace.cmd_strict(a, b)
    elif args.baseline:
        failed = phys_trace.cmd_strict(a, b, ram_size=min(guest_ram(a), guest_ram(b)))
    else:
        if [f[0] for f in phys_trace.load(a)] != [f[0] for f in phys_trace.load(b)]:
            raise ValueError("simulation frame numbers differ")
        failed = phys_trace.cmd_diff(a, b)
    for step in args.steps:
        camera = f"{step:06}.json"
        if (a.parent / camera).read_bytes() != (b.parent / camera).read_bytes():
            print(f"camera mismatch at {step}")
            failed = True
    for channel in ("rgb", "alpha"):
        rows = compare(a.parent / channel, b.parent / channel, args.out / ("diff_" + channel),
                       tolerance=args.tolerance, fraction=args.fraction)
        print(channel, json.dumps(rows))
        if channel == "rgb" or args.check_alpha:
            failed |= any(not row["passed"] for row in rows)
    return int(failed)


if __name__ == "__main__":
    raise SystemExit(main())
