# Instructions for agents in this repository

GT4 ReGPU: Gran Turismo 4 on PC, the game's code from the decompilation (`third_party/gt4-decomp`, which
has its own `AGENTS.md` for matching work) on a native hardware layer, with Z-tune, its GT Mode overhaul.
`README.md` describes the project; `docs/` the parts of it.

## Regression tests: with every feature and every fix

Releases have needed hotfixes for crashes a short play would have caught. So:

- **Every new feature and every bug fix adds a regression test, or extends one**, in `tests/regression/`
  (`tests/regression/README.md`: how they work, how to write and run one). A fix's test reproduces the bug:
  run it without the fix and see it fail, then with the fix and see it pass.
- A regression test runs on all six combinations of game and save: the original game, Z-tune, and Z-tune
  with Spec II's content, each on a new save and on an existing one. Add a method for each; one that cannot
  apply to a combination skips it with the reason (`self.skipTest(...)`), never quietly passes.
- It plays like a player, with the pad through the menus (`tests/regression/gtmode.py`), not by jumping to
  a screen or a race.
- Run the regression tests your change touches before you call it done, and the whole suite before a
  release; say which ran, which passed and which were skipped (and why) in the PR.
- Fixing a bug a regression test found: keep the test, and name the bug in its docstring.

## Building and the other tests

- Build: `linux/build.sh` on Linux (`docs/GAME-BUILD.md`), `build64.cmd` on Windows.
- `tests/automation/run_all.sh`: unit, SDK and build tests, then the automation E2E tests
  (`docs/AUTOMATED-TESTING.md`; `--unit-only` without the game).
- The automation server (`GT4_CONTROL_PORT`) and `tools/gt4_auto.py` drive the game for every live test.
  Code that only runs for it (`gt4_auto_active()`) must not crash the game: a crash there fails every
  automated run on that screen.
