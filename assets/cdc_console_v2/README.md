# CDC console, second version: greybox

A console for the CDC, laid out around what the runtime needs: Codex's list of 2026-12-25. It is a greybox: sizes
and shapes are provisional.

- **V2.3 (2026-12-26), active in the local game:** V2.2 with the instrument pod and its seventh screen,
  `thermal_metrics`. The runtime passed its tests and published it locally on 2026-12-26, from the stage
  `build/cdc-export-v2`. Whether the bench becomes curved later is still open.
- **V2.2:** three sectors of 2.8 m side by side, 8.4 m in all, straight, and a chair that rides a rail along the
  console. V2.3 replaced it, and keeps all of it.
- **V2.0:** the 2.0 m bench of 2026-12-25 that V2.2 replaced. Its export is not kept: `-ConsoleVersion V2` now builds
  V2.2.
- **V1:** the first bench is still in `assets/cdc_console` and still exports with `-ConsoleVersion V1`, the default.

The runtime draws the camera feeds, the radar and the systems pages on the six screens. The Titan of generation 2.7,
with its 16 weapon cameras, is also active in the local game: the runtime put it together in the local checkout, and
selecting, installing and extending the rear gun lights its feed on the console's screen. Neither is committed or
published remotely.

![The three sectors and the chair on its rail](renders/console_v2_front.png)

## Files

| Path | Content |
|---|---|
| `cdc-console-v2.glb` | The bench and the fixed rail, without the chair. Its child nodes are already called `Outline`, `Base` and `Cap` |
| `cdc-console-v2-chair.glb` | The chair alone, on its carriage, with its origin where it meets the rail |
| `inventory.json`, `inventory-chair.json` | Every screen, socket, control, lamp and marker of each file, read back from it: pose and extras |
| `renders/console_v2_plan.svg` | Plan from above and elevation from the operator's left, to scale |
| `renders/console_v2_seated.png`, `_seated_left.png`, `_seated_right.png` | The seated view at each of the three stops |
| `renders/console_v2_front.png`, `_top.png` | From behind the chair, and from above |
| `source/build_console.py` | Builds all of it in an empty Blender scene |
| `source/glb_inventory.py` | Reads a GLB back and writes its inventory |
| `source/console_v2.blend` | The scene, as built |

## Rebuild

From this folder, in PowerShell 7:

```powershell
$d = (Get-Location).Path
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --factory-startup --python "$d\source\build_console.py" -- "$d\cdc-console-v2.glb" "$d\renders" "$d\source\console_v2.blend"
python ..\cdc_console\source\tools\glb_names.py cdc-console-v2.glb cdc-console-v2-chair.glb
python source\glb_inventory.py cdc-console-v2.glb inventory.json
python source\glb_inventory.py cdc-console-v2-chair.glb inventory-chair.json
```

Give the script absolute paths: Blender resolves relative ones against its own folder. It writes the chair beside
the bench, as `<bench>-chair.glb`.

## Export for the game

From the repository root, in PowerShell 7:

```powershell
pwsh tools/export-cdc.ps1 -ConsoleVersion V2 -StageOnly -NoPreviews
```

It builds the console, the chair, the room and the room's collision in `build/cdc-export-v2`. Then it reads the
console and the chair back, writes the bindings and the rail contract, and lists what it would publish. Without
`-StageOnly` it publishes:

| From the stage | To |
|---|---|
| `cdc-console-v2.glb` | `models/cdc-console-v2.glb`. V1 stays in `models/cdc-console-bench.glb` |
| `cdc-console-v2-chair.glb` | `models/cdc-console-v2-chair.glb` |
| `cdc-room.glb`, `cdc-room-collision.glb` | `models/`, built for V2 |
| `TitanCdcBindings.hpp` | `src/` |

Built for V2, the room has its console anchor at (0, 4, -10.77), against the left wall since 2026-12-30. The bench's collision is 8.4 m wide and 1.80 m tall. `TitanCdcBindings.hpp` gets the V2 paths, the seated
view at (0, 5.2, -9.9) with a 60° vertical field of view, the stand position (0, 4, -9.12), and the rail:

```cpp
titan::CdcRailBinding{"models/cdc-console-v2-chair.glb", {0.0, 4.0, 8.23}, {0.0, 0.0, 0.0, 1.0}, {1.0, 0.0, 0.0}, {-2.8, 0.0, 2.8}}
```

The stage also holds `cdc-console-v2-rail.json`, the rail contract with every stop in the room, and
`available-sockets.txt`, which checks each available command from the seated eye at its stop.
`assets/cdc_room/source/build_room.py` and `tools/cdc_bindings.py` read the version from the `CDC_CONSOLE` variable
that the script sets. `tools/cdc_rail.py` writes the rail contract.

## Frame and conventions

- glTF: metres, +Y up. The seated operator looks along -Z. The floor is y = 0, and the front edge of the desk is z = 0.
- Screens, sockets, controls and lamps: origin in the middle, local +Y out of the panel, local +X to the operator's
  right. On a screen, the visual up is local -Z. Scale 1 everywhere.
- To put the console on the other flank, turn it 180° about +Y. Never mirror it with a negative scale: every face must
  read normally.
- Every node the runtime binds has `pixie_role` and `pixie_id` in its extras. Look nodes up by `pixie_id`, never by name.

## Sectors and screens

| Sector | x, metres | Screens | Available commands |
|---|---|---|---|
| Left | -4.2 to -1.4 | `camera_aux_left` 0.80 × 0.45 m | cameras: main, previous, next, auxiliary screens on or off |
| Middle | -1.4 to 1.4 | `camera_main` 0.88 × 0.495 m, `radar` 0.50 × 0.50 m, `status` 1.60 × 0.07 m, `systems` 0.52 × 0.26 m | stations 1 to 6, return to the exterior view, weapon extend, stow and install in the developer mode, the four systems pages |
| Right | 1.4 to 4.2 | `camera_aux_right` 0.80 × 0.45 m | radar: select, interrogate, clear |

**Instrument pod (V2.3, 2026-12-26):** a small instrument console of its own,
`Instrument_Pod`, stands on four standoffs over the band of the right sector, below `camera_aux_right` and right of
the radar's buttons. Its screen, `thermal_metrics`, the seventh, is 0.65 × 0.35 m. It sits at (3.26, 0.908, -0.216)
in the console's frame, tilted like the band, toward the seated eye at the +2.8 stop. From there it lies within the
level 60° view, and covers neither `camera_aux_right` nor the radar's buttons.

What the runtime draws on the thermal screens:

- **The main thermal view** follows the owner's 2D silhouette, in the ironbow palette of the Weapons Lab.
- **The pod's four gauges** show only what the simulation models: the traverse motor and its transmission, and the
  elevation motor and its transmission. The barrels and the reactor are not measured yet. The reactor is treated as
  unlimited power for now, while the components' temperatures and limits are still simulated.
- **The radar** draws a logarithmic range sweep that takes 4 s, with returns travelling at the speed of light.

Each screen is its own flat mesh, `Screen_<id>`, with its own material and one UV rectangle from 0 to 1: (0, 0) at
the visual top-left and (1, 1) at the bottom-right. The bezel (`Screen_<id>_Bezel`) and the glass
(`Screen_<id>_Glass`) are separate meshes. Extras: `width_m`, `height_m`, `aspect`, `use`.

## Commands

Every socket and control has `status` in its extras: `available` or `reserved`. Reserved ones also have
`reserved: true` and a note, and do nothing yet: they are not usable weapons.

| Available (`pixie_id`) | `suggested_use` |
|---|---|
| `slot_sqr_station_01` to `_06` | `select_station_1` to `_6` |
| `slot_rect_return_exterior` | `return_exterior` |
| `slot_rect_cam_main`, `slot_sqr_cam_previous`, `slot_sqr_cam_next`, `slot_rect_cam_aux` | `camera_main`, `camera_previous`, `camera_next`, `camera_aux_toggle` |
| `slot_sqr_radar_select`, `_interrogate`, `_clear` | `radar_select`, `radar_interrogate`, `radar_clear` |
| `slot_rect_weapon_extend`, `_stow`, `_install_dev` | `weapon_extend`, `weapon_stow`, `weapon_install_dev` |
| `slot_rect_page_thermal`, `_drive`, `_power`, `_damage` | `systems_page_thermal` and so on |
| `stick_main` (control, two axes, ±20°) | `turret_stick` |

That makes 21 available button sockets and one stick.

- **Back row:** each sector's commands sit in the back row of its shelf, within 0.5 m of the sector's middle. The
  level seated view at that sector's stop shows them all.
- **Front row:** only its far edge is inside the level view. It holds the sticks and reserved controls:
  maneuver requests and alerts on the left, the second stick and the guarded master fire in the middle, and drive
  (injection, the guarded overload, gear, thermal quick view) on the right.
- **Other reserved controls:** the rest of the sensors (stare, radar power, lock mode, keep expired), and the
  weapon's ready light and delegation, sit outside the seated views.
- **Test buttons:** there is one in each family: station 1, camera next, radar select, weapon extend and the return
  to the exterior view.

## The chair and the rail

- The chair is its own GLB. Its root, `Carriage` (`pixie_role` `carriage`), is where it meets the rail. Its markers
  are relative to that: `seat_point` (0, 0.48, 0), `seat_eye` (0, 1.20, -0.10) and `rail_attach` (0, 0, 0).
- The rail runs along the console's +X, which is +X in the room too. It has three stops, `rail_stop_left`,
  `rail_stop_center` and `rail_stop_right`, at -2.8, 0 and +2.8 m. Its limits are the two end stops. The fixed rail,
  the mesh `Rail` in the bench's file, runs from -3.25 to +3.25 m, flush with the floor, and has no collision.
- In the runtime, A and D move the chair one stop, and E sits or stands only at a stop. The camera, the chair and
  the stand marker move together.
- Stand points: `stand_point`, `stand_point_left` and `stand_point_right`, on the floor 1.65 m behind the desk's
  edge at each stop, 0.36 m clear of the chair's back. In the room they are at (x, 4, -9.12), on the second-floor
  ring. No collision lies within 0.45 m of any stop or stand point.
- Walk along the ring behind the chairs and the rail. The bench stands against the wall, so nothing passes behind it.

**Moved back on 2026-12-27.** The owner found the seated camera too close. The chair, the rail and the eye went 0.35 m back,
and the view narrowed from 76° to 60°. The framing is almost the same, with less stretching. From there the main stick covers
part of the HULL page button and of the weapon buttons.

## Open

- The final shape, sizes and look of the console, and whether the bench curves. This one is only a greybox.
- Which controls each station really carries, and the labels.
- The aft station and its carriage on the side rails.
