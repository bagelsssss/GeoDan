# Bug Log

Status key: **Fixed** (verified in the branch named), **Open**, **Decision** (needs owner input),
**Retracted** (earlier report was wrong), **Known limit** (deliberate, tracked).

| ID | Area | Summary | Status | Evidence / notes |
|---|---|---|---|---|
| BUG-001 | Rating | Trigger-bypass runs were rated. Suppression removed in Gemini's `6f741dc`. | Fixed (this branch) | Blast Processing now prints "not rated" with reason. Base `6b705c0` had the block. |
| BUG-002 | Reporting | `CandidatePath.usedTriggerBypass` was never exported, so every path showed `bypass=0`. | Fixed (this branch) | Blast paths now show `bypass=1`. |
| BUG-003 | Physics | Border, portal, and interactive lookups binary-searched on `maxX`, but lists are sorted by `minX`. | Fixed (window-fix commit) | Range query by `minX`. Verified; statuses on the four Ok levels unchanged. |
| BUG-004 | Physics | Hazards raised the local ceiling, so a spike could lift the ceiling above itself. | Fixed (window-fix commit) | Hazards excluded from ceiling calculation. |
| BUG-005 | Wave | Wave treated normal blocks as sliding surfaces, not lethal. | Fixed (wave commit) | Unit probe: dies on a block from outside, survives on the floor. |
| BUG-006 | Wave | Mini wave vertical speed was not doubled. | Fixed (wave commit) | Probe ratio 2.00. |
| BUG-007 | Dual | Second icon's spike contact was ignored. | Fixed (dual commit) | Unit trace dies at a ceiling spike with no input. Solver can avoid it with jumps, which is valid. |
| BUG-008 | Dual | Second icon does not collide with solid blocks or land on them. | Open | Planned next. Blocks Blast Processing's dual section. |
| BUG-009 | Robot | Robot shares the cube jump branch. Scaled, sustained jumps are missing. | Open | Wiki figures: up to ~3.51 units sustained (regular), ~2.77 (mini). |
| BUG-010 | Mini | Mini forms are not modeled except hitbox size. Only the wave's mini speed is fixed. | Open | Per-form mini figures are in `docs/gamemodes.md`. |
| BUG-011 | Old Swing | Unreachable: no portal ID or header code maps to it. | Open | Design: a condition over dual ball, not a gamemode. Entry, exit, and flipper rules are defined in `docs/design-decisions.md`. Trapped-icon size question is open. |
| BUG-012 | Mirror | Mirror portal sets a flag with no effect. Visual only. | Open | Visual flip is Geode-side. Axis is unresolved: wiki and owner screenshot disagree. |
| BUG-013 | Triggers | Move triggers (ID 901) are classified as generic `Trigger`, and move offsets are not parsed. | Open | Moving geometry is not modeled. |
| BUG-014 | Interactives | All interactive hitboxes are 36×36, including pads. | Open | A thin pad box was tested and broke Back on Track. Not a valid fix yet. |
| BUG-015 | Parser | Several frequent object IDs are unclassified and silently ignored (668, 641, 227, 61, and others). | Open | Need a verified object table. |
| BUG-016 | Blast | Blast Processing is unrated. The first blocker is a cube section near x≈946 (pad plus block gap). | Open | Independent 1-tick search tops out at x≈949 (x≈1045 with a rejected pad change). Not caused by wave, dual, or ball. |
| BUG-017 | GDodc'd | Memory skillset hard-set to 0, labeled "per user spec". | Decision | Roadmap says Memory should appear on the graph. Owner to confirm. |
| BUG-018 | GDodc'd | Overall Difficulty scale moved (Stereo 5.04 → 10.55, Base 9.81). | Decision | Caused by Gemini's GDodc'd rewrite. Dan unaffected. Owner to confirm the new scale. |
| BUG-019 | GDodc'd | Length classification now uses estimated duration, not simulated duration. | Decision | Owner to confirm intent. |
| BUG-020 | GDodc'd | "Gimmicky" is shown as "Gimmick" while the enum is `Gimmicky`. | Open | Keep display label consistent, or update lookups. |
| BUG-021 | Stage 2 comment | Comment said memory calculation was disabled, but it runs. | Fixed (this branch) | Comment corrected. |
| BUG-022 | Build | CLI target did not link `fmt`. | Fixed (merge commit) | `FetchContent` fallback when `fmt` is not installed. Tested both paths. |
| BUG-023 | Dan | Stereo Madness 3.00 vs 1st Dan target. Base After Base 3.25 vs 2nd Dan. | Open (Stage 4) | Dry Out (2.12) and Back on Track (1.91) match. Calibrate once physics is stable. |
| BUG-024 | Beam | Beam width was user-configurable. | Fixed (beam commit) | Fixed at 256 in the branch. Leftover `beam-width` reads in the local tree must be removed (`mod.json`, `DanButtonHelper.hpp`). |
| RET-001 | Ball / Spider | Reported mid-air click does nothing as a bug. | Retracted | Wiki: both need surface contact. Model is correct. |
| RET-002 | Wave | Reported wave should die on the floor. | Retracted | Wiki: ground and ceiling are safe contact. |
| RET-003 | Dual | Earlier probe placed the spike at y=75 and reported the level passes. | Retracted | Second icon rises to the ceiling, so the probe never tested the spike. Replaced by a ceiling-height test. |
| KL-001 | Performance | Beam 256 takes about 25 s per level. | Known limit | Accepted by owner. Optimize later. |
