"""GT Mode with Rygar Edition on, driven through its menus: tests/regression/gtmode.py's session on this folder's launcher
(two games at once at most) and a memory card with a car on it, made once."""
import os
import shutil
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "regression"))
import common  # noqa: E402
import gt4_auto  # noqa: E402
import gtmode  # noqa: E402

gtmode.ARTIFACTS = common.ROOT / "build" / "rygar"
CARD = common.ROOT / "build" / "rygar_card"  # git-ignored; delete it to have it made again


class Career(gtmode.GTModeSession):
    @classmethod
    def start(cls, name, variant="ztune", ini=("rygar = true",), card=True, hz=60, env=None, speed=3.0, autodrive=True, **more):
        inst = common.launch(hidden=True, speed=speed, movie_cut=1.0, autodrive=autodrive, clock_seed=4, physics_hz=hz,
                             memcard_template=saved() if card is True else card, ini_extra=[*gtmode.variant_ini(variant), *ini],
                             extra_env={"GT4_SPECII_IMAGE": None, **(env or {})}, keep_dir=True, startup_timeout=120.0, **more)
        return cls(inst, name, dwell=1.0)

    def rygar(self):
        return self.c.get_race_state().get("rygar", {})

    def logged(self, what="rygar"):
        return [line for line in self.game_log() if what in line]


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
        s.save_card(CARD.with_name("rygar_card_new"))
        shutil.rmtree(CARD, ignore_errors=True)
        os.replace(CARD.with_name("rygar_card_new"), CARD)
        failed = False
    finally:
        s.close(failed)
    return CARD
