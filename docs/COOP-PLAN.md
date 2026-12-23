# GT Mode co-op: plan

Written 2026-12-15. Status: stages 1, 2, 4, 5 and 6 built and tested on one PC (branch `coop`). Stage 3 (join codes) works and its service is online; two homes not tried yet: `COOP-JOIN-CODES.md`.

Two to six players go through GT Mode side by side (two until 16 December 2026; see "Up to six players"). Each keeps their own save, garage, cars and progress, moves around
the menus freely, and is invited whenever the other starts a race.

## Decided (interview, 2026-12-15)

| Topic | Decision |
|---|---|
| Connecting | Join code from the first version. Direct PC to PC only, no relay (changed 2026-12-15) |
| Progress | Each save stays its own; saves at different stages can play together |
| Menus | Both cursors visible to both players |
| Calendar | Each save keeps its own date. Only the used car dealers' week is shared while connected |
| Invites | Starting a race invites the other player. The starter waits in a lobby and can start alone at any time. A busy friend sees the invite when they are back in the menus. Declined: the race starts alone |
| Entry rules | The invite replaces the licence. The car must meet the event's rules and come from the guest's garage |
| Grid | The event's 6 cars plus the guest: 7 |
| Rivals | Run by the starter's PC, with no balancing between the two |
| Steering | Never delayed: each PC simulates its own player's car |
| Contact between the humans | Softened: leaning and nudging work, sudden hard hits caused by lag are limited |
| Rewards | Either human wins: both get the gold trophy, first place credits, prize car and event completion. A-Spec points come from each player's own car |
| Pausing | Either player pauses both games; the other sees who paused |
| Dropouts | The race goes on and the computer drives the missing car. The player who left gets nothing |
| First content | Single races. Championships and endurance races later. Licences and missions stay solo |
| Game | Normal GT4. Vspec, mod events and Spec II later |

## How a shared race works

Two copies of the race run, and each PC is in charge of some of the cars:

| Car | Simulated by | On the other PC |
|---|---|---|
| Starter's car | Starter | Follows received positions |
| Guest's car | Guest | Follows received positions |
| Five rivals | Starter | Follow received positions |

- The sender sends position, rotation, speeds, wheel and steering state, gear, revs and lights for each car it runs.
- The receiver predicts those cars forward to the present moment (settled in stage 2), so both players see the same
  positions at the same time.
- The starter's PC decides the finishing order, from lap times measured on the PC that runs each car.
- The starter's race rules apply to both: laps, start type, driving aids allowed, and tyre and fuel wear. Graphics, camera, controls
  and frame rate stay personal.
- A race starts only when both PCs report it loaded, on a shared countdown.
- **If the guest leaves:** the starter's PC turns the guest's car over to the computer driver.
- **If the starter leaves:** the guest's PC takes over the five rivals and the starter's car. This is harder, because
  those cars have only been followed there; the computer drivers must start from a moving car.

The alternative, swapping only controller inputs, would have kept both races identical and replays working. It
was dropped because it delays your own steering.

### What this costs
- **Replays:** GT4 saves inputs, not positions, so a shared race cannot be replayed as it is. First version: no replay
  after a shared race.
- **Contact with rivals:** exact for the starter. For the guest, the rival's reaction comes back one round trip later.

## What the code already gives us

- 7 or more cars in GT Mode events and championships (Extended Grid). The first six cars keep the game's own storage
  and later ones use ours; check which place suits the guest's car.
- Retail's LAN battle and the remains of its online battle (`RaceLanBattle`, `RaceInputLan`, `RaceNetBattle`). Useful as
  a map of what a race with a remote player needs. Its network layer has never run in this port, and we would use our own.
- Used cars: `MUsedCar` keeps its own week number, plus sold marks looked up by week and lot. Not yet proven that the week can be
  overridden for a session without reaching the save.
- The menu pointer is already hooked (`src/game/runtime/input_natives.c`), so reading the local cursor is easy.
- Our crash report service (`server/reports`, a Cloudflare Worker) is a pattern for the join code service.

## Stages

Each stage ends in something that can be tried. Stages 1 and 2 carry the risk, so they come before any menu work.

| # | Stage | Done when |
|---|---|---|
| 1 | **Two copies talk.** Network thread, messages, version and settings check. Two hidden copies on one PC | They connect, notice a lost connection, and reject a mismatched version |
| 2 | **Shared race prototype.** Fixed track and cars, launched from the command line, no menus. Lag, jitter and lost packets simulated | Seven cars race on both PCs, and it feels right at 30, 80 and 150 ms |
| 3 | **Join codes.** Code service, direct connection | Two homes connect with a code |
| 4 | **Menu presence.** Second cursor with a name, where the friend is, shared dealer week | Both see the same used cars, and both saves are unchanged afterwards |
| 5 | **Invite and lobby.** Invite, car choice, accept or decline, start alone, loading together | Either player can start any single GT Mode race with or without the other |
| 6 | **Results.** Shared win, trophies, credits, prize cars, return to the menus, dropouts | Every mix of win, loss and dropout pays out correctly on both cards |
| 7 | **Wider testing**, then release | |
| 8 | Championships, then endurance races | |

**Stop point after stage 2.** If shared races don't feel good there, we rethink before building the rest.

## Stage 2 results (2026-12-15)

Code: `src/hal/coop_net.cpp` (link, clock, start, pause), `src/game/runtime/coop.c` (sending and following cars).
GT4's own cut online mode left a car-following design in the disc (`func_003F12B0` and neighbours); ours follows the
same idea, for any grid size and at our physics rates. Two hidden copies on one PC, simulated lag on both sides,
compared with `tools/coop_run.ps1` and `tools/coop_compare.py`. Distance between where a car really was and where the
other screen showed it at that moment:

| Run | Round trip | Lost | Average | Worst |
|---|---|---|---|---|
| Rubbing side by side, quiet PC | 82 ms | 1% | 1 to 4 cm | 17 cm |
| Nervous guest, NSX, hits the barrier at 87 mph | 155 ms | 2% | 3 to 4 cm | 72 cm |
| Poor connection, busy PC | 250 ms | 8% | 20 cm (half the time under 5 cm) | 8 m, during stalls of a third of a second |

- Whole 2-lap race: the same finishing order on both, gaps equal to within 0.03 s.
- A pause holds both. After 1.5 s of silence the computer drives the missing car; it follows again when heard.
- Contact between the two players: each PC moves only its own car, with a soft push. Hardest knock to the starter's
  car in the ramming test 0.4 m/s, against 2.4 m/s with GT4's own contact.
- A PC that stalls is the main cause of visible jumps, more than the connection.
- Data: about 22 KB/s from the starter, 6 KB/s from the guest.
- Not covered yet: a real person judging the feel, two real PCs, contact between the guest and the rivals beyond
  ordinary racing, different physics rates on the two PCs.

## Stage 4 results (2026-12-15)

Code: `src/game/runtime/coop_menu.c` (page, pointer, dealers' week), `CoopShow` in `src/hal/coop_net.cpp`, drawing in
`src/host`. Test: `tools/coop_menus.ps1`, two copies with copies of two different saves.

- The friend's pointer shows on the page both have open, at the same place on the world map however each has scrolled it.
  A line at the bottom left says where they are.
- Saves on 2 April and 21 April showed the same used cars. The guest bought one: sold out on their screen only, their own
  date moved on as usual, and their save's dealer record (week and sold marks) was the same before and after.
- The sold marks of a shared week are forgotten when the game closes.

## Stages 5 and 6 results (2026-12-15)

Code: the lobby in `src/hal/coop_net.cpp`, `src/game/runtime/coop_menu.c` (joining, the shared field),
`src/game/runtime/coop_rules.c` (may this car enter), the event runner `func_00113B48.cpp` and the result
`func_00114498.cpp`. Tests: `tools/coop_menus.ps1` with `GT4_COOP_OPEN=seconds:label` (opens an event from the world
map) and `GT4_COOP_JOIN=1` (accepts every invitation).

What a player sees: opening an event's page invites the other, by the event's name. Select opens the question, Cross
joins, Circle is "not now". Start waits for the other's Start; the starter's Cross goes alone, the guest's Circle leaves.

Checked, with two different saves and cars:
- Either player can open the event. Same rivals, colours and places on both, 7 cars, both places the same at the flag.
- Either player's win is first place for both. A CR-X that came 6th got the gold trophy and the 600 Cr. first prize
  (4,586 to 5,186); A-spec points are for its own car; the results table keeps the real places.
- Retry runs another shared race. Exit takes each player to the map; both dates moved on one day.
- The car rules gave the expected answer for a Skyline and a CR-X on every event with a table row ("4WD cars only").
- Not now, leaving the lobby, no answer, both opening at once, the starter quitting, a lost connection in the lobby or in
  the race, pausing, and quitting from the pause menu on either side.
- The race check without co-op passes.

Not checked yet: two real PCs; a person judging the feel; a prize car arriving through a shared win (it follows
completion, which is recorded, but no event was completed); rally and one-against-one events; the bigger grid together
with co-op. The backup of the card (risk 2 below) was added in stage 3.

## Details still to settle, with proposed answers

| Question | Proposal |
|---|---|
| Both players open an event at about the same time | Settled in stage 5: each races alone; whoever is back in the menus first is invited again |
| Friend is on a different menu page | No cursor; a small label says where they are ("Used cars", "Racing at Suzuka") |
| Both want the same used car | Both can buy it: garages are separate |
| Which dealer week is shared | Settled in stage 4: the session creator's own current week, so the stock still changes as they play |
| Guest finishes first but the starter comes last | Counts as a win for both, as decided. Each player's own time goes in their own records |
| Neither human wins | Each gets the credits for their own finishing place |
| Guest has already won this event | Paid again, exactly as the game does for repeat wins |
| One-on-one events (rally) | No invites at first: these tracks may not fit a third car |
| One human finishes first | Settled in stage 6: they go on to their own results and replay; the next race waits for both |
| Same player leaves and returns mid-race | Back to the menus; they can't rejoin a running race |
| Talking | A few quick messages; players use Discord for voice |

## Risks

1. **Feel of contact and catch-up over the internet.** Tested first, in stage 2.
2. **Saves.** Shared wins write to a card that didn't run the race as its own. All testing uses copied cards, and the
   game makes a backup of the card before its first co-op session.
3. **Data from another PC.** Every message is checked for size and range before use; a bad one ends the session.
4. **Privacy.** Direct connections show each player's IP address to the other. The join screen must say so.
5. **Running costs.** None: the race goes directly from PC to PC, and the code service stays within the free plan.
6. **Takeover when the starter leaves.** Fallback: end the race with no result in that one case.

## Two PCs, simulated ping (2026-12-15)

This PC (starter) against the FX-8350 / GTX 970 over WiFi, linked by a code through the live service, Sunday Cup, both
cars on autodrive, render scale 1. How far a followed car was from where its newest state put it:

| Ping | Uneven by / lost | Average | Worst |
|---|---|---|---|
| 2 ms (real) | 0 | 3-4 cm | 14 cm |
| 106 ms | 8 ms / 1%, whole race | 4 cm | 0.8 m |
| 155 ms | 10 ms / 2% | 5 cm | about 2 m * |
| 206 ms | 15 ms / 2% | 6 cm | about 2 m * |
| 308 ms | 20 ms / 3% | 7-8 cm | about 2.4 m * |
| 115 ms | 60 ms / 8% | 4-5 cm | 1.2 m |
| 206 ms, cars pushed together | 15 ms / 2% | 6-10 cm | 0.95 m, 38 cm overlap |

\* includes a freeze while the FX saved a test picture over WiFi; later runs had none.

- The whole race ended the same on both: 3rd and 4th.
- 3 s without the starter's data: the computer drives, then the cars are put back and the race goes on together.
- 8 s: both race on alone to the end. The session links again by itself, the race does not.
- A PC that cannot hold 60 fps was the real weak point: 0.7-1.4 m off on both, and with vsync on a 60 Hz screen 2 m on
  average and 12 m at worst, as its race ran in slow motion. Fixed: a shared race owes every step it misses and makes it
  good over the next frames (startup func_001016E8, catch_up). Now 4-12 cm, also at about 20 fps, with both slow, and on
  the FX. A freeze of more than a fifth of a second is still lost time. Test switch: GT4_COOP_SLOW=ms[,spike,every].
- Contact feel and how it looks to a player were not judged; only numbers and still pictures.

### The first race between two homes (15 December 2026)

It connected, and races were shared and won. Then the guest's car was refused ("a car this game does not know") after
a tuning shop visit, with thousands of HP on its page. Not a co-op fault: the shop's part setters took the 64-bit part
id as 32 bits, so the id lost its table and named a row of the car table. Turbo kits (2,219 of 2,260 gave wild powers,
25,943 PS at most), transmissions, LSDs, brake controllers, nitrous and ASM, in every build up to 0.7.0; wheels
and wings bought by name lost theirs too. Fixed in eight functions, and a damaged car is mended when it is looked at
(`func_00441248`). `GT4_PART_TEST=1` fits every part to all 722 cars and checks the id, the power, the co-op check and
the mending; `GT4_PART_HURT=1` damages the player's car as the old builds did.

The same evening a Family Cup put each player on their own track (one on Tsukuba, one on the Nurburgring). The Family
Cup is one race (`family`, Tsukuba by default) for every track: the circuits' menu leaves the track's name (+4 of the
set-up block) and five picked rivals (+0xD4) beside it, and the invitation carried only the race's label. It now carries
the track, the rivals and the number the field is picked with, so both event pages list the same cars as well. The
starter's copy also set its picked rivals after the fields were exchanged, over the guest's car; they come first now.
The guest's car needs dirt or snow tyres where the track does. Messages are version 6: both need the same build.
Test: `GT4_COOP_OPEN=6:family@nurburgring@today_g_85+...` (track, up to five car codes).
Photo Drive runs its own mode and is not shared: no invitation goes out. Track Meets and championships are shared since (below).

### The lobby in the game (16 December 2026)

Sessions are set up on a page of GT4's own: the Co-op place on the world map (`Coop` in the GT Mode project) opens
`CoopRoot`, and its text boxes open `CoopKeyRoot`, the disc's own name keyboard. The widgets are written into the menu
projects as they are read (`src/hal/coop_lobby.cpp`, with `menu_text.h`) and worked from `src/game/runtime/coop_lobby.c`;
the words and what the buttons do are in `coop_net.cpp` (`gt4_coop_lobby`, `gt4_coop_lobby_press`). The pages' pictures
come from the player's disc at run time (`CoopArt`): nothing of it is in the repository. The blue pointer is the disc's
gold one with red and blue exchanged.

The strip, the notices and the friend's pointer are widgets of the cursor's project. The window draws only the pointer
itself from there, so `gt4_coop_overlay` (called by `ui_rootwindow.c`) draws the others. On the pages before and after a
race the strip is at the top, as the icons are at the bottom.

Places on the map are reached by the arrows through a grid of their own (`navigate_source`, `navigate_target`), not by
where they are. The map's script sees Enter first, so a place without a script handler needs `gt4_coop_map_key`.

Tests: `GT4_COOP_CODE=file` has the lobby write its code there, and `~` typed at the keyboard (`GT4_INPUT`,
`38:text=~`) types it. An invitation is answered with Select, then OK.
Messages are version 7 since Track Meets: test build 5 does not connect to earlier ones.

The player list has six rows (`kRows` in coop_lobby.cpp, `ROWS` in coop_lobby.c), each with a helmet in its own colour,
name, place and ping, filled by `gt4_coop_lobby_player(row, ...)`. `GT4_COOP_CROWD=1` fills the empty rows, to see a full one.

### Up to six players (16 December 2026)

The decisions in the table above hold; "the other player" is now everybody else in the session.

**Links.** Every guest is linked to the session's host only, directly, and the host's game passes the messages on. Guests
never learn each other's addresses, and one blocked link costs only that guest. The price: guests hear each other a
little later, through the host, and the host sends the most (about 1.9 Mbit/s in a six-player race). When the host leaves,
the session is over, and each guest races on alone.

**Seats.** The host has seat 0, guests 1 to 5 (`kSeats`, `kPathSeats`). Every message carries its sender's seat. An
invitation's number holds the seat of whoever opened the event (`g.starter`), who need not be the host.

**Cars.** Numbered as in the starter's game: the starter 0, then the computer's, then those who joined, by seat. Each copy
keeps its own player as car 0 and swaps the two (`gt4_coop_own_id`). A field has one car more for each who joined, so six
players in a six-car event are 11 cars, and the game's memory grows to 48 MB (`GuestRamSize`).

**Starting.** The first of those present names the start once all are ready. Nobody waits for a player who has gone, races
alone, or is not ready within 60 seconds.

**Leaving.** The first player still in runs the cars of those gone, and the rivals too if the starter is among them
(`Acting`). Any player's win still counts for everybody.

**The freeze at start-up.** With more than 32 MB, one start in six stood still for seconds. The game loads its VU programs
from a list on the thread's stack (`func_004A12B8`), which the DMA cannot reach here: it read the game's heap instead,
empty with 32 MB and not always with 48. The programs are translated, so that load is now dropped.

Tests: `tools/coop_many.ps1` runs three to six hidden copies, in a direct race or an event (`-Open seconds:label -Opener seat`).
Messages are version 8, so test build 7 and later do not connect to earlier ones.

### Names over the cars (16 December 2026)

Each car another player drives now has their name over it, in small white letters with a point in their lobby colour.
`coop_names = false`, or Names in Races in the lobby's Session Setup, hides them. Computer cars and one's own have none,
nor do replays and the course introduction, and a car the computer takes over loses its name.

The race draw (`func_0033EAB8`) hands `coop_names.c` each picture's final projection and view, so the names move with
the cars in the high frame rate's in-between pictures too. The HUD draws them first, under everything else
(`func_0039F698`). They fade from 130 m to nothing at 260 m, and below 6 m; a name behind another is lifted over it. They are not
hidden by scenery. The pictures are made by `src/hal/coop_names.cpp` and drawn through a TEX0 with PSM 0x3F, as the race
gauges' are: its TW and TH must be the picture's real size, or nothing shows.

### Switching co-op off (16 December 2026)

`coop = false` in gt4.ini (the launcher: Enhancements, Co-op; on by default) leaves co-op out. `CoopArt` makes none of the
menus' pictures, so the map and the pointer's project stay as the disc has them and there is no way in; `Start` in
`coop_net.cpp` opens no link; and the game's memory is not enlarged for the guests' cars.

### The guest's licence and car (16 December 2026)

Licence: an event's page asks for its licence as it opens (`func_00110498`, the scripts' `IsASpec`) and its Start button
refuses without it. The invitation now stands in for it: the override gives a yes to a player who has accepted another's
invitation. The one who opens an event still needs its licence, and so does anybody alone.

Car: after Join Now the game asks "Race in your ...?". Cancel opens GT4's own garage, and once the player is in another
car (Get In, saved) they join by themselves. A car that may not enter gets the reason and the same way to the garage.
Leaving the garage without a new car leaves the invitation open: Select asks again. With Always Join the player is only
asked when their car may not enter. During a championship of one's own the garage stays shut, as in GT4.
The tyres an event asks for go through the script's own `checkEntryTire` now, as at the event's own button.

Tests: `GT4_TEST_NO_LICENCE=1` empties the licences of that copy's save (use a copy of a card).
Checked so: single events (beginner and licence 1), the GT World Championship (licence 4) and a Track Meet joined without
licences and raced; another car picked in the garage and joined with; leaving the garage; Always Join; an unlicensed
opener refused; three players. Not checked: `checkEntryTire` fitting a set of dirt or snow tyres.

### The 64-bit build (17 December 2026)

Branch `coop-x64`: `x64` (the 64-bit game, the new renderer) with co-op merged in. What it took (docs/X64.md):
the host functions co-op's game code calls are marked `GT4_GAME_ABI`; the two that hand the game a text
(`gt4_coop_theirs`, `gt4_coop_car_code`) keep it in low memory; and co-op's game files format through
`gt4_host_sprintf` (`src/game/runtime/coop_fmt.h`), as the 64-bit game side has no `snprintf`.

Checked hidden, as for the 32-bit build: an unlicensed guest choosing another car in the garage and racing; the
GT World Championship (licence 4) joined without licences; three players on a licensed event, cars followed 0.04 m
off and the same lap times as the 32-bit build; joining by code; the older renderer; co-op switched off. A 64-bit
copy and a 32-bit one race together (the messages have no pointers or longs in them): 0.01 to 0.03 m off.
Not checked: names over cars on a triple screen or in VR.

### B-spec (19 December 2026)

A player can drive a shared race in B-spec, from the event page's B-spec icon or by handing over in the pits.

- The race speed stays at 1x in a shared race. B-spec's fast-forward (x4, in the Race Monitor) ran that player's
  copy four steps a frame and put their car far ahead on everyone else's screen. GT4's own LAN battles keep it at 1
  the same way (`RaceBase__setAcceleratedTime`, `RaceBase__isAccelarated`). Solo races keep x4.
- x4 also sets the render loop's picture interval to 4 VBLANKs (`func_00107AB8`, from the Race Monitor every
  frame): GT4's x4 is 4 steps a picture at 15 pictures a second, so real time (measured: 60 steps a second in the
  60 Hz, 360 Hz and interpolated paths, as the PS2 code does it). In a shared race the interval stays 1: at 4 the
  catch-up made the 3 VBLANKs good as steps of their own (873 a 300 frames) and the other cars jumped.
  The Race Monitor asking for its speed every frame is GT4's (`RaceBasic__updatePlay`), not a flicker.
- The B-spec icon's Start (the event page ends with 14, not 1) now waits for the others like Start does, rebuilds
  the field when a player comes or goes, and reports the race's end (`func_00113B48`, `func_00118EF0`). Before, a
  player who chose B-spec started a race of their own at once.
- Physics is always 360 Hz in a session, whatever each player's setting (co-op version 9).

Test aids: `GT4_COOP_JOIN=bspec` (a scripted guest starts from the B-spec icon), `GT4_TEST_BSPEC=1` (a direct race
runs as a B-spec race), `GT4_TEST_PIT_BSPEC=1` (B-spec takes over this player's car 1200 steps in, as the pit menu
does it). In a B-spec race R1 opens the Race Monitor, Select pauses.

## Z-tune in a session (co-op protocol 10)

Z-tune (src/hal/vspec*.cpp) can be on for one player and off for another, or set differently for each. What a shared race
needs the same everywhere is settled by the copies themselves:

- **The event.** Its RACE rows go with the invitation as the starter's game has them (RowMsg: track, laps, rules, prizes,
  and its opponents where they are not the disc's), and a guest's game reads those in place of its own until the event is
  left (CoopRaceRow, CoopRacePool). So random tracks with another seed, the Event Synthesizer, the Championship Builder
  and changed rows are the starter's race for everybody. The invitation shows once all of the rows are there.
- **An event or track a game does not have** is declined at once, with the reason, so the starter does not wait.
- **The cars.** Each status carries a number made of the car changes in use (VspecCarChanges). When those in a race have
  different ones, everybody's cars use GT4's own numbers for that race, by the way old replays do (gt4port_disc_cars).
- **Damage on driving** (damage_driving) acts only when it is on for everybody in the race. How damage looks is each player's own.
- **A part this game does not have** (a supercharger with Z-tune off): the car's own part stands in. The car is driven by its
  owner's copy, so this is for the looks and sound.

The Championship Builder's maker and power limits are in no row (GT4 has no place for them): a guest is not held to them.

## Rygar Edition in a session (co-op protocol 11)

As with Z-tune, each player has it on or off, and the copies settle what a shared race has:

- **Weather**: a race's weather is worked out from a few numbers (RygarWeatherSeed), so the starter's go out with the agreed
  round and every copy has the same sky, water and grip. Only when the feature is on for everybody in the race (and none has
  the old renderer, which cannot show it): else the race is dry. The clock runs from each player's own first crossing of the line.
- **Penalties** and **no wear in beginners' races**: when they are on for everybody; a penalty lasts as long as the starter's.
  Each copy judges its own player.
- **Qualifying, the cups' starts and disqualification** are not in a shared race. An event opened while others are in the
  session has no qualifying at all, so that nobody waits it out.
- Payouts, the dealer and the Circuit Experience are each player's own.
