"""GT Mode with Rygar Edition on, driven through its menus: tests/regression/gtmode.py's session on this folder's launcher
(two games at once at most) and a memory card with a car on it, made once."""
import atexit
import os
import re
import shutil
import sys
import tempfile
import time
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "regression"))
import common  # noqa: E402
import gt4_auto  # noqa: E402
import gtmode  # noqa: E402

gtmode.ARTIFACTS = common.ROOT / "build" / "rygar"
CARD = common.ROOT / "build" / "rygar_card"  # git-ignored; delete it to have it made again


class Career(gtmode.GTModeSession):
    PACE = 4.0  # (these were written at 4 times real time)

    @classmethod
    def start(cls, name, variant="ztune", ini=("rygar = true",), card=True, hz=60, env=None, speed=gtmode.SPEED, autodrive=True, **more):
        inst = common.launch(hidden=True, speed=speed, movie_cut=1.0, autodrive=autodrive, clock_seed=4, physics_hz=hz,
                             memcard_template=saved() if card is True else card, ini_extra=[*gtmode.variant_ini(variant), *ini],
                             extra_env={"GT4_SPECII_IMAGE": None, **(env or {})}, keep_dir=True, startup_timeout=120.0, **more)
        s = cls(inst, name, dwell=1.0)
        s.speed = speed
        return s

    def rygar(self):
        return self.c.get_race_state().get("rygar", {})

    def words(self, name, inside=None, ui=None):
        """What the text faces called name say on the screen now (inside: the box they are in)."""
        ui = ui or self.ui()
        boxes = {w["addr"] for w in ui["widgets"] if w.get("text") == inside and w.get("visible")}
        return [t["words"].strip() for t in ui["words"] if t["name"] == name and (inside is None or t["parent"] in boxes)]

    def grid(self, ui=None):
        """The rows of the grid on a page before or after a race: (car, time)."""
        ui = ui or self.ui()
        rows = [(self.words("CarName", f"Grid{i}", ui), self.words("Time", f"Grid{i}", ui)) for i in range(1, 7)]
        return [(car[0], time[0] if time else "") for car, time in rows if car]

    def rows(self, ui=None):
        """Those rows with the number each shows (a list longer than six scrolls): (number, car, time)."""
        ui = ui or self.ui()
        return [(int(self.words("GridNumber", f"Grid{i}", ui)[0]), *row) for i, row in enumerate(self.grid(ui), 1)]

    def credits(self):
        """What the player has, as the map and the prize screen show it (which counts up to it)."""
        last, since = None, time.monotonic()
        while time.monotonic() - since < 1.5:
            now = max(int(m.replace(",", "")) for t in self.ui()["words"] for m in re.findall(r"^(?:Cr\.)?(\d{1,3}(?:,\d{3})*)$", t["words"].strip()))
            if now != last:
                last, since = now, time.monotonic()
            time.sleep(0.1)
        return last

    def tip(self):
        """The line at the bottom of the screen."""
        return " ".join(self.words("tip", "ToolTip"))

    def leave_session(self):
        """Out of a race or a session by the pause menu's Exit."""
        self.press("start", settle=0.6)
        self.press("down", settle=0.4)
        self.press("cross", settle=1.0)

    def laps(self, n, timeout=75.0, speed=16.0):
        """The player's car round until it has begun lap n + 1; the state then."""
        st = self.c.wait_for_race(timeout=60, min_cars=2)
        self.c.set_speed(speed)
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            st = self.c.get_race_state()
            if st["cars"][0]["lap"] > n and st["cars"][0]["course_v"] > 20:
                self.c.set_speed(self.speed)
                return st
            time.sleep(0.05)
        raise AssertionError(f"no {n} laps in {timeout:.0f} s: {st['cars'][0]}")

    def logged(self, what="rygar"):
        return [line for line in self.game_log() if what in line]


def gone_wrong(test):
    """Whether this test has failed so far (in a clean-up, unittest's own `success` is the clean-up's)."""
    result = test._outcome and test._outcome.result
    return bool(result) and any(t is test for t, _ in result.failures + result.errors)


def put(new, card):
    """A finished card in its place, unless another test has put one there."""
    if not (card / "BASCUS-97328GAMEDATA").is_dir():
        shutil.rmtree(card, ignore_errors=True)
    try:
        os.replace(new, card)
    except OSError:
        shutil.rmtree(new, ignore_errors=True)


def saved():
    """A card with GT Mode under way, a used car in the garage and the player in it."""
    if (CARD / "BASCUS-97328GAMEDATA").is_dir():
        return CARD
    s = Career.start("_card", "original", ini=(), card=None)
    failed = True
    try:
        s.boot_to_map()
        s.buy_used_car(first_row=2)
        s.back_to_map()
        s.look(3.0)
        new = CARD.with_name(f"rygar_card_new.{os.getpid()}")
        s.save_card(new)
        put(new, CARD)
        failed = False
    finally:
        s.close(failed)
    return CARD


def cheated(name, cheats):
    """That card with these of the port's cheats."""
    card = CARD.with_name(f"rygar_card_{name}")
    if not ((card / "cheats.ini").is_file() and (card / "BASCUS-97328GAMEDATA").is_dir()):
        new = CARD.with_name(f"rygar_card_{name}.{os.getpid()}")  # (another test may be making it too: whole, or not there)
        shutil.copytree(saved(), new)
        (new / "cheats.ini").write_text("[cheats]\n" + "".join(f"{c}=1\n" for c in cheats))
        put(new, card)
    return card


def rich():
    """Every licence held, and money for any car."""
    return cheated("rich", ("infinite_money", "all_licenses"))


def licensed():
    """Every licence held, and the money that is won and spent."""
    return cheated("licensed", ("all_licenses",))


def patches(text):
    """The environment for a game with these data patches (README.md), such as races of one lap."""
    folder = Path(tempfile.mkdtemp(prefix="gt4_rygar_patches."))
    atexit.register(shutil.rmtree, folder, True)
    (folder / "test.ini").write_text(text)
    return {"GT4_PATCHES_DIR": gt4_auto.to_wine_path(folder)}
