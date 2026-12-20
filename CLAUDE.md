# GT4 ReGPU — notes for Claude

Follow `AGENTS.md`, imported here: @AGENTS.md

The rule that matters most: **every new feature and every bug fix adds or extends a regression test in
`tests/regression/`, on the original game, Z-tune and Z-tune with Spec II, each with a new and an existing
save** (`tests/regression/README.md`). A fix's test fails without the fix.
