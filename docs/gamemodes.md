# Geometry Dash Gamemodes (Reference)

Reference behavior for each form, as described by the Geometry Dash Wiki
(https://geometrydash.wiki.gg/wiki/Portals, revision of 8 November 2026).
Values in "units" are the wiki's grid units. Where the wiki has no figure, the entry says so.

## Form summary

| Form | Input | Needs surface contact? | Regular | Mini |
|---|---|---|---|---|
| Cube | Click / hold | Yes | Small jump (~2.13 units), sustainable (~2.23) | Smaller jump (~1.36), faster repeats (~1.44) |
| Ship | Hold | No | Propels up while held, descends gradually | Ascends and descends faster |
| Ball | Click | Yes | Inverts gravity, moves steeply | Ascends and descends faster |
| UFO | Click | No | Small hops (~1.57), descends gradually | Smaller hops (~1.2), descends faster |
| Wave | Hold | Ground and ceiling are safe; normal blocks are not (D-blocks are safe) | Fixed diagonal, ±45°; vertical speed equals horizontal | ±63.4°; vertical speed is double horizontal |
| Robot | Click / hold | Yes | Scaled jumps, up to ~3.51 sustained | Up to ~2.77 sustained, descends faster |
| Spider | Click | Yes | Teleports to nearest surface above and inverts gravity | Identical to regular |
| Swing | Click | No (works mid-air) | Inverts gravity gradually | Ascends and descends faster |

Safe contact for Ship, Ball, UFO and Swing is "above and below". Cube, Robot and Spider are
safe in the direction of gravity. H-blocks are safe above and below for Cube, Robot and Spider.

## Dual

- Dual on (portal ID 286) creates a second icon with inverted colours and gravity. It is red/orange.
- Dual off (portal ID 287) ends dual. It is blue.
- A crash by either icon ends the run. The two icons cannot collide with each other.
- Grid is locked to 9 units, or 10 if either form is a ship, UFO, swing or wave.
- If both icons of the same form share a gravity direction, they overlap. For same-form icons, a
  gravity flip on one flips the other so they stay inverted.
- Two balls are the exception: each has independent gravity. If an oncoming ball touches the
  other ball while both point the same way, the stationary ball pulses and reverses the oncoming
  ball's gravity.
- Two spiders can overlap, which nullifies the dual. The ball rule above is not implemented for
  spiders.

## Manipulation portals relevant here

- Mirror (portal IDs 45 on, 46 off): "Reverses the screen direction". The wiki says objects
  move horizontally toward the opposite side of the screen on entry. It is visual only.
  The axis is unresolved (see `design-decisions.md`).
- Gravity (IDs 10 and 11): inverts gravity without changing form.
- Size (IDs 99 and 101): mini or regular.

## Entry effects

Form portals show a coloured pulse as the icon passes through: ship purple, ball red, UFO yellow,
wave yellow, robot red, spider red, swing yellow. The cube portal has none. These are visual only.

## Sources

- geometrydash.wiki.gg/wiki/Portals (form and manipulation tables, dual notes, mirror notes)
- The swing's contact rule is also stated on geometry-dash.fandom.com/wiki/Portals ("does not need
  contact with a surface").
- Mini and jump figures are the wiki's values, not measured in-game.
