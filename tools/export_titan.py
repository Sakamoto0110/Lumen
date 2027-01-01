"""Export the assembled Titan and the two independently movable turret parts."""

import json
import math
import re
import runpy
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from temporary_hull import dress, height
from titan_scene import stage_main_scene


def gltf_position(point):
    return (point.x, point.z, -point.y)


def export_glb(path, selection_only=False):
    bpy.ops.export_scene.gltf(
        filepath=str(path),
        export_format="GLB",
        use_selection=selection_only,
        use_active_scene=True,  # titan.blend also holds the study scenes
        export_yup=True,
        export_extras=True,
        export_animations=False,
        export_cameras=False,
        export_lights=False,
        export_draco_mesh_compression_enable=False,
    )


def reject_flat_triangles(scene):
    """PixieEngine refuses the whole GLB when one triangle has no height."""
    flat = []
    for obj in scene.objects:
        if obj.type == "MESH":
            obj.data.calc_loop_triangles()
            vertices = obj.data.vertices
            if any(height([vertices[i].co for i in triangle.vertices]) < 1e-4 for triangle in obj.data.loop_triangles):
                flat.append(obj.name)
    if flat:
        raise ValueError("Meshes with flat triangles: " + ", ".join(sorted(flat)))


def export_moving_part(path, objects, pivot, joint):
    """Exports one moving part around its own pivot, in the rest pose. joint describes it for the game (glTF axes)."""
    bpy.ops.object.select_all(action="DESELECT")
    relative = Matrix.Translation(-pivot)
    for obj in objects:
        pose = obj.matrix_world.copy()
        obj.animation_data_clear()
        obj.parent = None
        obj.delta_location = (0, 0, 0)
        obj.matrix_world = relative @ pose
        obj.hide_viewport = False
        obj.hide_set(False)
        obj.select_set(True)
        for key, value in joint.items():
            obj[key] = value
    bpy.context.view_layer.update()
    export_glb(path, selection_only=True)
    for obj in objects:
        bpy.data.objects.remove(obj, do_unlink=True)


def placement(identifier, name, model, position):
    return {
        "id": identifier,
        "name": name,
        "components": {
            "StaticModel3D": {
                "v": 1,
                "model": "models/" + model,
                "visible": True,
                **dict(zip(("x", "y", "z"), position)),
                "rotationX": 0.0,
                "rotationY": 0.0,
                "rotationZ": 0.0,
                "scaleX": 1.0,
                "scaleY": 1.0,
                "scaleZ": 1.0,
                "buttonRound": "",
                "buttonSquare": "",
                "buttonRect": "",
                "slotOverrides": "",
            }
        },
    }


def interpolate_load(spec, nominal_elevation, field, guns=3):
    loads = [row for row in spec["loads"] if row["guns"] == guns]
    for left, right in zip(loads, loads[1:]):
        if left["elevation"] <= nominal_elevation <= right["elevation"]:
            fraction = (nominal_elevation - left["elevation"]) / (right["elevation"] - left["elevation"])
            return left[field] + (right[field] - left[field]) * fraction
    raise ValueError("The authored barrel elevation is outside the turret study")


def turret_figures(spec, nominal):
    """The study's figures for a turret with all three guns, and what one gun weighs and adds to its inertia."""
    inertia = {guns: interpolate_load(spec, nominal, "inertia", guns) for guns in (1, 3)}
    return {
        "kTurretReduction": spec["reduction"],
        "kTraverseMassKg": interpolate_load(spec, nominal, "rotating_kt") * 1e6,
        "kTraverseInertia": inertia[3],
        "kTraversePowerWatts": interpolate_load(spec, nominal, "peak_power_W"),
        "kTraverseTorque": interpolate_load(spec, nominal, "torque_total"),
        "kGunMassKg": spec["mass_kt"]["gun_each"] * 1e6,
        "kGunTraverseInertia": (inertia[3] - inertia[1]) / 2,
    }


# The four weapons the game can select, in order. Starboard is the right flank (-Z in glTF). The mass study only covers the main turrets.
WEAPONS = (
    {"id": "main_starboard", "name": "Main Starboard", "file": "starboard-turret", "body": "Main_Turret_R", "barrels": [f"Main_Turret_Barrel_R_{i}" for i in (1, 2, 3)],
     "entities": ("7dcab1e710525ed0", "6470c90b6fed44be"), "titles": ("Starboard turret traverse", "Starboard turret elevation")},
    {"id": "main_port", "name": "Main Port", "file": "port-turret", "body": "Main_Turret_L", "barrels": [f"Main_Turret_Barrel_L_{i}" for i in (1, 2, 3)],
     "entities": ("2b7f0c5e91d3a846", "c4e81a6d37f052b9"), "titles": ("Port turret traverse", "Port turret elevation")},
    {"id": "front_starboard", "name": "Front Starboard", "file": "front-starboard-gun", "body": "Front_Gun_R", "barrels": ["Front_Gun_Barrel_R"],
     "entities": ("5a90d7c2e6184f3b", "e13b68f47a0c95d2"), "titles": ("Front starboard gun traverse", "Front starboard gun elevation")},
    {"id": "front_port", "name": "Front Port", "file": "front-port-gun", "body": "Front_Gun_L", "barrels": ["Front_Gun_Barrel_L"],
     "entities": ("98c5f1307be2a64d", "3f6ad20b85c97e14"), "titles": ("Front port gun traverse", "Front port gun elevation")},
)


def find(scene, name):
    """The object with this name, which Blender may have numbered because other scenes use it too."""
    match, = (obj for obj in scene.objects if re.fullmatch(re.escape(name) + r"(?:\.\d+)?", obj.name))
    return match


def gltf_axis(vector):
    cleaned = Vector([round(value, 5) for value in gltf_position(vector.normalized())])  # drops the noise of the stored rotations
    return tuple(round(value, 6) + 0.0 for value in cleaned.normalized())


def mark_ship_parts(scene, root, layout):
    """Names every part that the game may move or switch later, and the places of the external cameras. Axes are local to each node, in glTF."""
    joints = (
        (r"(Radiator_(?:[A-Za-z]+_)*[RL]_\d+)", (0, 1, 0)),
        (r"(Docking_Outer_Ring|Docking_Inner_Ring)", (0, 1, 0)), (r"(Docking_Hatch_A)", (1, 0, 0)), (r"(Docking_Hatch_B)", (-1, 0, 0)),
        (r"(Cargo_Port_\w+_Ring)", (0, 1, 0)), (r"(Cargo_Port_\w+_Hatch_A)", (1, 0, 0)), (r"(Cargo_Port_\w+_Hatch_B)", (-1, 0, 0)),
        (r"(Lock_\w+_Shutter_A)", (1, 0, 0)), (r"(Lock_\w+_Shutter_B)", (-1, 0, 0)),
    )
    for obj in scene.objects:
        for pattern, axis in joints:
            if match := re.fullmatch(pattern + r"(?:\.\d+)?", obj.name):
                obj["pixie_role"], obj["pixie_id"], obj["joint"], obj["axis"] = "sim_joint", match[1].lower(), "slide", axis
        if match := re.fullmatch(r"Shutter_(\d)_(\d)(?:\.\d+)?", obj.name):  # slats on a curved rail, so they have no single axis
            obj["pixie_role"], obj["pixie_id"], obj["group"] = "ship_part", f"drive_shield_{match[1]}_slat_{match[2]}", f"drive_shield_{match[1]}"
        elif match := re.fullmatch(r"Lights_(\w+?)(_Glow)?(?:\.\d+)?", obj.name):
            obj["pixie_role"], obj["pixie_id"], obj["group"] = "ship_light", "lights_" + (match[1] + (match[2] or "")).lower(), "lights_white" if match[1] == "White" else "lights_nav"

    stations = layout["stations"]()
    places = [("nose", (-5000, 0, 0), (-1, 0, 0))]
    for name, x in (("front", -3600), ("citadel", -200), ("back", 2050), ("drives", 3520)):
        width = layout["at"](stations, x)[0] + 12
        places += [(f"{name}_starboard", (x, width, 0), (0, 1, 0)), (f"{name}_port", (x, -width, 0), (0, -1, 0))]
    for name, position, outwards in places:
        marker = bpy.data.objects.new("External_Camera_" + name.title(), None)
        scene.collection.objects.link(marker)
        marker.parent = root
        marker.matrix_world = Matrix.Translation(position) @ Vector(outwards).to_track_quat("Y", "Z").to_matrix().to_4x4()  # Blender +Y becomes -Z in the GLB, where a camera looks
        marker["pixie_role"], marker["pixie_id"] = "external_camera", "external_camera_" + name


def weapon_header(weapons):
    """Fills titan::WeaponBinding, which the runtime defines in src/WeaponBinding.hpp."""
    def triple(values):
        return "{" + ", ".join(f"{value:.12g}" if value % 1 else f"{value:.1f}" for value in values) + "}"

    rows = "\n".join(
        f'    {{"{w["id"]}", "{w["name"]}",\n     "models/{w["file"]}-traverse.glb", "models/{w["file"]}-elevation.glb",\n'
        f'     {triple(w["traverse_axis"])}, {triple(w["elevation_axis"])}, {w["nominal"]:.12g}, {len(w["barrels"])}, {w.get("most", len(w["barrels"]))}, "{w.get("outer", "")}"}},'
        for w in weapons)
    return f"""#pragma once

#include "WeaponBinding.hpp"

// Generated by tools/export_titan.py from the assembled Titan, in the order of the weapon selector.
// Positive traverse turns around the outward axis; positive elevation raises the guns away from the hull.
namespace titan_asset {{
inline constexpr std::array<titan::WeaponBinding, {len(weapons)}> kWeaponBindings{{{{
{rows}
}}}};
}}
"""


def main():
    stage, layout_path, turret_study = (Path(value) for value in sys.argv[-3:])
    stage.mkdir(parents=True, exist_ok=True)
    scene = bpy.data.scenes["Titan_Gen2"]
    bpy.context.window.scene = scene
    scene.frame_set(0)
    root = scene.objects["TITAN_GEN2"]
    # The game starts with the ship as it flies: assembled, with its ports, sensor shutters and radiators stowed.
    for prop in ("explode", "crew_explode", "dock_extend", "dock_inner", "cargo_front", "cargo_back", "lock_sensors", "radiators"):
        if prop in root:
            root[prop] = 0.0
    root.update_tag()
    bpy.context.view_layer.update()
    layout = runpy.run_path(str(layout_path))

    dress(scene)
    reject_flat_triangles(scene)
    for obj in scene.objects:
        if obj.get("pixie_role") == "socket":
            obj["pixie_role"] = "ship_hardpoint"

    entities = [placement("151d83d3204b71b5", "Titan Gen2", "titan-gen2-current.glb", (0, 0, 0))]
    weapons = []
    for weapon in WEAPONS:
        body = find(scene, weapon["body"])
        barrels = [find(scene, name) for name in weapon["barrels"]]
        middle = barrels[len(barrels) // 2]
        outwards = (body.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized()
        direction = (middle.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized()
        traverse_pivot = body.matrix_world.translation.copy()
        elevation_pivot = middle.matrix_world.translation.copy()
        weapon = dict(weapon, traverse_axis=gltf_axis(outwards), elevation_axis=gltf_axis(direction.cross(outwards)),
                      nominal=math.degrees(math.asin(direction.dot(outwards))))
        weapons.append(weapon)

        mount = bpy.data.objects.new("Mount_" + weapon["name"].replace(" ", "_"), None)  # stays on the hull, where the weapon turns
        scene.collection.objects.link(mount)
        mount.parent = root
        mount.matrix_world = Matrix.Translation(traverse_pivot)
        mount["pixie_role"], mount["pixie_id"] = "ship_hardpoint", weapon["id"] + "_mount"
        mount["axis"] = weapon["traverse_axis"]

        for part, objects, pivot, entity, title in (("traverse", [body], traverse_pivot, 0, 0), ("elevation", barrels, elevation_pivot, 1, 1)):
            file = f'{weapon["file"]}-{part}.glb'
            export_moving_part(stage / file, objects, pivot, {
                "pixie_role": "sim_joint", "pixie_id": f'{weapon["id"]}_{part}', "joint": "hinge", "axis": weapon[part + "_axis"]})
            entities.append(placement(weapon["entities"][entity], weapon["titles"][title], file, gltf_position(pivot)))

    mark_ship_parts(scene, root, layout)
    bpy.context.view_layer.update()
    export_glb(stage / "titan-gen2-current.glb")

    stage_main_scene(stage, entities)
    (stage / "TitanWeaponBindings.hpp").write_text(weapon_header(weapons), encoding="utf-8")

    pitch = layout["pitch"](layout["mass"](), layout["THRUST"])
    spec = json.loads(turret_study.read_text(encoding="utf-8"))
    nominal_elevation = weapons[0]["nominal"]
    figures = {
        "kShipCenterX": pitch["com"],
        "kShipPitchAcceleration": pitch["alpha"],
        "kNominalElevationDegrees": nominal_elevation,
        **turret_figures(spec, nominal_elevation),
    }
    declarations = "\n".join(f"inline constexpr double {key} = {value:.12g};" for key, value in figures.items())
    (stage / "TitanAssetData.hpp").write_text(
        "#pragma once\n\n// Generated from the assembled Titan and the provisional mass studies.\n"
        "namespace titan_asset {\n" + declarations + "\n}\n", encoding="utf-8")
    print("TITAN_EXPORT " + json.dumps({"weapons": [weapon["id"] for weapon in weapons], **figures}))


if __name__ == "__main__":
    main()
