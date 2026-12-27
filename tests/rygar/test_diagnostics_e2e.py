"""Session diagnostics must reflect the running game, including a card with its mod removed."""
import unittest

import common
from career import Career, gone_wrong, gt4_auto, gtmode


class TestReportDiagnostics(unittest.TestCase):
    def test_gameplay_log_matches(self):
        option = "[   0.0038] diagnostics: rygar_option payout=1.5"
        payment = "[  42.0000] rygar: payout 600"
        lines = [option, payment]
        self.assertEqual(common.matching_logs(lines, "rygar"), [payment])
        self.assertEqual(common.matching_logs(lines, "payout"), [payment])
        self.assertEqual(common.matching_logs(lines, "diagnostics: rygar_option"), [option])

    def test_renderer_overrides(self):
        inst = common.race(ini=("rygar = false", "vspec = false", "old_renderer = true", "msaa = 4",
                             "frame_interpolation = true"), hz=360)
        with inst:
            common.ready(inst.client)
            log = inst.log_path.read_text(errors="replace")
            self.assertRegex(log, r"diagnostics: requested .*msaa=4 ")
            self.assertRegex(log, r"diagnostics: resolved .*msaa=0 ")
            self.assertIn("interpolation_allowed=0 uncapped_physics=1", log)
            self.assertIn("diagnostics: rygar_active=0", log)

    @unittest.skipUnless(gtmode.specii_image(), "needs the Spec II image")
    def test_card_after_removing_mods(self):
        mods = gt4_auto.to_wine_path(common.ROOT / "docs" / "sample-mod")
        s = Career.start("ReportWithMods", "ztune_specii", ini=("rygar = true", "rygar_off = qualifying"),
                         env={"GT4_MODS_DIR": mods})
        try:
            s.boot_to_map()
            self.assertTrue(s.logged("diagnostics: specii_files="))
            self.assertTrue(s.logged("diagnostics: rygar_active=1"))
            self.assertTrue(s.logged("diagnostics: ztune_active=1"))
            self.assertTrue(s.logged("diagnostics: mods=1 "))
            credits = s.credits()
            card = s.save_card(s.artifacts / "diagnostic-card")
        finally:
            s.close(gone_wrong(self))
        s = Career.start("ReportAfterRemoval", "original", ini=("rygar = false", "vspec = false"), card=card,
                         env={"GT4_MODS_DIR": None})
        try:
            s.boot_to_map()
            self.assertEqual(credits, s.credits())
            self.assertTrue(s.logged("diagnostics: mods=0 "))
            self.assertFalse(s.logged("diagnostics: specii_files="))
            self.assertTrue(s.logged("diagnostics: rygar_active=0"))
            self.assertTrue(s.logged("diagnostics: ztune_active=0"))
            self.assertTrue(s.logged("diagnostics: card_error=0 retail_data=1 retail_garage=1"))
            self.assertTrue(s.logged("diagnostics: read_kind=2"))
        finally:
            s.close(gone_wrong(self))


if __name__ == "__main__":
    unittest.main()
