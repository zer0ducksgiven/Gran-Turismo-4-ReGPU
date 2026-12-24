#!/usr/bin/env python3
"""The pictures the launcher's graphics pages put together (launcher/GT4Launcher/wwwroot/preview.js).

One moment of a race, held still: the game draws it again with each setting changed (automation's set_setting), so the
pictures fit each other to the pixel and what a setting does is the difference between two of them. MSAA, the older renderer
and texture packs are read when the game starts, so there are four launches, two at a time. About two minutes.

No texture pack is shipped or needed: the game writes out the textures of this moment (GT4_PACK_DUMP), and finer() below
makes an example of a pack from them, in the temporary folder.

  tools/launcher_preview.py --disc <GT4 disc image> [--exe build/linux/gt4pc.exe] [--shaders gt4_shaders64.cache] [--raw folder]

Into wwwroot/preview/, for each view (c the chase view, g with the GT3 style camera, u Ultracam):
  near_<view>.webp   540 x 304 pixels of the 1920 x 1058 picture, one under the other: without and with sharper textures,
                     both again with MSAA, the older renderer's, then the differences (128 + half of it): LAYERS and MODELS
  near_h.webp        the same of the chase view's top left corner, where the race display is
  near_d.webp        and of its bottom right corner, where the gauge is (a larger part, made as small)
  near_t.webp        and of the ground beside the road, enlarged: for texture packs and the older renderer
  corner.webp        the race display in the top left corner, transparent: the PS2's, then the sharp one
  dials.webp         the gauges in the bottom right corner, transparent: all five with the PS2's lettering, then the sharp ones
  whole_<view>.webp  the whole picture at 720 x 397: without and with sharper textures, the older renderer's, then LAYERS
  hud.webp           the race display at 720 x 397, transparent: the PS2's and the sharp one, without the gauge; then under
                     them the gauges (180 x 150), the PS2's lettering in the first row and the sharp one in the second
"""
import argparse, sys, tempfile, threading, time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from PIL import Image, ImageChops, ImageFilter, ImageStat

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "tools"))
import gt4_auto

NEAR, CORNER, DIAL, GROUND, WHOLE, FRAME = (560, 540, 1100, 844), (0, 0, 540, 304), (1230, 670, 1920, 1058), (150, 800, 510, 1003), (720, 397), (1920, 1058)
PLAIN = dict(ss_lighting=0, ss_shadows=1, rt_shadows=0, paint_coat=0, sharp_textures=0, car_detail=1, hud=0, sharp_ui=1, race_gauge=0)
LIT = dict(ss_lighting=1)
LAYERS = {"open": (dict(LIT, ss_shadows=0), "plain"), "lit": (LIT, "plain"), "coat": (dict(LIT, paint_coat=1), "lit"), "rays": (dict(LIT, rt_shadows=1), "lit"),
          "pack": (dict(sharp_textures=1), "sharp")} # (with the pack: its own launch)
MODELS = {"original": (dict(car_detail=0), "plain"), "ultra": (dict(car_detail=2), "plain")}
VIEWS, GAUGES, GAUGE = "cgu", 5, (540, 247, 720, 397) # (the gauge's corner of the whole picture)


def finer(job):
    """An example of what a pack holds: a texture at up to four times its size, its edges sharper and its surface with more to see."""
    file, out = job
    t = Image.open(file).convert("RGBA")
    (w, h), pad = t.size, 8
    k = min(4, 2048 // max(w, h))
    if min(w, h) < 32 or k < 2:
        return
    around = Image.new("RGB", (w + 2 * pad, h + 2 * pad)) # (it repeats: with its own other side round it no seam shows)
    for x in (-w, 0, w):
        for y in (-h, 0, h):
            around.paste(t.convert("RGB"), (pad + x, pad + y))
    rough = ImageChops.difference(around, around.filter(ImageFilter.GaussianBlur(1.2))).convert("L").filter(ImageFilter.GaussianBlur(1))
    if ImageStat.Stat(rough).mean[0] < 3: # (paint, glass, sky, letters: they stay)
        return
    big = around.resize((around.width * k, around.height * k), Image.LANCZOS)
    big = big.filter(ImageFilter.UnsharpMask(k * .8, 95, 0)).filter(ImageFilter.UnsharpMask(1.2, 60, 0))
    rough = rough.resize(big.size, Image.BICUBIC)
    for grain, amount in ((1, 2.2), (3, 2.6)):
        noise = Image.effect_noise((big.width // grain, big.height // grain), 64).resize(big.size, Image.BICUBIC)
        much = rough.point(lambda v: min(255, int(v * amount)))
        for change, part in ((ImageChops.add, noise.point(lambda v: max(0, v - 128))), (ImageChops.subtract, noise.point(lambda v: max(0, 128 - v)))):
            big = change(big, Image.merge("RGB", [ImageChops.multiply(part, much)] * 3))
    big = big.crop((pad * k, pad * k, (pad + w) * k, (pad + h) * k))
    big.putalpha(t.getchannel("A").resize(big.size, Image.BICUBIC))
    big.save(out / (file.stem + ".png"), compress_level=1)


def capture(args, kind, raw):
    msaa = 4 if kind == "msaa" else 0
    ini = dict(native_lines="true", aspect="native", ultrawide="true", render_scale="native", msaa=msaa, sharp_textures="false", clarity="true",
               ss_lighting="false", ss_lighting_strength="1.5", ss_shadows="true", paint_coat="0", car_detail="high", rt_shadows="false", deflicker="false",
               tonemap="false", physics_hz="60", max_fps="60", sharp_ui="true", race_gauge="original", gt3_camera="false", chase_camera="true",
               vspec="false", rygar="false", old_renderer=str(kind == "old").lower(), texture_packs=str(kind == "pack").lower())
    env = {"plain": {"GT4_PACK_DUMP": raw / "textures"}, "pack": {"GT4_PACK_DIR": raw / "pack"}}.get(kind, {})
    env = {k: gt4_auto.to_wine_path(v) for k, v in env.items()}
    more = dict(shader_cache_src=args.shaders) if args.shaders else {}
    g = gt4_auto.GT4Instance.launch(disc=args.disc, exe=args.exe, hidden=True, clock_seed=42, width=1920, height=1080, profile="enhanced", autodrive=True,
                                    ini_extra=[f"{k} = {v}" for k, v in ini.items()], startup_timeout=40, extra_env=env, **more,
                                    direct_race=dict(course="deepforest", car="nsx_r_02", opponents=["supra_rz_97", "rx7_spiritr_a_02"], grid_cars=3, skip_countdown=True))
    try:
        c = g.client
        c.wait_for_race(timeout=40, min_cars=3)
        time.sleep(6) # (the course's name goes away)
        for _ in range(0 if kind == "old" else 30): # (the picture gets its own lines a few seconds into a race)
            if c.screenshot()[2] <= 1080:
                break
            time.sleep(.5)
        c.pause()

        def take(name, settings, warm=0):
            for k, v in dict(PLAIN, **settings).items():
                c.set_setting(k, v)
            for steps in ([warm] if warm else []) + [2]:
                c.load_snapshot("preview")
                c.step(steps)
            time.sleep(.15)
            size = c.screenshot(raw / f"{name}_{msaa}.png")[1:]
            assert size == FRAME or kind == "old", f"{name}: a picture of {size}" # (the older renderer draws more lines than the window has)

        for view in VIEWS:
            c.clear_camera()
            c.set_setting("gt3_camera", view == "g")
            if view == "u":
                c.resume(); c.tap("select"); time.sleep(.8); c.pause()
            for car, (ahead, aside) in enumerate(((0, 0), (13, 2.4), (30, -1.8))):
                c.teleport_car(car, distance=700 + ahead, lateral_offset=aside, speed=30)
            for _ in range(6):
                c.step(10)
            c.save_snapshot("preview")
            q = c.get_camera()
            c.set_camera(q["eye"], [e + 10 * f for e, f in zip(q["eye"], q["forward"])], q["up"], q["fov_deg"]) # (Ultracam's lens moves by itself)
            if kind in ("old", "pack"):
                for _ in range(4): # (a pack's pictures come in while they are looked at)
                    take(view + kind, LAYERS["pack"][0] if kind == "pack" else {}, 30)
                continue
            take(view + "plain", {}, 30)
            take(view + "plain", {}) # (a view settles within the first pictures)
            if not msaa:
                for name, (settings, _) in {**LAYERS, **MODELS}.items():
                    if name != "pack":
                        take(view + name, settings)
                if view == "c":
                    for sharp in (0, 1):
                        for gauge in range(GAUGES):
                            take(f"hud{sharp}{gauge}", dict(hud=1, sharp_ui=sharp, race_gauge=gauge), 30) # (a gauge fades in)
            take(view + "sharp", dict(sharp_textures=1), 20)
    finally:
        g.close()


def pack(raw, out):
    def at(name, msaa=0):
        i = Image.open(raw / f"{name}_{msaa}.png").convert("RGB")
        return i if i.size == FRAME else i.resize(FRAME, Image.BILINEAR) # (as the window shows it)
    whole = lambda i: i.resize(WHOLE, Image.LANCZOS)
    # half the difference about 128; what is too little to see is left out
    apart = lambda a, b: ImageChops.subtract(a, b, 2, 128).point(lambda v: 128 if abs(v - 128) < 2 else v)

    def sheet(images, name, **how):
        w, h = images[0].size
        s = Image.new(images[0].mode, (w, h * len(images)))
        for n, i in enumerate(images):
            s.paste(i, (0, n * h))
        s.save(out / name, method=6, **how)

    out.mkdir(exist_ok=True)
    for v in VIEWS:
        layers = lambda of, kinds: [apart(of(at(v + n)), of(at(v + base))) for n, (_, base) in kinds.items()]
        for name, box in ((v, NEAR), ("h", CORNER), ("d", DIAL), ("t", GROUND)) if v == "c" else ((v, NEAR),):
            near = lambda i: i.crop(box) if box[2] - box[0] == 540 else i.crop(box).resize((540, 304), Image.LANCZOS)
            sheet([near(at(v + n, m)) for m in (0, 4) for n in ("plain", "sharp")] + [near(at(v + "old"))] + layers(near, {**LAYERS, **MODELS}), f"near_{name}.webp", quality=84)
        sheet([whole(at(v + n)) for n in ("plain", "sharp", "old")] + layers(whole, LAYERS), f"whole_{v}.webp", quality=84)
    plain, corner, dials, hud = at("cplain"), [], [], Image.new("RGBA", (max(WHOLE[0], GAUGES * (GAUGE[2] - GAUGE[0])), WHOLE[1] * 2 + (GAUGE[3] - GAUGE[1]) * 2))
    for sharp in (0, 1):
        for gauge in range(GAUGES):
            full = at(f"hud{sharp}{gauge}")
            r, g, b = ImageChops.difference(full, plain).split()
            full.putalpha(ImageChops.lighter(ImageChops.lighter(r, g), b).point(lambda d: min(255, d * 10)))
            if not gauge:
                corner.append(full.crop(CORNER))
            dials.append(full.crop(DIAL).convert("RGBa").resize((540, 304), Image.LANCZOS).convert("RGBA"))
            full = full.convert("RGBa").resize(WHOLE, Image.LANCZOS).convert("RGBA")
            hud.paste(full.crop(GAUGE), (gauge * (GAUGE[2] - GAUGE[0]), WHOLE[1] * 2 + sharp * (GAUGE[3] - GAUGE[1])))
            if not gauge:
                full.paste((0, 0, 0, 0), GAUGE)
                hud.paste(full, (0, sharp * WHOLE[1]))
    sheet(corner, "corner.webp", quality=88)
    sheet(dials, "dials.webp", quality=88)
    hud.save(out / "hud.webp", method=6, quality=88)
    print(", ".join(f"{f.name} {f.stat().st_size // 1024} KB" for f in sorted(out.iterdir())))


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--disc", type=Path, required=True)
    p.add_argument("--exe", type=Path, default=ROOT / "build/linux/gt4pc.exe")
    p.add_argument("--shaders", type=Path, help="a shader cache to start from (faster)")
    p.add_argument("--raw", type=Path, help="keep the game's pictures here; with --pack-only, take them from here")
    p.add_argument("--pack-only", action="store_true")
    a = p.parse_args()
    with tempfile.TemporaryDirectory() as t:
        raw = a.raw or Path(t)
        raw.mkdir(parents=True, exist_ok=True)
        if not a.pack_only:
            failed = []
            def one(kind):
                try: capture(a, kind, raw)
                except Exception as e: failed.append(f"{kind}: {e}")
            for kinds in (("plain", "msaa"), ("pack", "old")):
                for folder in ("textures", "pack"):
                    (raw / folder).mkdir(exist_ok=True)
                if kinds[0] == "pack":
                    with ProcessPoolExecutor() as p:
                        list(p.map(finer, [(f, raw / "pack") for f in sorted((raw / "textures").glob("*.tga"))]))
                runs = [threading.Thread(target=one, args=(k,)) for k in kinds]
                for r in runs: r.start(); time.sleep(1)
                for r in runs: r.join()
                if failed: sys.exit("\n".join(failed))
        pack(raw, ROOT / "launcher/GT4Launcher/wwwroot/preview")
