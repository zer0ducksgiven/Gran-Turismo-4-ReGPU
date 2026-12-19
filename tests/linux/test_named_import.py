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


class NativeAliases(unittest.TestCase):
    def setUp(self):
        import port_source

        self.names = port_source
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        symbols = Path(work.name) / "symbol_addrs.txt"
        patcher = patch.object(port_source, "SYMBOLS", symbols)
        patcher.start()
        self.addCleanup(patcher.stop)
        port_source.aliases.cache_clear()
        self.addCleanup(port_source.aliases.cache_clear)
        symbols.write_text(
            "oldName = 0x00100010; // type:func reviewed\n"
            "Widget__assign = 0x00100020; // type:func reviewed source:func_00100020 rule:cast\n"
            "Widget__reset = 0x00100030; // type:func reviewed source:Widget__virtual_2 rule:access\n"
        )

    def test_native_paths(self):
        native = self.names.native_path
        self.assertEqual(native("ui/unit/Widget__assign.cpp"), "ui/unit/func_00100020.cpp")
        self.assertEqual(native("Widget__reset.c"), "Widget__virtual_2.c")
        self.assertEqual(native("ui/unit/oldName.cpp"), "ui/unit/oldName.cpp")

    def test_declarations_calls_and_literals(self):
        text = 'void Widget__assign(HandleCastSource **); Widget__reset(); oldName(); "Widget__assign" Widget__reset2'
        expected = 'void func_00100020(NodeB **); Widget__virtual_2(); oldName(); "Widget__assign" Widget__reset2'
        self.assertEqual(self.names.native_text(text), expected)

    def test_ambiguous_names_rejected(self):
        with self.names.SYMBOLS.open("a") as out:
            out.write("other = 0x00100020; // type:func reviewed source:func_00100020 rule:cast\n")
        with self.assertRaises(ValueError):
            self.names.aliases()

    def test_native_override_wins_after_rename(self):
        root = self.names.SYMBOLS.parent
        source = root / "Widget__assign.cpp"
        source.write_text("void Widget__assign() {}")
        rel = self.names.native_path(source.name)
        overrides = root / "overrides"
        overrides.mkdir()
        (overrides / rel).write_text("void func_00100020() { native(); }")
        with patch.object(port_import, "OVERRIDES", overrides), patch.object(port_import, "OUT", root):
            port_import._import_one((rel, str(source), True))
        self.assertEqual((root / "src" / rel).read_text(), (overrides / rel).read_text())
        self.assertFalse((root / "src" / source.name).exists())
