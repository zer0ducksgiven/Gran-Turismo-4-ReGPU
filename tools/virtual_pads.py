"""Controllers that aren't there, for tests of what becomes of a player's inputs (Linux): the kernel, Wine and the game take
them for real ones. They say when each stick or button changed, by the clock GT4_PADLOG has.

    with VirtualDualSense(hz=250) as pad:
        at = pad.set(lx=0)          # microseconds, CLOCK_MONOTONIC_RAW (QueryPerformanceCounter under Wine)
        pad.set(lx=128, cross=True)

VirtualDualSense (/dev/uhid) is one paired by Bluetooth, which sends its report as often as it is told to. It is an Edge
(054C:0DF2), so that GT4_PSPAD_PID=0df2 has a test game open this one and not a real one beside it. VirtualXbox (/dev/uinput)
is a wired Xbox 360 one. One of each at a time: the next waits. A game somebody plays meanwhile could take either for the player's: check `tools/dev ps` and keep it short.
"""
from __future__ import annotations

import fcntl
import os
import select
import struct
import tempfile
import threading
import time
import zlib
from typing import Dict, List, Optional, Tuple

UHID, UINPUT = "/dev/uhid", "/dev/uinput"
PRODUCT = 0x0DF2
CREATE2, DESTROY, OUTPUT, GET_REPORT, GET_REPORT_REPLY, INPUT2, SET_REPORT, SET_REPORT_REPLY = 11, 1, 6, 9, 10, 12, 13, 14
EVENT = 4380  # struct uhid_event


def _reports() -> bytes:
    """The report descriptor: the short report, the full one each way (77 bytes after the id), and the three feature reports."""
    d = bytes([0x05, 0x01, 0x09, 0x05, 0xA1, 0x01])  # a game pad
    d += bytes([0x85, 0x01, 0x09, 0x30, 0x09, 0x31, 0x09, 0x32, 0x09, 0x35, 0x15, 0x00, 0x26, 0xFF, 0x00, 0x75, 0x08, 0x95, 0x04, 0x81, 0x02])
    d += bytes([0x06, 0x00, 0xFF, 0x09, 0x20, 0x95, 0x05, 0x81, 0x02])
    d += bytes([0x85, 0x31, 0x09, 0x31, 0x95, 0x4D, 0x81, 0x02, 0x09, 0x32, 0x95, 0x4D, 0x91, 0x02])
    for report, size in ((0x05, 40), (0x09, 19), (0x20, 63)):
        d += bytes([0x85, report, 0x09, report, 0x95, size, 0xB1, 0x02])
    return d + b"\xC0"


def _signed(seed: int, report: bytes) -> bytes:
    """A Bluetooth report's checksum in its last four bytes."""
    return report[:-4] + struct.pack("<I", zlib.crc32(bytes([seed]) + report[:-4]))


def available(device: str = UHID) -> bool:
    return os.path.exists(device) and os.access(device, os.R_OK | os.W_OK)


def _alone(device: str) -> int:
    """One pad of a kind at a time on this computer: a game could not tell two of them apart. Waits for the other."""
    fd = os.open(os.path.join(tempfile.gettempdir(), f"gt4_virtual_{os.path.basename(device)}_{os.getuid()}.lock"), os.O_RDWR | os.O_CREAT | os.O_CLOEXEC, 0o600)
    fcntl.flock(fd, fcntl.LOCK_EX)
    return fd


def now_us() -> int:
    return time.clock_gettime_ns(time.CLOCK_MONOTONIC_RAW) // 1000


class VirtualDualSense:
    BUTTONS = {"square": (0, 4), "cross": (0, 5), "circle": (0, 6), "triangle": (0, 7), "l1": (1, 0), "r1": (1, 1),
               "create": (1, 4), "options": (1, 5), "l3": (1, 6), "r3": (1, 7)}

    def __init__(self, hz: float = 250):
        self.hz = hz
        self.lock_fd = _alone(UHID)
        self.fd = os.open(UHID, os.O_RDWR | os.O_CLOEXEC)
        self.state: Dict[str, int] = {"lx": 128, "ly": 128, "rx": 128, "ry": 128, "l2": 0, "r2": 0}
        self.held: Dict[str, bool] = {}
        self.lock = threading.Lock()
        self.sent = 0
        self.outputs: List[Tuple[int, bytes]] = []  # (what the game sent: rumble, triggers)
        self.end = False
        name = b"DualSense Edge Wireless Controller"
        d = _reports()
        self._write(CREATE2, struct.pack("<128s64s64sHHIIII", name, b"gt4 test", b"02:00:00:00:00:01", len(d), 5, 0x054C, PRODUCT, 0x0100, 0) + d)
        self.threads = [threading.Thread(target=self._answer, daemon=True), threading.Thread(target=self._send, daemon=True)]
        for t in self.threads:
            t.start()

    def _write(self, kind: int, body: bytes) -> None:
        os.write(self.fd, struct.pack("<I", kind) + body)

    def _feature(self, number: int) -> Optional[bytes]:
        if number == 0x05:  # the motion sensors' calibration
            body = struct.pack("<17h", 0, 0, 0, 8000, -8000, 8000, -8000, 8000, -8000, 540, 540, 8192, -8192, 8192, -8192, 8192, -8192)
            return _signed(0xA3, (bytes([5]) + body).ljust(41, b"\0"))
        if number == 0x09:  # its address
            return _signed(0xA3, (bytes([9]) + bytes([1, 0, 0, 0, 0, 2])).ljust(20, b"\0"))
        if number == 0x20:  # its firmware: hardware, version
            r = bytearray(64)
            r[0] = 0x20
            r[24:28], r[28:32] = struct.pack("<I", 0x0100), struct.pack("<I", 0x0100)
            r[44:46] = struct.pack("<H", 0x0300)
            return _signed(0xA3, bytes(r))
        return None

    def _answer(self) -> None:
        while not self.end:
            if not select.select([self.fd], [], [], 0.2)[0]:
                continue
            event = os.read(self.fd, EVENT)
            kind, = struct.unpack_from("<I", event)
            if kind == GET_REPORT:
                ident, number = struct.unpack_from("<IB", event, 4)
                r = self._feature(number)
                self._write(GET_REPORT_REPLY, struct.pack("<IHH", ident, 0 if r else 5, len(r or b"")) + (r or b""))
            elif kind == SET_REPORT:
                self._write(SET_REPORT_REPLY, struct.pack("<IH", struct.unpack_from("<I", event, 4)[0], 0))
            elif kind == OUTPUT:
                size, = struct.unpack_from("<H", event, 4 + 4096)
                self.outputs.append((now_us(), event[4:4 + size]))

    def _report(self) -> bytes:
        s = self.state
        b = [8, 0]  # (8: the d-pad let go)
        for name, (byte, bit) in self.BUTTONS.items():
            if self.held.get(name):
                b[byte] |= 1 << bit
        if s["l2"]:
            b[1] |= 4
        if s["r2"]:
            b[1] |= 8
        r = bytearray(78)
        r[0], r[1] = 0x31, (self.sent & 15) << 4 | 1
        r[2:12] = bytes([s["lx"], s["ly"], s["rx"], s["ry"], s["l2"], s["r2"], self.sent & 255, b[0], b[1], 0])
        r[34] = r[38] = 0x80  # nobody touches the touchpad
        return _signed(0xA1, bytes(r))

    def _now(self) -> None:
        r = self._report()
        self._write(INPUT2, struct.pack("<H", len(r)) + r)
        self.sent += 1

    def _send(self) -> None:
        due = time.monotonic()
        while not self.end:
            with self.lock:
                self._now()
            due = max(due + 1 / self.hz, time.monotonic() - 0.02)
            time.sleep(max(due - time.monotonic(), 0))

    def set(self, **change) -> int:
        """Moves sticks (lx, ly, rx, ry: 0-255), triggers (l2, r2) and buttons (cross=True), and sends that at once."""
        with self.lock:
            for key, value in change.items():
                if key in self.state:
                    self.state[key] = int(value)
                else:
                    self.BUTTONS[key]
                    self.held[key] = bool(value)
            at = now_us()
            self._now()
        return at

    def close(self) -> None:
        if not self.end:
            self.end = True
            for t in self.threads:
                t.join(1)
            try:
                self._write(DESTROY, b"")
            finally:
                os.close(self.fd)
                os.close(self.lock_fd)

    def __enter__(self) -> "VirtualDualSense":
        return self

    def __exit__(self, *_) -> None:
        self.close()


def _ioctl(way: int, number: int, size: int) -> int:  # (_IOC: 1 write, 2 read; 'U')
    return way << 30 | size << 16 | 0x55 << 8 | number


class VirtualXbox:
    """Sticks -32768..32767 (ly, ry: down is positive, as Linux has them), triggers lt, rt 0-255."""
    AXES = {"lx": 0, "ly": 1, "lt": 2, "rx": 3, "ry": 4, "rt": 5}
    BUTTONS = {"a": 0x130, "b": 0x131, "x": 0x133, "y": 0x134, "lb": 0x136, "rb": 0x137, "back": 0x13A, "start": 0x13B, "guide": 0x13C, "l3": 0x13D, "r3": 0x13E}
    EV_KEY, EV_ABS, EV_FF, EV_UINPUT, FF_RUMBLE = 1, 3, 0x15, 0x101, 0x50
    UPLOAD = 104  # struct uinput_ff_upload: number, answer, the effect and the one before (48 bytes each)

    def __init__(self) -> None:
        self.lock_fd = _alone(UINPUT)
        self.fd = os.open(UINPUT, os.O_RDWR | os.O_NONBLOCK | os.O_CLOEXEC)
        for number, values in ((100, (self.EV_KEY, self.EV_ABS, self.EV_FF)), (101, self.BUTTONS.values()), (103, (*self.AXES.values(), 16, 17)), (107, (self.FF_RUMBLE,))):
            for v in values:
                fcntl.ioctl(self.fd, _ioctl(1, number, 4), v)
        for axis in (*self.AXES.values(), 16, 17):
            low, high = (0, 255) if axis in (2, 5) else (-1, 1) if axis > 5 else (-32768, 32767)
            fcntl.ioctl(self.fd, _ioctl(1, 4, 28), struct.pack("<HxxiiiIii", axis, 0, low, high, 0, 0, 0))
        fcntl.ioctl(self.fd, _ioctl(1, 3, 92), struct.pack("<HHHH80sI", 3, 0x045E, 0x028E, 0x0114, b"Microsoft X-Box 360 pad", 16))
        fcntl.ioctl(self.fd, _ioctl(0, 1, 0))
        self.effects: Dict[int, Tuple[int, int]] = {}
        self.rumbles: List[Tuple[int, int, int]] = []  # when, strong, weak (0, 0: it stops)
        self.end = False
        self.thread = threading.Thread(target=self._answer, daemon=True)
        self.thread.start()

    def _answer(self) -> None:
        while not self.end:
            if not select.select([self.fd], [], [], 0.2)[0]:
                continue
            _, _, kind, code, value = struct.unpack("<qqHHi", os.read(self.fd, 24))
            if kind == self.EV_UINPUT and code == 1:
                up = bytearray(struct.pack("<I", value).ljust(self.UPLOAD, b"\0"))
                fcntl.ioctl(self.fd, _ioctl(3, 200, self.UPLOAD), up)
                kind_, ident = struct.unpack_from("<Hh", up, 8)
                if kind_ == self.FF_RUMBLE:
                    self.effects[ident] = struct.unpack_from("<HH", up, 8 + 16)
                struct.pack_into("<i", up, 4, 0)
                fcntl.ioctl(self.fd, _ioctl(1, 201, self.UPLOAD), bytes(up))
            elif kind == self.EV_UINPUT and code == 2:
                gone = bytearray(struct.pack("<IiI", value, 0, 0))
                fcntl.ioctl(self.fd, _ioctl(3, 202, 12), gone)
                fcntl.ioctl(self.fd, _ioctl(1, 203, 12), bytes(gone))
            elif kind == self.EV_FF and code in self.effects:
                self.rumbles.append((now_us(), *(self.effects[code] if value else (0, 0))))

    def set(self, **change) -> int:
        events = b"".join(struct.pack("<qqHHi", 0, 0, self.EV_ABS if k in self.AXES else self.EV_KEY, self.AXES[k] if k in self.AXES else self.BUTTONS[k], int(v)) for k, v in change.items())
        at = now_us()
        os.write(self.fd, events + struct.pack("<qqHHi", 0, 0, 0, 0, 0))
        return at

    def close(self) -> None:
        if not self.end:
            self.end = True
            self.thread.join(1)
            fcntl.ioctl(self.fd, _ioctl(0, 2, 0))
            os.close(self.fd)
            os.close(self.lock_fd)

    def __enter__(self) -> "VirtualXbox":
        return self

    def __exit__(self, *_) -> None:
        self.close()
