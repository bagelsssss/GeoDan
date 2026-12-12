# GeoDan Bug Log & Commit Registry

> **MANDATORY FOR ALL AGENTS:** Read this entire file before making changes. Every agent must log **every commit they push** AND **every commit yet to be pushed** (local/sandbox commits or pending patches) in the tables below, and keep `BUGLOG.md` present and synced across `main`, `gemini-workflow/master`, `claude-workflow/master`, and all feature branches.

Status key:
- **Fixed** — Verified in the named branch/commit.
- **Open** — Confirmed issue or missing behavior not yet resolved.
- **Decision** — Blocked on project owner (`bagelsssss`) confirmation.
- **Retracted** — Earlier bug report proven incorrect against Geometry Dash mechanics.
- **Known limit** — Deliberate trade-off accepted by the owner.

---

## 1. Branch & Master Sync Snapshot

| Branch | Role | Head SHA | `BUGLOG.md` Present | Notes |
|---|---|---|---|---|
| `main` | Production / Release | `5ee37ca` | Yes | Stages 1–6 + README pronunciation update + `AGENTS.md` / `BUGLOG.md` |
| `gemini-workflow/master` | Gemini Master | `bd745b4` | Yes | Stages 1–6 baseline + `AGENTS.md` / `BUGLOG.md` |
| `claude-workflow/master` | Claude Master | `d7e5d86` | Yes | Fixed beam (256), wave/dual/ceiling fixes, `docs/`, `AGENTS.md` / `BUGLOG.md` |
| `claude-implementation/gemini-merge-gamemode-fixes` | Active Feature Branch | `15a765c`+ | Yes | Adds `BUG-001`/`BUG-002` restore + `BUG-025` decorative ID cleanup |
| `gemini-implementation/blast-processing-fix` | Active Feature Branch (PR #1) | `9b25d34`+ | Yes | Stages 7–9 + Blast Processing physics, dual collision, OGG onsets |
| `gemini-implementation/live-preview-and-graph-ui` | Active Feature Branch | `ac20a72`+ | Yes | Stages 7–9 + live side-scroller preview + merged PR #1 |

---

## 2. Commit & Pending-Work Log

### A. Yet to Be Pushed (Local / Sandbox / Pending Commits)
*Agents: Log any local or sandbox commits here BEFORE finishing your turn if you cannot push directly to GitHub.*

| Local SHA / Patch ID | Agent | Target Branch | Base SHA | Linked Bugs | Summary & Status |
|---|---|---|---|---|---|
| `e31b87f` | Claude | `claude-implementation/bug-fix#027` | `b23f407` | `BUG-027` (attempt; `BUG-016` not verified) | Phase-quota beam selection (early-jump trajectories kept per vy phase); window floor 22 ms → 1 frame; timing windows under 20 frames (~83 ms @ 240 Hz) with score falling to zero; `kAlgorithmVersion` 8→9. Builds (`build-cli`), benchmark runs; not verified on regression levels. **PENDING PUSH** (awaiting confirmation). |
| `c925650` | Claude | `claude-implementation/bug-fix#027` | `e31b87f` | None (UI change; no bug ID) | Popup graph draws all visible gamemode and skillset series; average line drawn last, above all series; top-right toggles (cube = gamemode lines, trophy = skillset lines, style = line/bar); cube no longer opens breakdown popup. Not compiled (Geode SDK absent); needs in-game check. **PENDING PUSH** (awaiting confirmation). Label fixes ("Difficulty Graph", centring) on hold. |
| `f90bcfb` | Claude | `claude-implementation/bug-fix#027` | `b1262ca` | None (UI change; no bug ID) | Supersedes the `c925650` cube behaviour. Top-right cube opens the gamemode breakdown again. Right-edge column: line/bar style, `avg` text (average line, off by default, thin, drawn above series), cube face (gamemode lines), cup (skillset lines); disabled icons get a red X. Fixed colour per skillset/gamemode id, shared by lines and skillset labels. Bar mode unchanged. Not compiled (Geode SDK absent); CLI build passes. **PENDING PUSH** (awaiting confirmation). |
| `484b2d5` | Claude | `claude-implementation/live-preview` | `323071e` | None (UI feature; no bug ID) | Live analysis preview: new `show-live-preview` setting in `mod.json` (default on). Preview draws without a clipping node, with clamped points, which may fix the blank preview seen in game. Not compiled (Geode SDK absent); needs in-game check. **PENDING PUSH** (awaiting confirmation). |
| `effb374` | Claude | `claude-implementation/calculation-rewrite` | `484b2d5` | None (rewrite phase 1; no bug ID) | Clean-room boarder geometry: player as a point, Minkowski growth by the player's half-size box, point-in-shape and swept contact with entered-face normal. Hand-checked tests pass (scratch harness). Hitzones was a reference only (no license file). **PENDING PUSH** (awaiting confirmation). |
| `881009f` | Claude | `claude-implementation/calculation-rewrite` | `09198f0` | None (rewrite phase 1) | Hazards use the full player box, solids use a smaller inner square (`PlayerSizes`, placeholder 15/9). `classifySolidSweep` returns Landing (falling onto the top face), Crash (side, bottom, corner), StartsInside, or None. Unit target `geodan-boarder-tests` added (CMake, not in mod build); all checks pass. **PENDING PUSH**. |
| `ff27a35` | Claude | `claude-implementation/calculation-rewrite` | `ea39a3a` | None (rewrite base) | Merge of `gemini-implementation/calculation-rewrite` (`ea39a3a`) into the Claude rewrite branch as the new base. No conflicts. Boarder geometry and tests kept. Builds; boarder tests pass. **PENDING PUSH**. |
| `440ac6e` | Claude | `claude-implementation/calculation-rewrite` | `1a3ef0c` | None (pathfinder rewrite step 1) | Restart search: each attempt starts from the level start; a death marks its trajectory (path into the death point) impossible; backtracking flips the latest unmarked branch. Standalone module with `geodan-pathfinder-tests` (5 checks pass). Not yet wired into the physics search. **PENDING PUSH**. |
| `b5ffef6` | Claude | `claude-implementation/calculation-rewrite` | `b3e3098` | BUG-035 (partial), ground at start | Restart search replaces beam by default (`useRestartSearch`). Start placed on the solid block top under it (floor from geometry). Flat and three-spike solve; Stereo Madness not solved (furthest X 4360/26444 at 20000 attempts). Binary decisions per 6 ticks with DFS backtracking is too slow for long routes. Pits still snap to the fixed floor. **PENDING PUSH**. |
| `2fa6433` | Claude | `claude-implementation/calculation-rewrite` | `1832e77` | None (least-effort route) | Restart search counts presses (rising edges) and the solver raises the press budget from 0, so the fewest-press route wins. Flat: 0 presses. Three-spike: 2 presses. Stereo Madness not solved (furthest X 2414/26444 at 14766 attempts). **PENDING PUSH**. |
| `998e9db` | Claude | `claude-implementation/calculation-rewrite` | `2fc0965` | None (input passes) | Solver runs restart searches with input budgets 120, 100, 70, 60 in turn; each pass keeps its route, a failed pass keeps the previous one. Flat: 0 inputs. Three-spike: 3 inputs. Stereo Madness not solved: pass 1 is slow (over 100 s at 200000 attempts) and the pit floor bug blocks the route. **PENDING PUSH**. |
| `6c4730c` | Claude | `claude-implementation/calculation-rewrite` | `5a3e36f` | None (input definition) | Input = any state change (press or release), so one jump = 2 inputs. Pass budgets and the search cap inputs. Three-spike: 6 inputs (3 jumps). Flat: 0. Stereo Madness still not solved. **PENDING PUSH**. |

### B. Pushed Commits Log

| Commit SHA | Branch | Agent / Author | Linked Bugs | Summary |
|---|---|---|---|---|
| `e968c13` | `gemini-implementation/calculation-rewrite` | Gemini / bagelsssss | `BUG-015`, `BUG-025`, `BUG-026` | Strip decoration/visual triggers in `LevelParser`, precompute normal/mini Red/Blue/Green Minkowski hitborders, evaluate swept hull collisions in `PhysicsEngine`, and render center-point yellow trajectory + Minkowski hulls in `GeoDanPopup` (`kAlgorithmVersion = 10`). |
| `8d0a8c5` | `claude-workflow/master` | Claude / cherry-pick of `492d2e4` | `BUG-026` | Hazard and solid ID reclassification (`243`/`244` out of solid; `61`, `363–368`, `667` to hazards); `kAlgorithmVersion` 7→8. Not verified on regression levels |
| `c166b08` | `claude-implementation/bug-fix-027-test` | Claude | `BUG-026` | Test branch for in-game testing; contains `492d2e4` (BUG-026) and BUGLOG entry |
| `15a765c` | `claude-implementation/gemini-merge-gamemode-fixes` | Claude / merge | `BUG-025`, `BUG-026`, `BUG-027` | Updated bug log: decorative IDs fixed (`BUG-025`); hazard IDs (`BUG-026`) and Blast maze (`BUG-027`) open |
| `cd882e2` | `claude-implementation/gemini-merge-gamemode-fixes` | Claude / merge | `BUG-025` | Removed 34 decorative/non-solid IDs from solid-block list in `LevelParser.cpp` |
| `a35167a` | `claude-workflow/master` | Claude / merge | — | Restored `README.md` to owner's version (removed Docs link) |
| `9c88e1d` | `claude-workflow/master` | Claude / merge | `BUG-001`, `BUG-021` | Restored trigger-bypass rating suppression and corrected Stage 2 comment |
| `8be8538` | `claude-workflow/master` | Claude / merge | `BUG-002` | Exported `CandidatePath.usedTriggerBypass` on candidate paths |
| `99bd1ed` | `claude-workflow/master` | Claude / merge | `BUG-001`..`BUG-024` | Added initial `docs/bug-log.md` |
| `82b61ad` | `claude-workflow/master` | Claude / geodan-local | `BUG-003`..`BUG-007`, `BUG-022`, `BUG-024` | Fixed beam width (256), minX range queries, wave mini speed & block contact, dual spike contact, hazard ceiling exclusion, `fmt` FetchContent, and `docs/` |
| `ac20a72` | `gemini-implementation/live-preview-and-graph-ui` | Gemini / bagelsssss | `BUG-028` | Resolved `GeoDanPopup.cpp` merge conflict blocks after merging `blast-processing-fix` |
| `9b25d34` | `gemini-implementation/blast-processing-fix` | Gemini / bagelings | `BUG-008`, `BUG-013`, `BUG-016` | Resolved Blast Processing jump/wave physics, dual collision, triggers, OGG onsets, and cache (PR #1) |
| `6f741dc` | `gemini-implementation/live-preview-and-graph-ui` | Gemini / bagelsssss | `BUG-017`..`BUG-020` | Added Stages 7–9 (AudioAnalyzer, dual kinematics, group triggers, inline badge, 27 skillsets) + live side-scroller hitboarder preview |
| `9307247` | `main` | Owner / bagelings | — | Added pronunciation `(Gee'-Docked!)` for GDodc'd! in `README.md` |
| `6b705c0` | `claude-implementation/gamemode-fixes` | Claude / bagelsssss | `BUG-001` | Marked `LowConfidenceHeavyTriggers` runs as unrated (`kAlgorithmVersion = 6`) |
| `10f1cd9` | `claude-implementation/gamemode-fixes` | Claude / bagelsssss | `BUG-005`, `BUG-006` | WIP wave hitbox and `flipY` slope fixes |
| `ba81901` | `main`, `gemini-workflow/master` | Gemini / bagelsssss | — | Stage 6: persistent disk cache, force re-analyze, and Dan calibration benchmark CLI |
| `a00fcc3` | `main`, `gemini-workflow/master` | Gemini / bagelsssss | — | Stage 5: two-pane `GeoDanPopup`, custom `dan!` button hooks, and 100 badge sprites |
| `3cbbee9` | `main`, `gemini-workflow/master` | Gemini / bagelsssss | — | Stage 4: independent `DanAnalyzer` (1.00–100.00 scale, 20 tiers, 5 sub-stages) |
| `cc13912` | `main`, `gemini-workflow/master` | Gemini / bagelsssss | — | Stage 3: independent `GDodcdAnalyzer` skillset graph, power-mean demand, and style tags |
| `0a1ae47` | `main`, `gemini-workflow/master` | Gemini / bagelsssss | — | Stage 1–2: 240 TPS `HitboarderAnalyzer` core and `MemoryAnalyzer` |

---

## 3. Complete Bug Registry (Fixed & Open)

### Open Bugs & Pending Decisions

| ID | Area | Summary | Status | Evidence / Next Action |
|---|---|---|---|---|
| `BUG-008` | Dual | Second icon does not collide with solid blocks/slopes or land on them on `claude-workflow/master` / `main` (implemented in `gemini-implementation/blast-processing-fix` `9b25d34`, awaiting reconciliation). | **Open** | Unify `resolveIconBorders(...)` across both icons and implement same-gravity Dual Ball contact reversal. |
| `BUG-009` | Robot | Robot shares the cube jump branch; scaled, hold-sustained jumps are missing. | **Open** | Wiki figures: up to ~3.51 units sustained (regular), ~2.77 (mini). |
| `BUG-010` | Mini | Per-form mini kinematics are not modeled except hitbox size (only Mini Wave speed is fixed). | **Open** | Apply per-form mini physics for Cube, Ship, Ball, UFO, Robot, and Swing (`docs/gamemodes.md`). |
| `BUG-011` | Old Swing | Unreachable: no portal ID or header code maps to it. | **Open** | Implement as a condition layered over dual ball (portal `286` + blue orb `84` flipper column). Open question: whether trapped icon can change size mid-swing. |
| `BUG-012` | Mirror | Mirror portals (`45`/`46`) set a flag with no visual effect. | **Open** | Visual flip is Geode-side (not physics). Flip axis (portal x vs. screen midline) needs confirmation. |
| `BUG-013` | Triggers | Move triggers (`901`) and toggle triggers (`1049`) are unparsed on `main` / `claude-workflow/master` (initial group move/toggle added in `gemini-implementation/blast-processing-fix` `9b25d34`). | **Open** | Reconcile dynamic group movement/toggling into unified core. |
| `BUG-014` | Interactives | All interactive hitboxes (including pads) use a 36x36 box. | **Open** | A thin pad box broke *Back on Track*; needs verified pad/orb hitbox dimensions. |
| `BUG-015` | Parser | Several frequent object IDs (`668`, `641`, `227`, `61`, `507`, `516`, `473`, `498`, `647`, `722`, etc.) are unclassified and ignored. | **Open** | Build verified GD object classification table. |
| `BUG-016` | Blast Processing | *Blast Processing* is unrated on `main` / `claude-workflow/master` due to trigger-bypass fallback firing at stacked-block/maze sections (addressed in `9b25d34`, further isolated to `x ≈ 1040–1080` in `BUG-027`). | **Open** | Verify full no-bypass run on *Blast Processing* once `BUG-008`, `BUG-026`, and `BUG-027` are merged. |
| `BUG-017` | GDodc'd | Memory skillset hard-set to `0` on `gemini-implementation/live-preview-and-graph-ui` (`6f741dc`). | **Decision** | Roadmap specifies Memory on the skillset graph; owner to confirm whether Memory stays active or zeroed. |
| `BUG-018` | GDodc'd | Overall Difficulty scale shifted in `6f741dc` (*Stereo Madness* `5.04 -> 10.55`, *Base After Base* `9.81`). | **Decision** | Dan score unaffected; owner to confirm preferred OD scale. |
| `BUG-019` | GDodc'd | Length classification switched from simulated duration to estimated duration in `6f741dc`. | **Decision** | Owner to confirm intent. |
| `BUG-020` | GDodc'd | Display label shows `"Gimmick"` while enum is `Gimmicky`. | **Open** | Align display string and enum lookup. |
| `BUG-023` | Dan Calibration | *Stereo Madness* rates `3.00` (target 1st Dan `1.00–1.99`) and *Base After Base* rates `3.25` (target 2nd Dan `2.00–2.99`); peak term saturates around `6.5–6.7`. | **Open** | *Back on Track* (`1.91`) and *Dry Out* (`2.12`) match targets. Recalibrate `DanCalibrationCurve` once physics fixes (`BUG-008`..`BUG-010`, `BUG-026`) land. |
| `BUG-026` | Parser | Lethal hazard IDs are not treated as lethal: `243` and `244` (wavy black pit edges) are classed solid; `61`, `135`, `363–368`, `667` are ignored. | **Open** | Move `243`, `244` out of solid list and add `61`, `135`, `363–368`, `667` to `isHazardId`. |
| `BUG-027` | Blast Processing | Solid maze at `x ≈ 1040–1080` (IDs `468`, `469`, `641`, `642`, `659`, `722`) blocks 1-tick search after decorative wheel removal (`BUG-025`). | **Open** | Verify object IDs `641`, `642`, `722` and cube kinematics/hitboxes through that corridor. |
| `BUG-029` | Simulation | Simulation stops within seconds on several large levels, so they come back unrated: *Acheron* (0 s), *Killbot* (0 s), *Future Funk* (1 s), *Acu* (3 s). *Bloodbath* (2 s) and *Shiver* (32 s) are also unrated. Found with CLI on `levels2/` extracts (`hitboarder` run, `build-cli` at `c925650`). | **Open** | Find the tick where the beam dies on each level. Check the trigger-bypass path and the end-of-level condition. |
| `BUG-030` | Beam / Regression | After `e31b87f` (phase-quota beam + 20-frame timings), rated levels moved up: *Stereo Madness* `2.79 → 3.10` (expected `1.00–1.18`), *Base After Base* `3.12 → 3.30` (expected `2.40–2.60`). *Dry Out* unchanged (`2.10 → 2.12`, expected `2.10`). | **Open** | Compare each level before and after `e31b87f`. Isolate the phase-quota change from the timing change. |
| `BUG-031` | Skillsets | Main skillset disagrees with the expected main on every checked level except *Dry Out* (Timings, matches). Examples: *Stereo Madness* Unbalanced (expected Timings), *Polargeist* Clicksync (Timings), *Bloodbath* Unbalanced (Chokepoints), *Acheron* Bossfight (Fast-Paced), *Acu* Gimmick (Clicksync), *Shiver* Chokepoints (Timings), *Future Funk* Gimmick (Nerve Control), *Killbot* Bossfight (Memory). | **Open** | Trace `computeStyleSkillsets` and the per-skillset scores. *Bossfight* and *Gimmick* are returned as main but are not in any expected list. |
| `BUG-032` | Dan / OD | Overall Difficulty is inflated on *Acu* (`21.95` vs expected `~11.00`), *Shiver* (`26.67` vs `5.40–6.00`) and *Future Funk* (`12.38` vs `~6.90`). It is low on *Bloodbath* (`7.98` vs `~11.80`). | **Open** | Depends on `BUG-029` and `BUG-031`. Re-check after those land. |
| `BUG-033` | Memory | *Killbot*'s expected dan (`~13.20`) is memory-inflated. Its expected main is *Memory*, but the mod excludes Memory from main, so that expectation cannot match. | **Decision** | Owner to decide whether memory-inflated expected dans count as targets, and whether Memory can be a main. |
| `BUG-034` | Popup / UI | The graph caption reads "Diff Graph" and should read "Difficulty Graph". The caption is also not centred under the graph. | **Open (on hold)** | Owner asked to hold this fix. Do it after the current work. |
| `BUG-035` | Hitboarder / Gamemode | Stereo Madness never switches back to Cube. The Cube portal (id 12, x 12540–12570, y 104–194) sits in a 120-unit tunnel below a block wall (blocks up to y 270, x 12120–12510). Every candidate path flies over the wall at y ≈ 345–370 and never enters the tunnel, so Ship gets 71% of the time (portal layout predicts ~30%). Found with a scratch harness on `build-cli` at `f80da26`. Update: the beam does enter the tunnel and switches to Cube at x ≈ 12601, so the portal is reached. Every Cube branch then dies between x ≈ 20300 and 21000 (floor spikes with passable platforms, then a block at y 120–150 with spikes at y 98–112). Only Ship branches flying over the wall at y ≈ 345–435 reach the end, and the reported paths are those. Tried and reverted (patches kept outside the repo): a portal-seeker beam pass, and a completion penalty for paths that skip a mode portal. Neither changes the result while no Cube branch completes. | **Open** | Find why Cube branches cannot pass x ≈ 20300–21000 (search action set, jump timing, or the passable-platform handling). The root cause is the cube section, not the tunnel. Bump `kAlgorithmVersion` when fixed. |

### Fixed Bugs

| ID | Area | Summary | Status | Verification / Commit |
|---|---|---|---|---|
| `BUG-001` | Rating | Runs relying on the 48-tick physics-free trigger-bypass fallback were still rated (`1.00` Dan). | **Fixed** | `claude-workflow/master` (`6b705c0`, restored in `9c88e1d`). `LowConfidenceHeavyTriggers` reports `"not rated"`. |
| `BUG-002` | Reporting | `CandidatePath.usedTriggerBypass` was never exported, causing every path to report `bypass=0`. | **Fixed** | `claude-workflow/master` (`8be8538`). Paths using fallback now export `bypass=1`. |
| `BUG-003` | Physics | Border, portal, and interactive lookups binary-searched on `maxX`, even though vectors are sorted by `minX`. | **Fixed** | `claude-workflow/master` (`82b61ad`). Replaced with `rangeOverlappingX` widened by `maxWidthOf`. |
| `BUG-004` | Physics | Lethal hazards raised `localCeiling`, allowing a spike to lift the ceiling above itself. | **Fixed** | `claude-workflow/master` (`82b61ad`). Excluded `BorderKind::RedLethal` from ceiling calculation. |
| `BUG-005` | Wave | Wave treated normal solid blocks as sliding surfaces instead of lethal obstacles. | **Fixed** | `claude-workflow/master` (`82b61ad`) & `gemini-implementation/blast-processing-fix` (`9b25d34`). Normal blocks are lethal; ground, ceiling, and passable platforms stay safe. |
| `BUG-006` | Wave | Mini wave vertical speed (`±63.4°`, `2x` horizontal speed) was not doubled. | **Fixed** | `claude-workflow/master` (`82b61ad`) & `gemini-implementation/blast-processing-fix` (`9b25d34`). Verified `2.00` ratio on both icons. |
| `BUG-007` | Dual | Second icon's spike contact was ignored during dual mode. | **Fixed** | `claude-workflow/master` (`82b61ad`) & `gemini-implementation/blast-processing-fix` (`9b25d34`). Spike contact on `dualOuterHitbox()` is lethal. |
| `BUG-021` | Documentation | Stage 2 comment falsely claimed memory calculation was disabled. | **Fixed** | `claude-workflow/master` (`9c88e1d`). Comment updated. |
| `BUG-022` | Build | Headless CLI target (`geodan-cli`) failed to link `fmt` when not globally installed. | **Fixed** | `claude-workflow/master` (`82b61ad`). Added `FetchContent` fallback for `fmt 11.0.2` in `CMakeLists.txt`. |
| `BUG-024` | Beam / Settings | `beam-width` was user-configurable, causing non-converged ratings below `256`. | **Fixed** | `claude-workflow/master` (`82b61ad`) & `gemini-implementation/blast-processing-fix` (`9b25d34`). Locked at `256` and removed from `mod.json` / hooks (pending merge to `main`). |
| `BUG-025` | Parser | 34 decorative/non-solid IDs (wheels `137–139`, decorative bricks/thorns/clouds, pulsing shapes, glows, chains, fake spikes) were classified as solid blocks. | **Fixed** | `claude-implementation/gemini-merge-gamemode-fixes` (`cd882e2`). Moved *Blast Processing* reachable frontier from `x ≈ 949` to `x ≈ 1065`. |
| `BUG-028` | Merge / UI | Unresolved Git merge conflict markers left in `src/mod/GeoDanPopup.cpp` after merging PR #1. | **Fixed** | `gemini-implementation/live-preview-and-graph-ui` (`7e701f6`, `ac20a72`). |

### Retracted Reports & Known Limits

| ID | Area | Summary | Status | Notes |
|---|---|---|---|---|
| `RET-001` | Ball / Spider | Reported mid-air click doing nothing as a bug. | **Retracted** | GD Wiki confirms Ball and Spider require surface contact. |
| `RET-002` | Wave | Reported Wave should die on floor/ceiling contact. | **Retracted** | GD Wiki confirms ground and ceiling are safe contact for Wave. |
| `RET-003` | Dual | Early probe placed spike at `y=75` and falsely reported dual pass. | **Retracted** | Second icon rises to ceiling; replaced with ceiling-height spike test. |
| `KL-001` | Performance | Fixed `beamWidth = 256` takes ~25s per level. | **Known limit** | Accepted by owner for convergence accuracy; optimization deferred. |
