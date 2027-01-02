"""Drives GT Mode like a player for the regression tests (tests/regression/README.md).

A GTModeSession wraps one gt4pc.exe (tools/gt4_auto.py GT4Instance) and moves through the menus with the
pad, the way a player does: it reads the live widget tree (get_ui_state) to know which screen is up and
which widget has the focus, presses one button, and waits for the screen to answer. Nothing is jumped to
directly, so a crash or hang anywhere on the way fails the test.

Screens are told apart by the page the game last opened (`last_page`, e.g. UsedCarRoot) and by widget
names (HSymID names: the map's icons are BeginnerHall, UsedCarAsia, ...; dialog buttons OK, Yes, Buy).
"""
from __future__ import annotations

import os
import re
import shutil
import struct
import sys
import time
from pathlib import Path
from typing import Any, Callable, Dict, List, Optional, Sequence

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto  # noqa: E402
import gt4_env  # noqa: E402

# Where each scenario leaves its screenshots and, on a failure, its diagnostics (git-ignored).
ARTIFACTS = ROOT / "build" / "regression"

# The GT Mode map's icons (a few; the map has more). Seeing them means the map is up.
MAP_ICONS = ("BeginnerHall", "UsedCarAsia", "Home")
# The title screen's menu (Arcade Mode / Gran Turismo Mode / Replay Theater).
TITLE_ITEMS = ("Arcade", "GTmode", "ReplayTheater")
# Dialog buttons that move a new game on (create the game data, confirmations, notices).
CONFIRM_BUTTONS = ("Yes", "OK")


class GameCrashed(AssertionError):
    """gt4pc.exe exited while a scenario was running."""


# --------------------------------------------------------------------------------------------- variants

def specii_image() -> Optional[Path]:
    """The Spec II 1.10 disc image, or None (tools/gt4_env.py says where it is looked for)."""
    return gt4_env.specii()[0]


def variant_ini(variant: str) -> List[str]:
    """gt4.ini lines for a game variant: original, ztune (Z-tune) or ztune_specii (with Spec II's content)."""
    if variant == "original":
        return ["vspec = false"]
    if variant == "ztune":
        return ["vspec = true", "specii_image ="]
    if variant == "ztune_specii":
        img = specii_image()
        if img is None:
            raise FileNotFoundError("no Spec II 1.10 image: " + gt4_env.specii()[1])
        return ["vspec = true", f"specii_image = {gt4_auto.to_wine_path(img)}"]
    raise ValueError(f"unknown variant {variant!r}")


# --------------------------------------------------------------------------------------------- session

# How many times real time the menus and the races run. The waits below are the game's time, not the clock's on the
# wall: a slower computer, or another speed, only makes them longer or shorter to sit through.
SPEED = float(os.environ.get("GT4_TEST_SPEED", "12"))


class GTModeSession:
    """One running game, driven through GT Mode's menus."""

    PACE = 3.0  # game seconds in a second of `settle`, `look` and `wait` (the speed they were written at)

    def __init__(self, inst: gt4_auto.GT4Instance, name: str, dwell: float = 2.5):
        self.inst = inst
        self.c = inst.client
        self.name = name
        self.speed = SPEED
        # How long to look at a screen before acting on it, as a player would. Some crashes only come after
        # a screen has been up a moment (an event's info dialog crashed the automated game ~2 s in).
        self.dwell = dwell
        self.artifacts = ARTIFACTS / name
        shutil.rmtree(self.artifacts, ignore_errors=True)
        self.artifacts.mkdir(parents=True, exist_ok=True)
        self.steps: List[str] = []
        self.info_dialog_widgets: set = set()

    @classmethod
    def launch(cls, name: str, variant: str, memcard: Optional[Path] = None, mods: Optional[Path] = None, ini: Sequence[str] = (),
               movie_cut: float = 1.0, **kw: Any) -> "GTModeSession":
        """mods: a folder of mods to play with (the game keeps mods_known beside it). ini: more lines of gt4.ini.
        movie_cut: MB of a film to play (of 1 the page waits for a button; of 8 it ends, as a whole one does)."""
        inst = gt4_auto.GT4Instance.launch(
            hidden=True,
            speed=SPEED,          # a scenario takes a minute, not ten
            movie_cut=movie_cut,
            autodrive=True,       # GT4_AUTODRIVE: the B-spec driver drives the player's car in races
            clock_seed=4,
            memcard_template=memcard,
            ini_extra=[*variant_ini(variant), *ini],
            # The game reads GT4_SPECII_IMAGE too (src/main.cpp): only the Spec II variant may see it.
            extra_env={"GT4_SPECII_IMAGE": None, **({"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)} if mods else {})},
            keep_dir=True,        # removed in close() unless the scenario failed
            startup_timeout=120.0,
            **kw,
        )
        return cls(inst, name)

    # ----------------------------------------------------------------------------------------- reading

    def log(self, msg: str) -> None:
        self.steps.append(msg)
        if os.environ.get("GT4_REGRESSION_VERBOSE"):
            print(f"  [{self.name}] {msg}", flush=True)

    def alive(self) -> None:
        if self.inst.proc.poll() is not None:
            raise GameCrashed(f"gt4pc.exe exited (code {self.inst.proc.returncode}) after: {self.steps[-3:]}\n"
                              + self.crash_report())

    def crash_report(self) -> str:
        try:
            lines = self.inst.log_path.read_text(errors="replace").splitlines()
        except OSError:
            return "(no gt4.log)"
        crash = [l for l in lines if " crash: " in l and ("code " in l or "reading" in l or "frame" in l)]
        events = [l for l in lines if " event: " in l][-12:]
        return "\n".join(["gt4.log, the last screens:"] + events + ["gt4.log, the crash:"] + crash[:14])

    def ui(self) -> Dict[str, Any]:
        self.alive()
        try:
            return self.c.get_ui_state()
        except (OSError, gt4_auto.GT4AutoError):
            self.alive()
            raise

    @staticmethod
    def page(ui: Dict[str, Any]) -> str:
        return str(ui.get("last_page") or "")

    @staticmethod
    def focus(ui: Dict[str, Any]) -> Optional[str]:
        """The focused widget on top: a dialog's button over the page under it (drawn after it)."""
        focused = [w for w in ui.get("widgets", []) if w.get("focused") and w.get("visible") and w.get("text")]
        return str(focused[-1]["text"]) if focused else None

    @staticmethod
    def widget(ui: Dict[str, Any], name: str) -> Optional[Dict[str, Any]]:
        return next((w for w in ui.get("widgets", []) if w.get("text") == name and w.get("visible")), None)

    def on_map(self, ui: Dict[str, Any]) -> bool:
        """The map is up and takes the keys: the focus is on one of its icons (not on a menu or dialog over
        it). Closing a page over the map logs no new page, so this goes by the widgets, not `last_page`."""
        hall = self.widget(ui, "BeginnerHall")
        if hall is None or not all(self.widget(ui, n) for n in MAP_ICONS):
            return False
        focused = [w for w in ui.get("widgets", []) if w.get("focused") and w.get("visible")]
        return bool(focused) and focused[-1].get("parent") == hall.get("parent")

    def wait_for(self, pred: Callable[[Dict[str, Any]], Any], desc: str, timeout: float = 30.0) -> Dict[str, Any]:
        deadline = time.monotonic() + timeout
        ui: Dict[str, Any] = {}
        while time.monotonic() < deadline:
            ui = self.ui()
            if pred(ui):
                return ui
            time.sleep(0.05)
        raise AssertionError(f"timed out after {timeout:.0f}s waiting for {desc}; on page {self.page(ui)!r}, "
                             f"focus {self.focus(ui)!r}; steps: {self.steps[-5:]}")

    def wait_page(self, page: str, timeout: float = 30.0, focus: Optional[str] = None) -> Dict[str, Any]:
        desc = page + (f" with {focus} focused" if focus else "")
        self.wait_for(lambda ui: self.page(ui) == page and (focus is None or self.focus(ui) == focus), desc, timeout)
        self.wait(0.3)  # (a page takes no keys while it opens, and it may have opened only now)
        return self.ui()

    def dead_answers(self) -> List[str]:
        """What the scripts' lookup cache (D_0061A148) still answers for widgets and other modules whose memory is free
        again. The next one to get that memory would answer with it: a wheel ran a maker's script that way (issue 122).
        (One that is gone but still weakly referred to keeps its memory, and its answers go with it.)"""
        def left() -> set:
            self.alive()
            cache = self.c.read_mem(0x0061A148 + 0x30, 2048 * 12)  # module, name, value
            found = set()
            for module, name, value in struct.iter_unpack("<3I", cache):
                if module:
                    state = self.c.read_mem(module, 0x2C)
                    users, weak = struct.unpack_from("<i", state, 0)[0], struct.unpack_from("<i", state, 0x28)[0]
                    if users <= 0 and weak <= 0:
                        found.add(f"{module:08X}: name {name}, value {value:08X}")
            return found
        first = left()  # (the game goes on between the reads: what is there twice was really left)
        return sorted(first & left()) if first else []

    # ----------------------------------------------------------------------------------------- acting

    def wait(self, seconds: float) -> None:
        """Lets the game's own clock run on by this much (times PACE; a test that has slowed the game down waits by the
        speed it set)."""
        now = self.c.status()
        seconds *= min(self.PACE, now["speed"] or self.speed)
        until, limit = now["game_seconds"] + seconds, time.monotonic() + max(10.0, seconds * 2)
        while (left := until - self.c.status()["game_seconds"]) > 0 and time.monotonic() < limit:
            time.sleep(min(max(left / self.speed, 0.005), 0.25))

    def press(self, button: str, settle: float = 0.5) -> None:
        self.alive()
        self.log(f"press {button}")
        self.c.tap(button, duration=0.08, wait=True)
        self.wait(settle)

    def look(self, seconds: Optional[float] = None) -> None:
        """Stay on the screen a moment, as a player reading it would."""
        self.wait(self.dwell if seconds is None else seconds)
        self.alive()

    def move_focus_to(self, name: str, max_steps: int = 30) -> None:
        """Moves the focus with the d-pad to the widget `name` on screen (the map's icons, a menu's items)."""
        self.log(f"move focus to {name}")
        for _ in range(max_steps):
            ui = self.ui()
            cur_name = self.focus(ui)
            if cur_name == name:
                return
            target = self.widget(ui, name)
            cur = next((w for w in reversed(ui.get("widgets", [])) if w.get("focused") and w.get("visible")), None)
            if target is None or cur is None:
                raise AssertionError(f"{name} not on screen (page {self.page(ui)}, focus {cur_name})")
            dx = (target["x"] + target["w"] / 2) - (cur["x"] + cur["w"] / 2)
            dy = (target["y"] + target["h"] / 2) - (cur["y"] + cur["h"] / 2)
            if abs(dx) >= abs(dy):
                self.press("right" if dx > 0 else "left", settle=0.35)
            else:
                self.press("down" if dy > 0 else "up", settle=0.35)
        raise AssertionError(f"could not move the focus to {name}; it stays on {self.focus(self.ui())}")

    def screenshot(self, label: str) -> Path:
        path = self.artifacts / f"{len(list(self.artifacts.glob('*.png'))):02d}_{label}.png"
        try:
            self.c.screenshot(path)
        except Exception as exc:  # a screenshot is evidence, not a step: never fail on it
            self.log(f"screenshot {label} failed: {exc}")
        return path

    def events(self) -> List[str]:
        return [f"{e['tag']}: {e['text']}" for e in self.c.get_events().get("events", [])]

    # ----------------------------------------------------------------------------------------- GT Mode

    def boot_to_map(self, timeout: float = 150.0, title: bool = False) -> None:
        """From the start of the game to GT Mode's map: past the intro and the title screen and, on a card
        without GT4's game data, through creating it (the dialogs and the driver's name).
        title: only to the title screen, which a card that has been in GT Mode goes past."""
        self.log("boot to the title screen" if title else "boot to the GT Mode map")
        deadline = time.monotonic() + timeout
        typed_name = False
        while time.monotonic() < deadline:
            ui = self.ui()
            page, f = self.page(ui), self.focus(ui)
            if self.on_map(ui):
                self.log("on the GT Mode map")
                self.screenshot("map")
                self.look(1.0)  # (it is on screen a moment before it listens)
                return
            if page in ("MovieRoot", "LoadRoot") and f == "MovieRoot":
                self.press("cross")
            elif f in TITLE_ITEMS and title:
                return
            elif f in TITLE_ITEMS:
                # Act at once: left alone, the title screen starts its demo race.
                if f != "GTmode":
                    self.move_focus_to("GTmode")
                self.press("cross", settle=1.5)
            elif page == "EntryRoot" or (f or "").startswith("key_"):
                # The driver's name: one letter, then Enter (left of Enter is the L key).
                if not typed_name:
                    if f == "key_enter":
                        self.press("left", settle=0.3)
                    else:
                        self.press("cross", settle=0.3)
                        typed_name = True
                elif f != "key_enter":
                    self.press("right", settle=0.3)
                else:
                    self.press("cross", settle=1.0)
            elif f in CONFIRM_BUTTONS:
                self.press("cross", settle=1.2)
                typed_name = False  # (the keyboard again after this: the letter was lost, and it asked for a name)
            elif page == "HomeRoot":  # a game saved at Home starts there
                self.press("triangle", settle=1.5)
            else:
                self.wait(0.4)
        ui = self.ui()
        raise AssertionError(f"never reached the GT Mode map (page {self.page(ui)}, focus {self.focus(ui)})")

    def back_to_map(self, timeout: float = 30.0, max_presses: int = 6) -> None:
        """Triangle until the map is up."""
        for _ in range(max_presses):
            ui = self.ui()
            if self.on_map(ui):
                return
            self.press("triangle", settle=1.5)
        self.wait_for(self.on_map, "the GT Mode map", timeout)

    def open_map_icon(self, icon: str, page: str) -> None:
        self.wait_for(self.on_map, "the GT Mode map")
        self.move_focus_to(icon)
        self.press("cross", settle=1.0)
        self.wait_page(page)
        self.look()

    def buy_used_car(self, lot: str = "UsedCarAsia", first_row: int = 0, rows: int = 10) -> int:
        """Buys the first car the player can afford in a used car lot, from row `first_row` down, and gets in
        it. Returns the row bought. Rows sold out or too dear are passed over."""
        self.log(f"buy a used car at {lot}")
        self.open_map_icon(lot, "UsedCarRoot")
        self.screenshot("used_car_lot")
        for _ in range(first_row):
            self.press("down", settle=0.4)
        for row in range(first_row, first_row + rows):
            self.press("cross", settle=1.0)
            try:
                self.wait_page("BuyCarRoot", timeout=4.0, focus="Buy")
            except AssertionError:
                # A sold-out car (one bought before) does not open.
                self.log(f"row {row}: sold out")
                self.press("down", settle=0.4)
                continue
            self.look(1.0)
            self.press("cross", settle=1.0)
            self.wait_page("BuyCarDialog", focus="Cancel")
            self.press("right", settle=0.6)
            if self.focus(self.ui()) != "Buy":
                # Not enough credits: the dialog's Buy cannot take the focus.
                self.log(f"row {row}: too dear")
                # Cancel, back to the car's page and to the list. Closing the dialog opens no new page, so
                # these wait on the focus: the car's Buy, then a row of the list (Item, Item0, Item1, ...).
                self.press("cross", settle=1.0)
                self.wait_for(lambda ui: self.focus(ui) == "Buy", "the car's page again")
                self.press("triangle", settle=1.0)
                self.wait_for(lambda ui: (self.focus(ui) or "").startswith("Item"), "the used car list again")
                self.press("down", settle=0.4)
                continue
            self.screenshot("buy_car")
            self.press("cross", settle=2.0)
            # "Get in this car now?" Yes, then "Purchase complete" OK.
            self.wait_page("GetCarRoot", focus="Yes", timeout=20.0)
            self.press("cross", settle=2.0)
            self.wait_page("GetCarRoot", focus="OK", timeout=20.0)
            self.screenshot("car_bought")
            self.press("cross", settle=1.5)
            self.wait_page("UsedCarRoot", timeout=20.0)
            self.log(f"bought the car in row {row}")
            return row
        raise AssertionError(f"could not buy any of rows {first_row}..{first_row + rows - 1} at {lot}")

    def open_quick_menu(self) -> bool:
        """Select on the map: Z-tune's Quick Menu (page QuickMenu, its Home focused). Returns False when no
        menu came (the original game has none), after checking the map still takes the keys."""
        self.log("open the Quick Menu")
        self.wait_for(self.on_map, "the GT Mode map")
        self.press("select", settle=1.5)
        try:
            self.wait_page("QuickMenu", focus="Home", timeout=6.0)
        except AssertionError:
            self.wait_for(self.on_map, "the GT Mode map after Select", timeout=5.0)
            return False
        self.look()
        self.screenshot("quick_menu")
        return True

    def close_quick_menu(self) -> None:
        self.press("select", settle=1.5)
        self.wait_for(self.on_map, "the GT Mode map after closing the Quick Menu")

    def quick_menu_dealer(self) -> str:
        """The Quick Menu's Dealer button. Without a car: "Please get in a car." (a dialog, OK, back on the
        menu); returns "no car". With one: its maker's dealer (DealerRoot); returns "dealer"."""
        self.move_focus_to("Dealer")
        self.press("cross", settle=2.0)
        ui = self.wait_for(lambda ui: self.page(ui) == "DealerRoot" or self.focus(ui) == "OK",
                           "the maker's dealer or the dialog", timeout=30.0)
        if self.page(ui) == "DealerRoot":
            self.look()
            self.screenshot("dealer")
            return "dealer"
        self.look()
        self.screenshot("please_get_in_a_car")
        self.press("cross", settle=1.0)
        self.wait_for(lambda ui: self.focus(ui) == "Dealer", "the Quick Menu again")
        return "no car"

    def visit_used_car_lot(self, lot: str) -> None:
        """A used car lot and its first car's page (its price and mileage), then back to the map."""
        self.log(f"visit {lot}")
        self.open_map_icon(lot, "UsedCarRoot")
        self.screenshot(lot)
        self.press("cross", settle=1.5)
        self.wait_page("BuyCarRoot", focus="Buy", timeout=20.0)
        self.look()
        self.screenshot(lot + "_car")
        self.press("triangle", settle=1.0)
        self.wait_for(lambda ui: (self.focus(ui) or "").startswith("Item"), "the used car list again")
        self.back_to_map()

    def enter_sunday_cup(self) -> None:
        """Beginner Hall, Sunday Cup (the hall's first event), its first race, Entry: to the race's own menu."""
        self.log("enter the Sunday Cup")
        self.open_map_icon("BeginnerHall", "EventHallRoot")
        ui = self.ui()
        # The hall opens on its first event, the Sunday Cup (its widget is EventItem; the rest EventItem0...).
        self.assertEqual_(self.focus(ui), "EventItem", "the Beginner Hall's first event (Sunday Cup) focused")
        self.screenshot("beginner_hall")
        self.press("cross", settle=1.0)
        ui = self.wait_page("EventInfoDialog", focus="OK")   # the regulations and prizes
        self.info_dialog_widgets = {w["text"] for w in ui.get("widgets", []) if w.get("visible") and w.get("text")}
        self.look()
        self.screenshot("sunday_cup_info")
        self.press("cross", settle=1.5)
        self.wait_page("EventCourseRoot", focus="CourseItem")  # the cup's races; the first is focused
        self.look()
        self.press("cross", settle=1.5)
        self.wait_page("EventCourseRoot", focus="ModeItem")    # Entry (A-spec) / Preview
        self.look(1.0)
        self.screenshot("race_entry")
        self.press("cross", settle=2.0)
        self.wait_page("RaceEventRoot", focus="Start", timeout=60.0)
        self.look(1.0)

    def run_race(self, fast: float = 16.0, timeout: float = 240.0, win: bool = False) -> Dict[str, Any]:
        """Start on the race menu, let the B-spec driver finish it (fast-forwarded), on to the prize screen.
        Returns the player's car's last telemetry, with `total_laps` and `pages` (the screens after the race).

        win: the opponents are held on the grid (brakes on, through the automation's car control), so the
        player wins: some screens after a race only come with a win (a prize car, a trophy)."""
        self.log("start the race" + (" (to win it)" if win else ""))
        self.press("cross", settle=1.0)
        st = self.c.wait_for_race(timeout=90.0, min_cars=2)
        self.log(f"racing: {st.get('car_count')} cars, {st.get('total_laps')} laps on {st.get('course_code')}")
        if win:
            for car in range(1, int(st.get("car_count") or 0)):
                self.c.set_car_control(car=car, throttle=0.0, brake=1.0, steer=0.0)
        self.c.set_speed(fast)
        total_laps = int(st.get("total_laps") or 0)
        last_car: Dict[str, Any] = {}
        pages: List[str] = []
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            self.alive()
            st = self.c.get_race_state()
            # (Once over the line it stays at that: the replay after the race is a race too, and starts from lap 1.)
            if st.get("in_race") and st.get("cars") and not last_car.get("lap", 0) > total_laps:
                last_car = st["cars"][0]
            page = self.page(self.ui())
            if not pages or pages[-1] != page:
                pages.append(page)
            if page == "PrizeRoot":
                break
            time.sleep(0.1)
        else:
            self.screenshot("stuck_after_race")
            raise AssertionError(f"the race never reached the prize screen in {timeout:.0f}s: stuck on page "
                                 f"{pages[-1] if pages else '?'} (pages {pages}; player car {last_car})")
        if win:
            self.c.clear_inputs()
        self.c.set_speed(self.speed)
        last_car["total_laps"] = total_laps
        last_car["pages"] = pages
        return last_car

    def prize_screen(self, timeout: float = 60.0) -> Path:
        """The prize screen, loaded: its OK focused. Left on the loading screen (0.9.2: with Z-tune the page
        could not get memory for its model after a win), this fails with the game heap's state."""
        try:
            self.wait_page("PrizeRoot", focus="OK", timeout=timeout)
        except AssertionError:
            self.screenshot("prize_not_loaded")
            heap = [l for l in self.game_log() if "game heap:" in l][-1:]
            raise AssertionError(f"the prize screen never finished loading in {timeout:.0f}s (the loading "
                                 f"screen stays up); {heap[0].strip() if heap else 'no game heap line in gt4.log'}")
        self.look()
        return self.screenshot("prize")

    def leave_event_to_map(self) -> None:
        """Prize screen OK (and any screen a win brings after it, such as a prize car: OK / Yes), the
        after-race menu's Exit, then back out of the Sunday Cup to the map."""
        self.log("leave the event")
        self.press("cross", settle=1.5)
        deadline = time.monotonic() + 60.0
        while True:
            ui = self.ui()
            if self.page(ui) == "AfterRoot" and self.widget(ui, "Exit"):
                break
            if time.monotonic() > deadline:
                raise AssertionError(f"never reached the after-race menu (page {self.page(ui)}, focus {self.focus(ui)})")
            if self.focus(ui) in CONFIRM_BUTTONS and self.page(ui) != "PrizeRoot":
                self.screenshot("after_prize_" + self.page(ui))
                self.press("cross", settle=1.5)
            else:
                self.wait(0.4)
        self.look(1.0)
        self.move_focus_to("Exit")
        self.press("cross", settle=2.0)
        self.wait_page("EventCourseRoot", timeout=60.0)
        self.look(1.0)
        self.back_to_map()
        self.look()
        self.screenshot("back_on_map")

    # ----------------------------------------------------------------------------------------- end

    @staticmethod
    def assertEqual_(got: Any, want: Any, what: str) -> None:
        if got != want:
            raise AssertionError(f"{what}: expected {want!r}, got {got!r}")

    def game_log(self) -> List[str]:
        try:
            return self.inst.log_path.read_text(errors="replace").splitlines()
        except OSError:
            return []

    def save_card(self, dest: Path) -> Path:
        """Copies the memory card as it stands (GT4 saves after a purchase or a race) to `dest`."""
        shutil.rmtree(dest, ignore_errors=True)
        shutil.copytree(self.inst.work_dir / "memcard", dest)
        return dest

    def close(self, failed: bool = False) -> None:
        if failed:
            try:
                self.screenshot("failure")
                self.inst.dump_diagnostics(self.artifacts / "diagnostics.json")
                (self.artifacts / "steps.txt").write_text("\n".join(self.steps) + "\n", encoding="utf-8")
                if self.inst.log_path.is_file():
                    shutil.copy2(self.inst.log_path, self.artifacts / "gt4.log")
            except Exception:
                pass
        self.inst.keep_dir = False
        self.inst.close()


# --------------------------------------------------------------------------------------------- shared

_existing_card: Optional[Path] = None


def existing_save_card() -> Path:
    """A memory card with GT Mode already under way, for the 'existing save' scenarios.

    GT4_REGRESSION_SAVE=<memory card folder> (the folder holding BASCUS-97328GAMEDATA, e.g. a player's
    memcard/port0) uses that card; it needs room in the garage and credits for a used car. Otherwise the
    card is made once per run (per process: run the files together with `unittest discover`, or with `tools/dev
    test regression`, whose processes share the one it names in GT4_REGRESSION_CARD) by the original
    game: a new game, a used car bought from the third row of the Japanese lot (one of the cheaper ones:
    credits are left for another), and back to the map; GT4 saves after the purchase. Made by the original
    game for every variant, because that is the save players bring to Z-tune.
    """
    global _existing_card
    env = os.environ.get("GT4_REGRESSION_SAVE")
    if env:
        card = Path(env)
        if not (card / "BASCUS-97328GAMEDATA").is_dir():
            raise FileNotFoundError(f"GT4_REGRESSION_SAVE={env}: no BASCUS-97328GAMEDATA folder in it")
        return card
    shared = Path(os.environ.get("GT4_REGRESSION_CARD") or ARTIFACTS / "_existing_save_card")
    if os.environ.get("GT4_REGRESSION_CARD") and shared.is_dir():
        return shared
    if _existing_card is not None:
        return _existing_card
    s = GTModeSession.launch("_make_existing_save", "original")
    failed = True
    try:
        s.boot_to_map()
        s.buy_used_car(first_row=2)
        s.back_to_map()
        s.look(3.0)
        _existing_card = s.save_card(shared)
        failed = False
    finally:
        s.close(failed)
    return _existing_card


def specii_was_read(s: GTModeSession) -> bool:
    """Spec II's content logs what it read from the image at the start."""
    return any("Spec II image: " in line for line in s.game_log())
