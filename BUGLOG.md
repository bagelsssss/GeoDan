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
| `main` | Production / Release | `9307247`+ | Yes | Stages 1–6 + README pronunciation update + `AGENTS.md` / `BUGLOG.md` |
| `gemini-workflow/master` | Gemini Master | `ba81901`+ | Yes | Stages 1–6 baseline + `AGENTS.md` / `BUGLOG.md` |
| `claude-workflow/master` | Claude Master | `a35167a`+ | Yes | Fixed beam (256), wave/dual/ceiling fixes, `docs/`, `AGENTS.md` / `BUGLOG.md` |
| `claude-implementation/gemini-merge-gamemode-fixes` | Active Feature Branch | `15a765c` | In `docs/bug-log.md` (sync root `BUGLOG.md` on next commit) | Adds `BUG-001`/`BUG-002` restore + `BUG-025` decorative ID cleanup |
| `gemini-implementation/blast-processing-fix` | Active Feature Branch (PR #1) | `9b25d34` | Sync on next commit | Stages 7–9 + Blast Processing physics, dual collision, OGG onsets |
| `gemini-implementation/live-preview-and-graph-ui` | Active Feature Branch | `ac20a72` | Sync on next commit | Stages 7–9 + live side-scroller preview + merged PR #1 |

---

## 2. Commit & Pending-Work Log

### A. Yet to Be Pushed (Local / Sandbox / Pending Commits)
*Agents: Log any local or sandbox commits here BEFORE finishing your turn if you cannot push directly to GitHub.*

| Local SHA / Patch ID | Agent | Target Branch | Base SHA | Linked Bugs | Summary & Status |
|---|---|---|---|---|---|
| *(None currently unpushed)* | — | — | — | — | All prior Claude sandbox commits (`838c1ef` / patch sets) were superseded and pushed to `claude-workflow/master` (`a35167a`) and `claude-implementation/gemini-merge-gamemode-fixes` (`15a765c`). |

### B. Pushed Commits Log

| Commit SHA | Branch | Agent / Author | Linked Bugs | Summary |
|---|---|---|---|---|
| `0157276` | `claude-workflow/master` | Claude / docs | — | iArtie review batch 8: `src/Cells/GJLevelScoreCell`, `GJLocalLevelScoreCell`, `GJMessageCell`, `GJRequestCell` (.h/.cpp), 37 of 1219 files. Adds issues 20–21. `TableViewCell` declares no `init()`, yet cells use it. GJMessageCell and GJRequestCell release before retain and pass `this` to protocols they do not derive. |
| `14870fc` | `claude-workflow/master` | Claude / docs | — | iArtie review batch 6: `src/Cells/CustomSFXCell` and `CustomSongCell` (.h/.cpp), 29 of 1219 files. Adds issues 18–19. `CustomSongCell::onDelete` calls `isMusicPlaying` with a string and `stopAllMusic(true)`, which stops all music. `CustomSFXDelegate.h` is a self-including file of method definitions with no class. |
| `ffed44e` | `claude-workflow/master` | Claude / docs | — | iArtie review batch 5: `src/Cells/AchievementCell`, `ArtistCell`, `CommentCell`, `CustomMusicCell` (.h/.cpp), 25 of 1219 files. Adds issues 13–17. Critical as reconstructed: derived cell headers shadow TableViewCell members. CommentCell can use freed label pointers after spam or deleted reloads. ArtistCell builds URLs from unvalidated library data. |
| `c199547` | `claude-workflow/master` | Claude / docs | — | iArtie review batch 4: `src/Audio/FMODAudioEngine` (.h/.cpp), completing `src/Audio` (17 of 1219 files). Critical: null `m_system` after failed init, 8-byte write into `int` in `channelStopped`, music never gets a channel in this file. Adds issue 12 (receiver-as-first-argument decompiler pattern; `getGameVariable` called statically at 14 sites). |
| `534ecbe` | `claude-workflow/master` | Claude / docs | — | iArtie review batch 3: `src/Audio/MusicBrowser` and `SFXBrowser` (.h/.cpp), 15 of 1219 files. Adds issues 9–11 (FMODAudioEngine call mismatches, other compile-level signature mismatches, missing includes). SFXBrowser never builds its UI controls, so the first list build crashes. |
| `bcc5d4e` | `claude-workflow/master` | Claude / docs | — | Added `docs/iartie-decomp-review.md`: in-progress audit of iArtie/gd-2.2081-decompiled at `d08ca95` (11 of 1219 files; 8 cross-file integrity issues). Also indexed in `docs/README.md`. |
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
