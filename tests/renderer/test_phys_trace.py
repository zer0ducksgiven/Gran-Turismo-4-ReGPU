import contextlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import phys_trace


def record(frame, delta=0, other=0, clock=0):
    header = phys_trace.HEAD.pack(0x52544850, frame, 2, 0x10A0)
    car = bytearray(0x10A0)
    struct.pack_into("<II", car, 0, 0x100000 + delta, 0x104000 + delta)
    struct.pack_into("<I", car, 0x648, 0x120000 + other)
    return header + bytes([clock]) * 256 + car * 2


class StrictTrace(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.a, self.b = Path(tmp.name) / "a", Path(tmp.name) / "b"
        self.a.write_bytes(record(1) + record(2))

    def compare(self, data):
        self.b.write_bytes(data)
        with contextlib.redirect_stdout(io.StringIO()):
            return phys_trace.cmd_strict(self.a, self.b)

    def test_only_one_heap_delta(self):
        self.assertEqual(self.compare(record(1, 128) + record(2, 128)), 0)
        self.assertEqual(self.compare(record(1, 128) + record(2, 256)), 1)
        self.assertEqual(self.compare(record(1, 128, 128) + record(2, 128)), 1)

    def test_expanded_guest_ram(self):
        self.a.write_bytes(record(1, 0x02000000))
        self.b.write_bytes(record(1, 0x02000080))
        with contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(phys_trace.cmd_strict(self.a, self.b), 1)
            self.assertEqual(phys_trace.cmd_strict(self.a, self.b, ram_size=64 << 20), 0)
            self.b.write_bytes(record(1, 0x02000080, other=128))
            self.assertEqual(phys_trace.cmd_strict(self.a, self.b, ram_size=64 << 20), 1)

    def test_clock_and_frame_numbers(self):
        self.assertEqual(self.compare(record(1) + record(2, clock=1)), 1)
        self.assertEqual(self.compare(record(1) + record(3)), 1)
        self.assertEqual(self.compare(record(1)), 1)

    def test_malformed(self):
        for data in (b"", record(1)[:-1], record(1) + b"x", record(1) + record(1)):
            with self.assertRaises(ValueError):
                self.compare(data)
