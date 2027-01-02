#!/usr/bin/env python3
"""Regression test for race music playback when a saved playlist loses its songs (report 173: no music plays in a race).

The bug (1.0.0): gt4_mp3_list (func_0045FDF8.cpp) reconciles a saved BGMPlayList against the disc's Library
by song-name hash and disables every unmatched song. If none of the previously active songs match the current
Library (for example, a save carrying song keys from another disc or region, or a playlist whose only active
songs were mp3 files that were later removed), every entry ends up inactive (t9 = 0, a = -1). During a race,
the 7.8 s start jingle still plays, then RaceBGMPS2__play asks func_00438170 for the next race track, gets
NULL, and stops the BGM for the rest of the race. Separately, func_00438170 kept returning NULL if the empty
flag at +7 was stale even when active songs were present.

The journeys, driven with the pad:
  1. No mods (vspec = false, rygar = false, no mods, no mp3):
     - A save whose 65-song Race playlist has non-matching race track keys (the report's case): gt4_mp3_list
       restores the disc's race tracks and race music plays after the start jingle.
     - A save with a non-empty playlist and a stale empty flag (+7 = 1): func_00438170 clears the flag and
       race music plays.
     - An intentionally emptied playlist (all 65 disc keys match, all inactive): stays empty.
  2. Mods (Z-tune, Spec II, Rygar Edition, an installed event mod and custom mp3 songs):
     - A playlist whose only active entries are the custom mp3 songs plays an mp3 in a Sunday Cup race;
       the card is saved.
  3. Mods that are gone:
     - Opening that saved card without Z-tune, Spec II, Rygar Edition, the event mod or the mp3 folder:
       asserts all of them are gone (the playlist shrinks from 67 to 65), no crash, and race music plays
       from GT4's own race tracks.

Usage:
  python3 tests/regression/test_race_music.py -v
"""
from __future__ import annotations

import re
import shutil
import struct
import sys
import tempfile
import time
import unittest
import zlib
from pathlib import Path
from typing import Callable, List, Optional, Sequence, Tuple

sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "tools"))
import gtmode  # noqa: E402
import specii_save  # noqa: E402

SAMPLE_MOD = gtmode.ROOT / "docs" / "sample-mod" / "Longer Sundays"
D_00622F4C = 0x00622F4C
PLAYLIST_MEM_OFF = 0x38D40       # D_00622F4C + 0x38D40: Race BGMPlayList
PLAYLIST_SAVE_OFF = 0x389B8      # decrypted retail GAMEDATA offset of bgm_playlist
RETAIL_GAME_END = 0x3A080        # CRC32-covered payload end in retail GAMEDATA
START_JINGLE_BYTES = 393256      # bgm/us/gt4jg-12b.ads (7.8 s)
PBGM_PLAY_RE = re.compile(r"pbgm: play (?:mp3 song (\d+)|\"[^\"]*\" sector (\d+) bytes (\d+)( \(loop\))?)")


def song_hash(name: str) -> int:
    """Exact 64-bit hash used by GT4 (func_0044FEC0)."""
    data = name.encode("latin1")
    h = sum(data) & 0xFFFF
    for b in data:
        h = (((h << 7) | (h >> 57)) & 0xFFFFFFFFFFFFFFFF)
        h = (h + b) & 0xFFFFFFFFFFFFFFFF
    return h


def write_silent_mp3(path: Path, frames: int = 80) -> None:
    """Write a small valid MPEG-1 Layer III (44.1 kHz, 128 kbps, stereo) file without external tools."""
    # Frame header: sync 0xFFE, MPEG1 (3), Layer III (1), no CRC (1), 128 kbps (9), 44.1 kHz (0), no pad (0), stereo (0)
    frame = b"\xff\xfb\x90\x00" + bytes(413)
    path.write_bytes(frame * frames)


def patch_retail_save(src_card: Path, dst_card: Path, mutate: Callable[[bytearray], None]) -> Path:
    """Copy a retail memory card and mutate its decrypted BASCUS-97328GAMEDATA payload."""
    shutil.rmtree(dst_card, ignore_errors=True)
    shutil.copytree(src_card, dst_card)
    save_file = dst_card / "BASCUS-97328GAMEDATA" / "BASCUS-97328GAMEDATA"
    payload, k0 = specii_save.dec_main(save_file.read_bytes(), False)
    buf = bytearray(payload)
    mutate(buf)
    crc = zlib.crc32(buf[0x10:RETAIL_GAME_END]) & 0xFFFFFFFF
    struct.pack_into("<I", buf, 8, crc)
    save_file.write_bytes(specii_save.enc_main(bytes(buf), k0, False))
    return dst_card


def read_live_playlist(s: gtmode.GTModeSession) -> Tuple[int, int, int, int, List[Tuple[int, int, int, int, int]]]:
    """Read D_00622F4C->bgm_playlist from the running game."""
    game = struct.unpack("<I", s.c.read_mem(D_00622F4C, 4))[0]
    raw = s.c.read_mem(game + PLAYLIST_MEM_OFF, 0x810)
    n, cur, mode, flag, seed = struct.unpack_from("<IHBBh", raw, 0)
    entries = [struct.unpack_from("<QBBbb", raw, 16 + 16 * i) for i in range(min(n, 128))]
    return n, cur, mode, flag, entries


def race_bgm_plays(lines: Sequence[str]) -> List[str]:
    """Return pbgm: play lines for race tracks (mp3 songs or non-looping >1 MB disc tracks) after race start."""
    after_start = False
    plays: List[str] = []
    for line in lines:
        if "event: race: starts:" in line:
            after_start = True
            plays.clear()
            continue
        if not after_start:
            continue
        m = PBGM_PLAY_RE.search(line)
        if not m:
            continue
        if m.group(1) is not None:
            plays.append(line)
            continue
        size = int(m.group(3))
        loop = m.group(4) is not None
        if not loop and size > START_JINGLE_BYTES and size > 1_000_000:
            plays.append(line)
    return plays


def start_sunday_cup_race(s: gtmode.GTModeSession, rygar: bool) -> None:
    """Enter Sunday Cup race 1 and start the race (RaceNow when Rygar Edition puts Qualifying first)."""
    s.open_map_icon("BeginnerHall", "EventHallRoot")
    s.press("cross", settle=1.0)
    s.wait_page("EventInfoDialog", focus="OK")
    s.press("cross", settle=1.5)
    ui = s.wait_for(
        lambda ui: s.focus(ui) == ("OK" if s.page(ui) == "ConfirmDialog" else "CourseItem"),
        "the event's races",
    )
    if s.page(ui) == "ConfirmDialog":  # Rygar Edition first-time qualifying note
        s.press("cross", settle=1.5)
        s.wait_page("EventCourseRoot", focus="CourseItem")
    s.press("cross", settle=1.5)
    s.wait_page("EventCourseRoot", focus="ModeItem")
    s.press("cross", settle=2.0)
    s.wait_page("RaceEventRoot", focus="Start", timeout=60.0)
    if rygar:
        s.press("right", settle=0.6)
        if s.focus(s.ui()) != "RaceNow":
            s.move_focus_to("RaceNow")
    s.press("cross", settle=1.0)
    s.c.wait_for_race(timeout=60.0, min_cars=2)


def wait_for_race_bgm(s: gtmode.GTModeSession, expect_music: bool, timeout: float = 20.0) -> List[str]:
    """Wait past the standing-start countdown for race BGM (or confirm silence when expect_music is False)."""
    # At 4x speed the 10 s standing-start countdown finishes in ~2.5 s wall time and triggers race BGM.
    s.c.set_speed(4.0)
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        s.alive()
        plays = race_bgm_plays(s.game_log())
        if plays:
            return plays
        if not expect_music and time.monotonic() > deadline - (timeout - 6.0):
            return []
        time.sleep(0.25)
    return race_bgm_plays(s.game_log())


def make_foreign_race_keys(buf: bytearray) -> None:
    """Replace the 50 race-track hashes with non-US keys while keeping 36 active (the report's state)."""
    o = PLAYLIST_SAVE_OFF
    # Keep photo_01..15 (indices 0..14) as inactive US hashes, replace 15..64 with foreign keys.
    for i in range(15, 65):
        struct.pack_into("<Q", buf, o + 16 + 16 * i, song_hash(f"race_other_{i:02d}.ads"))


def make_stale_empty_flag(buf: bytearray) -> None:
    """Set the playlist's empty flag (+7) to 1 even though 36 race songs are active."""
    buf[PLAYLIST_SAVE_OFF + 7] = 1


def make_intentionally_empty(buf: bytearray) -> None:
    """Disable every song in the 65-song Race playlist (all keys still match the US Library)."""
    o = PLAYLIST_SAVE_OFF
    struct.pack_into("<IHBB", buf, o, 65, 0, 0, 1)
    for i in range(65):
        struct.pack_into("<BBbb", buf, o + 16 + 16 * i + 8, 0, 0, -1, -1)


def make_mp3_only_playlist(mp3_names: Sequence[str]) -> Callable[[bytearray], None]:
    """Build a 65+N playlist whose only active entries are the given mp3 filenames."""
    def mutate(buf: bytearray) -> None:
        o = PLAYLIST_SAVE_OFF
        n = 65 + len(mp3_names)
        struct.pack_into("<IHBB", buf, o, n, 0, 0, 0)
        for i in range(65):
            struct.pack_into("<BBbb", buf, o + 16 + 16 * i + 8, 0, 0, -1, -1)
        for k, fname in enumerate(mp3_names):
            idx = 65 + k
            struct.pack_into("<QBBbb", buf, o + 16 + 16 * idx, song_hash(f"mp3:{fname}"), 0, 1, k, k)
    return mutate


def make_shuffle_partial_drop(buf: bytearray) -> None:
    """Shuffle playlist (p6 = 1) with 3 disc race tracks and 1 removed mp3, with distinct a and b orders."""
    o = PLAYLIST_SAVE_OFF
    # 66 entries: 65 disc songs + 1 custom mp3 at index 65.
    # Active entries:
    #   disc 15: a=3, b=0
    #   disc 16: a=1, b=2
    #   disc 17: a=0, b=3
    #   mp3  65: a=2, b=1  (will be dropped)
    # Expected after compaction:
    #   disc 15: a=2, b=0
    #   disc 16: a=1, b=1
    #   disc 17: a=0, b=2
    struct.pack_into("<IHBB", buf, o, 66, 0, 1, 0)
    for i in range(65):
        struct.pack_into("<BBbb", buf, o + 16 + 16 * i + 8, 1, 0, -1, -1)
    for idx, a, b in ((15, 3, 0), (16, 1, 2), (17, 0, 3)):
        struct.pack_into("<BBbb", buf, o + 16 + 16 * idx + 8, 0, 1, a, b)
    struct.pack_into("<QBBbb", buf, o + 16 + 16 * 65, song_hash("mp3:gone_song.mp3"), 0, 1, 2, 1)


class RaceMusic(unittest.TestCase):
    def setUp(self) -> None:
        self.dir = Path(tempfile.mkdtemp(prefix="gt4_race_music."))
        self.addCleanup(shutil.rmtree, self.dir, True)
        self.base_card = gtmode.existing_save_card()

    def launch_session(
        self,
        name: str,
        variant: str,
        card: Path,
        ini: Sequence[str] = (),
        mods: Optional[Path] = None,
        mp3_dir: Optional[Path] = None,
    ) -> gtmode.GTModeSession:
        extra_env = {"GT4_SPECII_IMAGE": None}
        if mods is not None:
            extra_env["GT4_MODS_DIR"] = gtmode.gt4_auto.to_wine_path(mods)
        if mp3_dir is not None:
            extra_env["GT4_MP3_DIR"] = gtmode.gt4_auto.to_wine_path(mp3_dir)
        inst = gtmode.gt4_auto.GT4Instance.launch(
            hidden=True,
            speed=gtmode.SPEED,
            movie_cut=1.0,
            autodrive=True,
            clock_seed=4,
            memcard_template=card,
            ini_extra=[*gtmode.variant_ini(variant), *ini],
            extra_env=extra_env,
            keep_dir=True,
            startup_timeout=120.0,
        )
        return gtmode.GTModeSession(inst, f"race_music_{name}")

    def test_no_mods_foreign_keys_and_flags(self) -> None:
        """No mods (vspec = false, rygar = false): mismatched song keys restore disc race tracks and play music."""
        card = patch_retail_save(self.base_card, self.dir / "card_foreign", make_foreign_race_keys)
        s = self.launch_session("no_mods_foreign", "original", card, ini=("rygar = false",))
        failed = True
        try:
            s.boot_to_map()
            start_sunday_cup_race(s, rygar=False)
            plays = wait_for_race_bgm(s, expect_music=True)
            self.assertTrue(plays, "no race music played after foreign playlist keys were reconciled")
            n, _cur, _mode, flag, entries = read_live_playlist(s)
            self.assertEqual(n, 65)
            self.assertEqual(flag, 0)
            active_idx = [i for i, e in enumerate(entries) if e[2] != 0]
            self.assertGreater(len(active_idx), 0, "expected restored race tracks")
            self.assertTrue(all(i >= 15 for i in active_idx), f"expected only race tracks, got indices {active_idx[:10]}")
            places_a = sorted(entries[i][3] for i in active_idx)
            places_b = sorted(entries[i][4] for i in active_idx)
            self.assertEqual(places_a, list(range(len(active_idx))))
            self.assertEqual(places_b, list(range(len(active_idx))))
            failed = False
        finally:
            s.close(failed)

    def test_no_mods_stale_empty_flag(self) -> None:
        """No mods: a non-empty playlist with a stale empty flag (+7 = 1) still plays race music."""
        card = patch_retail_save(self.base_card, self.dir / "card_stale_flag", make_stale_empty_flag)
        s = self.launch_session("no_mods_stale_flag", "original", card, ini=("rygar = false",))
        failed = True
        try:
            s.boot_to_map()
            start_sunday_cup_race(s, rygar=False)
            plays = wait_for_race_bgm(s, expect_music=True)
            self.assertTrue(plays, "no race music played when playlist had a stale empty flag")
            failed = False
        finally:
            s.close(failed)

    def test_no_mods_intentionally_empty_stays_empty(self) -> None:
        """No mods: a playlist the player intentionally emptied (all 65 disc keys match, none active) stays empty."""
        card = patch_retail_save(self.base_card, self.dir / "card_empty", make_intentionally_empty)
        s = self.launch_session("no_mods_empty", "original", card, ini=("rygar = false",))
        failed = True
        try:
            s.boot_to_map()
            start_sunday_cup_race(s, rygar=False)
            plays = wait_for_race_bgm(s, expect_music=False, timeout=8.0)
            self.assertEqual(plays, [], f"intentionally empty playlist should stay silent, got {plays}")
            n, _cur, _mode, flag, entries = read_live_playlist(s)
            self.assertEqual(n, 65)
            self.assertEqual(flag, 1)
            self.assertEqual(sum(1 for e in entries if e[2] != 0), 0)
            failed = False
        finally:
            s.close(failed)

    def test_no_mods_shuffle_partial_drop(self) -> None:
        """No mods: dropping one removed song in shuffle mode compacts a and b separately and plays music."""
        card = patch_retail_save(self.base_card, self.dir / "card_shuffle_drop", make_shuffle_partial_drop)
        s = self.launch_session("no_mods_shuffle_drop", "original", card, ini=("rygar = false",))
        failed = True
        try:
            s.boot_to_map()
            start_sunday_cup_race(s, rygar=False)
            plays = wait_for_race_bgm(s, expect_music=True)
            self.assertTrue(plays, "no race music played after partial song drop in shuffle mode")
            n, _cur, mode, flag, entries = read_live_playlist(s)
            self.assertEqual(n, 65)
            self.assertEqual(mode, 1)
            self.assertEqual(flag, 0)
            active = [(i, entries[i][3], entries[i][4]) for i in range(65) if entries[i][2] != 0]
            self.assertEqual(active, [(15, 2, 0), (16, 1, 1), (17, 0, 2)])
            failed = False
        finally:
            s.close(failed)

    def test_mods_and_gone(self) -> None:
        """Mods (Z-tune, Spec II, Rygar Edition, event mod, mp3 folder), then that saved card with all mods gone."""
        if gtmode.specii_image() is None:
            self.skipTest("no Spec II 1.10 image (set GT4_SPECII_IMAGE)")

        mods_dir = self.dir / "mods"
        shutil.copytree(SAMPLE_MOD, mods_dir / SAMPLE_MOD.name)
        mp3_dir = self.dir / "mp3"
        mp3_dir.mkdir()
        mp3_files = ("track_a.mp3", "track_b.mp3")
        for fname in mp3_files:
            write_silent_mp3(mp3_dir / fname)

        # 1. Mods on, with a playlist containing only the two mp3 songs (and Spec II, Rygar, Longer Sundays on).
        card_mods = patch_retail_save(self.base_card, self.dir / "card_mods", make_mp3_only_playlist(mp3_files))
        saved_with_mods = self.dir / "saved_with_mods"
        s = self.launch_session(
            "with_mods",
            "ztune_specii",
            card_mods,
            ini=("rygar = true",),
            mods=mods_dir,
            mp3_dir=mp3_dir,
        )
        failed = True
        try:
            s.boot_to_map()
            log = s.game_log()
            self.assertTrue(gtmode.specii_was_read(s), "Spec II content should be read")
            self.assertTrue(any("rygar: Rygar Edition is on" in line for line in log), "Rygar Edition should be on")
            self.assertTrue(any("events: Longer Sundays/" in line for line in log), "Longer Sundays mod should load")
            self.assertTrue(any("mp3: 2 song(s) for the Jukebox" in line for line in log), "custom mp3s should load")

            start_sunday_cup_race(s, rygar=True)
            plays = wait_for_race_bgm(s, expect_music=True)
            self.assertTrue(any("pbgm: play mp3 song" in line for line in plays), f"expected mp3 race track, got {plays}")
            n, _cur, _mode, flag, entries = read_live_playlist(s)
            self.assertEqual(n, 67, "expected 65 disc songs + 2 mp3 songs")
            self.assertEqual(flag, 0)
            self.assertEqual([i for i, e in enumerate(entries) if e[2] != 0], [65, 66])
            s.save_card(saved_with_mods)
            failed = False
        finally:
            s.close(failed)

        # 2. Mods that are gone: reopen that card with no mods, no Spec II, no Rygar Edition and no mp3 folder.
        empty_mods = self.dir / "empty_mods"
        empty_mods.mkdir()
        empty_mp3 = self.dir / "empty_mp3"
        empty_mp3.mkdir()
        s2 = self.launch_session(
            "mods_gone",
            "original",
            saved_with_mods,
            ini=("rygar = false",),
            mods=empty_mods,
            mp3_dir=empty_mp3,
        )
        failed = True
        try:
            s2.boot_to_map()
            log2 = s2.game_log()
            self.assertFalse(gtmode.specii_was_read(s2), "Spec II content must be off")
            self.assertFalse(any("rygar: Rygar Edition is on" in line for line in log2), "Rygar Edition must be off")
            self.assertFalse(any("events: Longer Sundays/" in line for line in log2), "Longer Sundays mod must be gone")
            self.assertFalse(any("mp3:" in line for line in log2), "mp3 songs must be gone")

            start_sunday_cup_race(s2, rygar=False)
            plays2 = wait_for_race_bgm(s2, expect_music=True)
            self.assertTrue(plays2, "no race music played after mp3 songs and mods were removed")
            self.assertFalse(any("pbgm: play mp3 song" in line for line in plays2), "removed mp3 should not play")
            n2, _cur2, _mode2, flag2, entries2 = read_live_playlist(s2)
            self.assertEqual(n2, 65, "playlist should shrink back to the 65 disc songs")
            self.assertEqual(flag2, 0)
            active2 = [i for i, e in enumerate(entries2) if e[2] != 0]
            self.assertGreater(len(active2), 0, "disc race tracks should be restored when all mp3 songs are gone")
            self.assertTrue(all(i >= 15 for i in active2), f"expected only race tracks, got {active2[:10]}")
            failed = False
        finally:
            s2.close(failed)


if __name__ == "__main__":
    unittest.main()
