"""Regression tests for the pinned naming fork and native import."""
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import port_import


class NamedImport(unittest.TestCase):
    def test_pinned_repository(self):
        with tempfile.TemporaryDirectory() as work:
            lock = Path(work) / "decomp.lock"
            with patch.object(port_import, "LOCK", lock):
                lock.write_text("commit = abc\n")
                self.assertEqual(port_import.upstream_repository(), "https://github.com/gustavocanepa/gt4-decomp")
                lock.write_text("repository = https://example.com/fork.git\ncommit = abc\n")
                self.assertEqual(port_import.upstream_repository(), "https://example.com/fork.git")
                self.assertEqual(port_import.pinned_commit(), "abc")

    def test_graphics_register_forwarding(self):
        for name in ("pglDepthMask", "pgluTriangleStrip3fv"):
            code = f"void {name}();\nvoid draw(int mode) {{ {name}(); }}\n"
            self.assertIn(f"{name}(mode)", port_import.fix_passthrough(code, {}))

    def test_no_arguments_for_color_getter(self):
        code = "unsigned pglGetColor1ui();\nunsigned draw(int mode) { return pglGetColor1ui(); }\n"
        self.assertEqual(port_import.fix_passthrough(code, {}), code)
