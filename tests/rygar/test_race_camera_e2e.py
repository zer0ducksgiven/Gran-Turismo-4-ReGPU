"""The driving camera survives a licence retry (report 187)."""
import tempfile
import unittest
from pathlib import Path

from career import Career, gt4_auto, gtmode, saved


class TestRaceCamera(unittest.TestCase):
    def retry(self, name, card, mods=False, export=None, credits=None, opens=None):
        """The journey; `opens`: the view its first race must open in, from the card."""
        env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(gtmode.ROOT / "docs/sample-mod") if mods else None}
        s = Career.start(name, "ztune_specii" if mods else "original", card=card,
                         ini=("rygar = true" if mods else "rygar = false",), env=env)
        failed = True
        try:
            s.boot_to_map()
            self.assertEqual(bool(s.logged("events: Longer Sundays/sunday_")), mods)
            if credits is not None:
                self.assertEqual(s.credits(), credits)
            s.open_map_icon("License", "LicenseRoot")
            s.press("cross", settle=1.5)
            s.press("cross", settle=2)
            s.wait_page("LicenseRoot", focus="Start")
            s.press("cross", settle=3)
            s.c.set_speed(1)

            def view():
                return int(s.logged("pad: race view ")[-1].split()[-1])

            if opens is not None:
                self.assertEqual(view(), opens, s.logged("pad: race view"))
                self.assertEqual(bool(s.logged("cockpit dashboard: wheel")), mods)
            if opens == 1:  # in the cockpit, as the card was saved
                failed = False
                return credits
            for _ in range(6):
                if view() == 1:
                    break
                s.press("select", settle=.5)
            self.assertEqual(view(), 1)
            if mods:
                s.press("select", settle=.8)  # bonnet and cockpit both report view 1
                self.assertTrue(s.logged("cockpit dashboard: wheel"))
            starts = len(s.logged("event: race: starts"))
            s.press("start", settle=.8)
            s.press("down")
            s.c.set_speed(s.speed)
            s.press("cross", settle=4)
            self.assertGreater(len(s.logged("event: race: starts")), starts)
            self.assertIn("look: camera kind 1", s.logged("look: camera kind")[-1])
            self.assertEqual(view(), 1, s.logged("pad: race view"))
            if mods:
                # Exit B-1 and load a different car in B-2.
                s.c.set_speed(1)
                s.press("start", settle=.8)
                s.press("down")
                s.press("down")
                s.c.set_speed(s.speed)
                s.press("cross", settle=2)
                s.press("triangle", settle=2)
                s.wait_page("LicenseDetailRoot")
                s.press("right")
                s.press("cross", settle=2)
                s.wait_page("LicenseRoot", focus="Start")
                s.press("cross", settle=3)
                self.assertIn("usl0b0002", s.logged("event: race: loading")[-1])
                self.assertEqual(view(), 1)
                s.c.set_speed(1)
                s.press("select")
                self.assertEqual(view(), 0)  # from cockpit to bumper
                # Select cockpit again before the purchase saves the game.
                for _ in range(4):
                    s.press("select")
                s.press("start", settle=.8)
                s.press("down")
                s.press("down")
                s.c.set_speed(s.speed)
                s.press("cross", settle=2)
                s.back_to_map()
                s.buy_used_car(first_row=2)
                s.back_to_map()
                s.look(3)
                s.save_card(export)
                credits = s.credits()
            failed = False
            return credits
        finally:
            s.close(failed)

    def test_mods_then_removed(self):
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II image")
        with tempfile.TemporaryDirectory() as tmp:
            card = Path(tmp) / "card"
            credits = self.retry("camera_mods", None, mods=True, export=card)
            self.retry("camera_again", card, mods=True, credits=credits, opens=1)
            self.retry("camera_removed", card, credits=credits, opens=0)

    def test_original(self):
        self.retry("camera_original", saved())


if __name__ == "__main__":
    unittest.main()
