# Analyzer plan (draft, 2026-12-03)

Goal: get analysing working with no preset anchor levels. Planned first, nothing here is built yet.

## What is removed

Anchor-based calibration goes: `core/dan_mapping.hpp` (22 Robtop anchors, anchor curve),
`core/difficulty_model.hpp` (Deadlocked = 6.50), the interim `core/case_scorer.hpp`,
`deadlockedCalibrationAnchor()` in `core/dan_analyzer_model.hpp`, the anchor and leave-one-out parts of
`core/dan_scorer.hpp` and `cli/dan_cli.cpp`, and their tests. The skill solver's structure stays
(power mean over sections) but its constants stop being "fitted on anchors".

## What replaces it: three measured things

1. **Frame windows.** For each stretch where the player has to thread a hazard, how many physics frames
   an input can land in and still survive. Step 1 estimates it from the recorded clearance and the player's
   speed (window = clearance / speed, in frames at the physics rate). Step 2 replaces the estimate with the
   real window from the trajectory predictor (held and released paths, `trajectory.csv`): the range of press
   frames that survive. Narrow windows weigh far more than wide ones (power mean, k = 4 to start).
2. **Timings.** Gaps between required inputs and how tightly each one is placed: dense rhythm with narrow
   windows is hard, the same rhythm with wide windows is not.
3. **Endurance.** CPS over sliding windows, time spent above a high-CPS threshold, and a stamina term that
   builds while dense input continues and recovers in gaps (the same idea as MinaCalc's stamina). Length
   feeds this too.

Presses alone are still not an input (A22): clicks only count where they are needed to keep a window.

## Dan mapping without anchors

A fixed, documented monotone curve from the combined demand to the Dan scale (1.00 to 10.00, then 11.00 to
20.00). Its constants are written down once and never fitted per level. Your own estimates are used as a
sanity table to look at, not as calibration targets.

## Gmsd (skillsets and carries)

- Build `cli/gmsd_cli.cpp` outside the mod, from the MinaCalc C++ (licence to re-check: MIT per the vendored
  Cargo files, no top-level LICENSE seen).
- Encode a run into rows of (column bitmask, time): candidates are one column per player, columns by input
  type, columns by gamemode. The encoding decides whether the number means anything, so compare several.
- Outputs: the overall rating (shown to users as "Overall difficulty"), skillset shares (stream, jumpstream,
  handstream, stamina, jackspeed, chordjack, technical) mapped to the 29 tags, and carries (share per
  gamemode from the per-frame gamemode in the state log).
- Gmsd never feeds the Dan value. A large disagreement between the two is a flag, not an error.

## Order

1. Remove the anchors and their tests; the remaining suites stay green. Mark old case files as unscored.
2. Window and endurance measures as portable headers with tests on synthetic input (the cube test level
   gives known windows).
3. New Dan scorer on those measures, fixed curve, `dan_cli` rewritten.
4. Gmsd CLI, encoding comparison, then skillsets and carries into the case file.
5. Hub shows a result (a case file the mod can read), Analyze button on.

## Open questions

1. Physics rate for converting distance to frames: 240 Hz default, or read it from the recording?
2. Who sets the fixed curve's constants: I propose values from window thresholds and you adjust them from
   the sanity table.
3. Existing sessions were recorded for the anchor workflow; keep them as test data only?
