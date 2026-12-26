#!/usr/bin/env python3
"""Texture-pack fallback when a texture is indexed in textures/ but not bound as a pack picture.

Report 133 (broken textures in GT Mode world map, showrooms and glitched text in menus like Event Synthesizer):
when a texture matches a file in GT4_PACK_DIR (p0.pack >= 0) while PackFor() returns 0 — because texture_packs is off,
a picture is still loading, failed to load, or the pack budget is full — the renderer must draw the game's own texture
(or sharp UI art) instead of entering the shader's Packed() path with stale cut flags.

Tested three ways: without mods, with Z-tune / Rygar Edition / Spec II / an installed mod, and with a save made under
those mods loaded again once the mods are gone.

  python3 tests/rygar/test_texture_pack_e2e.py -v
"""
import re
import shutil
import sys
import tempfile
import unittest
from pathlib import Path

from PIL import Image

sys.path.insert(0, str(Path(__file__).resolve().parent))
import common  # noqa: E402
from career import Career, gone_wrong, gt4_auto, gtmode  # noqa: E402

SAMPLE = common.ROOT / "docs" / "sample-mod" / "Longer Sundays"


def pixel_diff(a_path: Path, b_path: Path):
    """(mean abs channel diff, fraction of pixels with any channel diff > 16) between two screenshots."""
    with Image.open(a_path) as ia, Image.open(b_path) as ib:
        ra, rb = ia.convert("RGB"), ib.convert("RGB")
        if ra.size != rb.size:
            rb = rb.resize(ra.size)
        ba, bb = ra.tobytes(), rb.tobytes()
    total = 0
    changed = 0
    n_px = len(ba) // 3
    for i in range(0, len(ba), 3):
        dr = abs(ba[i] - bb[i])
        dg = abs(ba[i + 1] - bb[i + 1])
        db = abs(ba[i + 2] - bb[i + 2])
        total += dr + dg + db
        if dr > 16 or dg > 16 or db > 16:
            changed += 1
    return total / len(ba), changed / max(n_px, 1)


def magenta_frac(path: Path) -> float:
    """Fraction of pixels strongly tinted bright magenta (R > 200, G < 60, B > 200)."""
    with Image.open(path) as im:
        b = im.convert("RGB").tobytes()
    hits = 0
    for i in range(0, len(b), 3):
        if b[i] > 200 and b[i + 1] < 60 and b[i + 2] > 200:
            hits += 1
    return hits / max(len(b) // 3, 1)


def make_pack(folder: Path, names, valid: bool) -> Path:
    folder.mkdir(parents=True, exist_ok=True)
    if valid:
        # Solid bright magenta with GS opaque alpha (0x80 = 128).
        im = Image.new("RGBA", (32, 32), (255, 0, 255, 128))
        sample = folder / "_sample.png"
        im.save(sample)
        raw = sample.read_bytes()
        sample.unlink()
    else:
        raw = b"not a valid png"
    for n in sorted(names):
        (folder / f"{n}.png").write_bytes(raw)
    return folder


def told_names(session: Career):
    return set(re.findall(r"texname: (\S+)", "\n".join(session.game_log())))


def hall_events(session: Career):
    """Event names listed in the Beginner Hall."""
    seen = []
    session.open_map_icon("BeginnerHall", "EventHallRoot")
    session.look(0.5)
    still = 0
    while still < 3:
        new = [t["words"].strip() for t in session.ui()["words"] if t["words"].strip() and t["words"].strip() not in seen]
        seen += new
        still = 0 if new else still + 1
        session.press("down", settle=0.25)
    session.back_to_map()
    return seen


class PackBase(unittest.TestCase):
    def setUp(self):
        self.tmp = Path(tempfile.mkdtemp(prefix="gt4_pack_fallback."))
        self.addCleanup(shutil.rmtree, self.tmp, True)

    def shoot_map(self, tag, variant, ini, env, card=True, open_synth=False):
        """Boot to the GT Mode world map (and optionally Event Synthesizer), capture screenshots and return (shots, log, names)."""
        s = Career.start(tag, variant, ini=ini, card=card, env=env)
        failed = True
        try:
            s.boot_to_map()
            s.look(1.5)
            shots = {"map": self.tmp / f"{tag}_map.png"}
            s.c.screenshot(str(shots["map"]))
            if open_synth:
                s.open_map_icon("Synthesizer", "SynthMenu")
                s.wait_page("SynthMenu", focus="Start")
                s.look(1.5)
                shots["synth"] = self.tmp / f"{tag}_synth.png"
                s.c.screenshot(str(shots["synth"]))
            log = "\n".join(s.game_log())
            names = told_names(s)
            failed = False
            return shots, log, names
        finally:
            s.close(failed)

    def assert_matches(self, base: Path, got: Path, label: str):
        mean, frac = pixel_diff(base, got)
        print(f"  [{label}] mean_diff={mean:.2f}, changed_frac={frac:.4f}", flush=True)
        # World map has slight icon/cursor animation; broken Packed() UVs corrupt large parts of the frame.
        self.assertLess(mean, 4.0, f"{label}: textures corrupted (mean diff {mean:.2f}, changed {frac:.2%})")
        self.assertLess(frac, 0.05, f"{label}: too many pixels changed ({frac:.2%}, mean diff {mean:.2f})")


class TestPackFallbackNoMods(PackBase):
    """No mods: original GT4 (vspec = false, rygar = false, no mods folder)."""

    def test_no_mods(self):
        empty = self.tmp / "empty"
        base_ini = ("rygar = false", "sharp_ui = true", "texture_packs = false")
        base_shots, _, names = self.shoot_map(
            "pack_nomods_base", "original", base_ini,
            {"GT4_PACK_NAMES": "1", "GT4_PACK_DIR": gt4_auto.to_wine_path(empty)},
        )
        self.assertGreater(len(names), 20, "expected world map textures to be named")

        pack_valid = make_pack(self.tmp / "valid", names, valid=True)
        pack_bad = make_pack(self.tmp / "bad", names, valid=False)

        # 1. texture_packs = false with matching files present in textures/ (exact scenario of report 133).
        off_shots, off_log, _ = self.shoot_map(
            "pack_nomods_off", "original", ("rygar = false", "sharp_ui = true", "texture_packs = false"),
            {"GT4_PACK_DIR": gt4_auto.to_wine_path(pack_valid)},
        )
        self.assertRegex(off_log, r"texture packs: \d+ pictures")
        self.assertNotIn("texture packs: up to", off_log)
        self.assert_matches(base_shots["map"], off_shots["map"], "no_mods texture_packs=false")

        # 2. texture_packs = true with unreadable pack files (PackFor returns 0 after kBad fallback).
        bad_shots, bad_log, _ = self.shoot_map(
            "pack_nomods_bad", "original", ("rygar = false", "sharp_ui = true", "texture_packs = true"),
            {"GT4_PACK_DIR": gt4_auto.to_wine_path(pack_bad)},
        )
        self.assertIn("left out:", bad_log)
        self.assert_matches(base_shots["map"], bad_shots["map"], "no_mods corrupt pack fallback")

        # 3. texture_packs = true with valid magenta replacements: active pack pictures must still apply.
        on_shots, on_log, _ = self.shoot_map(
            "pack_nomods_on", "original", ("rygar = false", "sharp_ui = true", "texture_packs = true"),
            {"GT4_PACK_DIR": gt4_auto.to_wine_path(pack_valid)},
        )
        self.assertIn("texture packs: up to", on_log)
        mean, frac = pixel_diff(base_shots["map"], on_shots["map"])
        mag = magenta_frac(on_shots["map"])
        print(f"  [no_mods texture_packs=true] mean_diff={mean:.2f}, changed_frac={frac:.4f}, magenta={mag:.4f}", flush=True)
        self.assertGreater(mag, 0.10, f"active texture pack did not render (magenta={mag:.4f})")


class TestPackFallbackMods(PackBase):
    """Mods on: Z-tune, Rygar Edition, Spec II image (when present), installed mod, sharp UI + Event Synthesizer."""

    def test_mods(self):
        variant = "ztune_specii" if gtmode.specii_image() else "ztune"
        mods = self.tmp / "mods"
        shutil.copytree(SAMPLE, mods / SAMPLE.name)
        empty = self.tmp / "empty"
        common_env = {"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)}

        base_shots, base_log, names = self.shoot_map(
            "pack_mods_base", variant, ("rygar = true", "sharp_ui = true", "texture_packs = false"),
            {**common_env, "GT4_PACK_NAMES": "1", "GT4_PACK_DIR": gt4_auto.to_wine_path(empty)},
            open_synth=True,
        )
        self.assertIn("Longer Sundays", base_log)
        if variant == "ztune_specii":
            self.assertIn("Spec II image:", base_log)
        self.assertGreater(len(names), 30, "expected world map + Event Synthesizer textures to be named")

        pack_valid = make_pack(self.tmp / "valid", names, valid=True)

        # 1. texture_packs = false with matching pack files: both World Map and Event Synthesizer text stay clean.
        off_shots, off_log, _ = self.shoot_map(
            "pack_mods_off", variant, ("rygar = true", "sharp_ui = true", "texture_packs = false"),
            {**common_env, "GT4_PACK_DIR": gt4_auto.to_wine_path(pack_valid)},
            open_synth=True,
        )
        self.assertRegex(off_log, r"texture packs: \d+ pictures")
        self.assertNotIn("texture packs: up to", off_log)
        self.assert_matches(base_shots["map"], off_shots["map"], "mods map texture_packs=false")
        self.assert_matches(base_shots["synth"], off_shots["synth"], "mods synth texture_packs=false")

        # 2. texture_packs = true with valid pack files: active pack still applies with mods on.
        on_shots, on_log, _ = self.shoot_map(
            "pack_mods_on", variant, ("rygar = true", "sharp_ui = true", "texture_packs = true"),
            {**common_env, "GT4_PACK_DIR": gt4_auto.to_wine_path(pack_valid)},
            open_synth=False,
        )
        self.assertIn("texture packs: up to", on_log)
        mag = magenta_frac(on_shots["map"])
        print(f"  [mods texture_packs=true] magenta={mag:.4f}", flush=True)
        self.assertGreater(mag, 0.10, f"active texture pack did not render with mods (magenta={mag:.4f})")


class TestPackFallbackModsGone(PackBase):
    """Save made with Z-tune, Rygar Edition, Spec II and an installed mod, then loaded without any of them."""

    def test_mods_gone(self):
        variant = "ztune_specii" if gtmode.specii_image() else "ztune"
        mods = self.tmp / "mods"
        shutil.copytree(SAMPLE, mods / SAMPLE.name)
        card_dir = self.tmp / "modded_card"

        # Step 1: create and save a card under mods; confirm mod features are present before removing them.
        s = Career.start(
            "pack_modsgone_make", variant,
            ini=("rygar = true", "sharp_ui = true", "texture_packs = false"),
            env={"GT4_MODS_DIR": gt4_auto.to_wine_path(mods)},
        )
        failed = True
        try:
            s.boot_to_map()
            self.assertIsNotNone(s.widget(s.ui(), "Synthesizer"), "Synthesizer should be present with mods")
            events_with_mod = hall_events(s)
            self.assertIn("Sunday Sprint", events_with_mod, "installed mod event should be in Beginner Hall")
            credits_before = s.credits()
            s.save_card(card_dir)
            failed = False
        finally:
            s.close(failed)

        # Step 2: load that card with all mods off/removed, assert mod content is actually gone, and test pack fallback.
        empty = self.tmp / "empty"
        s2 = Career.start(
            "pack_modsgone_base", "original", card=card_dir,
            ini=("rygar = false", "sharp_ui = true", "texture_packs = false"),
            env={"GT4_PACK_NAMES": "1", "GT4_PACK_DIR": gt4_auto.to_wine_path(empty)},
        )
        failed = True
        try:
            s2.boot_to_map()
            self.assertEqual(s2.credits(), credits_before, "save progress lost after removing mods")
            self.assertIsNone(s2.widget(s2.ui(), "Synthesizer"), "Synthesizer should be gone without mods")
            s2.look(1.5)
            base_map = self.tmp / "modsgone_base_map.png"
            s2.c.screenshot(str(base_map))
            events_without_mod = hall_events(s2)
            self.assertNotIn("Sunday Sprint", events_without_mod, "installed mod event should be gone")
            names = told_names(s2)
            failed = False
        finally:
            s2.close(failed)

        self.assertGreater(len(names), 20)
        pack_valid = make_pack(self.tmp / "valid", names, valid=True)
        pack_bad = make_pack(self.tmp / "bad", names, valid=False)

        off_shots, off_log, _ = self.shoot_map(
            "pack_modsgone_off", "original", ("rygar = false", "sharp_ui = true", "texture_packs = false"),
            {"GT4_PACK_DIR": gt4_auto.to_wine_path(pack_valid)}, card=card_dir,
        )
        self.assertRegex(off_log, r"texture packs: \d+ pictures")
        self.assert_matches(base_map, off_shots["map"], "mods_gone texture_packs=false")

        bad_shots, bad_log, _ = self.shoot_map(
            "pack_modsgone_bad", "original", ("rygar = false", "sharp_ui = true", "texture_packs = true"),
            {"GT4_PACK_DIR": gt4_auto.to_wine_path(pack_bad)}, card=card_dir,
        )
        self.assertIn("left out:", bad_log)
        self.assert_matches(base_map, bad_shots["map"], "mods_gone corrupt pack fallback")


if __name__ == "__main__":
    unittest.main(verbosity=2)
