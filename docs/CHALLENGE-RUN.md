# Challenge run

A mode of its own on the title menu: a random career with rules of its own, where a lost race costs the car it was lost in.
This page is how it works in the port. What is there so far is its groundwork: the entry, the run's own save, losses, and car names.

## The player's career and the run's

`src/game/runtime/challenge.c` packs the player's career in memory with the game's own save code when a run is entered, and puts
a new career in its place (packed once at the game's first page, before any save is read). The title menu puts the player's back.
The options stay the player's throughout.

Three things are not in the game's pack, or do not come back as they went, and are seen to there:

- the credits and the garage file's check word (they are in the garage file's head);
- the diary: loading one adds to the entries that are there, so its ring is emptied first;
- `ExistValidGameData`.

The run's save, garage file and our own files go in `challenge/<card>/` beside the memory cards (`hal::CardUse`, iop_mc.cpp). What the
port keeps in memory for a card (custom events' results, XP, the Synthesizer's and Championship Builder's choices, Rygar Edition's
circuit) changes over with it (`hal::...Card`). Money cheats do nothing in a run.

## Races

`run.ini` in the run's folder is written after every step.

| What happens | What the run does |
|---|---|
| A race starts (`RaceBase::raceStart`, not a replay) | `racing=1` |
| It is finished | its place is noted, `finished` goes up |
| Exit or Retry on the pause menu | a loss at once. Retry is off in a run, there and after the race |
| The game stops in the middle | next time the race may be run again (`again=1`). If that is cut off too, it is a loss |

## Names

GT4's own name screen (`EntryRoot`) asks for the car's name, up to 10 letters. It is shown at the top of GT Mode's pages.

The menus' changes are in `src/hal/challenge_pages.cpp`; they ask with `GetFormatString("@synth", "run:...")`, whose verbs are
listed in `src/hal/challenge.cpp`.
