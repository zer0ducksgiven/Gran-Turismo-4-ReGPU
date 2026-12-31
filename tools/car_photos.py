"""The used cars' photos as players get them (src/hal/rygar/car_photos.h): taken by the game itself, then all in one file.

  python3 tools/car_photos.py take FOLDER [--only LABEL,..] [--jobs 2]
  python3 tools/car_photos.py pack FOLDER OUT.pak [--quality 95]

take: every car the used car dealer or the Auction may have, in each of its paints, into FOLDER; those there already are left,
so it can be stopped and gone on with. The build is tools/dev's, without mods and with the renderer as it comes; the disc is
gt4.disc's (docs/DEVELOPING.md). Needs a GPU, or some hours with GT4_TEST_CPU=1.
pack: the colours as a JPEG and what is solid as a PNG each, in the file src/host/cabin_pack.cpp reads: car_photos.pak beside
gt4pc.exe. Attach it to the release and put that, its size and its SHA-256, which this prints, in
launcher/GT4Launcher/Downloads.cs: the launcher takes no other file."""
import argparse
import collections
import hashlib
import io
import lzma
import os
import re
import struct
import sys
import time
from concurrent.futures import ProcessPoolExecutor, ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path[:0] = [str(ROOT / "tools"), str(ROOT / "tests/rygar"), str(ROOT / "tests/regression")]
A_GAME = 240  # cars a game takes: as many as the lots of a week have, or a few less


def cars(iso):
    """{label: its paints} of the cars that may come up: the lots' of the disc and Z-tune's (vspec_used.h), and the Auction's
    pools (auction.cpp, Pools) with some to spare: race cars, and road cars from 2000 on"""
    import specdb
    db = specdb.DB(iso)
    raw = db.raw("VARIATIONamerican.dbt")
    paints = collections.Counter(struct.unpack_from("<I", raw, 16 + 8 * i)[0] for i in range(struct.unpack_from("<I", raw, 8)[0]))
    rows, ids = db.table("CAR_VARIATION_american").rows, db.ids("CAR_VARIATION_american")
    count = {label: paints[struct.unpack_from("<I", rows[key])[0]] for label, key in ids.items()}
    files = db.vol.ls()
    may = {m.decode() for f in files if f.startswith("usedcar/") for m in re.findall(rb"[a-z0-9_]{4,}", db.vol.get(files[f]))}
    may |= set(re.findall(r'"([a-z0-9_]+)"', (ROOT / "src/hal/vspec_used.h").read_text()))
    generic = db.table("GENERIC_CAR").rows
    may |= {label for label, key in db.ids("GENERIC_CAR").items() if generic[key][0x11] == 1 or struct.unpack_from("<H", generic[key], 0xC)[0] >= 2000}
    return {label: n for label, n in sorted(count.items()) if label in may and n}


def there(folder):
    return {p.stem.rsplit("_", 1)[0] for p in folder.glob("*.png")}


def session(folder, some, number):
    """One game: its dealer has these cars, page by page"""
    from career import Career, rich
    from gt4_auto import to_wine_path
    lines = folder / f"list{number}.txt"
    lines.write_text("".join(f"{label} {paint}\n" for label, paint in some))
    want = {f"{label}_{paint}" for label, paint in some}
    s = Career.start(f"car_photos{number}", "original", ini=("rygar = true",), card=rich(),
                     env={"GT4_CAR_PHOTOS": to_wine_path(folder), "GT4_CAR_PHOTOS_PAK": to_wine_path(folder / "none.pak"), "GT4_PHOTO_LIST": to_wine_path(lines)})
    try:
        s.boot_to_map()
        s.open_map_icon("UsedCarAsia", "UsedCarRoot")
        for _ in range(-(-len(some) // 6)):
            # a page's six: done when all are, or none more came for a while
            goal, now, since = min(6, len(want - there(folder))), 0, time.monotonic()
            before = there(folder)
            while now < goal and time.monotonic() - since < (40 if os.environ.get("GT4_TEST_CPU") else 3):
                if len(there(folder) - before & want) > now:
                    now, since = len(there(folder) - before & want), time.monotonic()
                time.sleep(0.05)
            if want <= there(folder):
                break
            s.press("r1", settle=0.2)
    finally:
        s.close(False)
        lines.unlink()


def take(o):
    import subprocess
    iso = os.environ.get("GT4_DISC") or subprocess.run(["git", "config", "gt4.disc"], cwd=ROOT, capture_output=True, text=True).stdout.strip()
    folder = Path(o.folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    every = [(label, paint) for label, n in cars(iso).items() for paint in range(n) if not o.only or label in o.only.split(",")]
    before = -1
    while True:
        have = there(folder)
        left = [c for c in every if f"{c[0]}_{c[1]}" not in have]
        print(f"{len(every)} photos, {len(left)} to take", flush=True)
        if not left:
            return
        if len(left) == before:
            sys.exit("these could not be taken: " + " ".join(f"{label}_{paint}" for label, paint in left))
        before = len(left)
        parts = [left[i:i + A_GAME] for i in range(0, len(left), A_GAME)]
        with ProcessPoolExecutor(o.jobs, max_tasks_per_child=1) as pool:  # (a game ends with the process it is of)
            for done in [pool.submit(session, folder, p, i) for i, p in enumerate(parts)]:
                try:
                    done.result()
                except Exception as e:  # (what is missing then is taken in the next turn)
                    print(type(e).__name__, str(e)[:200], flush=True)


def packed(job):
    from PIL import Image
    path, quality = job
    image = Image.open(path).convert("RGBA")
    colours, solid = io.BytesIO(), io.BytesIO()
    image.convert("RGB").save(colours, "JPEG", quality=quality, subsampling=0, optimize=True)
    image.getchannel("A").save(solid, "PNG", optimize=True)
    return colours.getvalue(), solid.getvalue()


def pack(o):
    RAW = PLAIN = 0  # (as tools/cabin_pack.py, which has more to it)
    FILTER = [{"id": lzma.FILTER_LZMA1, "preset": 9 | lzma.PRESET_EXTREME, "dict_size": 1 << 22, "lc": 3, "lp": 0, "pb": 0}]
    paths = sorted(Path(o.folder).glob("*.png"))
    blocks, index, at, known = [], b"", 0, {}  # (a car's facelift may look the same: those share)
    with open(o.out + ".body", "wb") as body, ThreadPoolExecutor(os.cpu_count()) as pool:
        for path, two in zip(paths, pool.map(packed, [(p, o.quality) for p in paths])):
            for ext, d in zip((".jpg", ".png"), two):
                name = (path.stem + ext).encode()
                if d not in known:
                    known[d] = len(blocks)
                    blocks.append(struct.pack("<QIIBBBB", at, len(d), len(d), RAW, PLAIN, 0, 0))
                    body.write(d)
                    at += len(d)
                index += struct.pack("<HI", len(name), 1) + name + struct.pack("<III", known[d], 0, len(d))
    index = struct.pack("<II", len(blocks), 2 * len(paths)) + b"".join(blocks) + index
    head = lzma.compress(index, lzma.FORMAT_RAW, filters=FILTER)
    with open(o.out + ".part", "wb") as f, open(o.out + ".body", "rb") as body:
        f.write(struct.pack("<8sIIII", b"GT4CABIN", 1, len(head), len(index), 0) + head)
        while d := body.read(1 << 20):
            f.write(d)
    os.remove(o.out + ".body")
    os.replace(o.out + ".part", o.out)
    with open(o.out, "rb") as f:
        print(f"{len(paths)} photos, {os.path.getsize(o.out)} bytes, SHA-256 {hashlib.file_digest(f, 'sha256').hexdigest()}")


def main():
    a = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    s = a.add_subparsers(dest="what", required=True)
    t = s.add_parser("take")
    t.add_argument("folder"), t.add_argument("--only"), t.add_argument("--jobs", type=int, default=2)
    p = s.add_parser("pack")
    p.add_argument("folder"), p.add_argument("out"), p.add_argument("--quality", type=int, default=95)
    o = a.parse_args()
    {"take": take, "pack": pack}[o.what](o)


if __name__ == "__main__":
    main()
