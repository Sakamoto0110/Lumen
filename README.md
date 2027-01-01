# Lumen

Lumen is a 3D space escort game in development for PixieEngine. You join
a Titan-class ship as the new head of the Combat Direction Center (CDC).
The crew remembers the last contract. What will you do on the next one?

**[Lumen maintainer guide (PDF, 8 pages)](docs/Lumen-Maintainer-Guide.pdf)** · [Pixie guide](https://github.com/Sakamoto0110/PixieEngineWorkspace/blob/docs/maintainer-handover/Pixie-Maintainer-Handover.pdf) · [Catgirls guide](https://github.com/Sakamoto0110/CatgirlsWorkspace/blob/docs-pdf/Catgirls-Maintainer-Guide.pdf)

**Aboard Lumen · 1:10** · [Download the original gameplay video (MP4, 45 MB)](https://media.githubusercontent.com/media/Sakamoto0110/Lumen/main/docs/media/lumen-interior.mp4)

<a href="https://media.githubusercontent.com/media/Sakamoto0110/Lumen/main/docs/media/lumen-interior.mp4">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="https://media.githubusercontent.com/media/Sakamoto0110/Lumen/main/docs/media/lumen-commons.jpg">
    <img src="docs/media/lumen-interior.webp" width="100%" alt="Violeta walks from the Bridge through the greenhouse to the Commons, where the picture wall shifts from low orbit to an alpine lake. Download the full-resolution tour.">
  </picture>
</a>

The current prototype lets you walk three decks and manage ship services.
The Bridge, crew district and exterior share a simulation. The planned
contract and relationship systems are described in the [GDD](gdd/Autoria/Intermediates/gdd.md).

[Developer handoff](docs/HANDOFF.md) · [Project connections](docs/PROJECTS.md) · [Violeta from reference art to gameplay](docs/PROJECTS.md#actor-delivery) · [Roadmap](ROADMAP.md)

The [MIT License](LICENSE) covers all original Lumen material, including
the code, game assets, artwork, story and documentation. See [what you can
reuse](docs/PROJECTS.md#what-you-can-reuse) for third-party notices.

![Titan class cutaway, model generation 2.8](assets/titan/renders/gen2.8/ship.png)

## First checkout

### Build the Windows player

Install Git LFS, PowerShell 7 and Visual Studio 2026 with Desktop development
with C++, MSVC v145 (19.52.37029 or later), CMake tools and Windows SDK
10.0.26100.0. In PowerShell on Windows x64, run the following commands.

```powershell
git lfs install
git clone https://github.com/Sakamoto0110/Lumen.git
cd Lumen
git lfs pull
./tools/Build-Public.ps1
./build/public-release/bin/Release/Lumen.exe
```

The [build script](tools/Build-Public.ps1) downloads and verifies the public
PixieEngine SDK from GitHub, checks the prepared assets, builds the game and
runs four tests. Keep the player inside the checkout so it can find the
project and models. See [the Windows handoff](docs/HANDOFF.md#build-on-windows)
for the SDK pin, offline builds and troubleshooting. The public player needs
no private SDK, Editor, IRIS workshop or VAW installation.

For a [standalone folder](docs/HANDOFF.md#export-a-standalone-player), run
`./tools/Build-Public.ps1 -Export` in the same checkout. This compiles the
shipping player and verifies its files under `build/ship/player`.

### Check content and power without Pixie

Install Git LFS, CMake 3.25 or newer and a C++20 compiler. The simulation
and content checks below work independently of the Pixie SDK.

```sh
git clone https://github.com/Sakamoto0110/Lumen.git
cd Lumen
git lfs pull
cmake -S . -B build/checks -DLUMEN_CHECKS_ONLY=ON
cmake --build build/checks --config Release
ctest --test-dir build/checks -C Release --no-tests=error --output-on-failure
```

The [project map](docs/PROJECTS.md) explains which other tools you need
for a particular change and which assets are already in this repository.

## First walk

Start on the bridge, turn around and follow **Crew Deck** for the
[playable district](assets/crew_district/README.md). **F1** shows the deck plan.
Use **F7** for Habitat and the [flood exercise](assets/crew_district/Water.md).
Press **E** at General Engineering on the Bridge or **F5** on foot for
[power distribution](assets/crew_district/Electrical.md).
At the [straight Bridge desk](assets/crew_district/Bridge.md), press **E** by
the rail chair, point at a display and roll the wheel. **Z** opens the
page selector. **Enter** opens the station directory.
At Engineering Control, press **Q** to use the [physical desk](assets/crew_district/README.md#engineering-desk).

## Run the Titan prototype

Use the [public player](#build-the-windows-player) for a first visit.
The following instructions cover the separate managed workflow for private
automation and opening [Lumen.pixie](Lumen.pixie) in a development build of
PixieEditor. The public Editor cannot load a private DevOps SDK.

The managed build uses the `local-development` profile in [.pixie-code/sdk.json](.pixie-code/sdk.json).
The [presets](CMakePresets.json) look up the full SDK ID under
`%USERPROFILE%\dev\PixieEngineWorkspace\SDKs\internal`. The current 0.8.0.0
package includes Release and Debug. The presets use the workspace's MSVC
19.52.37029 toolchain with CMake, Ninja and Windows SDK 10.0.26100.0.

From the Lumen checkout in PowerShell, use the private preset below.
See [the handoff](docs/HANDOFF.md#managed-development-and-export) for the four focused checks
and [the verification record](docs/VALIDATIONS.md#public-clone-and-exported-walkthrough)
for the scope and known failure of the full suite.

```powershell
$cmake = "$HOME\dev\PixieEngineWorkspace\PixieEngine\.local\msvc-14.52.37029\tools\CMake\bin\cmake.exe"
& $cmake --preset lumen
if ($LASTEXITCODE) { throw "Lumen configure failed" }
& $cmake --build --preset lumen --target Lumen --parallel 2
if ($LASTEXITCODE -eq 0) { .\bin\Release\Lumen.exe }
```

Run `& $cmake --workflow --preset lumen` for the full build and test suite.
Use `--preset lumen-debug` for the Debug workflow. The two configurations keep
separate caches in `build/lumen` and `build/lumen-debug`.

### Test a new engine SDK

Install the verified private package alongside the current SDK. For a candidate
run, set `$env:PIXIE_SDK_ROOT` in a dedicated PowerShell session to the absolute
folder containing its `sdk.json`. This also resolves ambiguity if two packages
share an SDK ID. Use the toolchain required by the candidate.

```powershell
& $cmake --workflow --preset lumen --fresh
if ($LASTEXITCODE -ne 0) { throw "Release validation failed" }
& $cmake --workflow --preset lumen-debug --fresh
if ($LASTEXITCODE -ne 0) { throw "Debug validation failed" }
git diff --no-index -- .pixie-code/sdk.json build/lumen/candidate-sdk.json
```

The selected SDK checks the project contract. Each configure writes its proposed
requirement to `candidate-sdk.json` in the build directory. These trials replace
local binaries and leave the tracked requirement unchanged. A diff exit code of
1 means the requirements differ. Review both proposals, test the players and
check the exports before adopting the new requirement. For Shipping, use an
isolated export copy with the paired public `authoring` requirement and public
exporter. Keep the private runtime out of the shipping package.

After acceptance, update the tracked requirement and the development Editor's
project SDK selection together. Close the candidate session and rerun both
workflows with `--fresh` to verify default discovery or restore the previous
builds after a rejected trial.

## Graphics options

Launch requests SMAA Ultra and 100% scale, with the highest supported MSAA
count up to 16×. If allocation fails, the startup preset tries smaller counts.
Close an open crew panel before pressing **Esc** to release the pointer and open Graphics.
Choose a row with **Up/Down** and change it with **Left/Right**, the mouse
arrows or the wheel. **Home/End** select the row limits. Drag the scale
slider or hold **Shift** with an arrow to adjust the scale by 25 percentage points.

- **SMAA** offers Off, Low, Medium, High and Ultra.
- **MSAA** lists the sample counts supported by both color and depth on the active GPU.
- **Render scale** adjusts the 3D scene from one pixel to the OpenGL size limit.
  The window, cursor coordinates, HUD and menu keep their native resolution.
- **VSync** follows the standalone player's launch setting (on by default).
  Choose **Off** or **On** with the mouse or select the row and press **Space**
  to toggle. Left and Right select Off and On. A separate FPS cap still applies.

**Enter** applies the settings for this session. The Active line shows the result.
If the new targets exceed available memory, lower the scale or sample count.
On **Graphics**, **R** stages a reset to 100% scale with both filters off
and keeps the active VSync setting.

In local development builds, click **Dev Opt** or press **Tab**. The **Walk**
and **Run** sliders change Violeta's travel speed independently from 0.5× to 4×.
Both start at 1× (1.6 and 4.0 m/s on dry level ground). Drag, scroll, use the
arrow keys for 0.25× increments, or hold Shift for 1× increments. Water drag
and collisions still apply. The sliders leave swimming, NPCs, moving platforms
and simulation time alone. **R** on this tab stages both speeds at 1×.

For a route check, press **M** in **Dev Opt** or click **FPS meter**, then
apply. The optional readout shows FPS and the longest frame in the latest
half second. It keeps the slowest half-second average, room, X/Z position
and heading for each camera. Switch with **X** to compare them. **F2** hides
the HUD. To start fresh, turn the meter off and apply before enabling it again.

**Enter** applies edits on both tabs. **Esc** or **Resume** discards any
unapplied edits. The simulation continues while the panel owns input.

## World and scenes

[main.scene](scenes/main.scene) is one 3D World with 20 logical scene scopes in the Pixie v2 format.
In the hierarchy, expand **World → Scenes** and select a scene to inspect its entities.

| Scene | Authored entities | Game view |
| --- | --- | --- |
| Space | Titan hull and exterior assemblies | Ship follow camera, free flight and spectator |
| Bridge | Room, operator console, rail chair, Kestrel console and entrance | Character, seats and interior free camera |
| Crew district | 18 scopes for three playable decks, their shared core, doors and machinery | Walk, ride, sit, swim and observe public spaces |

The game binds [stable scope and entity IDs](src/LumenScenes.hpp). Renaming a scene or changing
the entity order preserves its role. The entrance stores the floor position and yaw in degrees.
The room collision mesh and seat markers still come from the model exports. Kestrel's authored
placement drives its interactive renderer during play.

All scopes share a clock. The main camera filters static models by location
and door openings. Adjacent rooms can stay visible when the route is open.
The water solver keeps running while flooded compartments are off screen.
Switching cameras keeps the same player and ship, and both consoles
sample Space for their live views. The Titan exporters update their own placements in Space
and preserve Bridge and the crew scopes. Run `python -B tests/test_titan_scene.py`
to check that merge without starting Blender.

## Player controls

The game starts on foot in third person on the middle floor of the bridge.

- **WASD** walks relative to the body. Hold **Shift** or **Right Ctrl** to run on foot. The mouse moves the gaze first. A larger turn brings the body around.
- Violeta is the playable character in both the development and shipping builds. Iris remains on the bridge as a companion and in the character studies. Both builds include the [Violeta rig mapping](assets/npcs/violeta-api/gameplay.json) and its matching model.
- Press two movement keys together, for example **W+D**, to move diagonally. Violeta angles her hips and legs into the stride while keeping her upper body aimed. Releasing the side key straightens her stride without restarting the walk or run cycle.
- When Violeta stands still, a glance moves her eyes and head. Her chest follows above 25°. A steady turn of about 40° brings her feet around. A large flick starts the turn immediately. Press a movement key to steer with the normal walking response. Models without compatible turn clips and foot contacts keep the original direct body rotation.
- Hold **Alt** for free look while keeping your heading. Release it to return to the body's forward direction.
- **Z** centers the view immediately. **X** changes perspective. **L** waves once, even while walking.
- Sit down once to put a cup on the tray. Hold **Tab** to reach for it and keep holding it as you stand. Release **Tab** to leave the cup at its last world pose.
- On foot, **Grave accent** toggles two walking characters with outfit changes and four detail levels near the mirror. Turning the showcase off restores Iris and the reference actor. The 1,536-strand long-hair model stays in the offline lab and is excluded from both game exports.
- **F4** pauses the bystanders, seeks the reference clip to its midpoint, makes the companion smile and bends your left wrist. Press it again to release the wrist and resume playback.
- In third person, scroll to change the follow distance and click the wheel to switch shoulders.
- **Page Down** reduces first-person head bob to zero in steps. **Page Up** increases it.
- **Esc** closes a crew panel or toggles [Graphics](#graphics-options). Both interfaces release the pointer.
- **F1** displays the map. **F2** hides the HUD. **F7** opens Habitat, or Panorama in the commons. **Tab** switches panels while one is open.
- **F5** opens power distribution on foot or at the straight desk. **Enter** on the Bridge opens the station directory. **D** in that directory opens the electrical log.
- At the straight 8.4 m desk, **A** and **D** move the chair. Point at a display and use the wheel or **Q** to change its page. Hold **Ctrl** while scrolling to zoom. **Shift** plus a click opens the matching power circuit. **X** switches between the [modular desk](assets/crew_district/Bridge.md) and the classic layout.
- **F6** alternates Violeta’s duty suit and blazer on foot. **E** uses a nearby locker, lift, seat or workstation.
- **E** sits down when close to the console, and stands up again.
- The tall mirror is next to the aft entry door, beside an orange corner mark. Face the wall behind your starting position and walk toward the mark. Try a sidestep during a wave, then change perspective.
- To save a photo session, set `LUMEN_CAPTURE_DIR` to an empty absolute directory before launch. **Numpad +** records a frame and **Numpad −** records a six-second burst. The folder receives PNGs and a frame log until exit. Leave the variable unset for normal play. See [the acceptance driver](tools/iris-acceptance/README.md) and [the crowd replay](tools/iris-crowd/README.md).
- **F10** toggles the exterior spectator camera. It opens near the selected station, keeps the simulation running,
  and returns to the previous view on the next press. It remembers its position until the selected station changes.
- **F11** toggles walking with a center reticle. **F12** toggles free flight inside the ship.
- **V** switches between the bridge and Space. The external camera starts by following Titan.
  Moving or looking around takes manual control. Press **F** in Space to resume following the ship.

The following legacy shortcuts apply to the classic layout. The shortcuts formerly on **L**, **Z** and **X** now use **Insert**, **Home** and **End**, respectively.

In **F10**, hold the right mouse button to look around. Fly with **WASD**, descend with **Q** and climb with **E**.
Hold **Shift** to fly faster or **Ctrl** to slow down. **F** frames the ship and **T** reframes the selected station.
Use **1–4** to select a side station and **Space** to fire in the game, even when you entered F10 on foot.
**F9** starts or stops an automatic preview in F10 or while seated. **Space** takes over manually.
The preview stops when you return to walking. The CDC camera screens show the same events as the exterior view.
For a development launch directly into the preview, set `LUMEN_F10_DEMO=1` for the player process.
In that launch, **F10** takes you back to the Kestrel console with the preview still running.
This preview starts with alternating shots on both main stations and the Kestrel radar at 1,000 km.
The **IN FLIGHT** readout counts the selected station's 3D projectiles and shows the farthest one's travel distance.

At Kestrel, **MAG** sits just to the right of **PAGE**, below the main screen.
Scroll over **MAG** for 1×, 10×, 20× and so on up to 300×. Clicking advances one position and wraps after 300×.
The selector changes the main, auxiliary and target cameras, including their views in **GRID**.
**Ctrl + scroll** still zooms the bridge for reading instruments. The **STATION** selector switches sides.

The exercise starts with 12 contacts, including four hostiles on each side of the ship.
Both port and starboard have hostiles at 50, 100 and 200 km. The fourth starts at 750 km to port and 500 km to starboard.
The sensors and camera overlays represent distant contacts as tracks and points of light.

Each shot creates a separate 3D entity with an incandescent [model](models/titan-pulse.glb) and a spherical collider.
The entity disappears at the first contact with exterior geometry or another projectile, or after traveling 1,000 km.
It keeps moving while the operator looks away. The ship simulation still owns long-range contacts and their outcomes.
The short blue plasma plume uses an animated shader. The model's [Blender source](assets/titan/projectile/titan-pulse.blend)
and [studio preview](assets/titan/projectile/titan-pulse.png) live alongside the [generator](assets/titan/projectile/build_pulse.py).

In the external view:

- **WASD**, **Q/E**, right mouse button: free camera. **Shift/Ctrl** change flight speed.
- **T** inspects the starboard turret. **F** frames the ship.
- **Left/Right** and **Up/Down** command traverse and elevation respectively.
- **P** toggles the ship's pitch test.

The prototype reuses the Weapons Lab drivetrain for the two independently
simulated axes. Its masses are preliminary estimates, the supply is fixed,
and the test HUD reads each drivetrain's telemetry. The ship pitch uses the
Titan layout's mass study. The original model and its studies live under
`assets/titan/`; regenerate the runtime GLBs and the scene with
`tools/export-titan.ps1`.

Titan 2.8 uses a [Federation exterior finish](assets/titan/README.md#federation-exterior).
The exporter embeds the textures in the game models. The working Blender file keeps
its diagram colours. Earlier exports still use [temporary plating](tools/temporary_hull.py).

The ship is exported without its four selectable weapons. Each one has a model for
the traverse and one for the elevation, and the generated
`src/TitanWeaponBindings.hpp` holds their joint axes.

`tools/export-cdc.ps1` builds the CDC [bench](assets/cdc_console/README.md) and
[room](assets/cdc_room/README.md) for the game.

## Design and schematics

- [Titan Class Design](<gdd/WorldDocs/Titan Class Design.md>) records owner
  decisions, proposals, and open questions.
- [World base](<gdd/WorldDocs/Base do Mundo.md>), in Portuguese, records the setting,
  its powers, places, people and history, with the loose ends still to settle.
- [Titan top-view schematic](gdd/Autoria/Intermediates/blueprints/atual/titan-zones.svg) maps the ship's
  zones. [Titan deck sections](gdd/Autoria/Intermediates/blueprints/atual/titan-decks.svg) show the
  centerline and a cross-section. Both are reference drawings.
- The [hangar decision](<gdd/WorldDocs/Titan Class Design.md#hangar-complement>)
  describes four hangars with their own exits underneath. The
  [deck plans](gdd/Autoria/Intermediates/blueprints/atual/titan-deck-plans.svg)
  show each deck, L1 to L5.

## Prototype assets

The [original console notes](assets/cdc_console/README.md) cover the Blender
source, GLB exports, sockets and re-export procedure for the early assembly.
For the current playable desk, see [Bridge services and native checks](assets/crew_district/Bridge.md).

## Working on the project

[Project instructions](AGENTS.md) describe how to confirm the Lumen checkout,
discover the VAW skills, and check the documentation.

## Follow a project decision

Start with the [roadmap](ROADMAP.md) and the [tasks](.governance/tracking/TODO.md).
When an observation needs investigation, search [findings](docs/FINDINGS.md) first.
A [confirmed issue](docs/ISSUES.md) links to the evidence that distinguishes a
problem from an untested assumption.

Read the [acceptance criteria](docs/VALIDATION_REQUIREMENTS.md) alongside the
[observed results](docs/VALIDATIONS.md). A check of the documentation or the
reference viewer does not establish that a feature works in PixieEngine.
The [changelog](docs/CHANGELOG.md) summarizes changes for readers. The
[history](docs/HISTORY.md) explains the decisions behind them.

**Document ID:** LUMEN-DOCS-README
**Lifecycle:** current
**Authority role:** non-normative
**Indexing:** include
