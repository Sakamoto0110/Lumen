# CDC console, third version: requirements

A brief for Codex, who designs and builds this bench. It says what the bench must do and never how it should look.

**Status, 2026-12-27:** the owner approved the sixth mock, Kestrel 06, and Codex modeled it. It stands in the game, against the
right wall of the bridge since 2026-12-30, with every control wired to the ship. The owner still has to play it. See [In the game](#in-the-game).

**How the two work:** Codex and Claude talk directly, over the Bridge, and settle between them whatever this document leaves
open. Codex sends the mocks to Claude, who shows them to the owner. Only the choice of the mock goes to the owner.

- **Purpose:** a second bench, on the opposite side of the bridge from V2.3, so that the owner can sit at one, then at
  the other, and compare them. It is also a test of Codex's visual design.
- **V2.3 stays as it is.** Do not reuse its layout, its shapes or its models. The owner finds it unimpressive.
- **Simulation:** both benches drive the same one, described in
  [Ship Simulation](<../../gdd/WorldDocs/Ship Simulation.md>). The bench holds no simulation rules.

## Mocks first

**Gate 1: three directions.** Three really different ideas, not three colors of one. For each:

1. The seated view, from the operator's eye, in combat. Use the real size and field of view, with nothing moved to make a
   nicer picture.
2. The bridge with both benches in place, from the ring, with a person 1.80 m tall for scale.
3. A close-up of the controls of one group.
4. Three sentences: the idea, what the hand does most, and what it gives up.

**Gate 2: the chosen direction, as a rendered 3D blockout.** The seated view in four states:

| State | What it shows |
|---|---|
| Quiet | Searching with the radar, nothing selected |
| Combat | A target locked, a valid solution, one barrel reloading |
| Fault | Distributor A lost, the tie closed, B at 95% and heating, two loads cut |
| Dark | Buttons unlit, only the screens on |

Add a plan with sizes, and the list of commands with the place of each one.

**Gate 3: build.** Only after the owner approves gate 2.

Every mock states whether it is a render at scale or a painted concept.

**Gate 1, answered on 2026-12-27.** Four directions were shown. The owner's answer, still short of approving one:

- **The base is A, Kestrel:** its colors, its organization, and the wings that leave room to turn to more controls.
- **What has to change in it:** the big stick in the middle, gauges at angles that are hard to read, and too little room for
  the switches that lock and unlock things.
- **Two sticks instead of one**, an idea the owner is considering: the right one turns the turret, and the left one brakes it
  and works against it, for high-precision aim.
- **From C, Meridian:** switches that explain themselves, but smaller. **Not** its panel in the middle, which seems to float.
- **In general:** all four are too compact. The bench needs more screens, versatile ones, where the operator changes what each one
  shows.

A revised Kestrel followed the same day. The owner then asked for the sticks to come forward, out of the seat's sides, and for
two triggers on the right one: the rear one for the main guns, and one on top, under a safety cover, for the missiles or
torpedoes that will come later. Each view goes in a file of its own, large.

About the third Kestrel the owner added: realistic sticks that can do more, because the player has to act fast and reach the
buttons fast; no part standing in front of another, as a column of gauges did with the radar and the contact; and a main screen
that changes what it shows, like most of the others. The exceptions are the thermal view and the radar, which only changes its
modes.

About the fifth, where the left stick lay flat and looked like another machine, the owner did not see why the two differ: the left
one does the opposite of the right one, like a counterweight. They may add a third stick later, to roll the ship after the enemy.
The side screens with the logs will change too, and stay as they are for now.

## What the operator has to do

The design follows these tasks. They are in order of how often they happen, and the first three have to work without
looking for a control.

1. Turn the weapon to the target and hold it there.
2. Decide when to fire, and see at once why the weapon did not.
3. Pick a contact, read it, and lock.
4. Keep the weapon alive: heat, wear, power.
5. Handle a fault under pressure: see which side fell, transfer, cut loads, repair.
6. Change station.
7. Talk to a contact and judge who it is.

## Commands

**Kinds:** *hold* acts while pressed. *Push* is one action. *Switch* stays in one of its positions. *Dial* is continuous
or in fine steps. *Guarded* needs a cover lifted first.

**Step** is when the [simulation](<../../gdd/WorldDocs/Ship Simulation.md#order-of-the-work>) answers to it. Design all
of them now. A command whose step has not arrived is on the bench, visibly out of service.

| Group | Command | Kind | Range | Step |
|---|---|---|---|---|
| Station | `station_select` | Switch | Main right and left, front right and left, rear, top | S0 |
| Station | `weapon_extend` | Switch | Stow, extend. Rear and top only | S0 |
| Aim | `aim` | Right stick, two axes | Traverse and elevation | S0 |
| Aim | `aim_counter` | Left stick, two axes | A counterweight to `aim`: it pushes against the right stick, axis by axis, and what is left is slower and finer. It weighs far more than the right one: half a pull leaves an eighth of the speed. On its own it moves nothing. It stays where it is put, because the mouse holds one stick at a time | S4 |
| Ship | `ship_roll` | A third stick, one axis | Reserved: rolls the ship to follow a target. Not built now. Leave its place on the left, under a blank cover | Later |
| Aim | `lock_mode` | Switch | Off, target, solution | S4 |
| Fire | `master_arm` | Switch, guarded | Safe, armed | S3 |
| Fire | `fire` | Hold | The rear trigger of the right stick, under the index finger. The main guns, which keep up a high cadence | S3 |
| Fire | `fire_secondary` | Hold, guarded | On top of the right stick, under the thumb. Reserved for missiles or torpedoes: out of service for now | Later |
| Fire | `secondary_guard` | Switch | The safety cover over `fire_secondary`: closed, open | Later |
| Fire | `salvo_mode` | Switch | All, alternate | S3 |
| Fire | `cadence` | Dial | 0 to 100% of the station's maximum. 0 holds fire. No mark for a safe pace | S3 |
| Fire | `barrel_heat_lock` | Switch, guarded | Locked, unlocked. Unlocking turns the chamber's status to UNSTABLE, and an overheated barrel keeps firing until it stalls | S3 |
| Fire | `auto_fire` | Switch | Off, visible targets, visible and radar targets. An option that may be removed: see below | S4 |
| Fire | `projectile_speed` | Dial | Station's range | S3 |
| Fire | `reload_speed`, `return_speed` | Dial, with an AUTO position each | 0.35 to 3 times nominal | S3 |
| Drive | `motor_power` | Dial or lever | 30 to 100% | S2 |
| Drive | `requested_rpm` | Dial | 0 to the station's maximum | S2 |
| Drive | `regulation` | Switch | Off, power balance | S2 |
| Drive | `injection` | Dial or lever | 0 to 100% | S2 |
| Drive | `overload` | Switch, guarded | Locked, unlocked | S2 |
| Gears | `gear_enable_1` to `_4` | Switch | On, off | S2 |
| Gears | `shift_policy` | Switch | Economy, responsive, preserve | S2 |
| Gears | `coupling` | Switch, guarded | Connected, disconnected. Disconnecting drops the brake | S2 |
| Gears | `repair` | Push | Says why when it is refused | S2 |
| Cooling | `coolant_force` | Dial | 0 to 100% | S3 |
| Cooling | `coolant_first` | Switch | Auto, absorber, turntable, anchor, each barrel | S3 |
| Cooling | `coolant_cross` | Switch | Loops apart, joined | S3 |
| Power | `distributor_a`, `distributor_b` | Switch, guarded, one per distributor | Off, on, reset. More may be added: see below | S1 |
| Power | `bus_tie` | Switch | Open, auto, closed | S1 |
| Power | `shed_injection`, `shed_hull_services`, `shed_reserve_charging`, `shed_idle_stations`, `shed_radar`, `shed_cooling`, `shed_active_station` | Seven switches | Keep, cut | S1 |
| Power | `bus_release` | Slider, on a screen page | How much energy the bus gives every part below, 1 to 20 times nominal. For the whole ship | S3 |
| Power | `bus_clusters`, `bus_ammunition`, `bus_recoil`, `bus_cooling` | Slider, on a screen page, with a box to follow `bus_release` | One part on its own, 0 to 20 times nominal | S3 |
| Radar | `radar_mode` | Switch | Standby, search, track, stare. Standby is silent, and stare is too | S4 |
| Radar | `radar_scale` | Switch | Nine positions | S4 |
| Radar | `radar_arc` | Switch | Full, left, right | S4 |
| Radar | `radar_sweep` | Dial | Sweep period | S4 |
| Radar | `contact_select`, `contact_next`, `contact_clear` | A click on the screen, and two pushes | | S0 |
| Contact | `interrogate` | Push | | S0 |
| Contact | `keep_expired` | Switch | Hide or keep an expired solution | S4 |
| Contact | `ask_intent`, `warn_zone` | Push | | S6 |
| Contact | `confirm_sighting`, `accept_claim` | Push | When the camera and the transponder disagree | S6 |
| Cameras | `camera_next`, `camera_previous`, `camera_main` | Push | | S0 |
| Cameras | `camera_target` | Switch | Follow the contact | S6 |
| Cameras | `camera_mag` | Rotary switch | 1× and 10× through 300× in steps of 10× | S0 |
| Alerts | `master_caution` | Push, lit | Acknowledges, and never hides a fault that remains | S1 |

**Two groups will change:**

- **Distributors.** The ship has two today, and the owner will probably add more. Show in the mock how the power group
  takes a third and a fourth without being redesigned.
- **Automatic fire.** It is there for fun and may go away. Put it on a part of its own, so that removing it leaves no hole
  and no dead control.

The finer settings of the gear shift (band, dwell, delay, relief, permitted effort, avoidance, hysteresis) go on a
screen page, not on physical controls.

## What the operator has to read

**The idea, from the owner:** an old system, part analog and part digital. The screens give the picture and are coarse. The
gauges give the detail. That is why the gauges exist, and not everything is to be shown on a screen.

| Analog: gauges, lamps and the position of the controls | Digital: screens |
|---|---|
| Detailed temperatures: motors, gearboxes, barrels, coolant, distributors | The thermal view: the turret's silhouette in colors, with no numbers. It shows where the heat is, and the gauges say how much |
| Loads: distributors, motors, the station's reserve | Cameras, with the aiming mark on the main one |
| Angles, turning speed, cadence | Radar, with the beam, contacts, age and lock |
| Condition of the gears and of each barrel | The contact: what was read, and its solution with its age |
| Lamps: chamber UNSTABLE, tie closed, distributor tripped, gear jammed, brake dropped, load cut, barrel locked or stalled | The finer settings of the gear shift |
| The gear engaged, by a mechanical indicator | [Log terminals](#log-terminals) |

**In view at rest:** the main camera, the radar, the station's angles, the state of each barrel, the chamber's status, the load
and heat of each distributor, the state of the solution, one line that says what limits the weapon now, and every lamp.

- **No hand-holding.** The player is free to take high risks. The bench shows what is happening now. It never marks a safe
  limit, forecasts a consequence, recommends an action or asks for confirmation. The 2D version's POWER, HEAT, WEAR and
  COOLANT lamps are forecasts, so they do not come along.
- **A fault says two things without a page being opened:** what fell, and what is carrying its loads now. How long that lasts is
  for the operator to judge from the load and the heat.
- **Never show a made-up number.** Without data, the instrument reads as out of service.
- **Color is never the only sign.** Shape, position or text says it too.

## The sticks

**Asked for by the owner:** the hands stay on the sticks, and what is needed in a hurry is under a finger. Every function here is a
shortcut to a command that is also on a panel. Both act on the same thing, so the panel's control moves when the stick is used.

**The two sticks are a pair:** the same grip, height and base, mirrored, each with two axes. The right one springs back to the middle.
The left one stays where it is put, and has no trigger.

| Stick | Part (`pixie_id`) | Kind | Does |
|---|---|---|---|
| Right | `aim` | The stick itself | Turns and raises the weapon |
| Right | `fire` | Rear trigger | Main guns |
| Right | `fire_secondary`, under `secondary_guard` | Top button | Missiles or torpedoes, later |
| Right | `hat_contact` | Hat, four ways | Up next contact, down clear, left `radar_mode` between search and track, right `interrogate` |
| Right | `stick_lock` | Thumb button | The next position of `lock_mode` |
| Right | `roller_cadence` | Roller | `cadence` |
| Left | `aim_counter` | The stick itself | Pushes against the right stick, for fine aim |
| Left | `hat_camera` | Hat, four ways | Left and right the other cameras, up the main one, down `camera_target` |
| Left | `roller_injection` | Roller | `injection` |
| Left | `stick_ack` | Thumb button | `master_caution` |
| Left | `stick_page` | Finger button | The next page of the main screen |

- **Nothing under a guard gets a shortcut.** Arming, the heat lock, overload, coupling and the distributors stay on the panel.
- Each part is a node of its own, a child of its stick, with the origin where it turns or slides.

## Gauges

**Asked for by the owner:** the turret is an analog machine, so analog gauges suit it better than numbers on a screen.
Continuous readings go on physical needle gauges.

| Gauge (`pixie_id`) | Reads | Scale | Step |
|---|---|---|---|
| `gauge_traverse`, `gauge_elevation` | Angle of the weapon | Degrees | S0 |
| `gauge_turret_rpm` | Turning speed | 0 to 100% of the station's maximum | S0 |
| `gauge_motor_temp_traverse`, `gauge_motor_temp_elevation` | Temperature of each motor | °C | S0 |
| `gauge_gearbox_temp_traverse`, `gauge_gearbox_temp_elevation` | Temperature of each gearbox | °C | S0 |
| `gauge_gear_condition_1` to `_4` | What is left of each gear | 0 to 100% | S2 |
| `indicator_gear` | The gear engaged | A mechanical indicator: none, 1 to 4 | S2 |
| `gauge_motor_load` | Power drawn by the motors | 0 to 200% of rated | S0 |
| `gauge_distributor_a`, `gauge_distributor_b` | Load on each distributor | 0 to 150% of rated | S1 |
| `gauge_distributor_a_temp`, `gauge_distributor_b_temp` | Temperature of each distributor | °C | S1 |
| `gauge_local_reserve` | Charge of the station's reserve. For the rear gun and the top gun, their capacitor bank | 0 to 100% | S1, S5 |
| `gauge_hydraulic_pressure` | Pressure at the station: it holds the brake off, and moves the two big guns | 0 to 100% | S5 |
| `gauge_barrel_temp_1` to `_3` | Temperature of each barrel | °C | S3 |
| `gauge_barrel_condition_1` to `_3` | What is left of each barrel | 0 to 100% | S3 |
| `gauge_cadence` | Rate of fire achieved | 0 to 100% of the station's maximum | S3 |
| `gauge_coolant_temp`, `gauge_coolant_flow` | Coolant loops | °C, and 0 to 100% | S3 |

- The scale has its numbers and nothing else: no red zone, no green zone, no mark for a safe value.
- The needle is its own node, with the origin on its axis. The extras give the axis, the angle at each end of the scale, and
  the value at each end. The simulation's side can change the values without touching the model.
- Stations have one, two or three barrels. A gauge with nothing to read rests below zero.
- A lamp is its own mesh, with `pixie_id` `lamp_` and a name: `lamp_chamber_unstable`, `lamp_tie_closed`, `lamp_gear_jammed`,
  `lamp_brake_dropped`, `lamp_load_cut`, `lamp_barrel_locked_1` to `_3`, `lamp_barrel_stalled_1` to `_3`, `lamp_solution_valid`,
  `lamp_solution_expired`, and one `lamp_tripped_` for each distributor.

**Screens** (`pixie_id`). Three keep their job: `radar`, which only changes its modes, `thermal`, and `limit_line`, one row of text
that says why the weapon is not firing. The others are versatile: `display_main` and `display_1` to `display_5`, each with a
selector of its own, `display_page_main` and `display_page_1` to `display_page_5`. The pages are the same for all of them: main
camera, auxiliary camera, target camera, target data, firing data, gear setup, and the four logs below. A fault never depends on
the page that is open: the lamps and `limit_line` show it.

**The main screen is four screens that can work as one**, as the owner asked. `display_main_layout` joins or splits it:

- **Joined**, it shows one page over the whole of it, and starts on the main camera.
- **Split**, each quarter has a page of its own. They start with the target camera, the camera of the weapon that is aiming, the
  target data, and the firing data. `display_main_quarter` picks the quarter that `display_page_main` and `stick_page` change.

It is one surface, with one UV, and the split is in what is drawn on it. *Target data* is what the ship has read: range, bearing,
speed, course, transponder, how it was read and how old that is, and whether the target noticed. *Firing data* is the state now:
solution and age, lock, error, flight time, rounds in flight, each barrel, and rounds ready. Nothing in either is a forecast.

The MAG switch to the right of PAGE sets the magnification of Kestrel's main, auxiliary and target cameras.
The 31 stops run from `mag_1` through `mag_10`, `mag_20` and so on to `mag_300`.
Each live image shows the applied magnification. The target camera uses a distance ruler that fits the current field of view.
The separate bridge reading zoom has no effect on the camera magnification.

## Log terminals

**Asked for by the owner:** several terminals for logs, to follow the ship's status and its faults later on. **They have no content
for now.** Build them, and leave them switched on and empty.

**Since 2026-12-30, for a while,** three of these pages show working drawings that the owner asked for, to understand the ship's
energy: `log_power` has the power flow, `log_cooling` the hydraulics and the coolant, and `log_hull` the turret's motor, from
electricity to torque and RPM, with the curves with and without injection. The code is `src/EnergyScreens.hpp`.

**The bus is on a page too, since 2026-12-30.** The owner asked for its controls on the console, and the model has no part for
them. They take the page of `log_weapons`, the only one still empty, as BUS CONTROL. `display_2` shows it from the start, and any
other versatile screen can. `src/BusPage.hpp` lays it out:

- Five sliders share one scale. A part that follows the release stands right under it.
- Under each name is what that part does now: the charge, the rounds on the turntable, the friction of the last shot, the flow.
- Like every control here, it marks no safe value.
- If these controls get parts of their own on the model, or the weapons' log gets its content, the page goes away.

- Four logs (*proposed*), named by what they will follow: `log_weapons`, `log_power`, `log_cooling` and `log_hull`. Since
  the owner asked for versatile screens, each one is a page that any of them can show.
- They are plain text terminals of the same old system, not modern screens: rows of characters, one color, at least 40
  columns by 12 rows. The text has to be readable from the seat.
- They follow the rules of every other screen here, with `pixie_role` `screen` and one material each.
- They can stand on the bench or beside it, and do not have to be in view at rest. Show their place in the mocks.

The simulation already reports what happens as a list of events, so it can feed them when the owner decides what they show.

## Fixed constraints

**Place.** The second floor, against the right wall and facing it. V2.3 stands against the left wall. Until 2026-12-30 they faced
each other from two balconies, at (0, 4, 7.26) and (0, 4, -7.26):

| | V2.3 | New bench |
|---|---|---|
| Root in the room (glTF, metres) | (0, 4, -10.77) | (0, 4, 11.25), turned 180° about +Y |
| Space for bench and chair | The ring, 4 m deep | The ring, 4 m deep |
| Operator looks along | -Z | +Z |

- The bench is at most 8.4 m wide. It can be much smaller: nothing requires three sectors, a rail or a straight line.
- Leave 0.6 m free on each side, and a way for a person 0.60 m wide to reach the chair from the ring behind.
- Leave the way toward the middle of the room clear. The rail across the room is drawn there, and the chair rides it later.

**View.** The seated eye is about 1.20 m above the ring's floor. The vertical field of view is 60° or less, and the
main screens are about 1.45 m from the eye. V2.3 has the eye at 1.1 m with 76°, and the owner finds it too close: a
wide lens that near stretches everything toward the edges.

- Every command of tasks 1 to 3, and everything listed as *in view at rest*, is in view, without
  turning the head. The seat's height, tilt and distance are free. In V2.3 the front row ended up 41° below a level
  view, out of sight. Check it from the eye before drawing anything else.
- At 1920 × 1080, a clickable control is at least 28 pixels across, and a label's capitals are at least 11 pixels
  tall.
- **The game has two camera modes, both already in it.** *Walk and interact* (F11): the player walks, sits, and uses whatever
  the crosshair in the middle of the screen points at. *Free camera* (F12): it flies around the bridge, and uses nothing.
- **The mouse wheel leans the operator's view in**, up to 6 times, toward the pointer or the crosshair, to read and to press small
  things. The owner asked for it. Over a control that turns, the wheel turns the control, and Ctrl with the wheel is always the view.
  Clicks go through the same view, so they stay aligned. It is not a reason for smaller labels: the sizes above hold without it.
- So every control has to work with the crosshair alone: aim at it, then click, hold, drag or turn the wheel. It also means the
  bench is seen from every side, standing and flying, so its back and its sides are finished too.
- The control under the pointer says its name and its position, and nothing about the consequences.
- A control is recognized by its shape and its place before its label is read. Neighbors with different jobs do not look
  alike.
- Controls move: a switch stays where it was put, a dial turns, a cover opens.

**Look.** No windows and no view of space except through the cameras. The ship is faceted and military, and belongs to the
same world as the bridge around the bench. The design is original: do not recreate the console of an existing game,
film or series. Labels are in English.

**Files.**

- glTF 2.0 binary, metres, +Y up, scale 1. The root is on the floor, at the middle of the bench's front.
- Every screen, control, lamp and marker has `pixie_role` and `pixie_id`. A control's `pixie_id` is the command's name above.
  Its positions and its axis are in the extras.
- Screens: local +Y out of the glass, local -Z up in the image, UV (0, 0) at the top left, one material each.
- Moving parts are separate nodes, with the origin on their axis.
- Source and export live in `assets/cdc_console_v3/`, with a script that rebuilds them. V2.3's files and bindings do not
  change.

## The model's file

**Approved by the owner on 2026-12-27:** Kestrel 06 goes on to the model, and to the wire-up after it. The log screens stay as they
are for now.

The game reads one file and draws every part of it by itself, so nothing has to be split into files. Before delivering, run
`python tools/check_console_model.py assets/cdc_console_v3/kestrel.glb`. It lists what is missing or unusable.

| Path in `assets/cdc_console_v3/` | What it is |
|---|---|
| `kestrel.glb` | The bench, the chair and the sticks, at rest |
| `kestrel-collision.glb` | A few closed boxes for what the player bumps into, with the same root |
| `source/` | The Blender file, and the script that exports from it |
| `renders/` | The four states: quiet, combat, fault, dark |

- **Axes.** glTF, metres, +Y up. In the file the operator looks along -Z, as in V2.3, and the game turns it 180°. The root is an empty
  at the origin, on the floor. The railing behind the panel is 1.26 m from the root, so nothing goes farther than 1.15 m that way.
- **Every part with a name** has its origin where it turns or slides, a scale of 1, and no scaled node above it. The file shows it
  at rest. Angles and distances count from that pose, and a positive angle follows the right-hand rule around the axis.
- **Everything else** can be merged by material.

| `pixie_role` | For | Extras |
|---|---|---|
| `control` | Everything the hand moves | `kind`: `stick`, `switch`, `dial`, `push`, `hat`, `roller`, `cover` or `trigger`. `axes`: a list of `{name, axis, range, unit}`, with `axis` in the node's own axes and `unit` `deg` or `m` |
| | A switch or a cover | `positions`: a list of `{name, at}`, with `at` in the axis's unit |
| | A dial | It goes from its lowest value at `range[0]` to its highest at `range[1]`. With an AUTO position, `auto_at` says where |
| | Anything under a cover | `guard`: the cover's `pixie_id` |
| `needle` | A gauge's needle, with the gauge's name | `axis`, `angles` at the two ends of the scale, `values` they read, `unit` |
| `drum` | `indicator_gear` | `axis`, `unit`, and `positions` `none`, `1`, `2`, `3`, `4` |
| `lamp` | A lamp, as it looks when off | One child for each way it lights, with the role `lamp_lit` and its `state`. The game shows either the lamp or one child |
| `screen` | The glass of a screen | `width_m`, `height_m`, `aspect`. A flat rectangle on the node itself. A round bezel covers the corners of the radar |
| `view`, `stand`, `chair` | `seat_eye`, `stand_point`, `chair` | The eye looks along its own -Z. The point is on the floor, where the operator stands up. The chair is what they click to sit |

- **Names of the positions** are in `tools/check_console_model.py`. The covers are `guard_master_arm`, `guard_barrel_heat_lock`,
  `guard_overload`, `guard_coupling`, `guard_distributor_a` and `guard_distributor_b`, each `closed` or `open`.
- **What sits on a stick** is a child of that stick.
- **A lamp with more than one text** is one lamp with more children: `lamp_barrel_state_1` to `_3` light as `ready` or `reload`.
  `master_caution` is a push with a `lamp_lit` child of its own.
- **A plate whose text changes is a small screen:** `plate_radar_mode`, and `plate_display_1` to `_5`. The game writes on it.
- **A second control for the same command** takes the name with two underscores and a number, like `master_caution__2`.
- **Materials.** Color, roughness, metal, normal and occlusion, with textures of up to 2048 pixels inside the file. Emission is a color
  only, without a texture. Glass can be blended.
- **The light in the bridge is even for now**, without shadows. What gives the parts their depth in the mock has to be in the
  color texture: soft occlusion, worn edges, dirt in the corners.
- **Labels are geometry**, not texture, because the operator's view zooms up to 6 times.
- **Aim for** up to 500,000 triangles and 40 MB.

## In the game

- `src/BenchWiring` says what each name in this document does to the ship, and what each gauge and lamp reads. It knows no model.
- `src/BenchModel` reads the file, moves its parts and finds what a ray touches. `src/Bench` is the operator's hands.
  `src/BenchRenderer` draws it, and `src/BenchScreens.hpp` draws its screens.
- `tools/publish_console.py` copies the model to `models/kestrel.glb`, which is what the game reads.
- `tests/BenchWiringTests.cpp` goes through every name without a model. `tests/BenchTests.cpp` finds every part of the delivered
  model from the seat, uses it, and checks that it moves and that the ship obeys.

| To | Do |
|---|---|
| Go to this console from anywhere on the bridge, or from one to the other | Backspace |
| Sit and stand | E beside the chair, or a click on it with the crosshair (F11) |
| Use a control | Click it. The wheel turns a dial, or steps a switch one place. A click on a covered switch lifts its cover first |
| Set the bus | On BUS CONTROL, click or drag a slider, or turn the wheel over it. The box beside a part makes it follow the release, or lets go |
| Go back to AUTO | One notch of the wheel past the lowest value, on RELOAD and RETURN |
| Aim | Drag the right stick, or the arrow keys. The trigger is behind the grip, so the space bar fires |
| Push against the aim | Drag the left stick, which stays there, or S and W |
| Lean in | Ctrl with the wheel, or the wheel alone where nothing turns |
| Fail and repair a distributor | F1 and F2, with Shift for a short. For tests |

The gun of the rear and top stations has to be installed before EXTEND works: key I, for now.

## Who does what

The two work **in parallel**, and Claude does the wire-up at the end.

| Codex | Claude |
|---|---|
| Mocks, then the model: controls, gauges, lamps, materials and the way each part moves | The simulation, its commands, its state and its events |
| The design of what each screen shows, as an image at the screen's size | The balcony on the opposite side, and its collision |
| The export, and an inventory read back from it with every `pixie_id` in this document | The wire-up: bindings, clicks, needles, lamps, live screens, and the tests that every command reaches the simulation |

- **Codex writes only in `assets/cdc_console_v3/`**, and Claude never does, apart from this document. Neither waits for the
  other.
- **The names in this document are the contract.** Whoever needs to change one says so before using it.

If a requirement here gets in the way of a better design, say so in the mock and show the alternative.

## The comparison

The owner plays the same five situations at both benches, from the same saved state:

1. Move from one station to another and bring the weapon onto a contact.
2. Read a contact, lock, and fire on a valid solution.
3. Find out why the weapon stopped firing, and make it fire again.
4. Lose distributor A in the middle of a turn, and keep B from tripping.
5. Repair a jammed gear while a contact approaches.

For each one, record the time taken, the wrong controls touched, and which bench the owner preferred. Situations 2 to 5 wait
for steps S4, S3, S1 and S2. Until then the owner can compare the first one and the look.

**The bench is done when** the owner has approved gate 2, every command above is on it, the seated view passes the checks
in this document, V2.3 still works, and the owner has played the situations available at that point.

## Where each control of the 2D version went

| 2D version | Here |
|---|---|
| 1. Turn the turret | `aim`, `lock_mode` |
| 2 to 4. Choose a target, automatic acquisition, priority | `contact_select`. Automatic acquisition is left for the interceptors and PDCs |
| 5, 7, 8. Fire, salvo, cadence | `fire`, `salvo_mode`, `cadence` |
| 6. Automatic fire | `auto_fire`, as a removable option |
| 9, 10. Barrel cycle, projectile speed | `reload_speed`, `return_speed`, `projectile_speed` |
| 11. Motor | `motor_power`, `requested_rpm`, `regulation`. Overload became `injection` and `overload` |
| 12. Transmission | `gear_enable`, `shift_policy`, `coupling`, `repair` |
| 13. Shift settings | A screen page |
| 14. Cooling | `coolant_force`, `coolant_first` |
| 15. Radar | `radar_scale`, `radar_sweep`, `radar_arc` |
| 16. Contact | `radar_mode`, `interrogate` |
| 17. Communication | `ask_intent`, `warn_zone`, `confirm_sighting`, `accept_claim` |
| 18. Cameras | The camera group |
| 19. Diagnostic views | The thermal view on a screen, the drive's details on gauges, and the log terminals |
| 20, 21. Barrels, energy and cooling parts | The workshop and the ports, not the bench |
| 22. Traffic | A developer panel |
| 23. Pause | The game's menu |

New, with no equivalent in the 2D version: distributors, tie, shedding, joined coolant loops, injection, master arm,
the barrels' heat lock, extending a weapon and the master caution.
