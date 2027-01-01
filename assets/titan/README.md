# Titan class: 3D model and drawings

Greybox of the Titan class, the ship described in
[Titan Class Design](../../gdd/WorldDocs/Titan%20Class%20Design.md). It is a layout
model: blocks, not final meshes. Units are metres, front is -X, the right flank is
+Y and up is +Z. Made with Blender 5.3.

## Federation exterior

Titan 2.8 wears graphite plating with red removable covers. The original hull
was stripped during modernization. Fifteen years of service left chipped edges
and rubbed coating. The most recent refit replaced much of that steel. Look for
a run of cooler, wider plates meeting older, worn stock on the port shoulder.
The patch locations are art direction for this model. They do not record damage
in the simulation. There are no badges, slogans or decorative stripes.

[The finish generator](../../tools/titan_finish.py) runs on the export copy.
Four charts in one 5120 × 3072 image give the decks and flanks separate wear
patterns. The repair groups and grain use a fixed seed. Fittings use a small
shared trim design with local UVs. Passive panels use unmarked graphite ceramic.
The colour maps are embedded in each GLB with scalar roughness and metallic values.
The Blender diagram and the Bridge keep their existing materials.

| [Ship](renders/gen2.8/finish/federation.png) | [Replacement plates](renders/gen2.8/finish/refit.png) | [Surface detail](renders/gen2.8/finish/service.png) | [Aft](renders/gen2.8/finish/aft.png) |
|---|---|---|---|
| ![Ship](renders/gen2.8/finish/federation.png) | ![Replacement plates](renders/gen2.8/finish/refit.png) | ![Surface detail](renders/gen2.8/finish/service.png) | ![Aft](renders/gen2.8/finish/aft.png) |

Run the following from the Lumen root after exporting the 2.8 model. The
[review script](source/render_finish.py) reads visible placements from the
game scene and renders the exported GLBs under studio lighting in Cycles.

```powershell
python -B tests/test_titan_finish.py
blender -b --factory-startup --python-exit-code 1 -P assets/titan/source/render_finish.py -- assets/titan/renders/gen2.8/finish
```

## Files

| Path | Content |
|---|---|
| `source/fuso_layout.py` | The layout: every block, position and density, the crew floors and the nodes. Plain Python, no Blender needed. |
| `source/networks.py` | Generations 2.6 and 2.7: the lines (power, hydraulics, coolant, reaction mass, fusion fuel, monoprop, air), the local power distributors, the airlocks, the rail and the pressure zones. Plain Python. |
| `source/build.py` | Builds the scene `Titan_Gen2` from the layout in Blender. The scene keeps that name through every 2.x version. |
| `source/coupler.py` | The standard docking coupler, used by `build.py`. Alone, it also checks, renders and exports it. |
| `source/cargo_port.py` | The cargo ring and its armored hatch, used by `build.py`. |
| `source/sensors.py` | The passive arrays and the lock directors with their shutters, used by `build.py`. |
| `source/armor.py` | The slots in the hull armor and its inner side, used by `build.py`. |
| `source/lights.py` | The exterior lights, used by `build.py`. |
| `source/draw_blueprints.py` | Draws the blueprints into `gdd/Autoria/Intermediates/blueprints/atual/`, or into `blueprints/proposta/` while a generation waits for the owner's approval. |
| `source/draw_networks.py` | The two sheets of generation 2.6, lines and nodes, and access and pressure. `draw_blueprints.py` runs it. |
| `source/draw_side_guns.py` | The sheet of generation 2.8, with the side guns and the radiators on top. `draw_blueprints.py` runs it. |
| `source/explode.py` | The exploded view, used by `build.py`. |
| `source/titan.blend` | The model, and the owner's working file. It also holds the scenes of the studies. |
| `renders/` | Views of the model, made by `build.py -- --render`, and `stats.json` with mass and pitch numbers. |
| `models/docking_coupler.glb` | The docking coupler alone, for any ship or station. Its animations play in this order: `Dock_Hatch_Open`, `Dock_Extend` and, for another ship, `Dock_Inner_Extend`. Each one is a straight move. |
| `studies/` | Design studies made against the layout of 2026-12-16. Each script still imports the `fuso_layout.py` beside it, except `study_retract.py`, `study_escape.py` and `study_growth.py`, which read the current one in `source/`. |

## Two generations

### Export to Lumen

The game exporter defaults to **2.8**. From the Lumen checkout, run these commands in PowerShell.

```powershell
./tools/export-titan.ps1 -StageOnly
./tools/export-titan.ps1
python -B tests/test_titan_scene.py -v
```

The first command checks the export in `build/titan-export-gen28/`. The second publishes changed assets,
the scene and generated headers. Rebuild the player and any standalone packages after publishing.
Use `-Generation Gen27` or `-Generation Gen25` for an older export. The versioned sources stay intact.
By default the ship of 2.8 is the one the game starts with: the model's `game_start` slider, without the big guns, which the game
installs by itself. `-Loadout Full` exports every weapon as drawn. Anything the model hides stays out of either export, and the
script checks how many PDCs, side guns and interceptors came out. `TitanWeaponBindings.hpp` says how many guns each mount has and
how many fit. A turret that misses some keeps its motors and its magazine, and only turns lighter.

What the game can install while it runs comes as parts of its own: `*-turret-outer-guns.glb`, with the two outer guns of each main
turret, and `side-guns-*.glb`, with everything that stands on the four side sets of a flank, once per loadout and doors included.
`src/LoadoutMenu.hpp` is the temporary menu that switches them, in the view from outside.
The 2.7 and 2.8 exports share a Blender script. It checks the generation tag and the upper radiator
meshes in the GLB against the selected layout before the game files are replaced.

The standalone layout scripts still default to 2.7. Set `TITAN_GEN` before running those scripts directly
to work on the current ship:

```powershell
$env:TITAN_GEN = '2.8'
```

`build.py -- --render` writes the renders and lists of 2.8 into `renders/gen2.8/`. To redraw 2.7 without touching the
current drawings, point `TITAN_DRAWINGS` at another folder.

## Regenerate

Change `source/fuso_layout.py`, then run from `source/`:

```powershell
python fuso_layout.py
python networks.py
python draw_blueprints.py
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --factory-startup --python build.py -- --render --save "$env:TEMP\titan_build.blend"
```

`fuso_layout.py` prints whether any block leaves the hull, overlaps another, or
leaves a crew room or a cell without a corridor, how far the top gun clears the hull, and
how many rounds fit. `networks.py` prints whether any line runs through a block or out of the hull, and
whether a node is reached by fewer than two routes.

The docking coupler has its own command. It stops with an error if a part is not
closed, if two parts touch anywhere in the docking sequence, if something sticks out
of the hull when the coupler is hidden, or if something blocks the passage:

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" -b --factory-startup --python-exit-code 1 --python coupler.py -- --render --glb
```

`build.py` never saves over `titan.blend`, because that file holds the owner's
edits. It saves a clean build where `--save` points. To bring a change into
`titan.blend`, run `build.py` inside Blender with `titan.blend` open: it rebuilds
only the scene `Titan_Gen2`.

## Controls in Blender

- **Timeline:** frame 0 shows the ship as built, frame 100 pulls it apart, and
  frame 200 puts it back.
- **Custom properties on `TITAN_GEN2`:**
  - `explode`, the same exploded view, driven by the timeline;
  - `crew_explode` pulls only the three levels of the crew district apart;
  - `shield_1` to `shield_5` close the shutter over each drive;
  - `interceptors` shows the interceptors in their hardpoints;
  - `dock_extend` opens the docking hatch and brings the coupler out;
  - `dock_inner` then slides the inner ring out, for another ship;
  - `cargo_front` and `cargo_back` open the cargo hatches and bring the rings out;
  - `lock_sensors` opens the shutters of the active lock directors;
  - `radiators` slides the radiator fins out, underneath;
  - `lights_nav` and `lights_white` turn the navigation lights and the white lamps on and off;
  - `blackout` turns every light off, whatever those two say;
  - `networks` shows the lines, the nodes and the rail;
  - `pressure` shows the pressure zones: green with air by default, amber empty until
    someone needs it, grey never filled;
  - `top_gun_extend` brings the top gun forward and up out of its pit and channel, and
    only then does `top_gun_traverse` turn it, up to 30° to each side;
  - `pdc_extend` opens every PDC's doors, raises its lift and stands its gun up, and
    `pdc_aim` swings them all on their gimbals while they are out;
  - generation 2.7: `rear_gun_extend` and `rear_gun_traverse` do the same for the rear gun, which
    looks back over the drives;
  - generation 2.8: `side_extend` brings the side guns out, `side_turn` turns their turntables, `side_spin` turns the
    weapons of 2 and of 1 on their own rings, and `side_loadout` chooses what stands on every set: 0 as drawn, 3 a weapon
    of 3, 2 one of 2 and one of 1, 1 three of 1. `radiators` also opens the ones on top;
  - `game_start` shows the ship as the game starts: no top gun or rear gun, a plain plate over each
    of their openings, and the interceptor hardpoints empty.
- **Slots (generation 2.7):** every weapon position has an empty `Slot_...` in `G2_Slots`, with
  `module_type` (its kind) and `slot_start` (closed, open, occupied or undecided). The list itself is
  `hardpoints()` in `source/fuso_layout.py`, and `build.py -- --render` writes it to `renders/slots.json`.
- The position, rotation and scale of `TITAN_GEN2` are locked.

## History

Each approved generation is a Git tag. Older approved drawings also stay in
`gdd/Autoria/Intermediates/blueprints/historico/`.
