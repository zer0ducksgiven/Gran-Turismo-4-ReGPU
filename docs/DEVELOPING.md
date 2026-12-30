# Developing: `tools/dev`

One command for the daily work, the same on Windows and Linux (`tools\dev` in cmd and PowerShell, `tools/dev` in a
shell). It needs Python 3.12 or newer and no packages. Each command has its own `-h`. The exit code is 0 only when all went
well; a command prints a line or two, or what went wrong, and leaves the rest in `build/logs`.

| Command | What it does |
| --- | --- |
| `setup` | Makes the checkout ready: toolchain, `gt4-decomp` at the commit of `src/game/decomp.lock`, Python packages, disc images. Safe to run again. |
| `doctor` | What is there and what is missing, with what to do about it. |
| `build` | Builds the game and checks that every source of the port is in it. |
| `test [what...]` | Runs tests: the quick ones, or a suite, a file, a class (below). |
| `play` | Starts the launcher on this checkout's build and returns. |
| `ps`, `stop` | The test games open on this computer; ends this checkout's (`--all`: everybody's). |
| `game`, `py`, `shot` | Opens a hidden game and keeps it; runs Python on it; takes its picture. |
| `sheet` | Several pictures in one, to compare them at a glance. |
| `fn` | A function's source by name or PS2 address: the port's and the decompilation's, and where it is used. |

Where things are in the source: [CODE-MAP.md](CODE-MAP.md).

## The first time

```bash
tools/dev setup --disc "/path/to/Gran Turismo 4.iso" --specii "/path/to/SpecII-1.10.iso"   # Spec II: only for its tests
tools/dev build
```

- **Linux**: `setup` fetches the toolchain by `linux/build.sh setup` (2 GB, once), which asks you to accept Microsoft's
  licence for the Windows SDK. The first build compiles the game's code, about 10 minutes.
- **Windows**: Visual Studio 2022 with C++ and Git for Windows are needed, and LLVM unpacked into `tools\llvm`
  ([GAME-BUILD.md](GAME-BUILD.md)); `doctor` says which is missing. The first build takes about as long.

The disc images are remembered in git's configuration of the repository (`git config gt4.disc`, `gt4.specii`), which stays
on your computer and which all its worktrees share. `GT4_DISC` and `GT4_SPECII_IMAGE` come before it.

## Worktrees

`tools/dev setup` in a new worktree takes seconds: it links the main checkout's toolchain (on Windows with junctions),
checks out `gt4-decomp` beside it from the main checkout's clone, and copies the main checkout's compiled game code, from
which the first build compiles only what differs. To have a tool that makes worktrees run it by itself:

```bash
tools/dev setup        # Windows: tools\dev setup
```

## Building

`tools/dev build` runs `linux/build.sh`, or on Windows the same steps (`tools/port_import.py`, `port_build.py`,
`port_link.py`, `build64.cmd`). Three things it adds:

- **A changed header.** The game code's compile looks at each source's own date only, so a changed header left old objects
  in the game. `build` finds the overrides that include it and compiles them again; for a header all the game code includes,
  it compiles everything.
- **A source left out.** An override that doesn't compile is left out of the game without an error: the function runs as
  before. `build` ends with `tests/rygar/check_build.py` and fails then (`--no-check`: without).
- **A game that is open.** It goes on with the build it started with.

## Testing

```bash
tools/dev test                                  # quick: no game is opened
tools/dev test check                            # the foundation's tests and checkers (tools/check_all.sh)
tools/dev test regression -k ztune_new          # tests/regression, those with this in their name
tools/dev test test_race_e2e                    # a file of the live tests
tools/dev test TestWall TestBigGrid             # classes, wherever they are
tools/dev test --list rygar                     # what would run
```

A line for each test as it ends, and a failed one's error. The logs: `build/logs/test`. The live tests play a **copy** of the
build made at the start (`build/frozen`), so you can build and play the next version while they run.

What every test game gets, also one your own script opens with `tools/gt4_auto.py`:

- **A place.** Two games are open at once on this computer, over all checkouts and scripts; the next one waits
  (`GT4_TEST_GAMES` changes the number).
- **An end.** A watcher ends the game when the process that opened it is gone, also when that was killed.
- **Low priority, no window, no sound**, and on Linux a Wine folder of its own, named after the Proton's own
  (`build/test-compatdata-<Proton>`), not the one you play in: two Protons run at once do not share a registry.
- **A folder of its own** under `build/test-games`, not TMPDIR: where that is memory, what a session leaves there stays
  in memory. The folders of sessions that ended and of games open no more, some hours old, go at the next start.
- **A guard of the graphics driver.** The watcher reads the system's log (the kernel's on Linux, the event log on Windows)
  and the game's. At a fault of the driver it ends the game, keeps its log (`tools/dev ps` says where), and no other starts for an hour, or until you have looked into
  it and say `tools/dev stop --gpu-ok`. `GT4_TEST_GPU_GUARD=0` turns it off.

Without the GPU, for when the driver is what fails: `--headless` draws nothing (for tests that take no pictures; it runs
no faster than real time, so long ones reach their limits), `--cpu` draws with the CPU, a few frames a second (Linux: lavapipe, Windows: WARP): for a
picture, not for the journeys through the menus, which lose button presses at that speed.

## Looking into a running game

```bash
tools/dev game --course autumn --ini "rygar = true"      # open for 20 minutes (--minutes)
tools/dev py 'g.get_race_state()["cars"][0]["pos"]'      # g: GT4Client, tools/gt4_auto.py
tools/dev py < look.py                                   # more than a line
tools/dev shot out.png
tools/dev stop
```

One open game answers in a tenth of a second; a script that opens its own takes five seconds and a place each time.

## On Linux, what isn't tested

The checkers' small programs are built for 32 and 64 bit on Windows; on Linux for 64 bit alone (`tools/winsdk` has no 32-bit
libraries), and `check` says so with `SKIP i686`. They run through Proton.
