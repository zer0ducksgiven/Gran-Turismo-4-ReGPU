"""Z-tune's race and championship shortcuts, the quoted win and the car card after a win."""
import shutil
import tempfile
import unittest
from pathlib import Path

import gtmode


def face_text(session, widget):
    """Read the displayed string. get_ui_state's 'text' is the widget name.
    MTextFace.get_text follows the face's text object and its string (00245240, 002B71D0).
    """
    def pointer(address):
        return int.from_bytes(session.c.read_mem(address, 4), "little")

    text = pointer(widget["addr"] + 0x104)
    data = pointer(text + 12)
    return session.c.read_mem(data, 64).split(b"\0", 1)[0].decode("ascii", "replace")


def builder_state(session):
    widgets = session.ui()["widgets"]
    prize = next(w for w in widgets if w.get("text") == "prize")
    balance = next(w for w in widgets if w.get("text") == "label" and w["x"] == 410 and w["y"] == 19)
    return face_text(session, prize), int(face_text(session, balance).replace(",", ""))


class SynthesizerRegression(unittest.TestCase):
    def play(self, variant, save):
        if variant == "ztune_specii" and not gtmode.specii_image():
            self.skipTest("no Spec II image")
        with tempfile.TemporaryDirectory() as tmp:
            card = Path(tmp)
            if save == "existing":
                shutil.copytree(gtmode.existing_save_card(), card, dirs_exist_ok=True)
            # Known short races, with no tyre change or other required confirmations.
            (card / "synth.ini").write_text("course=mini\nlaps=1\nlevel=3\n")
            (card / "champ").mkdir(exist_ok=True)
            (card / "champ.ini").write_text("slot=1\n")
            (card / "champ/season1.ini").write_text("rounds=2\nround1=mini\nround2=kashiwa\nlaps=1\nlevel=3\ntheme=0\n")
            s = gtmode.GTModeSession.launch(f"synthesizers_{variant}_{save}", variant, memcard=card)
        failed = True
        try:
            s.boot_to_map()
            self.assertEqual(gtmode.specii_was_read(s), variant == "ztune_specii")
            if variant == "original":
                names = {w.get("text") for w in s.ui()["widgets"]}
                self.assertTrue(names.isdisjoint({"Synthesizer", "Championship"}))
            else:
                if save == "new":
                    s.buy_used_car(first_row=2)
                    s.back_to_map()
                    s.look(1.0)
                self.single_race(s)
                self.championship(s)
                if save == "existing":
                    self.finish_season(s)
                self.assertFalse(any("event: page: EventCourseRoot" in line for line in s.game_log()))
            failed = False
        finally:
            s.close(failed)

    def single_race(self, s):
        s.open_map_icon("Synthesizer", "SynthMenu")
        s.wait_page("SynthMenu", focus="Start")
        prize, before = builder_state(s)
        self.assertRegex(prize, r"^1st place: Cr\. [\d,]+$")
        win = int(prize.split()[-1].replace(",", ""))
        s.screenshot("quoted_win")
        s.press("cross")
        s.wait_page("RaceEventRoot", focus="Start", timeout=60)
        s.look(1.0)
        # The last telemetry may be from the replay. Check the credited amount on return.
        s.run_race(win=True)
        s.prize_screen()
        s.press("cross", settle=1.5)
        s.wait_page("AfterRoot")
        s.move_focus_to("Exit")
        s.press("cross")
        ui = s.wait_page("SynthMenu", focus="Start", timeout=60)
        s.look(1.0)
        s.screenshot("after_win")
        self.assertEqual(builder_state(s)[1] - before, win)
        name = next(w for w in ui["widgets"] if w.get("text") == "cname")
        xp = next(w for w in ui["widgets"] if w.get("text") == "xpgot")
        self.assertTrue(face_text(s, xp).strip())
        self.assertLess(name["x"] + name["w"], xp["x"])
        s.press("left")
        s.press("right")
        self.assertEqual(s.focus(s.ui()), "Random")
        s.press("cross")
        self.assertRegex(builder_state(s)[0], r"^1st place: Cr\. [\d,]+$")
        s.screenshot("random_win")
        s.back_to_map()
        s.look(1.0)

    def championship(self, s):
        s.open_map_icon("Championship", "ChampSeasons")
        s.wait_page("ChampSeasons", focus="Slot1")
        s.press("cross", settle=1.5)
        if s.page(s.ui()) == "ChampSeasons" and s.focus(s.ui()) == "Slot1":
            s.press("cross")
        s.wait_page("ChampMenu", focus="Start")
        s.press("cross")
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
        s.look(1.0)
        s.screenshot("championship")
        s.move_focus_to("Exit")
        s.press("cross")
        s.wait_page("ConfirmDialog", focus="Yes")
        s.press("cross")
        s.wait_page("ChampMenu", focus="Continue", timeout=60)
        s.look(1.0)
        s.screenshot("continue")
        s.press("cross")
        s.wait_page("ChampionshipRoot", focus="Start", timeout=60)

    def finish_season(self, s):
        # The six-car championship trophy used to hang on the loading screen.
        for round_number in (1, 2):
            s.look(1.0)
            s.run_race(win=True)
            s.prize_screen()
            s.press("cross", settle=1.5)
            if round_number == 2:
                # The overall championship has its own trophy after the round's.
                # OK can still have focus from the previous trophy during the count-up.
                s.wait_for(lambda ui: s.focus(ui) == "OK" and any(
                    w.get("text") == "Prize" and face_text(s, w) == "C.--" for w in ui["widgets"]
                ), "championship bonus credited", timeout=60)
                s.look(1.0)
                s.screenshot("season_trophy")
                s.press("cross", settle=1.5)
            s.wait_page("AfterRoot", focus="Replay")
            s.look(1.0)
            s.move_focus_to("Exit")
            s.press("cross")
            if round_number == 1:
                s.wait_page("ConfirmDialog", focus="Yes")
                s.press("cross")
                s.wait_page("ChampMenu", focus="Continue", timeout=60)
                s.look(1.0)
                s.press("cross")
                s.wait_page("ChampionshipRoot", focus="Start", timeout=60)
                race = next(line for line in reversed(s.game_log()) if "event: race: loading:" in line)
                self.assertIn("am_zzcb02x_0202", race)
        s.wait_page("PresentRoot", focus="OK", timeout=60)
        # OK gets focus before the prize car reveal accepts input.
        s.look(4.0)
        s.screenshot("prize_car")
        s.press("cross", settle=1.5)
        if s.page(s.ui()) == "PresentRoot":
            s.press("cross")
        s.wait_page("ChampMenu", focus="Continue", timeout=60)
        s.look(1.0)
        s.screenshot("season_complete")

    def test_original_new_save(self):
        self.play("original", "new")

    def test_original_existing_save(self):
        self.play("original", "existing")

    def test_ztune_new_save(self):
        self.play("ztune", "new")

    def test_ztune_existing_save(self):
        self.play("ztune", "existing")

    def test_ztune_specii_new_save(self):
        self.play("ztune_specii", "new")

    def test_ztune_specii_existing_save(self):
        self.play("ztune_specii", "existing")


if __name__ == "__main__":
    unittest.main(verbosity=2)
