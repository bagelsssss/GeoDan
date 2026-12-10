# Model Status

What the hitboarder simulation (`src/core/hitboarder/PhysicsEngine.cpp`) does for each form, and
how far it is from `gamemodes.md`. Status is based on code reading plus the probes listed.
Nothing here is validated against in-game results yet.

Status key: **OK** = matches reference for the basic case, **Partial** = implemented but
approximate or missing details, **Broken** = wrong behavior confirmed by a probe or code reading,
**Missing** = not implemented.

| Form | Status | Notes |
|---|---|---|
| Cube | Partial | Hold auto-jump present. Jump constants are not calibrated to the wiki's units. Mini not modeled. |
| Ship | Partial | Thrust and gravity present. Mini not modeled. |
| Ball | Partial | Click flips gravity only when grounded, matching the wiki. Dual-ball gravity reversal on contact is missing. Mini not modeled. |
| UFO | Partial | Click impulse and gravity approximated. Not calibrated. Mini not modeled. |
| Wave | OK (changed) | Diagonal ±45° matches. Mini vertical speed is double horizontal (fixed). Normal blocks are lethal on contact; ground, ceiling and passable platforms are safe (fixed, probe-verified). Slopes keep their slide behavior, which is unverified. |
| Robot | Broken | Shares the cube branch. Scaled, sustained jumps are missing. |
| Spider | Partial | Teleport on click, contact required, matches the wiki. Overlapping-spider rule not modeled. |
| Swing (NewSwing) | Partial | Mid-air click inverts gravity, matching the wiki. Constants are not tuned. |
| Swing (OldSwing) | Missing | No portal ID or header code maps to it, so it can't be entered. Planned as a condition, not a gamemode (see `design-decisions.md`). |
| Dual | Partial (changed) | Second icon's spike contact is now lethal (unit-verified). Second icon does not yet collide with solid blocks or land on them, so it can pass through blocks. Same-gravity ball rule not implemented. |
| Mirror | Missing (visual only) | Sets a flag with no effect. Visual only, so no physics change is needed. Geometry flip for the visual is planned. |
| Mini (all forms) | Missing | Only the hitbox is size-dependent. The per-form mini behavior above is not implemented. |

## Other known issues

- **Interactive hitboxes.** All interactive objects, pads included, use a 36×36 box. A thin pad
  box was tested and broke Back on Track, so it's not a valid fix yet.
- **Border search.** Borders are sorted by minX but were binary-searched by maxX. Fixed in the
  window-fix build (range query by minX). Changes Stereo Madness's rating (see `calibration.md`).
- **Trigger classification.** Move triggers (ID 901) and toggle triggers are classified as a
  generic `Trigger`, and move offsets are not parsed. Moving geometry is therefore not modeled.
- **Unclassified object IDs.** Several frequent IDs (668, 641, 227, 61, 507, 516, 473, 498, 647,
  722, 309, 321, 324, 50, 667, 409, 368, 29) are not classified as solids or hazards, so they are
  ignored. Whether they should be solid is unverified.
- **Unverified hitboxes.** Pad and orb hitbox sizes, and the 36×36 interactive box, have no
  reference data yet.

## Probes used

Probes are scratch programs in the sandbox, not committed. Their results are recorded here:

- Mid-air Ball click: no flip. Matches the wiki (contact required). Correct, not a bug.
- Mid-air Spider click: no teleport. Matches the wiki (contact required). Correct, not a bug.
- Dual icon with a spike at second-icon height: this earlier probe was flawed. The second icon
  rises to the ceiling, so the spike at y=75 was never reached. Retired.
- Dual second icon with no input and a spike at its ceiling height: dies at the spike (correct).
  The solver can avoid it with inverted-cube jumps off the ceiling, which is a valid route.
- Wave touching floor (no hold, 1 s): survives. Matches the wiki (ground is safe). Correct.
- Wave descending into a normal block from outside: dies (correct, after the wave contact change).
- Wave on floor for 1 s: survives (correct).

## Changes applied (this round)

- Wave mini vertical speed = 2 × horizontal (main and second icon).
- Wave: normal block contact is lethal; platforms safe; ground/ceiling clamps unchanged.
- Dual: second icon's spike contact is lethal.
- Local ceiling no longer raised by hazards (spikes). Previously a spike could lift the ceiling to
  hide itself from the second icon.

These changes move ratings. See `calibration.md`.

## Corrections

Earlier analysis that was wrong, now corrected:

- Called Ball mid-air click "broken". It isn't: the wiki says the flip needs contact.
- Called Spider mid-air click "broken". It isn't: the wiki says teleport needs contact.
- Said a wave touching the floor should die. It shouldn't: the wiki says ground and ceiling are
  safe.
- Said the mirror flips around a horizontal midline. The wiki says mirror reverses the screen
  direction, objects moving horizontally. This conflicts with the earlier reading and needs
  checking.
