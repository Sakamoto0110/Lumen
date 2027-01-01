# Crew district

Violeta starts on the bridge. Turn around, follow **Crew Deck** and walk
through the double door. The white concourse leads straight to Engineering
Control. Lift A and Stair A share one side of the hall. The service passage
leads to the workshops on the other side.

## A first trip

1. Walk into Lift A. The car answers a nearby call automatically. Step past
   the threshold and press **3**. Wait for the doors to open on 09.
2. Follow the green line towards Quarters C. Turn at the greenhouse sign.
   Try the daylight controls at the small workstation inside, then walk back
   to Stair A. The stairs work with the lift offline.
3. Return to 05. Try a glance while descending. **Alt** holds the direction
   of travel while the camera orbits. Release it to look ahead again. Turn
   onto a landing before holding Alt if you want to continue straight.
4. Enter the lift. Press **1** for 00. Follow the promenade to Commons. The
   two seating groups are between the dining tables and the picture wall.
   Stand in the gap between a sofa and its low table, then press **E**.
   The teal sofa on the galley side looks towards the picture.
5. Press **X** to watch from the seat. **F7** opens Panorama. Change the
   light, try a different landscape and switch to the live ship. Close with
   **Esc**, then stand with **E** or a movement key. Walk back along the
   promenade for the cabins. Use a locker to change outfits.
6. For a separate exercise, follow [Deck 00 flooding](Water.md). The deck
   starts dry. The first fill of a new target needs confirmation.

| Lift key | Deck | Walkable spaces |
| --- | --- | --- |
| 1 | 00 | Promenade, commons, galley, library, single cabin A and double cabin B |
| 2 | 05 | Bridge connection, concourse, engineering control, service passage, mechanical and electrical maintenance, engineers' room |
| 3 | 09 | Life support avenue, water treatment, atmosphere plant, infirmary, equipment room, four-berth quarters C and greenhouse |

**E** in the lift takes the shortcut from 05 to 00, or back to 05 from either
other deck. The number keys select a destination directly. A ride finishes if
power is lost in transit. The car can be isolated by a flooded landing.

## Controls

| Context | Input | Result |
| --- | --- | --- |
| On foot | WASD, Shift, mouse | Move, run and look. The body follows a sustained glance. |
| Camera | X, Z, wheel, middle click | Change perspective, recenter, change distance and swap shoulders. |
| District | E | Use the nearby seat, workstation, locker or lift. Sliding doors open on approach. |
| Engineering Control | Q | Focus the 48 keys on the physical console. Press Q again to leave. |
| District | F1, Up or Down | Open the plan and inspect another deck. The player marker stays on the occupied deck. |
| District | F2, F6 | Hide the HUD or switch between duty uniform and blazer. |
| District | F7 | Open Panorama in Commons or Habitat elsewhere. Pixie owns F3. |
| Bridge, lower floor | E | Use the [power diagram](Electrical.md) at General Engineering. |
| On foot or at the straight station | F5 | Open the power diagram. |
| Bridge, on foot or at the straight station | Enter | Open the directory of posts. Press D inside the directory for electrical events. |
| [Straight station](Bridge.md), seated | A, D | Move the chair between the distribution, overview and habitat bays. |
| Straight station, seated | Wheel, Q, Z | Cycle the page under the pointer or open the selector with Z. Hold Ctrl while scrolling to zoom. |
| Straight station, seated | X | Switch between service and classic layouts. |
| Panel | Tab, Esc | Switch between panels or return to the player. The simulation continues. |
| On foot | F12, F10, V | Interior free camera, exterior observer and Space view. Repeat to return. |

### Engineering desk

Walk straight through 05 to Engineering Control. Stop in front of the
three displays and press **Q**. Click a key or move the highlight with
the arrows and select with **Enter**. The caption identifies the action.
**F2** hides the caption, **Tab** opens the full panel and **Esc** exits.
After switching to a camera or the picture wall, **Q** returns to the desk
while the player is still at the station. **E** from the aisle keeps the
direct route to the large Habitat panel.

| Bank | Functions |
| --- | --- |
| 01 Deck | Select lights, check lamps, review alerts and control the lift and stair length. Use GRID for the [power diagram](Electrical.md) and Tab for Habitat. |
| 02 Flood | Select a room or all rooms. TOP sets the ceiling target in either cabin. FILL asks for confirmation and changes to STOP during a fill. OPEN holds a door and FREE releases that hold. IRIS stages the companion. OUT drains and END ends the drill. |
| 03 Plant | Change air circulation, pump capacity and greenhouse time. AIR, H2O and LEAF open the corresponding feeds. |
| 04 Panorama | Set or move the clock, link room lighting, change the picture and select a live angle. |

The left instrument measures remaining cubic metres in the reservoir and
names the direction of flow. The middle one shows water levels in metres,
the requested height, Iris's state and the picture wall. The right one shows
lift availability, fan speed, pump setting and greenhouse light. A lamp test
does not hide a pending confirmation. Releasing a door hold allows normal
proximity operation to resume.

The [desk renderer](../../src/CrewDesk.cpp) uses one shared instrument
texture and one instanced draw. The projection and [key layout](../../src/CrewDeskLayout.hpp)
are shared with input. Moving the pointer or pressing a switch refreshes
the board immediately. The readouts otherwise update at about 10 Hz
while the station is in view. The [switchboard](../../src/CrewPanel.cpp)
operates the same district from the physical and full-screen controls.

### Habitat

Select a page by clicking its tab or pressing its number. The keys below are
local to the active panel. The engineering desk opens this same interface.
Several desks around 05 and 09 open directly on the relevant controls.

| Page | Controls |
| --- | --- |
| **1 Deck** | B, N and U select work, quiet or emergency lighting. L changes lift power. J changes the stair length from outside the stairwell. T tests the lamps for three seconds. A acknowledges alerts. |
| **2 Flow** | Select a room on the plan or press I. F requests or pauses a fill. P pumps out. V balances rooms. R drains and resets the exercise. See the [drill](Water.md) for H, K and O. |
| **3 Cameras** | Select one of 18 live angles or step with Left and Right. F2 hides the controls. In the lower public areas, O can hold the selected door open. Private rooms and the infirmary have no interior feed. |
| **4 Plant** | A, S and D set fan speed. J, K and L change normal pump capacity. Z, X and C select greenhouse night, the Panorama clock or day. The tank columns and fan rotors respond in the rooms. |

The fan and greenhouse settings operate their visual systems. The pump
setting also affects the water ledger. Rapid recovery has a separate rate.
There is no atmosphere chemistry, medical simulation or ship-wide pipe network.

### Panorama

The wall plays an orbital sunrise or a mountain lake. The clock advances
through a day in 24 minutes. Local lighting can follow it. Seated and standing
players use the same controller.

| Input | Effect |
| --- | --- |
| 1, 2, 3, 4 | Ease towards dawn, noon, sunset or midnight and hold |
| Left, Right, 5 | Step by half an hour or toggle the automatic cycle |
| 6 | Change landscape or return from the ship to the current landscape |
| 7, 8 | Toggle live exterior or cycle its four angles |
| M, L, F2 | Pause background motion, link room light or hide the controls |

The [live window](../../src/CrewWindow.hpp) uses the current ship pose. It
draws at most one 2048 × 896 frame per two ordinary 60 Hz ticks while the
wall is visible. Changing the angle refreshes the composition. The room and
the outside view belong to the same simulation.

## Layout and scale

This is a playable cutaway of the L3 crew district in the
[Titan design](../../gdd/WorldDocs/Titan%20Class%20Design.md) and
[deck drawings](../../gdd/Autoria/Intermediates/blueprints/atual/).
One representative vertical core connects three stops. The playable routes
shorten the avenues and use representative rooms. The full set of repeated
ship sections and vertical cores remains in the design.

The floor heights are −16, 4 and 20 m. Stair A normally uses four flights
per connection. A matched landing changes elevation while carrying the
camera, character and stride into the next section. Full length mode uses
ten flights between 00 and 05 and eight between 05 and 09. Horizontal
travel and local stair slopes are the same in both modes. The stair treads
have separate walkable collision ramps.

Each space has a persistent scope in [main.scene](../../scenes/main.scene).
The core, sliding leaves, lift car, level indicators and rotors have authored
entity IDs. The [district](../../src/CrewDistrict.cpp) binds those objects
to the collision world and controls their presentation. Closing a door
occludes a room without pausing its machinery or water. Switching views
keeps the player's physical location.

The sofas expose all 12 cushion positions. The [seat controller](../../src/CrewLounge.hpp)
walks the capsule to an aisle mark and aligns the actor. The rig uses its
own sitting and standing tracks. The hands have rig-specific lap targets.
Looking around keeps the hips in the seat and the palms on the thighs.
Water in the footwell triggers a rise, including while another camera has
control. The dry seat becomes available again after drainage.

## Runtime and data

The [project build](../../CMakeLists.txt) packages the ready-to-play files
in [models/crew](../../models/crew/). Typical builds need neither Blender
nor an image service. The launch preset requests 100% scale, SMAA Ultra and
MSAA up to 16×. See [Graphics](../../README.md#graphics-options) for the
manual overrides.

| Area | Implementation |
| --- | --- |
| Construction | [Room compiler](build.py), [architecture](architecture.py), [furnishings](furnishing.py), [plant](plant_rooms.py), [upper decks](upper_decks.py), [greenhouse](conservatory.py) |
| Collision and controls | [Layout](../../src/CrewLayout.generated.hpp), [walking and camera](../../src/CdcView.hpp), [camera sweeps](../../src/CrewCamera.hpp), [map](../../src/CrewHud.hpp) |
| Room finishes | [Bridge batches](bridge_finish.py), [lightmaps](lightmap.py), [CPU ray baker](bake.cpp) |
| Visuals | [Sky and wall](../../src/CrewSky.cpp), [planet](celestial.py), [lake](alpine.py), [day cycle](../../src/CrewAmbience.hpp) |
| Panels | [Terminal](../../src/CrewTerminal.hpp), [Habitat](../../src/CrewPanel.cpp), [live framing](../../src/CrewFraming.hpp) |
| Bridge | [Station guide](Bridge.md), [desk controls](../../src/BridgeWatch.cpp), [instruments](../../src/BridgeWatchFace.hpp), [directory and log](../../src/BridgeConsole.cpp), [glass placement](bridge_glass.py) |
| Characters | [Duty meshes](duty.py), [rig mapping](../../src/CrewUniform.hpp), [contact shadows](../../src/CrewContacts.hpp), [swim and impact](../../src/CrewPose.hpp) |
| Water | [Simulation](../../src/CrewHabitat.cpp), [responder](../../src/CrewResponder.hpp), [surface](../../src/CrewWater.cpp), [shaders](../../src/CrewWaterShaders.hpp) |

Static shading combines baked ambient occlusion, bounce and runtime lighting.
The CPU baker uses a bounding volume hierarchy. The runtime uses the installed
Pixie SDK and OpenGL, including a screen-space reflection pass for water.
No hardware ray tracing extension is required. The bridge finish is derived
from the authored room. Keep the original markers, layout and collision
sources when re-exporting it.

### Bridge frame time

The walk camera reprojects each visible display on every frame. Its
[offscreen texture](../../src/CdcDisplays.cpp) keeps the original pixel
dimensions. While walking, a display under 100 pixels across refreshes its
contents at 15 Hz. A display under 220 pixels refreshes at 30 Hz. Larger
displays, close views and occupied stations refresh at the full render rate.
The [scheduler](../../src/PanelProjection.hpp) staggers these updates by
surface and refreshes immediately after culling, resizing or a clock reset.

[Character visibility](../../src/CharacterVisibility.hpp) tests the whole
gesture envelope in the main view and through the four edges of the mirror.
A character visible only in the mirror still has a complete pose. The
[outfit loader](../../src/OutfitBatches.hpp) groups opaque garment surfaces
that share a material, skin, parent, vertex format and outfit switch. It
preserves the source files and the separate head and hair meshes.
[Uniform tests](../../tests/CrewUniformTests.cpp) compare the deformed
triangle corners, UVs, normals, tangents and material assignment while the
character waves and sits.

## Rebuild the room assets

From the checkout root, use the Release preset documented in
[the project guide](../../README.md). Put the selected CMake and Ninja on
PATH. Authoring uses Python with Pillow. Keep the project font and its
license alongside the source.

```powershell
cmake --build build/lumen --target LumenCrewBake --parallel 5
python -B assets/crew_district/build.py --rays 48 --scene
python -B assets/crew_district/check_bridge.py
cmake --build build/lumen --target Lumen LumenCrewDistrictTests LumenCrewUniformTests LumenCrewWaterTests --parallel 5
ctest --test-dir build/lumen -C Release -R '^LumenCrew' --output-on-failure
```

The compiler writes the collision model, art and layout header. The
`--scene` switch also merges the authored crew entities into the world.
Omit it to check for scene drift after rebuilding. The fast `--preview` mode
writes unbaked surfaces. Rebuild without it before a playable export.
The lightmap cache under `build/lumen` is disposable. A full rebake can take
several minutes. The bridge check compares source and derived triangles,
winding, normals, original UVs, markers and collision data.

The two duty outfits have separate geometry. Regenerating one requires
Blender and a local IRIS workshop containing the original rig sources.
Set `$blender` to the executable path and `$iris` to the workshop directory.
The game validates joint names and inverse binds before drawing an outfit.

```powershell
& $blender --background --factory-startup --python-exit-code 1 --python assets/crew_district/duty.py -- --workshop $iris --actor violeta-api
& $blender --background --factory-startup --python-exit-code 1 --python assets/crew_district/duty.py -- --workshop $iris --actor iris
```

## Local test build

[crew_export.py](../../tools/crew_export.py) uses the Release cache to find
the pinned compiler, SDK and exporter. Choose fresh output names every time.
The snapshot lives under the ignored build directory and is discarded after
export. The optional Play copy requires the local IRIS actor variants and
their source hashes. Omit both `--workshop` and `--play` for the full-detail
package alone. These packages use the private development profile.

```powershell
$base = 'build/iris-0.8.0.0/DevOps-Crew'
$play = 'build/iris-0.8.0.0/DevOps-CrewPlay'
python -B tools/crew_export.py --output $base --play $play --workshop "$iris/optimization"
python -B tools/crew_export.py --verify $play
$bundle = (Resolve-Path -LiteralPath $play).Path
Start-Process -FilePath "$bundle/Lumen.exe" -WorkingDirectory $bundle
```

Open the executable from its own folder. For a Windows shortcut, set the
**Start in** field to the folder containing that executable. The SDK can
locate the project beside the executable, but some game assets still use
relative paths. Use the same convention for the full-detail build.

### Reproduce the walkthroughs

[crew_tour.py](../../tools/crew_tour.py) drives the native development
player with ordinary input and bounded simulation steps. Use its `--help`
for route names. [crew_reel.py](../../tools/crew_reel.py) records every
second 60 Hz tick as a 30 fps frame. Supply an FFmpeg executable or use
`--rehearse` to run the route without video. [crew_benchmark.py](../../tools/crew_benchmark.py)
runs at normal speed with an uncapped renderer. Each tool requires a fresh
tag. Evidence stays under the project's private qualification directory.

```powershell
python -B tools/crew_tour.py --player "$play/Lumen.exe" --root $play --route desk --size 2560x1080 --borderless --tag desk-check
python -B tools/crew_tour.py --player "$play/Lumen.exe" --root $play --route upper --tag upper-check
python -B tools/crew_tour.py --player "$play/Lumen.exe" --root $play --route vacate --tag wet-seat
python -B tools/crew_reel.py --player "$play/Lumen.exe" --root $play --scene stairs --rehearse --tag steps-check
python -B tools/crew_reel.py --player "$play/Lumen.exe" --root $play --scene immersion --ffmpeg $ffmpeg --tag swim-video
python -B tools/crew_benchmark.py --player "$play/Lumen.exe" --source $play --size 2560x1080 --span 1.8 --tag fps-check
python -B tools/crew_benchmark.py --player "$play/Lumen.exe" --source $play --size 2560x1080 --compare-vsync --tag sync-check
```

The benchmark verifies render size and sampling on the actual framebuffer.
It reports delivered frames and simulation updates separately. The interval
percentiles cover successive native render callbacks. They include CPU and
graphics scheduling and do not measure individual GPU kernels. For a fair
comparison, finish captures, baking and parallel builds before timing.

The VSync comparison starts with the player's default interval and no FPS
cap. It switches VSync through the Graphics menu and checks the reported
interval, quality and viewpoint. It measures the bridge, mirror, concourse
and engineering twice per setting, reversing the order within each view.
Each row in `bench.json` records its own VSync state. The measurements come
from the hidden native player, including presentation waits.
For a longer run in selected views, use `--compare-vsync bridge engineering
--warmup 6 --span 3`. Each pass warms up once and measures three spans.

### Isolate a frame cost

[crew_costs.py](../../tools/crew_costs.py) compares matched perspectives at
2560 × 1080 and 100% scale with no FPS cap or VSync. Use the same package for
every row of a comparison. Run one player at a time, with a fresh tag each time.

```powershell
$exe = "$play/Lumen.exe"
python -B tools/crew_costs.py --player $exe --source $play --case bridge --probe --all-rooms --tag bridge-flood
python -B tools/crew_costs.py --player $exe --source $play --case surface --tag water-pass
python -B tools/crew_costs.py --player $exe --source $play --case framing --tag camera-framing
python -B tools/crew_costs.py --player $exe --source $play --case panels --tag panel-cost
python -B tools/crew_costs.py --player $exe --source $play --case quality --where bridge --tag filter-cost
```

| Case | Change under test |
| --- | --- |
| `bridge`, `concourse`, `engineering`, `cabin` | Dry, flooded, then drained in the same session. The first three keep the water on another deck. Add `--all-rooms` for the largest wet area. |
| `surface`, `swim` | Keep the simulation active and alternate the water pass in the same flooded cabin. |
| `framing` | Repeat both camera views with and without the character submission in the dry and flooded cabin. |
| `console`, `panels` | Remove screens, consoles, bystanders, all character meshes, the mirror or adjacent static groups separately. The panel case distinguishes the two consoles. |
| `corridor` | Isolate character work and the cost of adjacent static groups. |
| `feeds` | Compare the exterior parts inside each monitor camera with all parts submitted. Both settings draw the monitors. |
| `quality` | Use the graphics menu to change one filter at a time and repeat the initial preset. Choose a location with `--where`. |

`--probe` requests extra counters in a private Windows capture. Cases that
suppress render passes enable the probe automatically. Both
`LUMEN_FRAME_PROBE=1` and a capture directory are required. Only in this
mode does Delete cycle the diagnostic exclusions. They leave the authored
scene alone. Local-only deliberately removes adjoining visible geometry.
It is a cost bound, unsuitable as a gameplay visibility rule.

In `bench.json`, `flowMs` measures the water update per fixed tick, including
its wet substeps. `waterDrawn` is the fraction of frames that submitted the
surface. `scopes` counts enabled static model instances before render culling.
The two console groups keep separate render targets and refresh schedules.
They share exterior models within one graphics context. Track first exposure
with `addedModels` and `residentModels`, and compare `benchDraws` with
`benchCulled` to see which rigid parts miss the camera. A placement counts
one submission to a feed. The `feedCulled` counter counts parts outside that
camera. Neither number measures the physics cost of a module. A camera pass
with a shadow map keeps offscreen casters.

The `streamMs` values come from delayed GL timestamps and can include idle intervals between
commands. They overlap CPU measurements. Compare elapsed time per frame
directly instead of adding those counters.

### Walk through a slowdown

[crew_walk_profile.py](../../tools/crew_walk_profile.py) walks a real-time
route using normal movement, camera input and door triggers. It records
position, heading, gait and frame pacing in `walk.json`. The `peak` object
records the slowest frame, including the partial window at the end. Half-second windows
separate sustained dips from individual slow frames. The player stays hidden,
and menu setup, screenshots, lift setup and warm-up stay outside the timed route.

```powershell
python -B tools/crew_walk_profile.py --player $exe --source $play --tag walk-3p
python -B tools/crew_walk_profile.py --player $exe --source $play --first --tag walk-1p
python -B tools/crew_walk_profile.py --player $exe --source $play --vsync --tag walk-sync
python -B tools/crew_walk_profile.py --player $exe --source $play --route lower --speed 2 --tag walk-lower
python -B tools/crew_walk_profile.py --player $exe --source $play --route upper --speed 2 --tag walk-upper
python -B tools/crew_walk_profile.py --player $exe --source $play --route doorway --speed 3 --probe --tag walk-turn
```

Use `--run` for Shift, `--speed` for the matching Dev Opt slider, `--msaa`
for samples and `--smaa` for the preset from 0 (Off) to 4 (Ultra). Camera
position and body visibility change with perspective. Compare matched routes
and report both frame times and the length of the slow intervals.

The doorway route looks back into the Bridge four times from the concourse
near X 18 and Z 0. Compare the first turn with the warm ones. For an unscripted
check, enable the FPS meter in Dev Opt and repeat the route in each camera.
The display stores only the in-memory low for each perspective. It excludes
menu, map, terminal, camera transition, free camera and unfocused time.
