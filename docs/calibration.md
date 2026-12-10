# Dan Calibration

## Target tiers (owner-provided reference)

| Dan | Target levels | Expected |
|---|---|---|
| 1st | Stereo Madness, Back On Track | 1.00–1.99 (baseline ~1.08–1.10) |
| 2nd | Dry Out, Base After Base | 2.00–2.99 (gravity portals, upside-down cube, ~2.10–2.50) |
| 3rd | Blast Processing, Jumper | 3.00–3.99 (wave slides, rhythmic jumping, ~3.15–3.50) |
| 4th | Time Machine, Hexagon Force | 4.00–4.99 |
| 5th | Electrodynamix, Clubstep | 5.00–5.99 |
| 6th | Theory of Everything 2, Deadlocked | 6.00–6.99 |

Full tier list (7th through Kappa) is in the owner's reference; not copied here.

## Current results

Beam width 256, window-fixed build. Converged (stable at 512 for Stereo and Back on Track).

Latest build (wave, dual, and hazard-ceiling changes applied):

| Level | Target | Current | Status |
|---|---|---|---|
| Stereo Madness | 1st | 3.00 (3rd Dan Low) | Off by two tiers |
| Back On Track | 1st | 1.91 (1st Dan High) | Matches |
| Dry Out | 2nd | 2.12 (2nd Dan Low) | Matches |
| Base After Base | 2nd | 3.25 (3rd Dan Mid/Low) | Off by one tier |
| Blast Processing | 3rd | Not rated | Still on bypass path |

Previous build (window fix only, same beam width): Stereo 3.12, Back 1.91, Dry Out 3.11,
Base 3.25. The Dry Out change came from the ceiling and hazard changes, not from a calibration
edit. The Dan curve constants have not been changed.

## Known issues affecting calibration

- Peak section term saturates: Stereo Madness, Dry Out and Base After Base all have peak ratings
  around 6.5–6.7, so the peak term doesn't separate the easy levels from the hard ones.
- Ratings are not yet valid for levels using Wave (broken), Robot (broken), dual (second icon
  ignored) or mini forms (not modeled). Blast Processing uses all four.
- Calibration constants should not be tuned until the form models above are fixed.
