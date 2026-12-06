#!/usr/bin/env python3
"""Drive GT4 in PCSX2 the way the port is driven, for side-by-side reference shots.

PCSX2's PINE interface reads and writes EE memory and saves states. PINE is a TCP socket on Windows. The script launches PCSX2 on the disc and then follows
the same script syntax as the port:

  --input  "20:down,24:cross"   presses: seconds after launch : button (held 0.25 s)
  --shot   "22,30,40,50"        screenshots: seconds after launch -> <out>/pcsx2_NN.png

Input: GT4's own IOP pad server DMAs each report into a pair of 0x80-byte slots in EE memory (the
port's iop_pad.cpp writes the same layout): buttons, active low, at +0x1C/+0x1D of each slot. The
buffer address is the one the game registers (socket 0, logged by the port as "pad: socket 0
(buffer ...)"). While a press is held, both slots' button bytes are rewritten every millisecond,
so the game's read sees the press whichever slot the IOP filled last.

Screenshots: a save state (slot 9) holds a PNG of the displayed frame, Screenshot.png in the .p2s
zip; it is copied out and the state file deleted.

Usage: py -3 tools/pcsx2_drive.py --iso "D:/GT4/SCUS-97328 (1.01).iso" --seconds 55 \\
           --input "20:down,24:cross" --shot "22,30,40,50" [--out D:/GT4/ref_pcsx2]
"""
import argparse
import glob
import os
import socket
import struct
import subprocess
import sys
import time
import shutil
import zipfile

# A portable copy of PCSX2 (build/pcsx2_ref, portable.ini beside the exe) with reference settings:
# native resolution, 4:3, nearest filtering, no game patches, PINE on. The user's own PCSX2 setup
# (Documents/PCSX2) is never touched.
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# GT4_PCSX2_DIR: another portable copy (build/pcsx2_reliq/app: a soft-float fork, the bit-exact FPU)
PCSX2_DIR = os.environ.get("GT4_PCSX2_DIR", os.path.join(ROOT, "build", "pcsx2_ref"))
PCSX2 = os.path.join(PCSX2_DIR, "pcsx2-qt.exe")
SSTATES = os.path.join(PCSX2_DIR, "sstates")
NAMES = ["select", "l3", "r3", "start", "up", "right", "down", "left",
         "l2", "r2", "l1", "r1", "triangle", "circle", "cross", "square"]
# socket 0's two DMA slots (the port logs "pad: socket 0 (buffer ...)"); GT4_PAD_BUF for other builds
# (Spec II 1.10: 0089B0C0)
PAD_BUF = int(os.environ.get("GT4_PAD_BUF", "0086F980"), 16)
# pressure bytes after the buttons and sticks (+0x22): right left up down triangle circle cross square l1 r1 l2 r2;
# GT4 reads cross/square pressure as throttle/brake, so a held button needs full pressure too
PRESSURE = ["right", "left", "up", "down", "triangle", "circle", "cross", "square", "l1", "r1", "l2", "r2"]
STATE_SLOT = 9


class Pine:
    READ32, WRITE8, WRITE16, WRITE32, VERSION, SAVESTATE, TITLE, ID, STATUS = 2, 4, 5, 6, 8, 9, 0xB, 0xC, 0xF

    def __init__(self, slot=28011):
        # PINE on Windows listens on TCP localhost:<slot> (PCSX2.ini [EmuCore] PINESlot)
        self.s = socket.create_connection(("127.0.0.1", slot), timeout=10)

    def _recv(self, n):
        b = b""
        while len(b) < n:
            c = self.s.recv(n - len(b))
            if not c:
                raise OSError("PINE connection closed")
            b += c
        return b

    def call(self, op, payload=b""):
        self.s.sendall(struct.pack("<IB", 5 + len(payload), op) + payload)
        size = struct.unpack("<I", self._recv(4))[0]
        body = self._recv(size - 4)
        if body[0] != 0:
            raise RuntimeError(f"PINE op {op} failed")
        return body[1:]

    def read32(self, a):
        return struct.unpack("<I", self.call(self.READ32, struct.pack("<I", a)))[0]

    def write8(self, a, v):
        self.call(self.WRITE8, struct.pack("<IB", a, v))

    def write16(self, a, v):
        self.call(self.WRITE16, struct.pack("<IH", a, v))

    def status(self):
        return struct.unpack("<I", self.call(self.STATUS))[0]  # 0 running, 1 paused, 2 shutdown

    def text(self, op):
        b = self.call(op)
        n = struct.unpack("<I", b[:4])[0]
        return b[4:4 + n].rstrip(b"\0").decode(errors="replace")

    def save_state(self, slot):
        self.call(self.SAVESTATE, struct.pack("<B", slot))


def parse_input(s):
    out = []
    for item in filter(None, (s or "").split(",")):
        at, name = item.split(":", 1)
        if name in NAMES:
            out.append((float(at), NAMES.index(name)))
        else:
            print(f"unknown button {name!r}", file=sys.stderr)
    return out


def connect(deadline):
    while time.time() < deadline:
        try:
            p = Pine()
            p.text(Pine.ID)  # fails until the game is running
            return p
        except (OSError, RuntimeError):
            time.sleep(0.25)
    sys.exit("PINE not reachable: enable it in PCSX2 (Settings > Advanced > Enable PINE)")


def shot(p, path, ram=None, keep=False):
    """save a state, keep its screenshot at path (and with ram, its EE memory at that path)"""
    before = set(glob.glob(os.path.join(SSTATES, f"*.{STATE_SLOT:02d}.p2s")))
    t0 = time.time()
    p.save_state(STATE_SLOT)
    for _ in range(100):  # the state is written asynchronously
        time.sleep(0.1)
        cands = [c for c in glob.glob(os.path.join(SSTATES, f"*.{STATE_SLOT:02d}.p2s")) if os.path.getmtime(c) >= t0 - 1]
        if cands:
            c = max(cands, key=os.path.getmtime)
            try:
                with zipfile.ZipFile(c) as z:
                    data = z.read("Screenshot.png")
                    if ram:
                        with open(ram, "wb") as f:
                            f.write(z.read("eeMemory.bin"))
            except (zipfile.BadZipFile, KeyError, PermissionError, OSError):
                continue  # still being written
            with open(path, "wb") as f:
                f.write(data)
            try:
                if keep:  # the whole state: GS.bin holds GS memory, vu1Memory.bin VU1 data memory
                    shutil.move(c, path[:-4] + ".p2s")
                else:
                    os.remove(c)
            except OSError:
                pass
            return True
    print(f"no state written for {path}", file=sys.stderr)
    return False


def hold(p, bit, seconds=0.25):
    """Hold one button: both report slots, rewritten every millisecond."""
    end = time.time() + seconds
    v = (~(1 << bit)) & 0xFFFF
    while time.time() < end:
        for slot in (0, 0x80):
            p.write16(PAD_BUF + slot + 0x1C, v)
        time.sleep(0.001)


TITLE_BOX = (150, 40, 490, 300)  # the GT logo on the title screen, 640x480 screenshot coordinates


def sync_title(p, out, t, timeout=150):
    """Skip logos and the intro movie with Start until the title logo shows; return the script's
    start time such that this moment is t seconds into it."""
    from PIL import Image
    tmpl = Image.open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "pcsx2_sync_title.png")).convert("L")
    probe = os.path.join(out, "_sync.png")
    begin = time.time()
    while time.time() - begin < timeout:
        if shot(p, probe):
            im = Image.open(probe).convert("L")
            if im.size == (640, 480):
                # normalised correlation: independent of the output's brightness and contrast
                a = list(im.crop(TITLE_BOX).getdata())
                b = list(tmpl.getdata())
                ma, mb = sum(a) / len(a), sum(b) / len(b)
                da = [x - ma for x in a]
                db = [x - mb for x in b]
                num = sum(x * y for x, y in zip(da, db))
                den = (sum(x * x for x in da) * sum(y * y for y in db)) ** 0.5 or 1
                corr = num / den
                if corr > 0.9:
                    os.remove(probe)
                    print(f"title screen after {time.time() - begin:.1f} s (correlation {corr:.2f})", flush=True)
                    return time.time() - t
        hold(p, NAMES.index("start"))
        time.sleep(0.4)
    sys.exit("title screen not reached")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--iso", required=True)
    ap.add_argument("--seconds", type=float, default=55)
    ap.add_argument("--input", default="")
    ap.add_argument("--shot", default="")
    ap.add_argument("--ram", action="store_true", help="also keep EE memory at each shot as pcsx2_NN.ram")
    ap.add_argument("--state", action="store_true", help="also keep the whole save state at each shot as pcsx2_NN.p2s")
    ap.add_argument("--out", default="D:/GT4/ref_pcsx2")
    ap.add_argument("--fastboot", action="store_true", help="skip the BIOS boot animation, as the port does")
    ap.add_argument("--sync-title", type=float, default=None, metavar="T",
                    help="press Start until the title screen's logo shows, then count that moment as T seconds "
                         "(boot and intro length vary with the memory card's contents)")
    a = ap.parse_args()
    os.makedirs(a.out, exist_ok=True)
    presses = parse_input(a.input)
    shots = sorted(float(x) for x in filter(None, a.shot.split(",")))

    args = [PCSX2, "-batch"] + (["-fastboot"] if a.fastboot else ["-slowboot"]) + ["--", a.iso]
    if subprocess.run(["tasklist", "/FI", "IMAGENAME eq pcsx2-qt.exe"], capture_output=True, text=True).stdout.count("pcsx2-qt.exe"):
        sys.exit("a PCSX2 is already running: its PINE port would answer instead of the reference copy")
    proc = subprocess.Popen(args)
    start = time.time()
    done = set()
    try:
        p = connect(start + 90)  # (a loaded machine: the game can take a minute to come up)
        print(f"PINE up after {time.time() - start:.1f} s; game {p.text(Pine.ID)!r} {p.text(Pine.TITLE)!r}", flush=True)
        if a.sync_title is not None:
            start = sync_title(p, a.out, a.sync_title)
        while time.time() - start < a.seconds and proc.poll() is None:
            now = time.time() - start
            held = 0
            for at, bit in presses:
                if at <= now < at + 0.25:
                    held |= 1 << bit
            if held:
                v = (~held) & 0xFFFF
                for slot in (0, 0x80):
                    p.write16(PAD_BUF + slot + 0x1C, v)
                    for i, name in enumerate(PRESSURE):
                        if held >> NAMES.index(name) & 1:
                            p.write8(PAD_BUF + slot + 0x22 + i, 0xFF)
            for t in shots:
                if t not in done and now >= t:
                    done.add(t)
                    path = os.path.join(a.out, f"pcsx2_{int(t):02d}.png" if t == int(t) else f"pcsx2_{t:05.2f}.png")  # fractional shots keep their own file
                    if shot(p, path, path[:-4] + ".ram" if a.ram else None, a.state):
                        print(f"shot {path} at {time.time() - start:.1f} s", flush=True)
            time.sleep(0.001 if held else 0.01)
    finally:
        proc.terminate()
        try:
            proc.wait(10)
        except subprocess.TimeoutExpired:
            proc.kill()


if __name__ == "__main__":
    main()
