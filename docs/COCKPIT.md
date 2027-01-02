# The cockpit view

Change view (Select / Back / V) goes: chase, bonnet, **cockpit**, bumper. The eye is where the car's driver has theirs,
in every car, left- or right-hand drive. `GT4_COCKPIT=0` (environment) leaves GT4's own three.

## Where the eye is

GT4 knows, for each car, where its seat is (to sit the driver's figure in it:
`CarGeometry`). The eye is 0.62 m over the hip point and 0.10 m behind it, looking level ahead. That camera goes into
an empty place (21) of the car's own table of cameras as the view is chosen (`src/game/runtime/cockpit.c`), so GT4's
camera code, the high frame rate's in-between pictures, triple screens, the look stick and VR take it as they do the
bonnet view. It has no shake or lean of its own, which in VR would be felt.

### The table

From some seats the road lay behind the dashboard, from others behind the roof's edge or a roll cage: `cockpit_cars.inl` has
how much higher or lower the eye goes in those (170 kinds of seat, -8 to +10 cm), and where every car's windscreen is (below).
`tools/cockpit_table.py` makes it from a picture and a log of each car; its head says how. A car is known by where its seat
and steering wheel are, so those with the same cabin share a line.

GT4 Spec II has such a view as well. Only its idea is used: none of its code, data or camera positions is here.

## The framing

On one screen the picture starts from one of three framings (`cockpit_framing`, "Framing" on the page below, "Cockpit framing"
in the game's Options):

| | Field of view, top to bottom | Eye to steering wheel | Looks |
|---|---|---|---|
| `standard` | 60 degrees | 50 cm | 3 degrees down |
| `close` | 46 degrees | 48 cm | 3 degrees down |
| `wide` | GT4's own lens (77) | as the car's seat has it | level |

`standard` was set beside pictures of Gran Turismo 7, Forza Horizon 5 (the same NSX in both) and Driveclub: their steering wheels
fill 30 to 47 % of the picture's width, ours filled 19 % of it (`wide`); the dashboard's edge is at three fifths of the height, and
there is little of the roof. The eye goes to that distance from each car's wheel, 8 cm back or 15 cm ahead at most, as the seats
of GT4's data are 23 cm to 1 m from it. In cars one sits upright in, the wheel low before one, it looks further down, by 6 degrees
at most, so that the hands stay in the picture. The head's movement is made less by as much as the lens is narrower: it looks
the same through each. Triple screens with their own field of view and VR have none of this.

## Moving the seat

Pause the race: **Camera**, then **Cockpit Cam**. The page is the pause menu's own (`src/hal/pause_menu.cpp`), with the cockpit as
the view behind it whichever view the race is driven in, so every change is seen at once; the view goes back as the page closes.
**Ultracam**, beside it, is the chase camera's page and works the same way. The seat's settings count from the framing, so one
setting fits every car; "Adjust for: This car" adds to them for the car being driven. **Reset** puts everything on the page back
as it comes, or with "This car" only that car's own numbers. Kept in `gt4.ini` at each change.

Besides the seat the page has:

- **Speed FOV** (`cockpit_speed_fov`, 0 to 20): so many degrees wider at 250 km/h, growing with speed. Off as it comes.
- **Head movement** (`cockpit_head`): off, slight, normal, strong.
- **Look into turns** (`cockpit_look`, 0 to 100): the view turns the way the car does, 18 degrees at the most. Off as it comes.
- **Level horizon** (`cockpit_level`, 0 to 100): how much of the car's lean is taken out of the view, so the cabin tips and the
  world stays level. Off as it comes.
- **Mirrors** (`cockpit_mirrors`) and **Wheel and dials** (`cockpit_dash`).

In the cockpit view Tab / View (Select) on the pause menu opens another page, with the same seat settings and those of the
interior and the steering wheel, as the hint under the menu says.

| `gt4.ini` | Range | |
|---|---|---|
| `cockpit_height`, `cockpit_forward`, `cockpit_right` | -0.3 to 0.3, -0.25 to 0.4, -0.3 to 0.3 | metres |
| `cockpit_tilt` | -20 to 20 | degrees, up + |
| `cockpit_fov` | -30 to 40 | degrees wider |
| `cockpit_turn` | -30 to 30 | degrees, to the right + |
| `cockpit_screens` | `seat`, `wheel`, `windscreen` | triple screens, below |
| `cockpit_dash` | `full`, `dials`, `wheel`, `off` | the wheel and dials, below |
| `cockpit_car_<name>` | | one car's own, the six numbers in that order |

In VR the tilt and the field of view are the headset's. On triple screens the field of view is the screens' where their page
(F7) sets it. The race's view is moved as each picture is drawn (`src/hal/cockpit_seat.cpp`), GT4's own camera stays put.

### Where triple screens stand

With the screens' real sizes and distance set (F7, "Screens"), the cockpit is drawn at true scale. "Screens stand at" on the
seat's page (`cockpit_screens`) picks where in the car that puts them, the seat moved for the screens' distance (`triple_dist`):

- **Own seat** (`seat`): the driver's own place; the screens are wherever their distance has them.
- **Wheel** (`wheel`): 8 cm past the car's steering wheel (GT4's data say where that is). Little changes at 55 to 65 cm.
- **Windscreen** (`windscreen`): at the foot of the windscreen, so that they are the car's windows and the dashboard is
  behind you. Where it is comes from the table; for a car that is not in it the renderer measures it as the race starts
  (`FindWindscreen`): the glass straight ahead of the driver's eye, followed down to the dashboard. The eye stays 30 cm from
  it. With no glass at eye level (the Caterham, the Formula car) the screens go 25 cm past the steering wheel.

The page's own forward / back comes on top.

## Head movement

The driver's head moves a little with the car (`src/hal/cockpit_head.cpp`): forward under the brakes and back under power,
out of a corner while the eyes turn into it, down and up over bumps, and it is never quite still. It is made for the look of
it, not worked out from the forces: each way is a damped spring, stepped with the race and drawn in between at any frame rate.

`cockpit_head` in gt4.ini is how much, in percent: 100 as it comes, 0 or `off` for none, 200 at most ("Head movement" in the
menu: Off, Slight, Normal, Strong). There is none in VR, where the head is your own, none when looking back, and the mirrors
stay set for where the driver sits. `GT4_HEADLOG=1` writes every step to the log.

## The driver

The driver is ours, in closed cars and in GT4's open ones ("Driver's body" in the game's options, `driver_arms`; off: GT4's own
few triangles in an open car, nobody in a closed one): race suit, light gloves and boots, or in a car up to 1974 (`driver =` in a
cabin's .ini says otherwise) a leather jacket, tan gloves and brown shoes. All of it is modelled in code (`cockpit_body.inl`):
the hands are one closed skin over bones, wrapped from distance fields when the first car is read; sleeves and trousers are cloth
laid over shoulder, elbow and wrist (hip, knee and ankle) anew each picture, with folds at the joints. An open car's steering
wheel is where GT4 has it; the few cars without a wheel keep GT4's driver.

- **The hands** rest at a quarter to three, as racing drivers are taught: the palm on the rim's outside, the fingers round
  behind it, the thumb over its near face, the elbows hanging. One takes hold again further round when the wheel turns past
  its reach. Every finger closes on the car's own wheel, joint after joint, until it lies on the rim or on the back of a spoke
  in its way, so none goes through a spoke; the hands rest (and take hold again) up to 18 degrees off where the spokes would
  hold the fingers open (`cockpit_grip.h`: how near the wheel's surfaces are; `cockpit_grip.inl`: `Grasp`). `GT4_HAND_LOG=1`
  writes each hand's pose to the log.
- **Changing gear.** With a gear lever in the cabin, the hand nearer to it goes over, takes it through the gate and comes
  back; the clutch goes down for it. GT4 names the next gear the moment a change begins and holds the drive off for up to
  0.7 s, which is the time this has. A sequential lever is pulled for the next gear up and pushed for the one down. Cars with an
  automatic gearbox have no clutch and no change by hand.
- **The feet.** The pedals of every cabin move: the throttle and the brake as far as GT4's own do, under the right foot, which
  turns over between the two on its heel; the left one rests beside the clutch.

`src/host/cockpit_shift.inl` has the timing, `cockpit_arms.inl` the shapes. For tests: `GT4_FEET_TEST=1` brakes and
accelerates by turns, `GT4_TURN_TEST=<degrees>[,<degrees a second>]` turns the wheel.

## The wheel and the dials

The wheel turns further than the car's own steering for small corners, as a road car's does, and is led there smoothly in
place of jumping once a race step; the hands follow it and change their hold one at a time. A steering wheel of your own on
the desk is shown exactly as you hold it (unless its page has "Turns with" on "The car"). `GT4_WHEEL_RAW=1` shows GT4's steering as it is.

GT4's closed cars are a blank shell inside. `src/host/cockpit_dash.cpp` gives them a steering wheel and, behind it, a rev
counter, a speedometer and the gear, all live. The wheel's place, size and tilt are GT4's own data for the car
(`CarGeometry`, what the open cars' drivers hold on to); the dials go to the revs, the red line and the speed the race's own
panel uses for the car (`func_0036CDF8`), in mph or km/h as the game is set. Open cars keep the dashboard, wheel and driver
they have. `renderer/dash.inl` puts the parts among the picture's shapes as native shapes of their own, with the car's
matrix, so triple screens, VR and MSAA need nothing more; their depths are put before the car's own shell, which would hide
them. With them the cabin gets a little light, a fifth of what `GT4_CABIN_LIGHT=1` gives.

"Wheel and dials" on the seat's page (`cockpit_dash`): both, the dials alone (with a real wheel before the screen), the wheel
alone, or none: then the cabin is black, as GT4 draws it.

## Your own wheel

For VR, where the wheel in your hands and its buttons are out of sight: a picture or a 3D model of it, in the cockpit where
the real one is. Put it in the folder `steering_wheels` beside `gt4pc.exe` (the page makes the folder and can open it):

| | |
|---|---|
| `.png`, `.jpg` | the wheel straight from the front, its hub in the picture's middle; a `.png` with the background cut out looks best |
| `.glb` | a binary glTF 2.0 model |
| `.obj` | with its `.mtl` and pictures beside it |

Then, in the cockpit view, pause, Tab / View (Select), "Steering wheel ...". The page:

| Row | `gt4.ini` | |
|---|---|---|
| Wheel | `cockpit_wheel` | a file of the folder, or `built-in` |
| Size | `cockpit_wheel_size` | metres across; 0: the model's or the car's own |
| Forward / back, height, left / right, tilt | `cockpit_wheel_forward`, `_height`, `_right`, `_tilt` | metres, degrees |
| Stands | `cockpit_wheel_place` | `car`: where each car has its wheel. `fixed` ("Same always"): the same place before your eyes in every car, as the real one is: 52 cm away and 27 cm down to begin with |
| Turns with | `cockpit_wheel_turns` | `wheel`: one to one with your wheel (its rotation as set on the Wheel page must be right); without one, or with `car`, as the car steers |
| In open cars | `cockpit_wheel_open_cars` | `true`: yours there too, in place of the car's wheel and its driver, whose hands would be on it |

**In VR:** pick "Same always", recentre the headset sitting as you drive, then move the wheel until your hand finds the real
rim where you see it.

A model is turned to face you by itself when it stands or lies (a wheel is flat: the way it is thinnest is the way it faces)
and turns about its own origin when that is near its middle. For one that comes out wrong, a text file of the same name
ending in `.ini` beside it (`mywheel.glb`, `mywheel.ini`):

```
diameter = 30
turn = 90 0 0
```

`diameter` in centimetres, `turn` in degrees about x, y and z. Models over 150,000 triangles are thinned out; pictures go up
to 2048 points a side. A file that cannot be used says so on the page, and why in `gt4.log`. `src/host/cockpit_wheel.cpp`.

## A dashboard in 3D

GT4's open cars have their dashboard as a few dozen triangles with a small picture on them. A car can have a real model in
its place, with its instruments live (`src/host/cockpit_cabin.cpp`): a folder `cabins` beside the game holds an `.ini` and a
`.glb` for it. `cockpit_cabins = false` in gt4.ini leaves them out.

Players get them all as one file, `cabins.pak` beside the game, which the launcher downloads by itself when Z-tune is on (`Downloads.cs`;
Z-tune, Races, 3D interiors stops or removes it, and `launcher_interiors = false` in gt4.ini remembers that).
`tools/cabin_pack.py` makes it from the `cabins` folder and the game reads it where it lies (`src/host/cabin_pack.cpp`); a file in the folder
goes before the same one in the pack. New interiors: make the pack, attach it to the release, and put that release, its size and its SHA-256
in `Downloads.cs`: the launcher takes no other file.

```
model = s2000_left.glb
cars = Honda S2000 '99; Honda S2000 '01      (as GT4 shows their names; only letters and figures count)
hide = 316af7a92abcfd70                      (GT4's pieces with these textures go, and the shine over them)
lever = f6eb74c6c4681ad4                     (the texture of its gear lever, when the model has one of its own)
wheel = 7ade2516be93647b                     (and of its steering wheel, likewise)
```

A texture's number is in the log with `GT4_PACK_NAMES=1`, the last word of its `texname:` line; `GT4_BODY_DUMP=file` writes the
car's pieces with them, as triangles in the space the model is made in, and logs those that move by themselves (the gear
lever is the one near the middle, at its foot; the steering wheel is before the driver) while the cockpit view shows them.

The model stands in the car's own space: metres, x to the right, y up, the front at -z. It is lit as the rest of the cabin is
(its base colours and their pictures, up to 2048 pixels a side; 150,000 triangles at most). A material's name tells what it
shows:

| Material | |
|---|---|
| `glow` and anything after a colon | a light of its own, not lit |
| `glow:revs:<from>:<to>` | a band of blocks, two triangles each in order: as many as the revs reach between the two |
| `glow:speed:<100, 10 or 1>:<0-9>` | shown while that place of the speed has that figure (no noughts in front) |
| `glow:gear:<0-9>` | shown while that gear is in (0: reverse) |
| `glow:unit:mph`, `glow:unit:km/h` | shown while the speed is in that unit |
| `glow:needle:<revs, km/h or mph>:<from>:<to>:<degrees at from>:<at to>:<x>:<y>:<z>:<lean>` | a needle: modelled upright with its points measured from its middle, which is at x, y, z; degrees go clockwise from upright, `lean` is how far its dial leans back. Any other word in place of `glow` has it lit |
| `lever` and anything after a colon | moves as GT4's gear lever does, its points measured from the lever's foot |
| `wheel` and anything after a colon | turns as GT4's steering wheel does, its points measured from the wheel's middle, its face towards +z. Left out while a steering wheel of your own is chosen |

`hide` can be finer than a texture: `<texture>/<triangles>/<points>` is the one piece of so many, `@x,y,z` after it the one whose first point is there (metres; a car's left and right are often alike in all else), and `:0-4,7,9-12` after it only those
of its triangles (counted from 0, in the order `GT4_BODY_DUMP` writes them). So the shell goes and what shares its picture
outside, a door mirror say, stays.

`eye = <up> <ahead> <right>` (metres) moves the driver's eye in that car; `wheel_tilt = <degrees>` leans its steering wheel's top
further forward. A model may have up to 200 pictures.

`dial_light = <r> <g> <b> [<r> <g> <b>]` (0 to 1): the colour its instruments shine in with the lamps on, by Rygar Edition's night, and
that of their needles. The bright ink of `glow:dials`, `glow:gauge` and `glow:keys` pictures takes it, or a white face; red zones and
other coloured ink keep their own. `dial_dark = <r> <g> <b>` (0 to 255) is a pale plate's colour that stays dark then.

The cabins are for the view from the seat alone: from outside, in the showrooms and in replays GT4's own cars are drawn as they
are. (One exception: a car raced open that GT4 has with a roof, `open = always`: the Hyundai HCD6.) From the seat:

- GT4 draws only the outer side of its bodywork. The inner side is drawn too then, dark about the cabin and in the car's paint
  ahead of the windscreen, so the road does not show through wings and bonnet (`GT4_BODY_BACKS=0` leaves it out, to compare).
- The pillars GT4 has painted on its window glass are left out, and the posts it has there as black cut-out pictures; the cabin has
  its own (`GT4_INSIDE_POSTS=0` leaves the posts in, to compare).
- With car damage on, a crash pushed the bodywork in by up to 45 cm, through doors and dashboard. The player's car has a rigid room
  inside its cabin now, found from the door trims (`dash::Room`): dents stop there, whichever view they are seen in, and what is
  in it anyway (an open car's own seats) stays as it is (`game/runtime/damage_model.c` `keep_out`; `GT4_INSIDE_ROOM=0` leaves it
  out, to compare). Only what is drawn: the driving is the same.
- The back of the driver's own seat is not drawn (but in VR it is): the eye is just ahead of it, and with the head turned it was
  most of the view.
- The ghost of a lap, or a free run's second car, is not drawn while it is in the same place as the player's car.

GT4 draws other pieces of the body, with the same triangles, while the car's lamps are lit (at night, and at each touch of the
brakes). `hide_tri` and `outside_tri` name the hidden triangles by a number made of where their corners are, in the body's own
units (4295, 4539, 5461 or 5705 to the metre, by the car), so they go from those too. `interiors/tools/units.py` finds each
car's units, `hidetri.py` writes the two lines after the cabins are made.

A car's textures are others in some of its paint colours, so `hide` alone can miss there: the white and silver Mira's cabin was
black, GT4's shell standing in it. The triangles are the same in every colour, so what `hide_tri` names is taken away even when
no texture of `hide` is known (`GT4_INSIDE_BYSHAPE=0` leaves it, to compare). Some cars' numbers were made with another car's
units: they are looked up in all four (`GT4_INSIDE_RESCALE=0`: only in the car's own). A cabin with no `hide_tri` has its unknown
textures matched to those in `hide` by how many triangles and points each has. `GT4_PAINT=2` puts every car in its third colour,
to look for such faults.

A closed car has no inside in GT4: a black shell (a slab at the windows' height, the roof, the windows' frames, the seats as flat
shapes, the mirror), in textures of their own, so `hide` takes it away. The model is then the whole cabin, with its roof, pillars and
seats, and openings where the windows are. There is no lever or steering wheel of GT4's either whose movement it could
take, so the two lines say where the model's own are instead, three figures in metres:

```
lever = -0.007 0.420 -0.260                  (the lever's foot)
wheel = 0.365 0.735 -0.250                   (the steering wheel's middle)
```

The lever then goes from gear to gear (1, 3 and 5 forward, the first two on the left) and the wheel turns as the built-in one does.
The built-in wheel and dials stay away; `cockpit_dash` at `dials` or `off` leaves out the model's wheel. To find the shell's
textures, dump the car twice, once looking back (`GT4_VR=stereo`, `GT4_VR_FAKE=155 -10 0 0 0 -0.25`): GT4 leaves out what is out of view.

A car with its wheel on the other side needs a model of its own: GT4 mirrors the car, not the writing in it.

## Racing interiors

The seat's page (Options, or F-keys as for the seat) has "Interior ...": what a car's cabin is fitted with, for all cars or for the one driven.

- **Interior**: Street, or Racing: bare metal, door skins with a pull strap, switches in place of the radio, a roll cage, a bucket seat
  with a six-point harness, a wheel without an airbag, a sequential lever, a bulkhead where the rear seats were. The car's own dashboard and dials stay.
- **Steering wheel, roll cage, seats, gear lever**: each by itself as well, so a street cabin can have a half cage and one racing seat.
- **Colours** of the seats, belts, cage, bare metal and dashboard: twelve, or the car's own paint.
  A racing interior's bare metal (floor, pillars, door skins) is the car's own paint unless another colour is chosen. That is the
  paint most of GT4's body has below its windows (`BodyTint` in `renderer/dash.inl`), learnt while the whole car is seen from
  outside, before the race and in the other views (`LearnPaint`), as from the seat GT4 draws only a part of it. It shines as the body does, GT4's
  own reflection layer over it.
- **Boost gauge**: on top of the dashboard, by itself once the car has a turbo or supercharger kit it did not leave the factory with; or always; or never.
  It shows the pressure over the open air (GT4's own figure for a turbo, in kgf/cm2; GT4 has none for a supercharger, so that is worked out from revs and throttle).

An open car's racing interior (a roll hoop, its stays on the rear deck) has a few keys more in its .ini: `hide` (what of GT4's own seats and doors goes), `own_wheel` and
`own_lever` (the pictures of GT4's own wheel and lever, which go too).

gt4.ini: `cockpit_interior = racing wheel=flat cage=half gauge=always` for all cars, `cockpit_interior_<car> = ...` for one; what is not named is standard.
Files: `cabins/race/` holds a racing twin of each street cabin (same names; every option in one model, told by a tag after `~` in its materials' names:
`interiors/tools/racespec.py`); `cabins/gauge/boost.glb` the gauge, its place by `gauge = x y z turned` in each cabin's .ini (`interiors/tools/gauge.py`).
For tests: `GT4_BOOST_KIT=1` (as if a turbo kit were on; 2: a supercharger), `GT4_KIT_PART=e0a63` (puts GT4's turbo kit of that row on; `1c....` a supercharger).

## Mirrors

`cockpit_mirrors` (gt4.ini; "Cockpit mirrors" in the menu; "Working mirrors" under Cockpit view on the launcher's Z-tune page),
off unless it is turned on, since the world behind is drawn a second time each race step:

- `on`: the inner mirror and both door mirrors show what is behind. Each pane is turned once so that the usual driver sees
  the right thing in it: straight back in the middle one; in the door mirrors the road beside the car, with a little of its flank.
- `follow`: the same panes turn with your head, as if you set them anew all the time (for VR). Only the pane turns; the
  door mirrors' housings stand still, the inner one's turns with it a little.
- `off` (default): plain glass, and nothing is drawn for it.

What a pane shows is worked out from where the eye is and how the pane lies, so leaning towards it shows more of the side it
faces away from. The housings are models in `cabins/mirrors`, one file to a body, in the colour GT4 has the car's mirrors in;
`mirrors.txt` there says which car has which, and which of GT4's pieces they stand for. The flank seen in the glass is GT4's
own body, read while the game runs.

The world behind is drawn once for all three panes, from the driver's eyes, so where a pane finds something in that picture
depends on how far off it is. The road's distance is known and the rest is taken to be 14 m away; the cars close behind are found
among that picture's shapes, and each is given its distance by the shape of its side (`src/host/mirror_reach.h`), or it would lean
over and have a pointed nose. `GT4_MIRROR_LOG=1` tells where it finds them.

The door mirrors' housings and arms follow the shape of GT4's own on each car: measured from them, then made smooth, with an
opening, a dark inner edge and a pane of their own that can turn. Where GT4's cannot be made out (a flat picture, scraps of
the body) a plain housing or arm of about that size stands in.

`cockpit_sun`: the sun's light falls through the windows on the cabin and on the driver's arms, and the pillars and the roof
throw their shadows on them. In a tunnel or under trees it fades as GT4 dims the car itself.

`cockpit_glass`: the windscreen and the windows are there: GT4's own panes, drawn from inside. Low in the windscreen is a faint
mirror of the dashboard's top, with the sun's patches and the pillars' shadows on it; against the sun a little haze; hardly
anything in the side windows. At night, which has no sun, a trace of it that street lamps do not change. The dashboard is seen
from above once for each cabin (`dash::Deck`) and `PaneLight` in gs.hlsl finds where each point of the glass mirrors it. Cars
without glass have none. `GT4_CABIN_GLASS=5` shows it plainly, `0` turns it off.

`cockpit_detail`: what the cabin is made of, by its materials' names: moulded plastic (one even colour, its grain only in its
shine), padded vinyl, leather with its creases, cloth with a weave that can be seen from the seat, carpet, suede, the roof's
knit; and the windows' and the sun's light in each as rough as it is (`StuffAt`, `WindowsIn` in gs.hlsl). A cabin's .ini tells
what the real car has: `made = seats:leather dash:vinyl doors:cloth pillars:plastic roof:cloth rim:leather` (plastic, vinyl,
leather, suede, cloth, metal, wood, carbon; what is not named goes by the material's name). `seats = leather` is the older,
shorter way for the seats alone. The pictures of plastic and leather should have no speckle in them: it looks like cloth.
A cabin with a piece named `cage` or `tub:side` is a race car's: its floor and rear deck are painted metal. A light grey
`panel_x` or `panelled` piece is taken for bare metal. Pale trim in the sun is rounded off below white, so its shape stays.

## Convertibles

GT4 has an open body, with its whole interior and a driver, for 77 cars (`car/open/` beside `car/lod/`), and races them in it
with two cars on the track at most: the PS2 had no memory for more. `roofs_down` (gt4.ini; "Convertibles" among the
Enhancements) has them open in any field, opponents too (`func_003B5358`). The cockpit view then shows the car's own
dashboard. A few soft tops have a closed body only (the 1998 SLs, the Opel Speedster, the Eclipse Spyder) and stay closed.

## Looking back

L1 / C turns the view round, as in the bumper view, and likewise without the car: from the seat there would be little but
its own back to see. (GT4 does this for the bumper view's camera alone: `func_0037B580`.)

## What is drawn differently (`InsideCar`, gs_renderer.cpp)

The car the eye is in is known by its shapes' own matrices: the eye, taken back into the car's space, lies in it.

- **The driver.** A closed car's driver is a flat dark figure, an open one's head or helmet a piece of its
  own, left out wherever the eye is (leaning back in VR). What else is small and at the eye is left out too. An open car's
  arms and hands on the wheel stay.
- **The windows.** Their frames, the mirrors and some steering wheels are cut out of small pictures (64 to 256 points
  across) whose points are either solid or clear, so from the seat they had steps as large as a finger. The picture is
  read a little out of focus and cut where it is half solid, then evened out along the edge's own direction (a nearly level edge is steps
  ten points long): a smooth edge. Frames drawn with tinted glass are
  blended, and are softened only; the tint, there against looking in, is a quarter as
  strong from inside.
- **The cabin.** Black, as GT4 draws it. `GT4_CABIN_LIGHT=1` gives what has no colour of its own a little daylight by the
  way it faces, less at night; on a plain dashboard that shows as a grey block, so it is a fifth of that, and only with the
  wheel and dials. `=0` to `=1`: that much.

- **The windscreen's posts.** Where GT4 only prints a black edge on the glass, a cabin has it lined in its own trim.
  `GT4_INSIDE_TRIM=0` leaves those black.
  In a racing interior that trim is the car's own paint, as the pillars are. What lies low and far ahead, such as a bonnet's vent,
  keeps its black.
- **A racing interior's sills.** The painted door skin and the feet of the painted pillars are moved down under the dark sill when
  the interior is loaded (`TuckUnderSills`): they came through it in shreds. Open cars keep theirs as they are.

`GT4_INSIDE_PLAIN=1` draws it as GT4 does; `GT4_INSIDE_LOG=1` logs the shapes; `GT4_MOUNT=21` starts a race in it.

## Limits

- The built-in wheel and dials are the same for every closed car (without a 3D cabin) but for their place, size and scales. A few cars (the Mitsubishi i concept) have a very coarse steering wheel picture.
- The mirrors' and wheel's pictures keep their own low resolution; only their outlines are smoothed.
- VR was tried with made-up head poses, not with a headset on.
- An open car's seat goes back 8 cm at most with GT4's own driver in it (`driver_arms = false`): further, the eye is inside them.
- Tried: one picture of every car (722) at Deep Forest; a few again at New York, on triple screens and in VR.
