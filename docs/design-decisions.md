# Design Decisions

Decisions made with the project owner. Items marked **Open** still need an answer.

## Beam width is fixed at 256

- Not user-configurable. The `beam-width` mod setting has been removed, along with the request
  option and the clamp.
- Rationale: beam width changes the rating (Stereo Madness: 1.79 at 64, 2.84 at 96, 3.12 at 256;
  stable at 512). Ratings must be converged to be comparable.
- Cost: about 25 seconds per level at width 256. Optimization is deferred until it's a real
  problem.

## Mirror stays, as a visual skillset

- Mirror (portals 45 and 46) stays as a skillset, not removed as previously proposed.
- Behavior: flips the entire level horizontally, used in levels like Silent Clubstep. Confirmed
  visual only, with no physics change.
- **Open:** the flip axis. The owner's screenshot reading and the wiki disagree (see
  `model-status.md`, Corrections).

## Old Swing is a condition, not a gamemode

- Old Swing is a condition layered over dual ball, not a separate `Gamemode` value.
- **Entry:** dual turns on while the player is in ball mode, so both icons are balls. Dual on is
  portal 286.
- **Flipper:** blue orbs (ID 84) are the main flipper. Other orbs can count too. The flipper is
  the trapped icon's gravity source. An orb column is usually along the top of the dual section,
  sometimes along the bottom.
- **Trap:** visual only. It has no blocks or triggers behind it.
- **Movement:** behaves like New Swing. A mid-air click inverts gravity, so the player goes up
  like a ball and comes down on the next click. Other forms can swap in their own variant but
  keep the click-to-reverse core.
- **Exit:**
  - Player 1 or player 2 changes gamemode.
  - The trapped icon gets free. "Free" is defined by the trapped icon leaving the orb column's
    bounds, not by y movement. A mini icon in the column can move freely and must not count.
    Tracking the trapped icon by identity, not y, is the preferred approach.
  - Dual off (portal 287, blue) ends the swing.
- Implementation needs: one gamemode per icon (not one shared `gamemode` field), and dual
  collision for both icons.
- **Open:** whether the trapped icon can change size mid-swing. If it can, identity tracking
  matters more than a distance check.

## Dual colours

- Dual on (286) is red/orange. Dual off (287) is blue. Confirmed by the owner.

## Open questions

- Mirror axis: portal x-position, or screen midline (vertical), or horizontal screen reversal?
- Old Swing: can the trapped icon change size mid-swing?
- Robot: confirm the wiki's jump figures before tuning.
