# Lumen and its neighbouring projects

Read the [Lumen maintainer guide (PDF)](Lumen-Maintainer-Guide.pdf) for the game, the [Pixie guide (PDF)](https://github.com/Sakamoto0110/PixieEngineWorkspace/blob/docs/maintainer-handover/Pixie-Maintainer-Handover.pdf) for the engine and editor, and the [Catgirls guide (PDF)](https://github.com/Sakamoto0110/CatgirlsWorkspace/blob/docs-pdf/Catgirls-Maintainer-Guide.pdf) for character reference art.

**Start here if you only have the public checkout.** Lumen owns the game, the ship state, the playable layout and the acceptance tests. The surrounding projects produce libraries, authoring tools or files that Lumen consumes. They do not need to run together.

| Goal | Enough to get started | Follow next |
| --- | --- | --- |
| Understand the game and pick a first change | This checkout | [Premise and design principles](HANDOFF.md#the-game-we-are-making) |
| Test power behaviour and check prepared content | Git LFS, CMake 3.25+, a C++20 compiler | [Independent checks](#independent-checks) |
| Change the district or the service desk | Above plus Python and Pillow for authoring. Use the public player for in-game checks. | [District sources](../assets/crew_district/README.md#runtime-and-data) and [desk](../assets/crew_district/Bridge.md) |
| Inspect character motion | The included model pair, original rig, test fixtures and Python with NumPy | [Actor delivery](#actor-delivery) |
| Build the game and walk the ship | Windows x64, Visual Studio 2026, Git LFS and PowerShell 7. The script downloads the public Pixie SDK. | [Player build](HANDOFF.md#build-on-windows) |
| Make a standalone player folder | The same checkout and public SDK, including the paired shipping exporter | [Standalone export](HANDOFF.md#export-a-standalone-player) |
| Run private automation or make a development bundle | The managed toolchain, development SDK and exporter | [Managed workflow](HANDOFF.md#managed-development-and-export) |
| Recreate an outfit from its original rig | The separate workshop sources and Blender | [Authoring dependencies](#what-stays-outside-this-repository) |

## Independent checks

Run from the repository root. Use a separate CMake build directory for these checks. They compile the same electrical simulation sources and test used by the game build. The content check reads the committed baseline instead of discovering only files that happen to be present.

```sh
git lfs pull
cmake -S . -B build/checks -DLUMEN_CHECKS_ONLY=ON
cmake --build build/checks --config Release
ctest --test-dir build/checks -C Release --no-tests=error --output-on-failure
```

Expect **LumenPowerQuality** and **LumenRuntimeAssets**. The first exercises the load recorder and recovery behaviour. The second checks the declared inputs, GLB and PNG signatures, the source rig digest and the Violeta mapping. For a content-only check, run `cmake -P tests/RuntimeAssets.cmake` from the root. Neither check creates a player or verifies rendering.

A bandwidth-limited checkout can fetch the minimum model sets first with `git lfs pull --include="models/**,assets/npcs/**"` after cloning with `GIT_LFS_SKIP_SMUDGE=1`. Run a full `git lfs pull` before asset authoring, documentation review or the complete handoff check.

### Check a contribution before opening the game

These checks run from the repository root on Windows with Python 3.11 or later. They read the default asset list, exercise handoff failures and run the [offline driver tests](../tools/iris-acceptance/README.md#inspect-or-test-the-routes-offline). The driver tests use simulated replies. To check the actual player, use [the walkthrough](HANDOFF.md#walk-one-watch).

```powershell
git lfs fsck --objects HEAD
git lfs fsck --pointers HEAD
python -B tools/check_handoff.py --product tests/runtime-assets.json --list
python -B tests/test_handoff.py
python -B -m unittest discover -s tools/iris-acceptance -v
```

Run the handoff report on a clean commit for a zero-change result. During development it lists modified inputs for review. For character changes, also run [the rig and motion tests](../tools/iris/README.md) with NumPy. For room changes, use [the district checks](../assets/crew_district/README.md#rebuild-the-room-assets).

## Who supplies what

```mermaid
flowchart LR
    GDD["Lumen design and plans"] --> Authors["Room and ship generators"]
    Authors --> Files["Lumen scene and models"]
    Studio["Catgirls Studio"] -->|reference art| Workshop["IRIS workshop"]
    Workshop -->|GLB and mapping| Files
    Motion["Lumen motion tools"] -.->|reviewed copies| Workshop
    Engine["PixieEngine"] -->|selected SDK| Game["Lumen player"]
    Files --> Game
    State["Lumen simulation"] --> Game
    Game -.->|reproduction and evidence| Engine
    Engine --> Lib["PixieLib"]
    Lib --> Inspector["PixieInspector"]
    Inspector --> Editor["PixieEditor"]
    Engine --> Editor
    Editor -.->|authored changes| Files
```

Solid arrows describe supplied inputs. Dotted arrows require a separate review or authoring step. There is no automatic release or cross-repository write.

| Boundary | Producer and handoff | Consumer and proof |
| --- | --- | --- |
| Game design | The author records decisions. Lumen reconciles the [GDD](../gdd/Autoria/Intermediates/gdd.md), [Titan design](<../gdd/WorldDocs/Titan Class Design.md>) and drawings. | The playable district preserves connections and purpose at a compressed scale. Review stairs, lift access and sightlines in both camera modes. |
| Engine | [PixieEngine](https://github.com/Sakamoto0110/PixieEngine) provides the project contract, runtime, tools and SDK. | The [public entry point](../cmake/public/CMakeLists.txt) selects the [public SDK](../cmake/public/.pixie-code/sdk.json). The managed presets select the [development SDK](../.pixie-code/sdk.json). Both compile the [same game](../CMakeLists.txt). |
| Authoring | [PixieLib](https://github.com/Sakamoto0110/PixieLib), [PixieInspector](https://github.com/Sakamoto0110/PixieInspector) and [PixieEditor](https://github.com/Sakamoto0110/PixieEditor) provide the editor integration. | Review changes to [the scene](../scenes/main.scene) in Git. Verify the player and exported package separately from Editor behaviour. |
| Ship model code | The existing 2D prototype contributed a local snapshot of game model code in [third_party](../third_party/). | The build consumes the vendored files. There is no sibling checkout lookup. Review upstream changes separately and keep attribution intact. |
| Characters | [CatgirlsStudio](https://github.com/Sakamoto0110/CatgirlsStudio) supplied reference artwork. The workshop produced geometry and motion data. The game also owns [Iris motion tools](../tools/iris/README.md). | Lumen loads prepared assets, selects the cast and verifies locomotion, uniforms and visibility. A new image alone changes none of these. |
| Resources | The external resource catalogue is an optional source of materials. | Put the chosen resource and its attribution in the game or its authoring inputs, then verify the exported result. A catalogue entry on one workstation is insufficient. |
| Coordination | IRIS coordinates deliveries across projects. VAW can manage work, records and validation inside a registered project. | [Project guidance](../AGENTS.md) applies to that installed workflow. The public checks and game data have no dependency on a running coordinator. |

## Actor delivery

Violeta's graphite and violet uniform started as an illustration in [CatgirlsStudio](https://github.com/Sakamoto0110/CatgirlsStudio/blob/main/PRODUCT.md). A separate character workshop fitted the garments to her rig and mapped the image onto the fabric. The illustration guides the appearance. The exported model determines how the sleeves move when Violeta waves.

IRIS (Interproject Resource Integration & Synthesis) coordinates the workshop and delivery. Iris is the companion character. The workshop has its own copy of some motion routines derived from Lumen. Compare revisions before bringing changes back. No step synchronizes them automatically.

To retrace the artwork, see the [Catgirls maintainer guide (PDF)](https://github.com/Sakamoto0110/CatgirlsWorkspace/blob/docs-pdf/Catgirls-Maintainer-Guide.pdf). The following checks use the files in Lumen.

1. **Inspect the pair.** A workshop export contains `gameplay.glb` and `gameplay.json` under `assets/npcs/<id>/`. In the [Violeta example](../assets/npcs/violeta-api/gameplay.json), the schema is `iris-pixie/1`. The model path is relative to the game root. Check the ID, byte count and SHA-256 together. A ZIP is only transport.
2. **Include the asset.** [IrisActors.cmake](../cmake/IrisActors.cmake) validates the pair. The default includes Violeta. Additional workshop IDs can be supplied through `LUMEN_IRIS_ACTORS` at configure time. A machine-specific optional selection stays outside the default baseline.
3. **Assign the role.** [BridgePlayer](../src/BridgePlayer.hpp) selects the player and companion. Violeta is the current player. Iris uses a separate [legacy mapping](../assets/npcs/iris-gameplay/README.md) and serves as a comparison character. Check eye height, joint names, skin and animation clips. Adding a model does not change the cast.
4. **Verify in context.** Check planted turns, eyes, a wave, seated alignment, apparel and the mirror. Repeat in a packaged player. Keep the short and long hair test fixtures separate from runtime selection. The long-hair study belongs only to import and motion tests.
5. **Record changes.** Keep the generating source, delivered pair and test evidence distinct. For Iris, [the local tool instructions](../tools/iris/README.md) describe the source rig and reference deformation. Those tests run independently of the character workshop and Studio.

Close-up dialogue may use a 3D performance or illustrated expressions for selected shots. There is no committed illustrated dialogue asset contract yet. Treat a new portrait pipeline as a proposal until it has an owner, format and demonstrated consumer.

## Changes that cross a boundary

**A new room or service.** Start with the approved adjacency and the [room generator](../assets/crew_district/build.py). Keep entity and scope IDs stable when regenerating. Update collision and visible geometry together. Route a control through the owning system and read its result from the common simulation. Check the same reading from a second seat. A camera change must leave the system running. See [one complete example](HANDOFF.md#trace-a-change).

**An SDK update.** Keep the last working SDK installed. Compare the candidate package with the full project identity following the [SDK procedure](../README.md#test-a-new-engine-sdk). A public authoring SDK and a local development SDK have distinct contracts. A matching version label alone cannot make them interchangeable. Send the engine maintainer a small reproduction, the SDK ID, the game revision, expected and observed results and the failing context. Keep an Editor-only issue distinct from a player or export regression.

**A change to shipped inputs.** The public build checks the default cast against the reviewed [asset baseline](../tests/runtime-assets.json). Use `build/public-release/pixie-export/Release/Lumen.json` for a public build. For the managed workflow, configure the default Release preset first and run the following on the revision intended for transfer.

```powershell
python -B tools/check_handoff.py --product build/lumen/pixie-export/Release/Lumen.json --reference tests/runtime-assets.json --list
```

The report includes local Git changes as well as asset names. For an intentional change, review additions and omissions, then refresh just the names. Use the default cast and verify the diff before committing. The SDK's full product declaration stays local.

```powershell
$release = Get-Content -Raw build/lumen/pixie-export/Release/Lumen.json | ConvertFrom-Json
@{ assets = $release.assets } | ConvertTo-Json | Set-Content -Encoding utf8 tests/runtime-assets.json
git diff -- tests/runtime-assets.json
cmake -P tests/RuntimeAssets.cmake
```

Follow through with a clean checkout and the [package walkthrough](HANDOFF.md#walk-one-watch). If a change is visible only in the source checkout, compare the package contents with the declaration before changing rendering code.

## What stays outside this repository

- The [public player](HANDOFF.md#build-on-windows) gets its SDK from a GitHub release. Private development automation and test-bundle export require the separate [managed installation](HANDOFF.md#managed-development-and-export).
- Catgirls Studio, Catgirls Calibrator, the IRIS coordination data, the character workshop, VDR resource store and VAW installation are separate. The calibrator is an upstream tool. There is no direct calibrator-to-player data dependency here. Request the original rig workshop for a new outfit bake and use the [district build notes](../assets/crew_district/README.md#rebuild-the-room-assets). Using existing clothing requires only the prepared models.
- The NPC experiment directory is intentionally a selection. It contains the original source rig, four hair variants and one test-only long-hair rig. Raw experiments, private API information, account balances, personal settings and machine-local captures stay with the originating workspace.

## What you can reuse

The [MIT License](../LICENSE) covers all original Lumen material. This includes the code, tools, tests, the author's [2D prototype source](../third_party/weapons-lab/), game assets, models, rigs, animations, art, audio, scenes, blueprints, story and documentation. For example, you can reuse both a room generator and the original rooms it produces under MIT. Include the copyright and permission notice in copies or substantial portions of the work.

Third-party material keeps its own terms. Keep the [Inter font license](../fonts/inter-license.txt) and [nlohmann/json notice](../third_party/nlohmann-json/LICENSE.MIT) with those dependencies. When adding a resource, record the source, rights holder, terms and allowed distribution with it. Check the exported package as well as Git.

**Document ID:** LUMEN-DOCS-PROJECTS
**Lifecycle:** current
**Authority role:** non-normative
**Indexing:** include
