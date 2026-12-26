# Reproducing a reported session

Open the report's private `diagnostics.json`. In a checkout with the same build and local game data run

    tools/dev reproduce /path/to/diagnostics.json --export build/repro-example
    tools/dev reproduce /path/to/diagnostics.json
    tools/dev py "g.status()"
    tools/dev stop

The export writes a new `repro.ini` and `race.json`. Choose an empty output folder. The launch uses
the same hidden, isolated game as `tools/dev game` with a fresh memory card and a ten-minute limit.
It never imports file paths, saves, executable names, raw INI lines or command strings from a report.
Set up the local Spec II image with `tools/dev setup --specii` and supply matching external mods through
the local test environment. The export excludes the image path. The command does not download assets.

The direct race uses the last recorded course, first listed car, grid size and available Rygar weather
seed and in-game calendar day. The first entry may be an opponent. The command does not reproduce the
player's inputs, save progress, exact opponents, camera or replay. Without a recorded race it opens the
menus. Incomplete races, legacy Spec II executable sessions, VR and triple screens require manual setup.
Fullscreen is forced off. A hidden window can suppress VSync. Local overrides can affect the result.

## Reading the files

- `settings` contains resolved numeric settings. `requestedOverrides` contains parsed startup values
  that differ from the last recorded settings. These can include edits made during play. Numeric booleans
  are 0 and 1. Enum conversions are in `tools/reproduce.py`. The shared allowlist is
  `src/host/report_settings.inc`. Keep paths, account details, free text and network settings out of it.
- `runtime` records facts observed during play. An initialized ray tracing pipeline does not establish
  that any particular frame used it. Look at the cumulative lighting, traced and missing-geometry pass
  counts. Interpolation allowed by the engine can still be skipped for an individual frame.
- The game records the card source, presence of the two supported save layouts, expected retail file
  sizes and read results. A size flag of -1 means unavailable. A full read does not prove that the game
  accepted the data. Import format is known only for cards imported in the same launcher run.
- `events.json` holds up to 128 recent recognized events, 24 game stack offsets and 12 performance
  samples. Timestamps are seconds from game startup. Samples normally span five seconds. The 99th
  percentile of present gaps is rounded to milliseconds and capped at 500. GPU timing is zero when
  unavailable. A missing exit record can mean a running game, an interrupted log or a forced exit.
- The report uses the newest retail or Spec II game log, reading its beginning and end if over 4 MiB.
  Intermediate events can be absent. Old builds provide fewer fields. The original developer logs
  remain local and may contain paths, player-entered text or memory contents. Do not publish them.

## Verification

Run `tools/dev test TestReportDiagnostics TestWeatherGone`, `python3 tests/dev/test_dev.py Reproduce`,
`tests/launcher/run.sh` and `node server/reports/test.mjs`. The launcher test program also accepts
`--diagnostics FILE` for a local game log and `--local-report FILE` for a local submission with
the [test receiver](../server/reports/README.md). The latter replaces its temporary log after previewing it
to check that the submitted files match the original preview. It uses synthetic contact details.
