#!/usr/bin/env python3
"""Step-by-step control of the reference PCSX2 (build/pcsx2_ref) over PINE, one command per call,
for parity checks that need looking before the next press (tools/pcsx2_drive.py runs a fixed script).

  py -3 tools/pcsx2_pine.py launch [--iso PATH] [--slowboot]   start PCSX2 on the disc, wait for PINE
  py -3 tools/pcsx2_pine.py press cross[+up] [SECONDS]         hold buttons (full pressure), default 0.25 s
  py -3 tools/pcsx2_pine.py shot OUT.png [--ram] [--state]     screenshot of the displayed frame (via a
                                                               save state in slot 9; --ram keeps EE memory)
  py -3 tools/pcsx2_pine.py shots DIR EVERY SECONDS            screenshots every EVERY s for SECONDS s
                                                               (DIR/s_<elapsed>.png)
  py -3 tools/pcsx2_pine.py r32 ADDR [N]                    read N words
  py -3 tools/pcsx2_pine.py w32 ADDR VALUE                     write a word (code too: PCSX2 drops the
                                                               recompiled blocks of a written page)
  py -3 tools/pcsx2_pine.py rstr ADDR [N] / wstr ADDR TEXT     read / write a NUL-terminated string
  py -3 tools/pcsx2_pine.py course CODE [CAMERA]               at Arcade Driving Options: press OK and swap
                                                               in course CODE (e.g. motegi), camera 2 chase
  py -3 tools/pcsx2_pine.py save SLOT / load SLOT             save / load states (slots 1-8; 9 is shot's)
  py -3 tools/pcsx2_pine.py status                             running / paused / shutdown
  py -3 tools/pcsx2_pine.py quit                               stop the PCSX2 that launch started

The user's own PCSX2 (Documents/PCSX2) is never used: launch refuses when any PCSX2 is running,
since its PINE port would answer instead."""
import os
import struct
import subprocess
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pcsx2_drive as d  # noqa: E402

PIDFILE = os.path.join(d.ROOT, "build", "pcsx2_ref", "pine_launch.pid")
OPS = {"READ8": 0, "READ32": 2, "WRITE8": 4, "WRITE32": 6, "SAVE": 9, "LOAD": 10}


def pine():
    return d.connect(time.time() + 20)


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    cmd, args = sys.argv[1], sys.argv[2:]
    if cmd == "launch":
        iso = args[args.index("--iso") + 1] if "--iso" in args else os.path.join(d.ROOT, "SCUS-97328 (1.01).iso")
        if subprocess.run(["tasklist", "/FI", "IMAGENAME eq pcsx2-qt.exe"], capture_output=True, text=True).stdout.count("pcsx2-qt.exe"):
            sys.exit("a PCSX2 is already running")
        boot = "-slowboot" if "--slowboot" in args else "-fastboot"
        proc = subprocess.Popen([d.PCSX2, "-batch", boot, "--", iso],
                                creationflags=subprocess.DETACHED_PROCESS | subprocess.CREATE_NEW_PROCESS_GROUP)
        with open(PIDFILE, "w") as f:
            f.write(str(proc.pid))
        p = d.connect(time.time() + 90)
        print(f"PCSX2 {proc.pid} up: {p.text(d.Pine.ID)!r}")
    elif cmd == "press":
        bits = 0
        for name in args[0].split("+"):
            bits |= 1 << d.NAMES.index(name)
        secs = float(args[1]) if len(args) > 1 else 0.25
        p = pine()
        end = time.time() + secs
        v = (~bits) & 0xFFFF
        while time.time() < end:
            for slot in (0, 0x80):
                p.write16(d.PAD_BUF + slot + 0x1C, v)
                for i, name in enumerate(d.PRESSURE):
                    if bits >> d.NAMES.index(name) & 1:
                        p.write8(d.PAD_BUF + slot + 0x22 + i, 0xFF)
            time.sleep(0.001)
    elif cmd == "shot":
        path = os.path.abspath(args[0])
        os.makedirs(os.path.dirname(path), exist_ok=True)
        ok = d.shot(pine(), path, path[:-4] + ".ram" if "--ram" in args else None, "--state" in args)
        print(path if ok else "no shot")
    elif cmd == "shots":
        out, every, total = args[0], float(args[1]), float(args[2])
        os.makedirs(out, exist_ok=True)
        p = pine()
        t0 = time.time()
        while time.time() - t0 < total:
            t = time.time() - t0
            d.shot(p, os.path.join(out, f"s_{t:07.1f}.png"))
            time.sleep(max(0.0, every - (time.time() - t0 - t)))
    elif cmd in ("r32", "w32", "rstr", "wstr"):
        p = pine()
        a = int(args[0], 16)
        if cmd == "r32":
            for k in range(int(args[1]) if len(args) > 1 else 1):
                print(f"{a + 4 * k:08X}: {p.read32(a + 4 * k):08X}")
        elif cmd == "w32":
            p.call(OPS["WRITE32"], struct.pack("<II", a, int(args[1], 16)))
        elif cmd == "rstr":
            n = int(args[1]) if len(args) > 1 else 64
            b = bytes(p.call(OPS["READ8"], struct.pack("<I", a + k))[0] for k in range(n))
            print(b.split(b"\0")[0].decode(errors="replace"))
        else:
            for k, c in enumerate(args[1].encode() + b"\0"):
                p.write8(a + k, c)
    elif cmd == "course":
        # at the Arcade Driving Options box: press OK, then as soon as the menus fill in the set-up
        # block's course code (block at *0x622F4C, code at +4) put ours there, camera at +0x39DA4
        p = pine()
        b = p.read32(0x622F4C)
        old = p.read32(b + 4)
        cam = int(args[1]) if len(args) > 1 else 2
        end = time.time() + 0.3
        v = (~(1 << d.NAMES.index("cross"))) & 0xFFFF
        t0 = time.time()
        while time.time() - t0 < 10:
            if time.time() < end:
                for slot in (0, 0x80):
                    p.write16(d.PAD_BUF + slot + 0x1C, v)
            w = p.read32(b + 4)
            if w != old and w != 0:
                for k, c in enumerate(args[0].encode() + b"\0"):
                    p.write8(b + 4 + k, c)
                p.call(OPS["WRITE32"], struct.pack("<II", b + 0x39DA4, cam))
                print(f"course {args[0]} written {time.time() - t0:.3f} s after OK (was {w:08X})")
                break
        else:
            print("course code never changed")
    elif cmd in ("save", "load"):
        pine().call(OPS[cmd.upper()], struct.pack("<B", int(args[0])))
        time.sleep(2.0 if cmd == "load" else 0.5)
    elif cmd == "status":
        print(["running", "paused", "shutdown"][pine().status()])
    elif cmd == "quit":
        if os.path.exists(PIDFILE):
            pid = open(PIDFILE).read().strip()
            subprocess.run(["taskkill", "/PID", pid, "/T", "/F"], capture_output=True)
            os.remove(PIDFILE)
            print(f"stopped {pid}")
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
