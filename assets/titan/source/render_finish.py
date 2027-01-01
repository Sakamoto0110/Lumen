"""Render the exported Titan and its visible attachments from main.scene in Blender.

blender -b --factory-startup -P assets/titan/source/render_finish.py -- OUTPUT_DIR [VIEW ...]
"""

import json
import sys
from pathlib import Path

import bpy
from mathutils import Vector

PROJECT = Path(__file__).resolve().parents[3]
# Target and direction from target to eye, in Blender coordinates, then frame width in metres.
VIEWS = {
    "federation": ((200, 0, 0), (-0.93, -1, 0.57), 9830),
    "refit": ((-1300, -445, 320), (-0.52, -1, 1.35), 2220),
    "service": ((1130, -915, 30), (0.60, -1, 0.42), 1450),
    "aft": ((3470, -380, 30), (0.94, -1, 0.65), 3850),
}


def load_ship(scene):
    # This is a review of the shipping UVs and baked materials, not the diagram.
    data = json.loads((PROJECT / "scenes/main.scene").read_text(encoding="utf-8"))
    for entity in data["entities"]:
        model = entity["components"].get("StaticModel3D")
        if entity.get("sceneScope") != "5350414345000001" or not model or not model["visible"]:
            continue
        if any(model["rotation" + dim] or model["scale" + dim] != 1 for dim in "XYZ"):
            raise ValueError("Check placement of " + entity["name"] + " before reviewing this scene")
        before = set(scene.objects)
        bpy.ops.import_scene.gltf(filepath=str(PROJECT / model["model"]))
        imported = set(scene.objects) - before
        for obj in imported:
            if obj.parent not in imported:
                obj.location += Vector((model["x"], -model["z"], model["y"]))


def studio(scene):
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 12
    scene.cycles.max_bounces = 2
    scene.cycles.use_denoising = True
    scene.cycles.use_adaptive_sampling = True
    prefs = bpy.context.preferences.addons["cycles"].preferences
    if "OPTIX" in {entry[0] for entry in prefs.get_device_types(bpy.context)}:
        prefs.compute_device_type = "OPTIX"
        prefs.refresh_devices()
        for device in prefs.devices:
            device.use = device.type == "OPTIX"
        if any(d.use for d in prefs.devices):
            scene.cycles.device = "GPU"
    scene.render.resolution_x, scene.render.resolution_y = 2400, 1350
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGB"
    scene.view_settings.view_transform = "AgX"
    scene.view_settings.look = "AgX - Medium High Contrast"
    world = bpy.data.worlds.new("Studio")
    scene.world = world
    if world.node_tree is None:
        world.use_nodes = True
    nodes, link = world.node_tree.nodes, world.node_tree.links.new
    background = nodes.get("Background")
    light = nodes.new("ShaderNodeLightPath")
    mix = nodes.new("ShaderNodeMixRGB")
    mix.inputs[1].default_value = (0.065, 0.08, 0.10, 1)
    mix.inputs[2].default_value = (0.008, 0.013, 0.024, 1)
    link(light.outputs["Is Camera Ray"], mix.inputs[0])
    link(mix.outputs[0], background.inputs[0])
    for name, direction, strength, rgb in (
        ("Key", (-1, -0.47, 0.48), 2.1, (1, 0.89, 0.75)),
        ("Rim", (0.25, 1, 0.13), 3.1, (0.57, 0.73, 1.0)),
        ("Bounce", (0.75, -0.4, -0.38), 0.52, (0.65, 0.77, 1)),
    ):
        sun = bpy.data.lights.new(name, "SUN")
        sun.energy, sun.color, sun.angle = strength, rgb, 0.12
        obj = bpy.data.objects.new(name, sun)
        scene.collection.objects.link(obj)
        obj.rotation_euler = Vector(direction).to_track_quat("Z", "Y").to_euler()
    camera = bpy.data.cameras.new("Review")
    scene.camera = bpy.data.objects.new("Review", camera)
    scene.collection.objects.link(scene.camera)
    camera.type, camera.clip_start, camera.clip_end = "ORTHO", 1, 60000


if __name__ == "__main__":
    output, *views = sys.argv[sys.argv.index("--")+1:]
    Path(output).mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    load_ship(scene)
    studio(scene)
    for view in views or VIEWS:
        centre, direction, width = VIEWS[view]
        camera = scene.camera
        camera.location = Vector(centre) + Vector(direction).normalized() * 22000
        camera.rotation_euler = Vector(direction).to_track_quat("Z", "Y").to_euler()
        camera.data.ortho_scale = width
        scene.render.filepath = str(Path(output) / (view + ".png"))
        bpy.ops.render.render(write_still=True)
