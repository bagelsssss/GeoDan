# GeoDan

A private Geode mod for Geometry Dash 2.2081 that rates levels on the osu!mania-style dan scale
(1st to 10th Dan, then alpha to kappa). Mod id: `bagelsssss.geodan`.

## Pipeline

| # | Stage | Job | Status |
|---|---|---|---|
| 1 | Statistical tools | Diagnostic tools: hitboxes, hitbox trail, player position, live trajectory | Built; hitboxes, trail and trajectory log are in the mod |
| 2 | Level recorder | Records the run as **data**: a 240 Hz physics-step log, level objects and predicted paths. Also keeps the video recording, now only for memory levels and preview. Includes the simulator and the macro bot that plays the recorded simulation | Video recorder built; step log, simulator and bot planned |
| 3 | I/I Analyzer | Reads the step log and level objects and measures frame windows, timings and endurance. **No longer reads video.** | Being rebuilt from scratch |
| 4 | Dan analyzer | Turns those measures into a Dan rank. Gmsd gives the overall difficulty, skillsets and carries | Planned |

**Changed purpose (2026-12-03):** the level recorder is no longer the analyzer's input (video at 60 fps
cannot resolve 240 Hz frame windows). The I/I Analyzer now reads data, not video. See
[`docs/DECISIONS.md`](docs/DECISIONS.md).

## Current focus: analyzing

Difficulty is no longer calibrated from preset anchor levels (Stereo Madness, Jumper, Deadlocked and
the rest). It is analysed strictly from **frame windows, timings and endurance** (high CPS, stamina), at a fixed 240 Hz.
Skillsets and carries come from **Gmsd**. See [`docs/DECISIONS.md`](docs/DECISIONS.md) and
[`docs/ANALYZER-PLAN.md`](docs/ANALYZER-PLAN.md).

## Layout

- `core/` portable C++ (no Geode dependency): models, parsers, scorers. Tested in plain `g++`.
- `cli/` command-line front ends for the core.
- `tests/` one test program per core header.
- `tools/` the Geode mod (hub popup, tools panel, recorder, trajectory, badges in `tools/resources/`).
- `docs/` roadmap, handoff, design notes, `BUGLOG.md`, owner decisions.
- `checks/` the work log.

## Build and test

Mod (from `tools/`): `GEODE_SDK=<path to Geode SDK> geode build --platform windows --config RelWithDebInfo --ninja`

Core tests: `g++ -std=c++20 -Wall -Wextra -Werror -pthread -Icore -I. tests/test_X.cpp -o /tmp/x && /tmp/x`

`BUILD.md` has the full steps. Mod code under `tools/src/` is only checked by building with the Geode SDK.

## Branches

`workflow-claude/master` is the working branch. Tested work is merged into `main`. Feature branches
are named `workflow-claude/<topic>`.

## Status

The recorder and tools have been run on the owner's PC; the hub's analysis is not hooked up yet
(the analyzers run outside the game). Dan values are not meaningful until the new analysis exists.

The earlier repositories are `GeoDan-alpha` (history) and `GeoDan-deprecated` (archived).
