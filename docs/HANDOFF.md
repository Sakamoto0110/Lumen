# Taking over Lumen

The [maintainer guide (PDF, 8 pages)](Lumen-Maintainer-Guide.pdf) follows the public Windows build from a fresh clone through a walk aboard the ship and a standalone export. It links to the Pixie and Catgirls guides.

Lumen is the working title of a 3D space escort game and the name of the ship. The first thing to understand is **what the player is responsible for**. The second is **what keeps happening when the player looks away**.

| If you have... | Start here |
| --- | --- |
| A working development player | [Walk one watch](#walk-one-watch). It takes a few minutes. |
| The public source | [Build the Windows player](#build-on-windows) or [run the two independent checks](PROJECTS.md#independent-checks). See [the project map](PROJECTS.md#who-supplies-what) for where the files come from. |
| The private development SDK | [Use the managed workflow](#managed-development-and-export) for automation and test bundles. |
| A change to design or code | [Find the decision](#find-the-decision), then [trace a change](#trace-a-change). |
| A checkout you plan to share | [Check the handoff](#check-the-handoff) **on the original machine** before relying on a fresh clone. |

The [first public revision](https://github.com/Sakamoto0110/Lumen/commit/16d3fe5a4b4f3328ec13d29985af2acd447d70bc) is a snapshot. Earlier revision IDs in the planning records refer to the author's local history. Use the dates, stable record IDs and linked design decisions to follow that work. Start new contributions from the public `main` branch.

**Earlier evidence.** The [public checkout and package check](VALIDATIONS.md#public-clone-and-exported-walkthrough) covers public asset retrieval, a private development build and a service desk walkthrough. It records one failed integration test in the full suite. A successful four-test run leaves that separate question open.

## The game we are making

A corporation escorts people and high-value cargo across the inhabited Solar System. Some contracts are hard to defend in public. The **Lumen** is a Titan-class ship already in service. A disastrous decision by the previous head of the Combat Direction Center (CDC) left the ship damaged and the crew divided. You have inherited that job. Your colleagues remember what happened.

The captain hears the department heads, chooses the route and remains accountable. The pilots fly. The player exercises delegated judgment within a contract. Give the player decisions worth owning and give other people aboard room to do their jobs.

The intended rhythm alternates ordinary life with moments that demand attention. A quiet breakfast can tell you how a colleague feels about yesterday's decision. A contract can change the condition of the ship, the next offers and who trusts you. Read sections 1, 2 and 5 of the [living game design document](../gdd/Autoria/Intermediates/gdd.md). The two deliveries to the same moon in section 5 are a useful test of whether a decision carries weight.

**Today the playable slice is the ship.** It includes the Bridge, exterior views, crew spaces, moving between decks, power and habitat systems, and a controllable flood exercise. The contract arc, persistent consequences and social routines above describe the design. A working room or a test character is evidence for that room or character only.

### Principles for the next change

- **Respect attention.** Normal operation is automatic. Let a timely manual intervention improve the outcome. Design for one focused intervention at a time. Try the same situation with the controls untouched.
- **Give every reading a consequence.** Start with a summary. Let a curious player reach a trend, the relevant system and the effect of a change. Keep an active fault distinguishable from an unread event after recovery. Acknowledging an event leaves the physical condition alone.
- **Keep routine work on the Bridge.** The engineer has a post there. A trip into the district should have a reason, such as an inspection, a conversation or a problem that really needs someone on site.
- **Preserve relationships when compressing space.** Keep the purpose of a room, its neighbours, the sightlines and a usable exit. The Bridge spans multiple levels. The CDC occupies the middle level. Test travel with the lift unavailable and with the third-person camera near door frames. A deck number alone says little about walking time.
- **Make the ship feel inhabited.** A seat with a view, a light change at the end of a shift or a reaction from a colleague can carry a quiet scene. Violeta and Iris are useful test assets. Their presence in a build does not establish the final cast.

## Walk one watch

1. Start on deck 05. Approach the straight 8.4 m desk with the rail chair and press **E**. From the initial position on foot, **Backspace** twice also reaches it. The opposite desk is a separate station.
2. Click **Air**, then **Inspect**. Change the fan setting once. Press **Esc** and watch the trace settle. Its history covers up to 30 seconds of simulation. Compare with the reading at General Engineering. Both surfaces should follow one fan.
3. Point at a single display. Roll the wheel or press **Z** to assign a page. Check that its neighbours stay put. Try **Save**, **Plant**, **Mine**, then **Undo**. These change layouts. The fan setting should survive. Layouts last for this player session.
4. **A** and **D** move the seated chair between bays. **Enter** opens the directory. **Esc** closes the panel and **E** stands up. **X** switches the straight desk between its service and classic views while seated. On foot it changes camera perspective. Leave **F3** to the engine.
5. Follow **Crew Deck**. Use **F1** for the plan. Take Lift A to 09, find the greenhouse and walk back to 05 via Stair A. Visit 00 for the commons and picture wall. Repeat a doorway in both camera modes. A route that works in only one camera needs another pass.

See the [desk controls](../assets/crew_district/Bridge.md), [electrical overview](../assets/crew_district/Electrical.md), [district walkthrough](../assets/crew_district/README.md) and [water exercise](../assets/crew_district/Water.md) for reproducible checks.

## Find the decision

The [author's notebook](../gdd/Autoria/gdd_wip.md) records answers. Follow the [reconciliation rules](../gdd/doc_rules.md) to find how those answers reached the GDD. The notebook and much of the lore are in Portuguese. Keep new project documentation and code in English. Preserve the author's wording and the distinction between decisions, proposals and questions.

| Question | Evidence to read |
| --- | --- |
| What is true in the setting? | [World](<../gdd/WorldDocs/Base do Mundo.md>) and the [GDD](../gdd/Autoria/Intermediates/gdd.md) |
| What does the ship have to preserve? | [Titan decisions](<../gdd/WorldDocs/Titan Class Design.md>), [deck plans](../gdd/Autoria/Intermediates/blueprints/atual/titan-deck-plans.svg) and [sections](../gdd/Autoria/Intermediates/blueprints/atual/titan-decks.svg) |
| Why does a system work this way? | [Ship simulation](<../gdd/WorldDocs/Ship Simulation.md>) separates proposals, decisions and open questions. Compare those with the current code. |
| What was promised and demonstrated? | [Roadmap](../ROADMAP.md), [work list](../.governance/tracking/TODO.md), [acceptance criteria](VALIDATION_REQUIREMENTS.md) and [observations](VALIDATIONS.md) |

When text, drawing and player disagree, record the three versions with their dates or revisions. Preserve the approved intent, describe the discrepancy and identify the question that still needs the author. A feature may have advanced beyond its last recorded validation. Include a repeatable observation before changing its status.

## Trace a change

Start with the fan. Follow one command from the desk to the plant, then follow the result back to two different displays.

1. [Project entry](../Lumen.pixie) points to [main.scene](../scenes/main.scene). Space, Bridge and the district occupy named scopes inside one active World. [LumenScenes](../src/LumenScenes.hpp) binds stable scope and entity IDs. A camera switch changes presentation. A closed door can hide a room while its water continues to move.
2. [LumenProject](../src/LumenProject.cpp) routes input to the active context. In `TickShip` it passes grid controls and demand to the ship, clears the one-shot request, advances the simulation once and supplies the resulting meters to the habitat. Keep that order. A monitor must never advance time.
3. [Engineering](../src/sim/Engineering.cpp) owns the electrical model. [PowerRecorder](../src/sim/PowerRecorder.cpp) records events. [Habitat](../src/CrewHabitat.cpp) and [district](../src/CrewDistrict.cpp) connect services to the rooms. A requested setting, available capacity and actual delivery can be three different numbers.
4. [BridgeWatch](../src/BridgeWatch.cpp) owns the straight desk's interaction. [Readings](../src/ServiceReadings.hpp), [screen drawing](../src/BridgeWatchFace.hpp) and [the display network](../src/BridgeNetwork.hpp) present the results. [CrewDesk](../src/CrewDesk.cpp) draws the panel surfaces. Two views of the same reading must agree. Changing a page must leave the physical load and controls alone.
5. For a cabinet change, start with [the furniture generator](../assets/crew_district/bridge_console.py) and its original V2 inputs. [The glass generator](../assets/crew_district/bridge_glass.py) binds the room displays. Regenerate derived files from their sources. Check the visible labels, the clickable area and the walking collision together.

### A first contribution

A useful first patch would be a **continuity test** for the first delivery in GDD §2.2. This is a proposal. Before adding a save menu, describe the smallest state the game would need at a stop. Try two cases with a fixed initial state.

| Leave the game... | Expected state on return |
| --- | --- |
| On arrival | The ship retains its arrival fuel and progress. |
| After resupply | It retains the updated fuel. Reloading a second time cannot credit the delivery twice. |

Use values and stable IDs. A camera, a scene handle and a graphics resource all belong to the current session. Document the unresolved timing of autosave separately. Keep the first test independent of graphics and add a player check once a persistence path exists.

## Build on Windows

Start with a short local path on Windows x64 and a CPU with AVX2, F16C and FMA. Install Git with Git LFS, PowerShell 7 and Visual Studio 2026 with Desktop development with C++, MSVC v145 (19.52.37029 or later in that toolset), its x64 redistributable, Windows SDK 10.0.26100.0 and C++ CMake tools. The script looks for the bundled CMake first. A standalone CMake 4.2+ on `PATH` also supports the Visual Studio 18 generator. Playing the game needs OpenGL 4.5.

```powershell
git lfs install
git clone https://github.com/Sakamoto0110/Lumen.git
cd Lumen
git lfs pull
git rev-parse HEAD
./tools/Build-Public.ps1
```

Run the full `git lfs pull` before building. The independent content check reads the runtime models. The [engineering test](../tests/EngineeringTests.cpp) also opens the original console and chair GLBs under `assets/cdc_console_v2/`. A checkout limited to `models/` and `assets/npcs/` can pass the content check and still fail that test.

Expect the asset check, a Release build, four passing CTest results and the player path. Run `./build/public-release/bin/Release/Lumen.exe` from this checkout and [walk one watch](#walk-one-watch). Keep the executable inside the clone. It finds [Lumen.pixie](../Lumen.pixie) above it and reads the scene and models there. The script never opens a game window.

The [build script](../tools/Build-Public.ps1) verifies the [public PixieEngine 0.8.0.0 SDK ZIP](https://github.com/Sakamoto0110/Lumen/releases/download/build-inputs-2027-01-01/PixieEngine-SDK-0.8.0.0-e776cafb.zip) against SHA-256 `28d35aea18528601b1586172fed766ea71c349a6bbec20637a988180242d5fd6`. For an offline build, hydrate Git LFS first and supply that ZIP with `./tools/Build-Public.ps1 -Archive <path-to-zip>`. The script verifies the SDK catalog and payload under `build/inputs/e776cafb-9e637e1e` before using them, including on repeat builds. If validation fails, keep the suspect folder aside and retry with the original ZIP.

The [public CMake entry point](../cmake/public/CMakeLists.txt) selects [authoring/Release](../cmake/public/.pixie-code/sdk.json) and compiles the same game sources as the managed build. Its cache lives in `build/public-release`. The script checks both character mappings and compares the configured inputs with [the runtime baseline](../tests/runtime-assets.json). A text pointer in place of a GLB means Git LFS still needs to fetch it. All gameplay models are prepared. Studio, IRIS, Blender, private SDK access and provider credentials are unnecessary for compilation. Rebuilding a new outfit from the rig is a [separate authoring task](PROJECTS.md#actor-delivery).

### Export a standalone player

Use a clean Git checkout with Git LFS content available, PowerShell 7.2 or later, Visual Studio 2026 with Ninja and internet access. The same SDK archive includes its own shipping runtime and paired exporter. Run this separate command to produce a self-contained folder.

```powershell
./tools/Build-Public.ps1 -Export
```

The script stages the game from tracked paths under `build/ship/project` and places the public requirement in that copy. The original checkout retains its managed SDK setting. Shipping can reject a compiler newer than its installed redistributable. The script downloads and checks the SHA-256 of the pinned [Pixie toolchain selector](https://github.com/Sakamoto0110/PixieEngine/blob/b268a32d7ccea13e418ea68460fcfddb004ca679/scripts/release/select-msvc.ps1). In a child PowerShell process the selector uses a compatible Visual Studio installation or downloads and verifies matching Microsoft compiler and runtime packages under `build/ship/msvc`. The installation itself stays unchanged.

The exporter compiles a separate `shipping/Release` build, verifies the package and records its manifest under `build/ship/work`. The script then checks the declared inputs against the runtime baseline. Move the entire `build/ship` tree aside before a new export. Keep the source, work folder and SDK at their original paths until verification finishes.

Only `build/ship/player` holds the standalone game. Copy this folder intact to a location outside the source checkout, launch `Lumen.exe` there and [walk one watch](#walk-one-watch). Verification covers the files. Check controls, movement and rendering separately. Keep the [MIT license and dependency notices](PROJECTS.md#what-you-can-reuse) with the package.

### Managed development and export

Use this route for development-channel automation and the private test-bundle exporter. It has its own SDK identity and toolchain. From the checkout root, run `git lfs pull` and check [the LFS patterns](../.gitattributes).

- **Toolchain.** The [presets](../CMakePresets.json) expect the private PixieEngine workspace layout, MSVC 19.52.37029, Windows SDK 10.0.26100.0, CMake 3.25 or newer and Ninja. The target is Windows x64 with AVX2, F16C and FMA.
- **Engine.** Match the full SDK ID and `local-development` profile in [sdk.json](../.pixie-code/sdk.json). The [resolver](../cmake/DevOpsSdk.cmake) looks under `$HOME\dev\PixieEngineWorkspace\SDKs\internal`. For a different store, set `$env:PIXIE_SDK_ROOT` to the absolute package directory containing its own `sdk.json`. The preset still needs its toolchain file. Use the [public build](#build-on-windows) without this installation. The public Editor cannot open the private build.
- **Content.** A normal build consumes prepared assets. No paid generation or Blender session is needed. Use Python 3.11+ for the export tools and Pillow for the [district generators](../assets/crew_district/README.md#rebuild-the-room-assets). Rebuilding character outfits or making the optional optimized package also takes separate IRIS workshop inputs.
- **Contributing.** For the owner's managed workflow, see [project instructions](../AGENTS.md) for VAW binding, documentation checks and ownership. A setup receipt belongs to its machine. Contributors working from the public checkout can use the standalone commands in [Project connections](PROJECTS.md) without a VAW installation.

The following commands build the Release player and run four focused checks. Expect **four** passes. If a target is missing, inspect the asset list and generated bindings before narrowing the test selection.

```powershell
$toolchain = "$HOME\dev\PixieEngineWorkspace\PixieEngine\.local\msvc-14.52.37029"
$cmake = "$toolchain\tools\CMake\bin\cmake.exe"
$ctest = "$toolchain\tools\CMake\bin\ctest.exe"
$env:PATH = "$toolchain\tools\Ninja;$toolchain\tools\CMake\bin;$env:PATH"

& $cmake --preset lumen
if ($LASTEXITCODE) { throw 'Lumen configure failed' }
& $cmake --build --preset lumen --parallel 1 --target Lumen LumenBridgeWatchTests LumenBridgeServicesTests LumenEngineeringTests LumenPowerQualityTests
if ($LASTEXITCODE) { throw 'Lumen build failed' }
& $ctest --preset lumen --no-tests=error -R '^Lumen(BridgeWatch|BridgeServices|Engineering|PowerQuality)$' --output-on-failure
if ($LASTEXITCODE) { throw 'Lumen check failed' }
.\bin\Release\Lumen.exe
```

For the full configured workflow use `& $cmake --workflow --preset lumen`. For a handoff, also run the walkthrough in a separate development bundle. This helps catch accidental reads from the source checkout. Choose a new, unused output name under `build/`.

```powershell
python -B tools/crew_export.py --output build/handoff-crew --jobs 1
if ($LASTEXITCODE) { throw 'Export failed' }
python -B tools/crew_export.py --verify build/handoff-crew
if ($LASTEXITCODE) { throw 'Bundle verification failed' }
.\build\handoff-crew\Lumen.exe
```

The [exporter](../tools/crew_export.py) reads the configured Release cache and needs the private Pixie test-build exporter. Its verification checks package membership, file sizes, hashes and the presence of the Lumen, Inter and JSON notices. Rebuild an older bundle if it predates the license file. Keep the development bundle local.

Close the player and [replay the desk walkthrough](../assets/crew_district/Bridge.md#replay-one-watch) for a repeatable input test. Record screen size, renderer, effective graphics settings and observed behaviour separately. A software-rendered walkthrough can check the interface. Measure GPU performance on the intended hardware.

### If the first build looks wrong

| Symptom | First check |
| --- | --- |
| Configure finds zero or several SDKs | Compare the full package identity with the project requirement and the selected toolchain. A version label alone is ambiguous. |
| The exporter reports a missing SDK after a successful build | Reconfigure with `cmake --preset lumen`. Check `LUMEN_RESOLVED_SDK_ROOT` in `build/lumen/CMakeCache.txt`. Automatic discovery leaves the optional override `PIXIE_SDK_ROOT` empty. Keep the generated cache local. |
| The player starts but a room or test is absent | Check the exported names against the original list below. Check `src/TitanCdcBindings.hpp` and the local models. Several targets are conditional. |
| A model fails to load | Check the file is present and hydrated by Git LFS. Verify a fresh package, then reproduce outside the source tree. |
| A historical NPC report links to missing input images or lab scripts | Some reports came from a larger IRIS experiment. Request that source collection separately for authoring. The playable subset is listed in the Release declaration. |
| A change appears only in the Editor | Repeat it in the standalone player and the exported bundle. Check the [runtime and data map](../assets/crew_district/README.md#runtime-and-data) for the owning generator and system. |

## Check the handoff

On the source machine, configure the intended revision first. The [handoff check](../tools/check_handoff.py) compares the checkout with the last commit, including selected design files, source trees and assets in the generated Release declaration. It also flags unexpanded LFS pointers. It never stages, commits or uploads files. For a public build, substitute `build/public-release` for `build/lumen` in the commands below.

```powershell
git status --short
git lfs status
python -B tools/check_handoff.py --product build/lumen/pixie-export/Release/Lumen.json --list
```

Start with the paths marked **[Release]**. Exit code **1** means review the named paths. **2** means the check could not run. Omit `--product` for a preliminary source check before configuring. An intentionally local file can appear on the list. Review each group with its owner. A clean result only covers the inputs checked.

1. Check the [code and asset terms](PROJECTS.md#what-you-can-reuse) before sharing new content. Preserve the [project license](../LICENSE) and dependency notices in exports. Review the source, tests, scene, generator inputs and outputs together. Exclude credentials, private SDKs and bundles, local databases, captures, recovery files, `.governance/state/`, `.local/`, `bin/`, `build/` and `worktrees/`.
2. Keep just the original Release asset names as a reference. CMake discovers some models by scanning directories. A file absent from Git can also disappear from a fresh build's list. A passing test subset on a smaller list can conceal missing content.

   ```powershell
   $release = Get-Content -Raw build/lumen/pixie-export/Release/Lumen.json | ConvertFrom-Json
   @{ assets = $release.assets } | ConvertTo-Json | Set-Content -Encoding utf8 build/handoff-assets.json
   ```

3. For the default cast, the reference already travels with the project in [runtime-assets.json](../tests/runtime-assets.json). Use [the standard comparison](PROJECTS.md#changes-that-cross-a-boundary) after configuring in an independent clone. For a custom cast, give the maintainer the saved list from step 2 separately. They can compare it with their local declaration using the following command.

   ```powershell
   python -B tools/check_handoff.py --product build/lumen/pixie-export/Release/Lumen.json --reference build/handoff-assets.json
   ```

4. Build, verify a new bundle and repeat [the walkthrough](#walk-one-watch). Record the commit, SDK ID, checks run, omissions and the first open question in the [project records](../README.md#follow-a-project-decision). The comparison covers names. The package verifier checks content against its own manifest.

**Document ID:** LUMEN-DOCS-HANDOFF
**Lifecycle:** current
**Authority role:** non-normative
**Indexing:** include
