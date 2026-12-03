# External references (read only unless a licence says otherwise)

## camila314/gdp ("GD Physics", https://github.com/camila314/gdp)

- **What it is:** decompiled, partly cleaned C++ of Geometry Dash 2.2 physics functions: `PlayerObject`
  (`updateJump`, `collidedWithObjectInternal`, `collidedWithSlopeInternal`, rotation, `boostPlayer`,
  `updateTimeMod`, ...), `GJBaseGameLayer::update`, `PlayLayer::postUpdate`, `PlayLayer::destroyPlayer`,
  `GameObject::slopeYPos`. About 2,400 lines. Last commit 2025-09-23 (branch `2.2`).
- **What it is not:** a library, a simulator or a verified 1:1 copy. The README makes no such claim
  ("i like to decomp the physics sometimes. i am pretty thorough"). It lacks `PlayerObject::update`,
  `checkCollisions`, `processCommands`, `getModifiedDelta` and others, and some fields are still
  unnamed (`m_unk`, `m_bool_934`). It is not checked against a build of 2.2081.
- **Licence: none.** With no licence file, all rights stay with the author, and it is also a
  decompilation of Robtop's code. GeoDan's rule allows MIT, Apache-2.0 and BSD. So: **do not copy or
  adapt its code**. Reading it to understand the game is fine. To use code from it, ask the author for
  a licence first.
- **Used for so far:** the call order inside one physics step. `GJBaseGameLayer::update` computes
  `stepCount = max(1, delta * 240 / min(timewarp, 1))` and, per step, calls `processCommands(dt)` first,
  then `PlayerObject::update`, `checkCollisions`, `checkForEnd`. This fixed what a `steps.csv` row means
  (the state entering the step, with the input applied in that step).

## GD-Decompiled-2-2 (https://github.com/GD-Decompiled-2-2), checked 2026-12-03

- **`cpp`** ("Geometry Dash's source in C++", WTFPL, archived 2026-05-28): two source files, 89 lines in
  total, last commit "add unfinished cocos wrapper" (2025-11-07). No physics. Nothing to use.
- **`bindings`**: a fork of geode-sdk/bindings (addresses and signatures only, no source). Its newest
  version folder is 2.2074; the mod targets 2.2081, which Geode's own bindings already cover. Nothing to use.
- The organisation's other repositories are a website and an Android repository; not looked at.
