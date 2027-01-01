# Bridge (`cdc_room`)

Greybox of the bridge, for walking in first person. The Combat Direction Center (CDC) is its middle floor,
with the two consoles. The files keep the name `cdc_room`, from when the whole room was called the CDC.

It follows [the plans that the owner approved on 2026-12-30](<../../gdd/WorldDocs/Titan Class Design.md#the-approved-plans-2026-12-30>).
Every post stands in its place, at its size, as a raw stand-in with nothing connected. The owner asked for the
furniture first and the connections later. There are no windows to the outside, as decided.

![The bridge in the game, from the entrance](renders/game_entry.jpg)

- **Floors.** Three, of 4 m. The second and third are scaffolding rings, 4 m deep, around an open middle that goes from
  the floor to the ceiling.
- **Consoles.** The two that work stand on the second floor, each against a side wall and facing it: V2.3 on the left and
  Kestrel on the right. Neither is part of this model.
- **Map.** A table on the first floor, and over it a sphere of lines, 6 m wide, in place of the hologram.
- **Captain.** A ring of glass around the map, a glass walkway to it from his door, and a straight stair on the map's axis
  down to the pilots. His room is behind the back wall. A stand-in captain stands in it and looks at the map.
- **Chair.** Its rails run beside the consoles and across the room, over the map. The chair does not ride them yet.
- **Between floors.** Two pairs of diagonal stairs, at the front on the right and at the back on the left, and four vertical
  ladders from the second floor to the third. Nobody can climb the ladders yet, so lids close their hatches.
- **Entrance.** A double door, 2 m wide, in the middle of the front wall, on the second floor.

| File | What it does |
|---|---|
| `source/draw_plans.py` | Draws the plans, holds the size and the place of every post, and checks what fits and who sees whom |
| `source/build_room.py` | Builds the room and its collision mesh, from the sizes at its top and the ones in `draw_plans.py` |
| `source/furniture.py` | Puts the raw stand-ins in place |
| `tools/export-cdc.ps1 -ConsoleVersion V2` | Runs it all and writes `models/cdc-room.glb`, `models/cdc-room-collision.glb` and `src/TitanCdcBindings.hpp` |

The room is 32 m long, 24 m wide and 12 m high. The open middle is 24 m by 16 m. In the GLB, the origin is in the middle of
the first floor, +X is the front of the ship, +Z its right side and +Y is up. The plans use u toward the back and v toward the
right, so X = -u and Z = v.

The diagonal stairs have 22 risers of 0.18 m, treads of 0.27 m, and are 1.2 m wide. The captain's stair has 20 risers of
0.20 m, treads of 0.25 m, and is 2 m wide. His room adds 3 m beyond the back wall (-X), from 4 m to 7.4 m high.

The farthest corner is 28 m from the seat of V2.3. Two materials are blended (glTF `alphaMode` `BLEND`): the window's glass,
with an alpha of 0.12, and the captain's floor, with 0.26 because people walk on it.

## The posts

Each stand-in is a set of meshes named `Prop_<Post>_*`, with one stripe of its department's colour and its name on it. Each seat
has a marker, `Station_<Post>`, on the floor, facing the way the seat faces, with its floor in the `floor` extra. **To put a real
console in, take the post out of `source/furniture.py` and place the new model at its marker.**

| Floor | Posts |
|---|---|
| First | `Pilot`, `Copilot_Right`, `Copilot_Left`, `Logistics`, `Navigator`, `Radar`, `Engineer`, `Hull`, `Motor_Right`, `Motor_Left`, and two emergency cabinets |
| Second | `Communications`, and the benches of the front and rear guns beside each console, where `Stop_*` marks the stop of the chair |
| Third | `Top_Gun` and `Rear_Gun` with two seats each, the two firing globes (`Globe_*_Centre`), and 16 virtual pilots, `Hangar_*_1` to `4` |

Three of them are more than a row of screens. `Navigator` turns the back right corner. `Motor_Right` and `Motor_Left` have one
screen, and the rest is gauges, step levers and switches. `Engineer` has the main breaker, the breakers of the two buses, the
checks of the five drives, the temperatures and the two coolant loops. No gauge marks a safe zone, which is the owner's rule.

Every chair stands on a carriage, on a rail along its console. `CHAIR_RAILS` in `draw_plans.py` says how far each one goes. Nothing
moves yet.

Two things on the plans are suggestions: the balcony around each globe, and the closed door toward the engineering room on the
first floor.

## Collision

`models/cdc-room-collision.glb` is what the player stands on and bumps into, in the
same space as the room. It is never drawn. `LoadStaticGlb` reads it, and each part goes
into a `CollisionWorld3D`. It has 6,532 triangles in three meshes:

| Node | What it is |
|---|---|
| `CDC_Collision` | Floors, rings, stairs, walls, railings, posts, the V2 bench, the furniture and the captain's room. Kestrel brings its own |
| `CDC_Door_Collision` | The closed entrance. Leave it out when the door opens |
| `Captain_Collision` | The stand-in captain. Leave it out when a real character takes his place |

It is simpler than what is drawn:

- The stairs are real steps, of 0.18 m and 0.20 m, with closed risers. The character motor climbs
  steps of up to 0.25 m.
- The railings are solid panels, so nobody catches on the tubes.
- A diagonal brace blocks the way only where it is below head height.
- Bars close the glass ring where the chair crosses over the map, and the lids of the ladders are solid.

`tests/CdcWalkTests.cpp` walks a capsule 1.8 m tall and 0.6 m wide through it with the
SDK's `CharacterMotor3D`: every floor by both stairs, the captain's stair, the whole glass ring, the footbridges, the
captain's room, the consoles, the walls and railings, and people running at random. Run it after changing the room.
It checks this export. The game's own walking code is separate.

## Markers

Every marker has `pixie_role` and `pixie_id` in its extras. Views, lights and the
spawn point look along their own -Z.

| Node | Role | Use |
|---|---|---|
| `CDC_Console_Anchor` | `anchor` | Where V2.3 goes, against the left wall |
| `Second_Console_Anchor` | `anchor` | Where Kestrel goes, against the right wall. `src/LumenProject.cpp` repeats the place |
| `OperatorView` | `view` | Eyes of the operator seated at V2.3, 1.20 m above the floor |
| `CDC_Entry` | `spawn` | On the second floor, inside the entrance, facing the map |
| `Light_Ceiling_01` to `08` | `light` | Two rows on the ceiling, over the open middle |
| `Light_Floor1_01` to `08` | `light` | Under the second-floor ring, lighting the ground floor along the walls |
| `Light_Floor2_01` to `08` | `light` | Under the third-floor ring, lighting the second floor |
| `Light_Console`, `Light_Captain` | `light` | Over V2.3, and on the captain's face from above the window |
| `Station_*`, `Stop_*`, `Globe_*_Centre` | `station` | [The posts](#the-posts), the stops of the chair and the middle of each globe |
| `CDC_Door_Leaf_Right`, `CDC_Door_Leaf_Left`, `Workshop_Door_Leaf` | `sim_joint` | The leaves of the doors, which slide along the wall |
| `Captain_Post`, `Captain_Ring` | `post` | Where the captain stands in his room, and where he stands on the glass ring during operations |
| `Captain_Placeholder` | `placeholder` | A greybox captain with crossed arms, until a real character takes its place |

Every light gives its place, direction, colour, cone, range and brightness.

The brightness is set for the game, not for Blender. There a light fades as
(1 - distance / range) squared, and the image reaches the screen without a display curve,
so the room needs strong lamps and light paint. If the engine adds such a curve later,
lower both. Since 2026-12-27 the game lights the bridge evenly and leaves these lamps out.

The lamps are separate meshes named like their lights: `Lamp_Ceiling_01` to `08`,
`Lamp_Floor1_01` to `08`, `Lamp_Floor2_01` to `08`, `Lamp_Console` and `Lamp_Captain`.
Each one names its light in the `light` extra. `tools/cdc_bindings.py` expects these 26
lights. The engine takes up to 32.

## Previews

The images in `renders/` are from the game, on 2026-12-30:
[entrance](renders/game_entry.jpg), [overview](renders/game_overview.jpg), [first floor](renders/game_first_floor.jpg),
[navigator](renders/game_navigator.jpg), [turret motor](renders/game_motor.jpg), [engineering](renders/game_engineering.jpg),
[breakers](renders/game_breakers.jpg), [drives](renders/game_drives.jpg),
[captain's ring](renders/game_captain_ring.jpg), [captain's stair](renders/game_captain_stair.jpg), [Kestrel](renders/game_kestrel.jpg),
[V2.3](renders/game_v2.jpg) and [third floor](renders/game_third_floor.jpg).

`export-cdc.ps1` without `-NoPreviews` also renders 14 views in Blender, into its stage folder in `build/`. They show the shapes. For
the light, look at the game. A fourth argument to `build_room.py` saves the preview scene as a `.blend`, with both consoles and
the lamps, for walking through it in Blender.
