# Lumen work

**Document ID:** LUMEN-DOCS-TODO
**Lifecycle:** current
**Authority role:** non-normative
**Indexing:** include

<!-- vaw-tracking:1 -->

## LUMEN-T001

**Work ID:** LUMEN-T001
**Parent:** [LUMEN-R001](../../ROADMAP.md#lumen-r001)
**Status:** completed
**Acceptance:** Check button fit, press motion, and label orientation using the console and button exports in Three.js.
**Evidence:** [Recorded reference-viewer results](../../assets/cdc_console/README.md#avisos).
**Child report:** none

## LUMEN-T002

**Work ID:** LUMEN-T002
**Parent:** [LUMEN-R002](../../ROADMAP.md#lumen-r002)
**Status:** planned
**Acceptance:** Run the console import and one button interaction in a PixieEngine test scene and record the observed results.
**Child report:** none

## LUMEN-T003

**Work ID:** LUMEN-T003
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** A contact is held as position, velocity, heading and class, advances with the simulation step without any engine or drawing type, and automated tests check its range, bearing and motion.
**Evidence:** `LumenWeaponSelection` checks a contact's range, bearing and motion, passed on 2026-12-27 in the `lumen` preset.
**Child report:** none

### Describe a far contact in a few numbers

- Hold the state of a far ship in under ten numbers, as in the [design document](../../gdd/Autoria/Intermediates/gdd.md#41-um-disparo-no-limite-do-alcance):
  position (3), velocity (3), heading (2) and class (1). Size, noticing factor and
  escape limit come from a table of classes.
- Use kilometers and seconds, relative to the Titan, apart from the scene's units.
- Start with one fixed contact at 1 million km, inside the firing arc of Main Starboard.

**Needs:** nothing. **Area:** runtime.

## LUMEN-T004

**Work ID:** LUMEN-T004
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** A flat logarithmic radar panel in the CDC HUD shows the contact with its range and bearing, and the player can pick and clear it with the mouse; an automated test covers the picking.
**Evidence:** The radar shows and picks contacts on the console and in the exterior view. `LumenWeaponSelection` covers the picking, passed on 2026-12-27 in the `lumen` preset.
**Child report:** none

### Show and pick the contact on a radar

- Copy `RadarModel.hpp` from the Weapons Lab to `third_party/weapons-lab/`. Its
  `RadarMapping` turns a distance into a logarithmic radius and has no engine
  dependency beyond a 2D point.
- Leave the Lab's `FireControl.hpp` out. It reads 2D entities from the Lab's own
  scene and brings identity, sensor lock and automatic fire, which R010 does not need.
- Draw it with `ScreenCanvas`, like the present weapon selector. The console
  bench is not needed yet.

**Needs:** T003. **Area:** runtime.

## LUMEN-T005

**Work ID:** LUMEN-T005
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** The generated weapon bindings give each of the four weapons its barrel direction and muzzle position, and a check confirms them against the exported models.
**Evidence:** `models/titan-muzzles.json` gives them for the four weapons and the two big guns, and the build embeds it. `LumenTitanDeployable` compares each one with the end of its barrel in the exported model, to within 5 cm, passed on 2026-12-27 in the `lumen` preset.
**Child report:** none

### Export where each weapon points

- `tools/export_titan.py` already computes the barrel direction, but writes only the
  joint axes and the nominal elevation. Without the direction, the game cannot tell
  whether a weapon points at the contact.
- Add the direction and the muzzle to `WeaponBinding`, in the elevation model's
  local frame.

**Needs:** nothing. **Area:** asset export, plus the fields in `src/WeaponBinding.hpp`.

## LUMEN-T006

**Work ID:** LUMEN-T006
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** With a contact picked, the selected weapon turns to its predicted position through its own motors, the panel shows the remaining angle and whether it is aligned or out of its arc, and automated tests cover the three cases.
**Evidence:** `LumenShipSimulation` locks a turret onto a contact, through its own motors, and covers aligned, not aligned and out of its arc, passed on 2026-12-27 in the `lumen` preset. The owner chose both ways: LOCK follows, and a held stick wins.
**Child report:** none

### Aim a weapon at the contact

- Compute where the contact will be when the round arrives, from its position,
  velocity and flight time.
- Let `TurretAxis` receive a target angle. Its drivetrain already tracks one, and today
  the arrow keys only send it to either limit.
- Keep the arrow keys as manual control.
- Treat the weapon as aligned within a tunable tolerance. At 1 million km the real
  tolerance is far below what a player can steer, so the fine pointing is assumed.

**Needs:** T003 and T005. **Area:** runtime.
**Proposed:** the weapon follows the picked contact by itself. The owner still has to
choose between this and aiming by hand.

## LUMEN-T007

**Work ID:** LUMEN-T007
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** Given a shot, a contact and a seed, the rules return the flight time, the moment the contact notices, and a hit or a miss with its reason, and automated tests reproduce the tables of the design document.
**Evidence:** `LumenShipSimulation` reproduces both tables of the design document within 1%, passed on 2026-12-27 in the `lumen` preset.
**Child report:** none

### Decide a hit or a miss

- Follow [the rules of one shot](../../gdd/Autoria/Intermediates/gdd.md#41-um-disparo-no-limite-do-alcance), in plain code without engine
  or drawing types.
- Flight time: with a real speed `v` up to a distance `d0`, `t = d0 / v × (1 + ln(d / d0))`
  beyond it. This matches the document's table: 100 km/s and 1 million km give 15 s
  with `d0` at 153 km and 30 s with `d0` at 333 km.
- Noticing: `chance = 1 − e^(−k · N · (T / t − 1))`, with one draw for the salvo. A new
  salvo starts after 7 s without firing.
- Check the document's values with `k` at 0.1 and a limit of 7 s: one shot is noticed
  in time 28% of the time in a 30 s flight and 11% in a 15 s flight.
- Take the draws from the engine's seeded `Random`, so that a test repeats the same shot.
- Keep `k`, the escape limit and the accuracy provisional and in one place. The
  document does not set them yet.

**Needs:** T003. **Area:** runtime.

## LUMEN-T008

**Work ID:** LUMEN-T008
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** The player fires an aligned weapon, sees the round advance on the radar with a countdown, reads a hit or a miss with its reason, and can fire again without restarting.
**Evidence:** Played in the running game on 2026-12-27: a salvo at 1 million km, its rounds and countdown on the console, and a hit. The trigger always fires, and a shot that is not aligned goes wide: the owner wants no hand-holding.
**Child report:** none

### Fire and follow the round

- Accept the fire request only with a picked contact and an aligned weapon, and
  otherwise say why it was refused.
- Move the round on the radar with the flight time from T007. On the logarithmic
  display it advances at a steady pace.
- Report the result as an event that the panel reads, so that R012 can add damage
  without changing the shot.
- Leave power, heat and ammunition out. They belong to [R011](../../ROADMAP.md#lumen-r011).

**Needs:** T004, T006 and T007. **Area:** runtime.

## LUMEN-T009

**Work ID:** LUMEN-T009
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** planned
**Acceptance:** An automated test plays one hit and one miss from picking to result, and the owner plays it in the game and records whether it makes them want to fire again.
**Child report:** none

### Play the whole shot

- Extend `LumenWeaponSelectionTests` or add a test beside it, with fixed seeds.
- Try flights of 15 s and 30 s with the owner and keep the one that holds the tension.
- Record the provisional values used and what the owner wants to change.

**Needs:** T008. **Area:** runtime and owner.

## LUMEN-T010

**Work ID:** LUMEN-T010
**Parent:** [LUMEN-R017](../../ROADMAP.md#lumen-r017)
**Status:** completed
**Acceptance:** The export writes a plain collision mesh of the CDC in the same space as the room, and a check walks a capsule through it from the door to every floor, into the captain's room, and against the walls and railings.
**Evidence:** [Walking test](../../tests/CdcWalkTests.cpp), passed on 2026-12-22 with Pixie SDK 0.6 in the `lumen` preset. Not yet seen in the running game.
**Child report:** none

### Export what the player can stand on and bump into

- `models/cdc-room-collision.glb` holds the floors, rings, stairs, walls, railings,
  bench, closed door and captain's room, apart from the
  [visual room](../../assets/cdc_room/README.md#collision). The stairs are real steps, as
  agreed with the runtime.
- `tests/CdcWalkTests.cpp` walks a capsule 1.80 m tall and 0.60 m wide through it.
  The first run found a scaffolding post in the way from each stair tower to the third
  floor, and the room was corrected.
- `kCdcEntryBinding`, in the generated `src/TitanCdcBindings.hpp`, gives the pose of `CDC_Entry`:
  on the floor, inside the door, facing the bench.

**Needs:** nothing. **Area:** asset export.

## LUMEN-T011

**Work ID:** LUMEN-T011
**Parent:** [LUMEN-R017](../../ROADMAP.md#lumen-r017)
**Status:** completed
**Acceptance:** The player starts at the door, walks and looks around in first person, climbs both stair towers, does not cross walls or railings, sits down at the console and gets up again, and automated tests cover the walk on the stairs and against a wall.
**Evidence:** `LumenWeaponSelection` covers the entry, sitting and standing, the closed door and both stair towers with the game's own input and camera. It and `LumenCdcWalk` passed on 2026-12-22 in the `lumen` preset, and the game opened at the door at 100 frames per second.
**Child report:** none

### Walk in first person

- The SDK already has the pieces: `CharacterMotor3D` moves a capsule with gravity and
  steps of up to 0.25 m, and `CollisionWorld3D` holds static triangles. The stairs
  have steps of 0.18 m.
- The player is 1.80 m tall and 0.60 m wide, with the eyes at 1.65 m.
- Place the player at least 0.3 m behind the seat when standing up. At the seat itself
  the capsule overlaps the bench by 2 cm.
- Smooth the eye height on the stairs, and do not take `grounded` alone as falling. Going
  down, the motor reports no ground for up to 7 frames when walking and 22 when running.
- Raise the far plane of the CDC camera while walking. It is 30 m today, and the room
  measures about 42 m from corner to corner.
- Keep the seated view for the console.

**Needs:** T010. **Area:** runtime.

## LUMEN-T012

**Work ID:** LUMEN-T012
**Parent:** [LUMEN-R017](../../ROADMAP.md#lumen-r017)
**Status:** completed
**Acceptance:** The owner walks through the room in the game and records whether its size and light feel right, with the changes they want.
**Evidence:** The owner walked the room on 2026-12-22 and accepted its size and light for now. On 2026-12-30 they approved the [plans with the changes they want](<../../gdd/WorldDocs/Titan Class Design.md#the-approved-plans-2026-12-30>).
**Child report:** none

### Walk the room with the owner

- The first look in the engine showed the room almost black. The lamps and the paint were
  set again for the game on 2026-12-22, as seen in the
  [new view from the door](../../assets/cdc_room/renders/game_entry.jpg). The owner
  walked the room that night and accepts its size and light for now, but not for good.
- What should change is now in the approved plans, and [T014](#lumen-t014) builds it.
- Since 2026-12-23 this room is the whole bridge, and the CDC is its middle
  floor, so it also needed places for three pilots and a navigator, a second console on the
  other side, rails across the middle and along the sides for the player's chair, a manual
  post for the top guns on the third floor and, for a test, the globe.
- Since 2026-12-25: vertical ladders at the second floor's four corners lead to the third
  floor, close to the ends of the side rails, as the fast way up. The two stair towers will
  probably stay, somewhat rearranged. The collision mesh and the walking tests change with
  them, and the runtime has to let the player climb a ladder.

**Needs:** T011. **Area:** owner, then asset export.

## LUMEN-T013

**Work ID:** LUMEN-T013
**Parent:** [LUMEN-R010](../../ROADMAP.md#lumen-r010)
**Status:** completed
**Acceptance:** The two main turrets and the two front guns turn all the way round in the game, in both directions, and a check shows at which elevations the barrels clear the hull on the way.
**Evidence:** `LumenShipSimulation` turns a mount past a full circle, passed on 2026-12-27 in the `lumen` preset. The [clearance check](../../tools/check_barrel_clearance.py) found the first contact with the hull 57° below the rest elevation, and the game stops at 30°.
**Child report:** none

### Let the turrets turn all the way round

- The owner noticed on 2026-12-22 that the turntable does not turn 360° in the game. It
  should, on the two main turrets and the two front guns. The top gun is not part of
  this and keeps its 30° to each side.
- The cause is a limit in the code, not the 3D model: `TraverseSetup` in
  `src/WeaponMount.hpp` allows 60° to each side for all four weapons. The design document
  sets no such limit for the main turrets.
- `TurretAxis` holds the left and right keys as "go to the limit", so turning without a
  limit needs a change there too.
- Check first whether the barrels hit the hull on the way round, and at which elevation.

**Needs:** nothing. **Area:** asset check, then runtime.

<!-- vaw:block id="LUMEN-T014" -->
## LUMEN-T014

**Work ID:** LUMEN-T014

**Parent:** [LUMEN-R017](../../ROADMAP.md#lumen-r017)

**Status:** active

**Acceptance:** In the running game, the bridge has the floors, stairs, ladders, rails, glass ring and posts of the approved plans, and the player reaches all of them on foot without crossing a wall or falling through a floor.

**Child report:** none

### Rebuild the bridge from the approved plans

- The [plans](<../../gdd/WorldDocs/Titan Class Design.md#the-approved-plans-2026-12-30>) were approved on 2026-12-30.
  `assets/cdc_room/source/draw_plans.py` has every size.
- Done on 2026-12-30: the room, its collision mesh, the new entrance, the two working consoles against the side walls, and a raw
  stand-in at every post. `LumenCdcWalk` and `LumenWeaponSelection` walk the stairs, the glass ring and the footbridges, and sit
  at both consoles.
- Remaining in the runtime: climb the ladders, whose hatches are closed until then, and move the chair along the rails and
  across the room.
- Connecting each department's console comes after that, post by post. The new CDC console is a task of
  [R006](../../ROADMAP.md#lumen-r006).

**Needs:** nothing. **Area:** asset export, then runtime.
<!-- vaw:end -->

<!-- vaw:block id="LUMEN-DOCS-T001" -->
## LUMEN-DOCS-T001

**Work ID:** LUMEN-DOCS-T001

**Parent:** [LUMEN-DOCS-R001](../../ROADMAP.md#lumen-docs-r001)

**Status:** completed

**Acceptance:** Check both adapter commands from the current receipt and confirm that the original roadmap and task entries still resolve under the expanded tracking selection.

**Child report:** none

**Evidence:** [Project documentation check](../../docs/VALIDATIONS.md#project-documentation-check)
<!-- vaw:end -->
