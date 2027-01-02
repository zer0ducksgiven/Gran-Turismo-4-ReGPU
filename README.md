# Gran Turismo 4 ReGPU

![Gran Turismo 4 ReGPU](docs/images/regpu-title-art.jpg)

A native Windows port of **Gran Turismo 4** (NTSC-U, SCUS-97328 v1.01). It is not an emulator: the
game's own code is compiled to native x86 from the [gt4-decomp](https://github.com/gustavocanepa/gt4-decomp)
decompilation, and the PlayStation 2's hardware is replaced with native PC code, including a Direct3D 12
renderer modelled on [ReGPU](https://github.com/zer0ducksgiven/ReGPU). It comes with [Z-tune](#z-tune), its own
overhaul of GT Mode.

**Latest release: [1.0.2](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases/tag/v1.0.2)**, a small fix for
[1.0](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases/tag/v1.0.0), which added the
cockpit view with 3D interiors, [Carzlocke](#carzlocke), [campaigns](docs/CAMPAIGNS.md) and, as a beta,
[GT Mode co-op](#gt-mode-co-op-beta).
[Install it](#installing), see
[what Z-tune adds](#z-tune), or read the [known issues](#known-issues).

<a href="#z-tune">
  <picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/ztune-logo-on-dark.png">
  <img alt="Z-tune" src="docs/images/ztune-logo-on-light.png" width="420">
  </picture>
</a>

Created by [zeroducksgiven](https://github.com/zer0ducksgiven), developed with Claude Code.

> **No game data is included.** You need your own Gran Turismo 4 disc, as an `.iso` image (or a `.chd` made
> from it). The port reads
> everything (code tables, cars, tracks, sound, music) from it while it runs.
>
> An independent project, not affiliated with or endorsed by Sony Interactive Entertainment, Polyphony Digital
> or the gt4-decomp project. The Gran Turismo name, logo and artwork belong to Sony and Polyphony Digital.

## Screenshots

![Nürburgring Nordschleife](docs/screenshots/nurburgring.jpg)

| Circuit de la Sarthe | Smokey Mountain (dirt) |
|---|---|
| ![Circuit de la Sarthe](docs/screenshots/sarthe.jpg) | ![Smokey Mountain](docs/screenshots/smokey-mountain.jpg) |

| Extended Grid: 16 cars at Fuji Speedway | Ultrawide (21:9) at Special Stage Route 5 |
|---|---|
| ![A 16-car race at Fuji Speedway](docs/screenshots/extended-grid.jpg) | ![Route 5 in 21:9](docs/screenshots/ultrawide.jpg) |

Z-tune's own screens are under [Z-tune](#z-tune). Smokey Mountain and the Z-tune pictures are from 0.9.9, the others
from 0.5.2, all at render scale 4.

## Status

The game is playable, with everything below working. The
[release notes](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases) say what changed in each
version. Parts of the game that haven't been played through yet will have bugs: please send them from the
launcher's **Report a bug** page, or open an [issue](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/issues).

What works:

- The intro and attract movies, with sound, and every top-level menu.
- GT Mode: the world map, events and championships, licences, dealers and buying cars, tune shops, GT Auto,
  the garage, car settings and the Driving Park.
- Arcade: single races and Time Trial on the circuit, city, and dirt and snow courses, through to the results
  and the replay.
- Replays: saving and loading, the Replay Theater, and replays saved on PCSX2.
- Photo mode.
- Sound: menu effects and music, engines, tyres and race music, with the PS2's reverb.
- Saves in the PS2's own memory card format.

## Z-tune

Z-tune is this port's overhaul of GT Mode: new races, rules, cars, parts, menus and effects for retail GT4. It runs on
your own GT4 disc and your existing GT4 save.

![The title screen with Z-tune on](docs/screenshots/ztune-title.jpg)

**To turn it on,** choose **Z-Tune** when the launcher first starts (it is the recommended choice), or use the switch on the
launcher's **Z-tune** page or under ReGPU, Enhancements on the game's own Options screen. Each of its 66 features has its own switch on that page, so you can keep
the ones you like and leave the rest.

### On the track

| Car damage | Backfires |
|---|---|
| ![A BMW M3 with a crushed front](docs/screenshots/ztune-damage.jpg) | ![A BMW M3 backfiring at night](docs/screenshots/ztune-backfire.jpg) |

- **Car damage,** by [Aiden-Piercee](https://github.com/Aiden-Piercee): crashes dent the bodywork, scuff the paint and
  break lamps and glass, and hard ones tear off bumpers, bonnets, boots, spoilers and mirrors. Sliding along a wall or
  another car leaves scratches down that side, and cars leave their paint on each other. Every car in the race can
  be damaged, and a pit stop mends yours. It only changes how cars look, unless you turn on **Damage affects driving**.
- **Cockpit view,** by braaap-stututu: drive from the driver's seat, with live dials, a driver who steers, shifts and works
  the pedals, and working mirrors if you turn them on. The launcher downloads the cars' **3D interiors** (365 MB) by
  itself when Z-tune is on; you can stop or remove them in Z-tune, **Races**. Without them, the view shows a steering
  wheel and dials. **Camera** in the
  pause menu changes the seat, the field of view and how much the view moves.
- **Modern controller layout:** R2 accelerates, L2 brakes, Cross shifts up and Square shifts down. Buttons you set up
  yourself stay as they are.
- **Backfires that suit the car:** small blue pops, turbo fireballs, V8 and V12 jets, rotary flashes and rally anti-lag
  bangs. They light up the road, and each kind of car has its own sounds.

### Races of your own

| Event Synthesizer | Championship Builder |
|---|---|
| ![The Event Synthesizer](docs/screenshots/ztune-synthesizer.jpg) | ![A six-round season in the Championship Builder](docs/screenshots/ztune-championship.jpg) |

- **Event Synthesizer:** make a single race. Choose the course, laps, difficulty, rivals, number of cars (2 to 6) and a
  rolling or standing start, then race it for prize money.
- **Championship Builder:** make a season of your own, with the courses, entry rules, length and difficulty you want. It
  is saved, so you can come back to it. Winning a championship wins a prize car.
- **Driver levels:** both give XP, up to level 30. Levels raise their prize money and bring discounts at the maker you
  race most.
- **Randomizers:** draw GT Mode's prize cars (events, licences, missions and game completion) from every car in the game, and its event tracks from every tarmac circuit, by a seed. The same seed always gives the same
  game, so you can share it.

### Buying and selling cars

| The Auction | This week's cars |
|---|---|
| ![Bidding on a race car, with the bidders' clipboard](docs/screenshots/ztune-auction.jpg) | ![The Auction's six cars of the week](docs/screenshots/ztune-auction-list.jpg) |

| Random used car lots | A tuned car's parts |
|---|---|
| ![Used cars with RARE and TUNED badges](docs/screenshots/ztune-used-lots.jpg) | ![The dealer's clipboard of fitted parts](docs/screenshots/ztune-parts.jpg) |

| Trade-in | Quick Menu |
|---|---|
| ![Trading a Fiat Panda in for a Daihatsu MOVE](docs/screenshots/ztune-trade-in.jpg) | ![The Quick Menu over the World Map](docs/screenshots/ztune-quick-menu.jpg) |

- **The Auction:** a place on the World Map with six cars a week, three of them race cars. They open well under their
  value, and you bid against rivals to win them. You can sell your own cars there too, one a week.
- **Random used car lots:** each save gets its own mix of used cars every week, with different paint, mileage and
  prices. The dearest finds wear a **RARE** badge.
- **Tuned used cars:** about one in eight comes with parts fitted and a **TUNED** badge. Its **Parts** button brings up
  the dealer's clipboard, with every part, its grade, and power and weight against the stock car's.
- **Trade-in:** at every dealer, the car you're in can go towards the next one. If yours is worth more, you get the
  difference.
- **More cars to buy:** cars hidden on the disc, a Vauxhall dealership, weekly 20% sales at three makers, and prize cars
  on sale once you've won them. The hidden cars are in Arcade too.

### GT Mode co-op (beta)

**Co-op is a beta feature:** it needs more testing between real PCs, so expect some bugs, and please report them.

Play GT Mode with up to five friends, each with your own save, garage and cars. **Co-op** is a place on the World Map: one player
starts a session and gives the others its join code, and Discord's Join button works too. You see each other's pointers on the
map, race the same events together, and if one of you wins, you all do. While you are connected, everyone sees the same used cars.

- Players connect to each other directly, so a strict router can stop two of you from meeting.
- A shared race has up to 32 cars, licences and missions stay solo, and there is no Co-op in a campaign.
- Turn it off with **Co-op** in the launcher.

### Carzlocke

A roguelike mode on the title menu, under Gran Turismo Mode. You start with one cheap car and a map of branching stops: races,
used car lots, auctions, parts and chance events, with a boss at the end of each of eight stages. **Lose a race and you lose the car
you raced.** The finale asks for a garage, not one car: four finalists and then the champion, and a car that wins is done. Each run is
different and keeps its own save, so your career isn't touched. [How it works](docs/CHALLENGE-RUN.md).

### Tuning and GT Auto

- **More parts for more cars:** turbo kits, superchargers, displacement, stage 3 engine tuning, close gearboxes and AWD
  conversions for cars GT4 sells none for. Parts are fitted at once, with no waiting.
- **Paint shop, Full Restoration and the makers' own wheels** at GT Auto.
- **Car corrections:** weights, balance, grip, downforce and torque put right for 185 cars.

### Getting around

- **Quick Menu:** press Select to jump to the garage, dealers, GT Auto, used car lots, licences and more.
- **Car descriptions** and engine names at the dealers, more garage columns to sort by, and event pages that show the
  prize car, the opponents and which of your cars can enter.

### Every feature

<details>
<summary><b>All 66 features, as they are on the launcher's Z-tune page</b></summary>

**GT Mode rules**

| Feature | What it does |
|---|---|
| Extreme Events at International B | Extreme Events ask for an International B licence, not A. |
| Endurance events at 20% | Endurance events open once 20% of the game is done. |
| Rigidity Refresher price | A quarter of the car's value, up to 35,000 Cr. |
| Power limits include the exact value | A car with exactly an event's power limit may enter. |
| Any car in events already won | Once every race of an event is won, any car may enter it. |
| Cylinder rules | Four, Six and Eight-Plus Cylinder events check the engine. |
| Shorter endurance races | 1000 Miles! and the Formula GT championship, a third as long. |
| Road cars start on road tyres | New road cars come on N3 tyres; sports tyres are bought at the tune shop. |
| Dirt and snow tyres for rally cars | Race cars that can take dirt tyres own a set of each. |
| More older used cars | Some everyday used cars make room for older ones, week by week. |
| Random used car lots | Each card gets its own used cars each week; some come tuned or with high mileage. |
| The Auction | A World Map place with six cars a week, race cars among them, won by bidding against rivals. |
| Trade-in at the dealers | Part-exchange the car you are in: what it sells for comes off the new one's price. |
| Dealership sales | Each week three makers sell their cars for 20% less. |
| Cheat codes at any time | GT4's button codes for money, gold results and licences work from the first day, not after 365. |
| Prize cars on sale once earned | A prize car no shop sells is at its maker's once its event is won. |

**Cars and parts**

| Feature | What it does |
|---|---|
| Car corrections | Weights, balance, grip, downforce, torque and more for 185 cars. |
| Power on every car's sheet | Power and torque where GT4 prints ----. |
| Hidden cars on sale | Cars on the disc that no shop sells: the Mini 1.3i, the Altezzas, the Esso cars and more. |
| Vauxhall dealership | Six Vauxhalls in the British showroom. |
| Ford GT without stripes | Sold beside the striped one. |
| Turbo kits for more cars | Stages 1 to 3 for the road cars GT4 sells none for. |
| Superchargers | For 110 road cars. |
| More displacement for every car | GT4's one bore-up, for every tunable car but the rotaries. |
| Stage 3 engine tuning | For the 11 road cars GT4 stops at stage 2. |
| Close and super-close gearboxes | For the cars GT4 sells only a close one, or none. |
| AWD conversions | For two-wheel-drive road cars, 25,000 Cr. |
| Missing parts | Dirt and snow tyres for every road car, nitrous for four more; intercoolers need boost. |
| Parts fitted at once | No timer bar, no question: a bought part is on the car. |

**GT Auto**

| Feature | What it does |
|---|---|
| Paint shop | Repaint your car in any of its colours, 5,000 Cr. |
| Full Restoration | Engine, oil and body as new, the mileage back to 0. |
| Maker wheels | The makers' own wheels at the Wheel Shop. |

**Menus**

| Feature | What it does |
|---|---|
| Z-tune logo on the title screen | Under the Gran Turismo 4 logo. |
| Quick Menu on Select | Jump to any place in GT Mode. |
| L1 and R1 jump by 10 | In lists and sliders. |
| L2 and R2 on the world map | To GT Auto and Tuner Village. |
| Makers A to Z in the garage | The garage lists its makers in alphabetical order. |
| Garage columns | Engine, displacement, length, year, mileage and oil, to show and sort by. |
| Owned cars marked | "(owned)" after a car's name in the showrooms and used car lots. |
| Car descriptions | A Description button in the dealers, and a line in the garage's car view. |
| Engine names | On the spec sheet and in the descriptions. |
| Fixed car names | 102 names with their spacing and slips put right. |
| Gear chart lines | Upright lines at 100, 200 and 300 km/h in the Gear Ratios chart. |
| The week on Home | The week number after the days. |
| Your car on Home | Its power, weight and engine under the garage door. |
| Prize car on event pages | The car an event gives, on its page. |
| Prize car's paint name | On the prize screen. |
| Best A-spec points on event pages | Your best A-spec points for the event, on its page. |
| Opponents on event pages | Every car an event's first race can give you. |
| Garage from an event's page | When an event does not take your car, your garage with only the cars it does. |
| Your best licence times | On the licence pages. |
| Licence and mission prize cars | Shown in the licence hall and the missions. |
| Next prize car and course | In Game Status. |
| Different cars owned | "3 cars (3 of 721)" in Game Status. |
| Ask before the Replay Theater | A question before the Replay Theater opens. |
| Course Registration of any course | Courses not open yet can be registered too. |
| Arcade laps up to 99 | Options, Arcade and 2 Player (GT4: 50). |
| Hidden options shown | The two option pages GT4 keeps for controller 2. |

**New races**

| Feature | What it does |
|---|---|
| Event Synthesizer | Make your own races. |
| Championship Builder | Make your own championships. |

**On track**

| Feature | What it does |
|---|---|
| Modern controller layout | Accelerate with R2 and brake with L2, shift up with Cross and down with Square. A button layout you set up yourself stays as it is. |
| Rolling or standing time trials | Time trials and solo practice ask how you want to start: rolling, or standing on the grid. See [docs/SOLO-STARTS.md](docs/SOLO-STARTS.md). |
| Cockpit view | Drive from the driver's seat: change view goes there after the bonnet. Convertibles race with their roofs down. By braaap-stututu. |
| New exhaust flames | Backfires that differ from car to car: pops, crackles, fireballs, long jets and anti-lag bangs. |
| New backfire sounds | A bang for every flash of the new exhaust flames, and a different one for each kind of car. |
| Car damage | Crashes dent the bodywork, scrapes scratch the paint, hard hits break lamps and glass and tear parts off, on every car. The driving stays GT4's own. By Aiden-Piercee. |

All are on when Z-tune is on. Car damage also has the **Damage affects driving** switch, off by default; licences, time
trials and LAN races never use it.

</details>

![Z-tune's features in the launcher, each with its own switch](docs/screenshots/ztune-launcher.jpg)

### Spec II content, from your own copy

Z-tune is complete without it, and includes none of Spec II's files. If you have your own **Spec II 1.10** disc image,
choose it on the launcher's Z-tune page, under **Spec II content**, and the game reads these from it while it runs:

- Ten more cars at the dealers and in Arcade, and more paints for 13 of GT4's cars.
- 21 more events, and Spec II's changes to GT4's own.
- Circuit de la Comunitat Valenciana.
- Its turbo kits, AWD conversions and supercharger.
- Its engine and exhaust sounds.

## Rygar Edition

A mod by Rygar Nelson, version 1.3.3, rebuilt for this port and included in it. It is a mod of its own, not a part of Z-tune:
the two work together, or each without the other. Its heart is time and weather that change while you race.

**It is off until you turn it on:** the switch is on the launcher's **Z-tune** page, under **Rygar Edition**, and in the game under **Options**, **ReGPU**,
**Rygar Edition**. Each part has a switch of its own.

- **Dynamic time and weather:** the clock runs and the sky changes as you race: dawn, noon, dusk and night, with rain,
  storms, sleet, snow and fog. The road wets, floods, whitens and dries little by little, with less grip on it. It needs the
  native renderer, and a night storm can halve the frame rate.
- **Snow tyres for every car:** buy them, start any race on them, and change to them and back in the pits. The modern computer
  drivers do the same. They hold far better on snow, and less on tarmac.
- **Real clutch and gearbox:** with a clutch pedal and an H-shifter, each car is driven with the gearbox it really has, and it can
  stall, grind its gears and wear its clutch. This part is off until you switch it on. See [docs/GEARBOX.md](docs/GEARBOX.md).
- **Race weekend:** a qualifying session, alone on the track, sets the grid. The Beginner cups start standing on the grid,
  and the open car and wagon cups roll off.
- **Rules:** time penalties for contact, walls, cones and leaving the track with all four wheels. A very hard impact
  disqualifies you.
- **Economy:** the top three are paid more and the others nothing. Beginner races use no fuel and no tyres.
- **Used car dealer:** all used cars on one page, with sorting and filters. With Z-tune on, its tuned and rare cars, the Parts
  clipboard and trade-in work there too.
- **Circuit Experience:** circuits to learn sector by sector and then as a whole lap, with medal times, cups and prizes. It has
  its own place on the World Map.

It keeps its progress in a file of its own beside the memory card. Switched off, the game is as it was, and your save works
without it. It is new here: VR, triple screens and steering wheels have had little testing with it.

## Game presets

The launcher's first start offers **Enhanced** and **Z-Tune**, which is Enhanced with [Z-tune](#z-tune) on. Choose **Original** or
**Original HD** in the launcher under **Options**, **Experience**, for GT4's 4:3 framing, 60 Hz physics, original car detail, HUD, cameras and sound filter. Both leave
the right stick available for GT4's own controls. Changing individual choices shows **Custom**.

| Preset | Picture | Driving and sound |
|---|---|---|
| Original | 1× GS sampling for the 640×448 scene, 4:3 | GT4 timing, cameras and sound filter |
| Original HD | Window resolution, 4:3 | Same as Original |
| Enhanced | Window aspect, high car detail, Sharp UI, Clarity and texture packs | 360 Hz, extra camera and right-stick controls, trigger effects and clear sound |

Presets leave the disc, saves, bindings, wheel setup, display mode and race rules alone. GT7 tone
mapping, sharper textures and anti-aliasing are opt-in. The Original presets target the PS2 look. The
PC still presents a progressive image and small rasterization differences remain.

Existing installations keep their settings. For a minimal new `gt4.ini`, use `settings_version = 4`
and `profile = original_hd`, `original` or `enhanced`. Explicit keys take precedence regardless of
their order. Use the launcher to replace the preset's values together in a fully populated file.

## What the port adds

### Picture

- **Resolution:** any window or screen size, drawn at the screen's own resolution (native, the default) or from 1x to 6x the PS2's.
- **Ultrawide races:** on 21:9 and 32:9 screens, races fill the screen with a wider view. The HUD, mirror and
  race menus stay in the middle at 16:9. Menus and movies are 16:9 with bars.
- **Car detail:** GT4 swaps rival cars for simpler models from about 8 metres away. High keeps the detailed ones three
  times as far, Ultra ten times (it costs speed with a big grid). High by default; change it on the in-game ReGPU
  Graphics screen or in the launcher.
- **Texture packs made for PCSX2:** put a pack's folder (`SCUS-97328`, or its `replacements` folder) in a folder named
  `textures` beside `gt4pc.exe`. PNG, JPG and DDS pictures are read. **Texture packs** on the in-game ReGPU Graphics
  screen or in the launcher turns them off.
- **Mods:** replace GT4's own files (cars, courses, sounds, menus) without touching your disc image. Install them in
  the launcher's **Mods** page from a zip, a folder or loose files, and switch them on and off there.
  [docs/MODS.md](docs/MODS.md) covers installing them, making one and packing it for others,
  and the commands scripts and AI agents can use.
- **Sharp UI:** the race HUD and the menus' lettering redrawn by hand to match GT4's, so they're sharp at any
  resolution. It's a remake, not an upscale. On by default; the launcher turns it off under Options, Graphics, Advanced, **Race HUD**.
- **Clarity mode** (full-resolution effects, filtered scaling) and an optional deflicker filter.
- Shaders are compiled once and cached, so races don't hitch on new effects.
- **New renderer** (0.8.0, by [braaap-stututu](https://github.com/braaap-stututu)): cars and tracks are drawn on the
  graphics card instead of being worked out on the processor first. **Older renderer** in the launcher (Options,
  Graphics, Advanced, **Fixes**) draws races the way 0.7.3 did.
- **GT7 tone mapping,** off by default, in the launcher under Options, Graphics, Advanced, **Colour**. In the game, F6 sharpens textures and F5 trades smoother 3D edges for
  speed; `msaa` in `gt4.ini` (2, 4 or 8) smooths the race scene's edges.
- **Widescreen by default:** GT4's own 16:9 option follows the shape of your window, so new games and old saves are
  16:9 without visiting GT4's Options. Pick 4:3 under Aspect ratio to play it the PS2's way.
- **Triple screens and VR** (experimental, not yet tried on real hardware): three screens each drawn from its own
  angle (Options, Graphics, Advanced, **Three screens** in the launcher; F7 adjusts), and OpenXR headsets as a virtual screen or head-tracked stereo races
  (**VR**, in the same place; F8 recentres).

### Sound

- **Clear sound:** effects and engines keep more of their high notes than on a PS2. On by default; Sound filter on
  the in-game Enhancements screen, or Clear sound in the launcher, switches to the PS2's own softer filter.

### Driving

- **360 Hz car physics** by default; the launcher can set it back to the PS2's 60 Hz. Replays play at the rate
  they were recorded at. See [docs/PHYSICS-360HZ.md](docs/PHYSICS-360HZ.md).
- **Extended Grid:** 6 (GT4's own) to 128 cars in Arcade races, GT Mode events and championships. The difficulty
  isn't rebalanced: you still start last, so every extra car is one more to pass. A GT Mode event with fewer
  rivals on its list than the grid needs uses some of them twice. Every car adds work for the CPU: past about
  48 cars even a fast PC can't always keep the race at full speed, and the largest grids are there for the
  spectacle. With large mod cars installed the grid may stop short of 128, at what fits in the game's memory.
- **Career lap multiplier** (part of Extended Grid): GT Mode events and championships can run 1.25x to 10x their laps,
  for more time to work up from the back. Endurance races, licences and missions keep their length, and prize money
  doesn't change. Set it in the launcher or on the game's own Options screen.
- **Race options,** each GT4's own way unless you choose otherwise: every race with a rolling or a standing start,
  the long waits in missions 25 to 34 skipped (the other cars keep their head start), and ASM and TCS off in GT
  Mode without changing every car. In the launcher under Options, **Races**, and on the game's own Options screen.
- **Your own events:** races and championships you write as small text files join GT Mode's event halls, with your
  choice of courses, cars, rules and prizes. See [Your own events](#your-own-events).
- **Data patches:** small text files change the numbers of GT4's cars and events: power, weight, gears, prices, laps,
  prizes and more. See [Data patches](#data-patches).
- **Your own paint colours** for GT4's cars, from small text files. See [Your own paints](#your-own-paints).
- **Steering wheels of any make,** with force feedback: Logitech, Thrustmaster, Fanatec, Simagic, Moza, Simucube
  and others. GT4 sees a Logitech Driving Force Pro, the wheel it was made for. Separate pedals, H-shifters,
  handbrakes and button boxes work alongside it, and every control can be bound in the launcher under Options, **Controls**.
  See [docs/WHEELS.md](docs/WHEELS.md).
- **Controllers, keyboard and mouse:** Xbox-style (XInput) controllers, the DualShock 4 and the DualSense, all
  with analogue triggers; keyboard driving, and the mouse in the menus and the pause menu. The sticks' deadzones can
  be set in the launcher under Options, **Controls**.
- **Ultracam:** an extra chase view in the style of Forza Motorsport's, after GT4's own in the change-view cycle.
  Its settings are on the race pause menu under **Camera**, and change the view live.
- **GT3 style camera:** GT4's own chase view follows the car as loosely as Gran Turismo 3's did, so the car turns in front of
  the camera in corners. Off by default; switch it on in the launcher
  (Options, Graphics, Advanced, **Cameras**) or on the game's own Options screen (ReGPU, Cameras).
- **Your own race cameras:** views you place off the car in a `cameras.ini` (helicopter, wheel, bumper looking back,
  whatever you like), added to the change-view cycle after the chase views. See [Your own cameras](#your-own-cameras).
- **Race gauge:** four gauges to choose from (an open arc, a 90s digital bar, a painted clock and a ring round
  the gear) in place of the chase view's digital revs, gear and speed. Off by default, in the launcher under Options, Graphics, Advanced, **Race HUD**.
- **Look around** in races with the right stick.
- **Turn the cars in the showrooms**, the garage and Arcade's car selection with the right stick, and click
  it to zoom in or out. Two seconds after you let go, the car turns by itself again.
- **Rumble**, from GT4's own DualShock 2 vibration (Options > Vibration turns it off).
- **DualSense triggers:** the brake trigger stiffens with speed and throbs as the ABS works, and the throttle buzzes
  as the driven wheels slip. They work on L2 and R2 when GT4's controller options have the brake and the throttle
  there. **Trigger effects** in the launcher (Options, Controls) turns them off.
- **Settings in the game:** the game's own Options screen has a ReGPU section: graphics, enhancements and the wheel,
  most of it changing at once.
- **A race HUD of your own:** Race HUD and Race meters on that screen show or hide each part of it: course map,
  position, lap counter, lap times, speedometer, rev counter, gear, G meter, tyres, fuel and more.

### Launcher

![The launcher's Play page: your garage, your car and your career](docs/screenshots/launcher-garage.jpg)

It looks and works like GT4's own menus, with a controller, the keyboard or the mouse, and opens on your garage, with your car as
it is in your save. The first start asks for your disc (unless the installer had it), the experience and how you drive. An
update keeps your settings and saves, and asks none of it again.

| Choosing the experience | Controls |
|---|---|
| ![The launcher's first start, with Z-Tune recommended](docs/screenshots/launcher-experience.jpg) | ![Controller, steering wheel, or keyboard and mouse](docs/screenshots/launcher-controls.jpg) |

- **Play, Z-tune, Mods, Saves, Options, Report a bug** and **Update,** each with a page of its own. Graphics, sound, controls and
  race options are under Options.
- **Button layouts** (Options, Controls): Modern, Forza, Bumpers, Original, or your own. New players start with Modern: R2 and L2
  are the pedals.
- **Older renderer** (Options, Graphics, Advanced, Fixes): a fallback that draws races the way 0.7.3 did, if the new renderer gives you
  trouble on your PC.
- **Memory cards** (Saves): any number of cards, with backups, export, and copying a save from card to card.
  It imports PCSX2 memory cards and `.psu` saves, so a save from PCSX2 or a real PS2 carries on here.
  A Spec II save can be [converted for Z-tune](#bring-your-spec-ii-career-to-z-tune).
- **Cheats** (Saves): infinite money, all licenses complete and everything unlocked in Arcade, switched on for
  each card. Turn one off and the card's own money, licenses and unlocks come back.
- **The European soundtrack** (Options, Sound): GT4 came out with other music in Europe, 97 songs in the Jukebox instead
  of 65. Choose your own European disc image (SCES-51719, an `.iso`) and its music plays in races and menus in place of the
  American disc's, which the game still runs from. It's read from your image as you play: nothing is copied, and no music
  comes with the port.
- **Gran Turismo 2 music** (Options, Sound): an optional pack that adds GT2's nine menu songs to GT4's menus,
  beside GT4's own. Choose your own GT2 disc image, the GT Mode (Simulation) disc, as a `.cue`, `.bin` or `.iso`,
  and the launcher makes the songs from it. No GT2 music comes with the port.
- **Your own MIDI songs:** put `.mid` files in a folder named `midi` beside `gt4pc.exe` and GT4 plays them on the World
  Map, GT Mode's main menu, every other time you open it. The other menus keep their own music. GT4's own music player
  plays them, with GT4's own instruments, off your disc. Not in races.
- **Your own mp3 songs:** put `.mp3` files in a folder named `mp3` beside `gt4pc.exe` and they join the Jukebox Library
  (the music icon at the top right of the World Map), with the title, artist and genre from their tags, or from a file
  name like `Artist - Title.mp3`. Play them there, and add them to the Race or Slideshow playlist like GT4's own songs.
  Up to 63 songs (31 with the European soundtrack), read when the game starts; a song whose file goes leaves the playlists.
- **Telemetry for SimHub:** revs, gear, speed, pedals, G-forces and more in Forza's Data Out layout, for dashboards
  and motion rigs (Options, Connections, **Telemetry out (SimHub)**).
- **New computer drivers:** they see you and each other, leave room, and slow down for rain and snow. They come on with
  [Rygar Edition](#rygar-edition), or by themselves in the game under Options, ReGPU ([how they work](docs/AI-DRIVERS.md)).
- **Discord status:** your Discord profile shows the menu you're in, or the course, car, lap and place in a race
  (Options, Connections turns it off).
- **Mods that add cars, makers, rims and tracks,** in GT4 Revisited's form, installed from the Mods page.
- **Updates** (Update) and **bug reports** (Report a bug).

## Performance

Measured on the developer's PC during development (a desktop CPU and a 12 GB graphics card), with the AI driving.
Your numbers will differ; they show what costs what.

| Test | Result |
|---|---|
| Tsukuba, 1920x1080 native, uncapped, 64-bit, by grid size | 6 cars 659 fps, 16 cars 604, 24 cars 593, 32 cars 380-480 |
| New renderer against the old one, Hong Kong | about 1.6 times the frame rate |
| Graphics memory, 16 cars at 6x render scale | 5.2 GB (12.2 GB before 0.8.0's fix), 103 fps |
| GTX 970 (4 GB), a race | 90 fps at 3x (1.75 GB), 72 fps at 4x (2.35 GB) |
| Car detail Ultra, 16 cars | about 25% slower than High; High costs nothing measurable |
| Lamp flare check made asynchronous (0.6.x), Seattle and Hong Kong | about 70 fps to about 200 |

What limits it:

- **Grid size** is the CPU: every car is physics, AI and sound work. Past about 48 cars even a fast PC can't always
  keep the race at full speed.
- **Uncapped frame rate** is mostly the translated VU1 code (the PS2's geometry processor), which builds every
  picture on one thread, then the graphics card at high render scales.
- **Graphics memory:** high render scales on ultrawide screens use a lot of it. If a race drops to a few frames a
  second after a minute, lower the internal resolution.
- Compare settings back to back: busy background programs and Windows' core sharing can move the frame rate by 30%.

## Gran Turismo 4 Spec II

**The port doesn't run the Spec II mod.** Releases up to 0.9.9 had an old, separate Spec II game beside GT4. It was no
longer supported, and it is gone from 0.9.10 on: [Z-tune](#z-tune) replaces it. If the launcher has already installed it
for you, it stays on your PC, and the launcher's Options still have it.

If you have your own Spec II 1.10 disc image, Z-tune can still
[add its cars, events and engine sounds](#spec-ii-content-from-your-own-copy).

### Bring your Spec II career to Z-tune

GT4 can't load a Spec II save, so the launcher converts it. In **Saves**, choose **Import a file** and pick your PCSX2
memory card or `.psu` save (a Spec II card already in the list works too), then choose **Convert for Z-tune**. You get a
new card, and the Spec II one is left as it was.

- **What comes along:** money, days, every car with its tuning, paint, wheels and mileage, race results and A-spec points,
  a championship in progress, licenses, missions, lap records, prize cars, the diary and most options. Photos and films
  come too when you import the whole memory card (a `.psu` holds only the game's save).
- **What can't:** replays and ghosts, race numbers, the online account, a few of Spec II's own options, and results of the few races Z-tune doesn't have. A championship
  in progress starts over if it has a different number of races in Z-tune, as nine of them do.
- **What looks different:** Z-tune has some other races than Spec II, so the completion percentage and A-spec total
  can be different. The launcher says what changed, and keeps the whole list in `converted.txt` on the new card.
- **Your Spec II 1.10 disc image** isn't needed to convert, but a save with Spec II's own cars, paints or wheels, or a
  championship in progress from its own events, needs it. [Choose it](#spec-ii-content-from-your-own-copy) before you convert.
- Only saves from **Spec II 1.10** have been tried. If something looks wrong, please send a report from the launcher's
  **Report a bug** page or open an [issue](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/issues).

## Known issues

- **Mac:** new, and only run on one MacBook Air M1. Sound and controllers have had little testing, and some options
  aren't there yet ([Mac](#mac)).
- **Deep Forest Raceway reversed:** the picture turns white for a moment (reported on AMD graphics).
- **Split screen:** reported not to work, with the cars missing
  ([#2](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/issues/2)).
- **The game closes straight after Play** ([#1](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/issues/1)):
  0.5.2 works around memory that Kaspersky reserves inside the game. Not yet confirmed on a PC with Kaspersky. If
  yours still closes, please send a report from the launcher's **Report a bug** page.
- **Data patches and replays:** a replay, licence demo or title-screen replay can play out differently while a patch
  changes a car in it.
- **Extended Grid:**
  - You hear the engines of the eight loudest cars around you.
  - Saved replays keep the first eight cars; pit crews and B-spec show the first six.
  - Saving partway through a championship and continuing later hasn't been tested with more than six cars.
- **Triple screens and VR** haven't been tried on real triple-screen or headset hardware yet.
- **Linux** has only run under Wine in WSL2 on a software Vulkan driver, not yet on a real Linux graphics driver.
- **Spec II's cars:** a save that owns one needs its data, which the game keeps in `specii_cars.bin` beside itself and in `memcard`.
  Take the whole `memcard` folder when you move a save. Without the data the car has no name in the garage, and drives as a
  stock Honda CR-X. Choosing your Spec II disc image once brings it back.
- **GT Mode:** long championships and endurance races haven't been played through yet.
- **Wheels:** not every brand has been tried. If yours pulls the wrong way, turn on **Invert force feedback** in the
  launcher (Options, Controls, Steering wheel); if a pedal, button or shifter is wrong, please send a report and say which devices you have.
- **Ultrawide:** split screen and photo mode stay 16:9.
- **Picture:** the brightest highlights are a few levels darker than on PCSX2, and some very minor graphical glitches
  remain.
- **Speed:** the fly-by before a race can drop frames on slower CPUs.
- **Sound:** levels and reverb haven't been compared with PCSX2 recordings yet.

## Credits

- **[zer0ducksgiven](https://github.com/zer0ducksgiven)**: creator and sole developer of this PC port, and a
  [contributor to gt4-decomp](https://github.com/gustavocanepa/gt4-decomp/pulls?q=is%3Apr+author%3Azer0ducksgiven+is%3Amerged).
- **Car damage** by [Aiden-Piercee](https://github.com/Aiden-Piercee).
- **Cockpit view** and its interiors by braaap-stututu.
- **[Rygar Edition](#rygar-edition)** and the [launcher's](#launcher) new design by [RygarNelson](https://github.com/RygarNelson).
- **[gt4-decomp](https://github.com/gustavocanepa/gt4-decomp)** by Gustavo Canepa and contributors (MIT).
  This port exists because of their work: a matching decompilation of GT4's engine, 98% of its functions,
  which is the game code this port compiles. Their project in turn builds on
  [OpenAdhoc](https://github.com/Nenkai/OpenAdhoc) and the
  [Gran Turismo Modding Hub](https://nenkai.github.io/gt-modding-hub/)'s format documentation, which this
  port also uses (the GT4 volume format, for one).
- **[ReGPU](https://github.com/zer0ducksgiven/ReGPU)** (MIT): the renderer's design and code
  ([third_party/regpu](third_party/regpu)).
- **[GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited)** (MIT), the engine of
  [GT4 Revisited](https://github.com/matt-pulsipher/GT4-revisited): the sound filters' table and design,
  how PCSX2 names the pictures of a texture pack, the format of event files, the columns of GT4's car tables, how a car's paints are kept, what the DualSense's triggers do, the idea and settings of
  your own race cameras
  ([third_party/gt3-revisited](third_party/gt3-revisited)), and the form of mods that add cars, with GT4 Revisited's
  code that reads them ([src/hal/gt4r](src/hal/gt4r)).
- [PCSX2](https://pcsx2.net/): the reference the picture and sound were checked against. No PCSX2 code is
  used.
- [xxHash](https://github.com/Cyan4973/xxHash) by Yann Collet (BSD 2-Clause, [third_party/xxhash](third_party/xxhash)).
- [libchdr](https://github.com/rtissera/libchdr) by Romain Tisserand (BSD 3-Clause, with miniz, Zstandard and the
  LZMA SDK; [third_party/libchdr/NOTICE.txt](third_party/libchdr/NOTICE.txt)) for CHD disc images.
- [zlib](https://zlib.net/) (zlib licence), [Photino.NET](https://www.tryphotino.io/) (Apache 2.0) for
  the launcher.
- **[Fredrik Johansson](https://fredrikj.net)**: the Auction's music, "maybe", from his
  [MIDI collection](https://github.com/fredrik-johansson/midi) ([CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/)),
  played on GT4's instruments.
- [TeX Gyre Adventor](https://www.gust.org.pl/projects/e-foundry/tex-gyre) by the GUST e-foundry (GUST Font
  License) for the PC font option.

## How it works

- **Game code:** gt4-decomp's C and C++ (`src/game`, imported at the revision in
  [src/game/decomp.lock](src/game/decomp.lock)), compiled with clang-cl for 64-bit Windows
  ([docs/X64.md](docs/X64.md)). Functions the decomp
  doesn't have in C yet are recompiled from the PS2 code. Where the PS2
  and the PC disagree (calling conventions, float maths, 64-bit values) the fix is a per-function override in
  `src/game/override`; checkers in `tools/check_*.py` find each class of mismatch.
- **EE kernel and IOP:** threads, semaphores, interrupts and the IOP's servers (disc, memory card, sound,
  music streaming, pad) are native (`src/hal`).
- **Graphics:** the Graphics Synthesizer is replaced by a Direct3D 12 renderer; the VU1 microcode the game
  uploads is translated to native code (`tools/vu1_translate.py`).
- **Sound:** the SPU2 is reimplemented natively and mixed through WASAPI.
- **Launcher:** `launcher/` is the settings and update app (C#, .NET 10, Photino/WebView2): resolution,
  display mode, image quality, the disc image, wheels, memory cards and backups, and updates from this
  repository's releases.

[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) has the full design.

## Installing

Download `GT4-ReGPU-Setup-<version>.exe` from [Releases](https://github.com/zer0ducksgiven/Gran-Turismo-4-ReGPU/releases)
and run it. It installs per user (no administrator rights) and asks for your disc image, which must be
exactly this one:

| | |
|---|---|
| Game | Gran Turismo 4, USA (NTSC-U), version 1.01 |
| Serial | SCUS-97328 |
| Size | 5,314,478,080 bytes |
| SHA-1 | `5b1dbf056f45f8023e8e4958e6d7deb31fc64a47` |
| MD5 | `b179e241b9e696063a8c915f1bde78e1` |
| CRC32 | `d1d25931` |

The installer reads the whole image to check it (about a minute). Other versions and regions don't work:
the port is compiled from this disc's code. Your image stays where it is; the port reads it while it runs.

**CHD images** work too: MAME's compressed disc images, about 15% smaller here, made from the `.iso` with
`chdman createdvd -i "SCUS-97328 (1.01).iso" -o gt4.chd` (chdman comes with
[MAME](https://www.mamedev.org/release.html)). The installer checks one from the SHA-1 it records of the disc,
which is the table's, so it needs no full read. The port reads it through
[libchdr](https://github.com/rtissera/libchdr) (BSD-3-Clause). Spec II still needs `.iso` images.

**On a Mac** with Apple Silicon, download `GT4-ReGPU-Mac-<version>.zip` instead and follow [Mac](#mac).

**Portable:** `GT4-ReGPU-Portable-<version>.zip` holds the same files with nothing to install. Unpack it anywhere you
can write to (not `Program Files`) and run `launcher\GT4Launcher.exe`, which asks for your disc image. Saves
(`memcard`), settings (`gt4.ini`), mods and logs stay in that folder, so you can move it to another drive or PC. Keep
the disc image in the folder too and it moves along: its path is then kept relative to the folder. A folder the
installer made can be moved the same way (its shortcuts and uninstaller stay behind).

The Windows version needs 64-bit Windows 10 or 11 and a Direct3D 12 GPU. The launcher uses Microsoft Edge WebView2, which the
installer downloads if it is missing (with the portable zip, Windows 10 may need it from
[Microsoft](https://developer.microsoft.com/microsoft-edge/webview2/)).

Updates: the launcher's **Update** page checks this repository's releases and installs the newest
`GT4-<version>-patch.zip` over your install. Your saves (`memcard`) and settings (`gt4.ini`) are kept, and
uninstalling leaves them too. Problems: the launcher's **Report a bug** page sends a bug report with your `gt4.log`
(your Windows user and PC names are removed first).

Releases are built with `installer\build-release.ps1` (Inno Setup 6): it stages the port's own files only.

## Building

Needs Visual Studio 2022 Build Tools (C++ workload with the C++ Clang tools), CMake 3.25+, Ninja and
Python 3. The launcher needs the .NET 10 SDK.

1. Get the decomp at the pinned revision (see [docs/GAME-BUILD.md](docs/GAME-BUILD.md)):
   ```bat
   git clone https://github.com/gustavocanepa/gt4-decomp third_party\gt4-decomp
   git -C third_party\gt4-decomp checkout <commit in src\game\decomp.lock>
   ```
2. Build the game library and the executable:
   ```bat
   build64.cmd Release
   ```
   GAME-BUILD.md covers the game library steps (`tools/port_import.py`, `port_build.py`, `port_link.py`). 
3. Build the launcher:
   ```bat
   dotnet build -c Release launcher\GT4Launcher
   ```

### Automated testing

The retail x64 build includes an opt-in localhost TCP automation server, Python SDK (`tools/gt4_auto.py`),
and unit + live E2E test suite (`bash tests/automation/run_all.sh`) for autonomous menu navigation,
direct race spawning, car/spline control, teleporting, deterministic stepping, snapshots, camera/screenshot
capture, and full telemetry/diagnostics. See [docs/AUTOMATED-TESTING.md](docs/AUTOMATED-TESTING.md).

## Running

Start the launcher, choose your disc image and press Play. Or run the game directly:

```bat
build\Release\gt4pc.exe --boot "path\to\SCUS-97328 (1.01).iso"
```

Settings live in `gt4.ini` beside `gt4pc.exe` (the launcher edits it; see
[gt4.ini.example](gt4.ini.example)). Saves go to `memcard\port0` beside it (or the card picked on the launcher's Saves page), in the PS2's
own format.
Alt+Enter toggles borderless fullscreen.

The main game settings (the launcher's Options write them):

| Key | Values | |
|---|---|---|
| `profile` | `enhanced` (default), `original`, `original_hd` | base settings before individual overrides |
| `render_scale` | native, or 1 to 8 | internal resolution: native draws at the window's own resolution (the default); a number is times the PS2's 640x448 |
| `car_detail` | `original`, `high` (default), `ultra` | how far away race cars keep their detailed models: GT4's own distances, 3 times or 10 times them |
| `physics_hz` | 60 to 960, a multiple of 60 (default 360) | car physics steps a second; above 60, races run uncapped |
| `ultrawide` | `true`, `false` | races fill a screen wider than 16:9 |
| `race_gauge` | `original`, `arc`, `sweep`, `heritage`, `ring` | the chase view's revs, gear and speed: GT4's digital readout or one of four gauges |
| `hud_map`, `hud_position`, `hud_lap`, `hud_clock`, `hud_lap_times`, `hud_speed`, `hud_revs`, `hud_gear`, `hud_g_meter`, `hud_tyres`, `hud_fuel`, `hud_aids`, `hud_pedals` | `true`, `false` | each part of the race HUD, shown or hidden |
| `grid_cars` | 6 to 128 (default 6) | Extended Grid: cars in every race |
| `lap_multiplier` | 1 to 10 (default 1) | Extended Grid: GT Mode events and championships run this many times their laps, to the nearest lap |
| `start_type` | `original` (default), `rolling`, `standing` | how Arcade races, GT Mode events and championships start; licences, missions and drag strips keep theirs |
| `skip_mission_wait` | `true`, `false` (default) | runs through the waits in missions 25 to 34 |
| `driving_aids` | `original` (default), `tcs`, `off` | ASM and TCS in GT Mode for every car, without changing the cars' settings |
| `vspec` | `true`, `false` (default) | [Z-tune](#z-tune), the GT Mode overhaul |
| `evo_on` | feature keys, separated by commas (default none) | the Z-tune features that are off at first to turn on (none at present); the launcher's Z-tune page writes it |
| `evo_off` | feature keys, separated by commas (default none) | the Z-tune features to turn off, such as `car_damage,random_lots`; the launcher's Z-tune page writes it |
| `damage_driving` | `true`, `false` (default) | with Z-tune's car damage: it also acts on how cars drive |
| `cockpit_head` | `100` (default), 0 to 200 | with Z-tune's cockpit view: how much the driver's head moves with the car, in percent; `0` or `off` keeps it still. Not in VR |
| `cockpit_mirrors` | `off` (default), `on`, `follow` | with Z-tune's cockpit view: its mirrors show the road behind, at the cost of some frame rate; `follow` turns them with your head (VR) |
| `random_prizes`, `random_tracks` | `true`, `false` (default) | with Z-tune: every prize car, and the events' tracks, dealt out again by the seed |
| `random_seed` | any text, up to 32 characters | the randomizer's seed: the same one always gives the same prize cars and tracks |
| `gt3_camera` | `true`, `false` (default) | GT4's own chase view follows the car as loosely as GT3's did |
| `look_camera` | `true` (default), `false` | use the right stick to turn the race camera |
| `showroom_rotate` | `true` (default), `false` | the right stick turns the car on show in the dealerships, the garage and Arcade's car selection; clicking it zooms |
| `stick_deadzone_left`, `stick_deadzone_right` | `auto` (default), or 0 to 50 | a controller stick's deadzone, in % of its travel; `auto` is about 25 for Xbox-style controllers and 10 for PlayStation ones |

Ultracam's keys (its pause-menu page writes them; values outside the ranges are clamped):

| Key | Default | Range | |
|---|---|---|---|
| `chase_camera` | `true` | | offered by change view (after GT4's chase view) |
| `chase_orbit` | `rear` | `rear`, `middle`, `front` | the point the camera swings round: the car's middle, or about its rear or front axle |
| `chase_fov` | 54 | 35 to 95 | vertical field of view, degrees (GT4's chase view: 48) |
| `chase_distance` | 3.3 | 3 to 14 | metres behind the car (GT4's chase view: about 5.9) |
| `chase_height` | 1.9 | 0.5 to 6 | metres above it (GT4's chase view: about 1.6) |
| `chase_tilt` | -6 | -10 to 25 | degrees further down than looking at the car |
| `chase_swing` | 75 | 0 to 100 | % of the heading lag shown: how far the camera swings out in turns |
| `chase_smoothing` | 10 | 0 to 100 | % how slowly the heading follows the car's (0 stiff, 100 loose) |
| `chase_look_ahead` | 3.25 | 0 to 10 | metres ahead of the orbit point the camera aims |
| `chase_speed_fov` | 12 | 0 to 25 | degrees wider at 250 km/h |
| `chase_speed_distance` | 0.9 | -2 to 4 | metres further back at 250 km/h |
| `chase_shake` | 65 | 0 to 100 | % high-speed shake |

The steering wheel's keys (the launcher writes them, under Options, Controls):

| Key | Default | Range | |
|---|---|---|---|
| `wheel` | `auto` | `auto`, `off`, part of a name | the wheel: auto is the first steering wheel Windows lists |
| `wheel_rotation` | 900 | 90 to 2520 | the rotation the wheel's own driver is set to, degrees (GT4 steers as a 900 degree wheel) |
| `wheel_deadzone` | 0 | 0 to 20 | % of the steering travel around the centre |
| `wheel_steer` | `x` | an axis | the steering axis; `-x` turns it round |
| `wheel_throttle`, `wheel_brake`, `wheel_clutch` | `y`, `rz`, `s0` | an axis | the pedals: `x y z rx ry rz s0 s1`, with `+` or `-` in front for the way pressed (none: away from where the pedal rests at the start) |
| `ffb_gain` | 50 | 0 to 100 | % overall force feedback strength |
| `ffb_constant`, `ffb_damper`, `ffb_spring` | 100 | 0 to 200 | % of GT4's road and tyre forces, its damping and its centring spring |
| `ffb_invert` | `false` | true, false | the road and tyre forces push the other way (for a wheel that pulls the wrong way) |

Wheel, pedal, shifter and handbrake bindings are in `wheel_bindings.ini`, beside `gt4.ini`.

### Your own cameras

Race cameras of your own go in `cameras.ini` beside `gt4pc.exe`: copy
[cameras.ini.example](cameras.ini.example) (beside `gt4pc.exe` in a release) and edit it. Change view goes through GT4's
views as before; after GT4's chase view (and the Ultracam) come your cameras in the file's order. Each one is a
`[camera]` section: a mount (`follow`: behind the car, level, eased after its heading; `body`: fixed to the car,
pitching and rolling with it), the eye's place from the car's middle in metres (`x` right, `y` up, `z` back), the
view's `yaw`, `pitch` and `roll` in degrees, and its `fov`. The game reads the file again when it changes, so you
can edit a camera with a race running. The idea comes from GT3 Revisited's race cameras.
### Your own events

Make a folder named `events` beside `gt4pc.exe`, copy [event.ini.example](event.ini.example) (in `docs` in a release)
into it as `my_event.ini`, and edit it. One file is one event: up to ten single races, or a championship. It goes to
the end of the list in the hall it names. At its first start with an event there, the game writes `names.txt` into the
folder, with the names of your disc's courses, cars and races. Changes show the next time you start the game.

The files use [GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited)'s format. These of its keys do nothing
here: `icon`, `picture`, `prize_cars`, `points`, `grid`, `place`, `start`, and tunes for opponents.

Your save stays a normal GT4 save. Results of your events are kept beside it, in `modevents.ini` in the memory card's
folder; they don't count towards the game's completion, and the diary has the races as ones at a family cup. Take an
event's file away and the event is gone; if you were halfway through its championship, that championship is given up.

### Data patches

Make a folder named `patches` beside `gt4pc.exe`, copy [patch.ini.example](patch.ini.example) (in `docs` in a release)
into it as `my_patch.ini`, and edit it:

```ini
[car:civic_r_97]
power = +10%
weight = 980

[event:am_sunday]
prizes = x2
```

A number is the new value, or a change of the old one (`+10%`, `-50`, `x1.5`). Files work together, in the order of their
names. At its first start with a patch there, the game writes `names.txt` into the folder: every car and event of your
disc, with its numbers. Changes show the next time you start the game, and the log says what it could not use.

- A change to a car is for every one of that car: yours, the computer's and the dealer's.
- Your save isn't changed: take a patch away and your cars are back to normal. What you won or spent stays. The garage
  list keeps showing a parked car's old power until you get in it.
- Replays hold what the driver did, not the car's numbers. One recorded with other numbers won't play back as it was
  driven, GT4's own demonstrations of the licence tests and its title replays included.

### Your own paints

Make a folder named `paints` beside `gt4pc.exe`, copy [paint.ini.example](paint.ini.example) (in `docs` in a release)
into it as `my_paints.ini`, and edit it:

```ini
[paint]
name = Sunday Blue
cars = civic_*
color = #1E3A8A
```

At its first start with a file there, the game writes `cars.txt` into the folder: the names of the cars. The colour comes
after the car's own paints at the dealers and in Arcade. The game makes it from the car's own paints, so
lights, windows, trim and wheels stay as they are. The computer's cars and the used cars keep GT4's paints.

- A car bought in your colour keeps it, also when you take the file away: the folder's `numbers.txt` remembers it. Keep
  that file with your save. Without it the car shows its first paint, or another of yours.
- **Don't take a save with such a car, or a replay of it, to an older ReGPU, a PS2 or PCSX2:** GT4 itself stops on a paint number it doesn't
  know. Sell the car first.
- Cars with a single paint (about 200, most of them race cars) can't have more, and a race car whose paints are whole
  liveries takes a new colour less well.

### Controls

| | Keyboard and mouse | Controller |
|---|---|---|
| Menus | Arrows / WASD move, Enter or Space Cross, X Circle, Esc or Backspace Triangle, F Square, Q/E L1/R1, Tab Select, P Start; the mouse points and clicks (a first click switches to it from the keyboard or controller), the wheel scrolls lists | D-pad and buttons |
| Driving | W / Up accelerate, S / Down brake, A / D or Left / Right steer, Space handbrake, E or Shift shift up, Q or Ctrl shift down, R reverse, C look back, V or Tab change view | Left stick; with Z-tune RT accelerates, LT brakes (analogue), A shifts up, X shifts down. GT4's own layout has A and X for the pedals and the triggers for the gears |
| Look around; turn a showroom car (click to zoom) | | Right stick |
| Pause | Esc, P or Pause; then the mouse picks an option | Start |
| Camera settings | In the pause menu: Camera, then Ultracam or Cockpit Cam; Up/Down choose, Left/Right change, OK goes back | The same, with the d-pad or left stick |

Any XInput controller, a DualShock 4 or a DualSense works as a DualShock 2. The PlayStation ones need no other
program, by USB or Bluetooth; with Steam or DS4Windows running they work through it as before, without the trigger
effects if that program hides the controller. With two controllers connected, the one you last used counts. A steering wheel drives as a Driving Force Pro: plug it in
before starting the game, and set it up in the launcher under Options, Controls. F9 saves the last pictures shown (a capture aid).

### Mac

`GT4-ReGPU-Mac-<version>.zip` on the release page is a native build for Apple Silicon Macs (M1 or newer, macOS 14 or
later), new and still a beta: it has only been run on one MacBook Air M1. It isn't signed by Apple, so macOS needs one
Terminal command before it opens; `README-MAC.md` in the folder has the steps and what isn't there yet (wheels, the mouse
in menus, texture packs, mp3 songs, tone mapping, VR, triple screens).
The launcher's **Update** page updates it. `tools/macos` builds it: see [docs/MACOS-PLAN.md](docs/MACOS-PLAN.md).

### Linux

A beta since 0.8.0: `GT4-ReGPU-Linux-<version>.tar.gz` on the release page holds the same 64-bit game, run through
Proton (or Wine), and the launcher built for Linux. `README-LINUX.md` inside says what it needs and what is Windows
only (VR, triple screens, Discord status). It has run menus and
races under Wine with VKD3D-Proton in WSL2, on a software Vulkan driver; it hasn't been tried on a real Linux graphics
driver yet. `tools/make_linux.py` builds the package; `tools/wine/setup.sh` and `tools/wine/run.sh` run a build in a
Wine prefix.

## Licence

The port's own code is MIT ([LICENSE](LICENSE)). Sources from gt4-decomp keep their MIT licence;
ReGPU's files are MIT ([third_party/regpu/LICENSE](third_party/regpu/LICENSE)), and so are the GT3 style camera's values
([third_party/silent-cheats/LICENSE](third_party/silent-cheats/LICENSE)); zlib under the zlib licence; libchdr and
what it bundles under their own ([third_party/libchdr/NOTICE.txt](third_party/libchdr/NOTICE.txt));
TeX Gyre Adventor under the GUST Font License ([assets/fonts/GUST-FONT-LICENSE.txt](assets/fonts/GUST-FONT-LICENSE.txt)).
The Auction's music is under CC BY-SA 4.0 ([assets/auction_song.txt](assets/auction_song.txt)).
Gran Turismo is a trademark of Sony Interactive Entertainment.
