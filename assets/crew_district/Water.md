# Deck 00 flood exercise

The exercise starts dry. It uses a closed training tank and the existing crew
actors. It is optional and does not spend or modify ship supplies.

## Run the surge

The [physical desk](README.md#engineering-desk) shares the same water,
doors, lamp state and companion. In front of the three Engineering screens,
press **Q**. Select **B**, **TOP**, **IRIS** and **FILL**. Check the requested
room and height on the middle monitor before confirming with **FILL**.
Wait for 3.81 m, press **OPEN**, then **CAM** and choose **Drill**.
Press **Q** to return to the switches and **END** to drain.

For the full-screen panel from any deck, use the steps below.

1. Start on foot. Press **F7** for Habitat, or stand at the desk in Engineering
   Control and press **E**. From Panorama, **Tab** switches to Habitat.
2. Select **2 Flow**, then **Cabin B**. Press **H** for the full 3.81 m
   ceiling. Press **K** to station Iris on the dry promenade. Stay clear of
   her starting point and the door. Leave the common link off.
3. Press **F**, read the target and press **F** again within five seconds.
   A very fast double tap is ignored. Wait for **At target**. Check that
   the door is shut, the other rooms are dry and the pressure reads about
   37.4 kPa. Normal fill stops at 2.87 m.
4. Select **3 Cameras** and **Drill**. **F2** hides the controls. **O**
   holds the selected physical door open. **Right** moves to **Landing**
   to watch the flow reach Stair A. **O** again releases the hold. The door
   can remain open while a person is in its path.
5. Press **2** to see the gauges, then **R** for rapid recovery. The exercise
   drains the water before ending. Iris stays where the current took her.
   Once the area is dry and she has regained her footing, **K** recalls
   her. Select a room and press **K** again to stage a fresh trial.
6. **E**, **F7** or **Esc** returns to the same player position. Closing
   the interface does not stop the flow. Use **R** on Deck or Flow to end
   the exercise.

**I** cycles the inlet between Commons, Promenade, Cabin A, Cabin B and
All rooms. Selecting another target or changing the ceiling setting requires
fresh confirmation. **F** pauses and resumes the same target. **P** starts
or stops a slower drain. **V** toggles a balancing duct connected to the
promenade, so a closed door can coexist with a measurable transfer.
The arrows in the diagram indicate the net transfer direction. A positive
door or link rate is from that room to the promenade. The large total is
the volume outside the tank, and its rate is the net supply or drain.
**A** acknowledges the current alerts without clearing their causes.

## Swim through a cabin

Go to Deck 00, step inside Cabin B and walk beyond the doorway until the
leaves close. Fill the cabin normally with the link off. Close the console.
Use movement keys to swim, **Left Ctrl** to dive and **Space** to surface.
The motor automatically switches between wading and swimming. **X** changes
perspective. Approach the doorway and follow the outflow. A flooded landing
isolates Lift A until the sill drains. Stair A remains walkable, including
the transition from swimming to dry steps. A ride already underway completes.

## Simulation and rendering

- [CrewHabitat](../../src/CrewHabitat.cpp) computes free-surface elevation
  and horizontal momentum on a 20 cm finite-volume grid. The bed uses the
  collision model and the physical stair slopes. Two 120 Hz substeps per
  normal 60 Hz game tick resolve propagation and wetting of dry cells. The
  HLL flux uses hydrostatic reconstruction, a nonnegative-depth limiter,
  drag and a gameplay velocity cap. Dry frames skip the wet solver.
- Each of the three doorways couples cells only through its measured clear
  aperture. The flow integral accounts for the receiving water level and
  the lintel. The gauge shows equivalent hydrostatic pressure difference at
  the floor. A full cabin is vented. Excess volume against the ceiling is
  redistributed or returned to the tank. There is no compressed gas model.
- [CrewResponder](../../src/CrewResponder.hpp) samples the incident flow and
  the pressure difference across the body. Sustained impulse can overcome
  footing. Partial obstruction grows along the torso during the fall. A deep
  current can overtop a prone actor. The projected body and stroke wake
  feed back into the grid. Motion uses swept collision probes, buoyancy and
  a [procedural skeleton layer](../../src/CrewPose.hpp). This is a single
  companion exercise. It does not simulate an articulated rigid-body crowd.
- [CrewWater](../../src/CrewWater.cpp) resolves the opaque scene once per
  visible wet view. Depth, velocity and foam drive refraction, attenuation,
  caustics and reflection. A near-plane check keeps a partly submerged lens
  continuous. Reflection rays use screen-space depth with a lighting
  approximation for missing geometry. The outlet sheet, fine ripples and
  short-lived spray visualize the flow without changing the mass ledger.
  The lip varies with discharge, distance from the jamb and travel time.
  A ray exiting a wave can enter a second submerged stretch before reaching
  the floor. The shader estimates this extra optical path from the height
  field, using the same near-plane classification as the underwater pass.
  A transient film eases the change in spray and reflections on emergence.
  Its optical path follows the submerged sections of the ray to the scene.
  A distant door seen through a short splash retains its contrast.
  Entrained air follows local currents and buoyancy until it reaches the
  free surface or a solid. Spray and bubbles have separate fixed budgets.
- The solver is depth-averaged. It supports one free surface per horizontal
  position. It does not resolve overturning waves, pressure transients in
  pipework, air pockets or individual fingers. Furnishings use collision
  proxies. Flow rates and simulated time are tuned for a playable drill.

## Reproduce the checks

Run from the Lumen root in PowerShell after configuring the lumen preset.

```powershell
cmake --build build/lumen --target Lumen LumenCrewWaterTests LumenCrewDistrictTests --parallel 6
& ./bin/Release/LumenCrewWaterTests.exe $PWD.Path
& ./bin/Release/LumenCrewDistrictTests.exe $PWD.Path
python tools/crew_tour.py --route surge
python tools/crew_tour.py --route repeat
python tools/crew_tour.py --route water
python tools/crew_tour.py --route unattended
```

### Compare a clear path with a fixed obstruction

The [water test](../../tests/CrewWaterTests.cpp) can record two releases on
the same bed with identical door travel. A horizontal capsule in one run
isolates the effect of a fallen body. It stays fixed while the live actor in
the game can fall, move with the current and recover.

```powershell
$run = Join-Path $PWD ".governance/state/qualification/crew-district/flow-$(Get-Date -Format yyyyMMdd-HHmmss)"
New-Item -ItemType Directory -Path $run -ErrorAction Stop | Out-Null
& ./bin/Release/LumenCrewWaterTests.exe $PWD.Path "$run/evolution.csv" "$run/pair.csv"
python -B tools/crew_current_map.py "$run/pair.csv" "$run/flow.html"
```

Open the [viewer](../../tools/crew_current_map.py) output in a local browser.
Select the centre, edge or wake, or move the probe with the arrow keys.
The 26 × 23 patch covers the first 4.6 m of the promenade outside Cabin B.
Fifty snapshots cover 196 game ticks. Each sample contains water depth and
two horizontal velocity components. The map records millimetres and
millimetres per second internally. It displays SI units. The separate
evolution trace follows the full regression run, including the other rooms.

### Record the game

The development player writes frames, control inputs and measurements under
the ignored project qualification directory. Use a new tag for every run.
[The recording tool](../../tools/crew_reel.py) accepts `--scene surge` or
`--scene immersion` and an installed FFmpeg encoder. Each video frame samples
two fixed simulation ticks. Video playback speed does not measure rendering
throughput.
