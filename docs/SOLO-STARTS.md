# Rolling or standing time trials

A Z-tune feature (`solo_starts`, on with Z-tune). The runs you drive alone, GT Mode's Practice and Arcade's Time Trial, ask
"Rolling or standing start?" in GT4's own dialogue before they load. Back leaves the box and stays on the page; in GT
Mode nothing is paid until the question is answered.

- **Rolling**: the car is driven up to the line and handed over after three seconds, as GT4's own rolling time trials
  are. A track GT4 has no run-up for gets the one its races use (400 m at 80 km/h; 300 m at 60 on dirt and snow).
- **Standing**: the car stands on the track's grid, in the front place, as in a race from standing.

The lap clock is GT4's: it starts at the line either way. The box opens at the answer given last. A restart keeps the
start, and so does a replay (the start mark in its header). Drag strips and the Valencia test track have no rolling
start, so there the question is not asked, and neither is it before the machine tests (Power and Speed).

A Track Meet is not asked about: it keeps its own start from the pits. (GT4's scripts and code call it "practice", and
GT Mode's Practice "freerun".)

How it works: `src/hal/vspec_script.cpp` (SoloStart...) puts the question into the menus, `src/hal/solo_start.cpp` keeps
the answer, `src/game/runtime/solo_start.c` gives it to the run, and `DynamicsConductorFreeRun__getSpecialStart` places
the car. `GT4_SOLO_START=0|1|2` sets the start in test runs without asking (GT4's own, rolling, standing).
