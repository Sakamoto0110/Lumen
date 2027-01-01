"""Exports the weapon cameras alone, as a fixture for the runtime's loader: the camera empties, the chain of nodes above each one, and a
1 m reference cube, because the engine refuses a GLB without geometry. The ship's model is not changed.
    blender -b TITAN.blend --python export_camera_fixture.py -- OUTPUT.glb
The big guns are exported extended and not turned, as the sliders on TITAN_GEN2 stand in the file.
"""
import sys

import bmesh
import bpy

out = sys.argv[sys.argv.index("--") + 1]
bpy.context.view_layer.update()
root = bpy.data.objects["TITAN_GEN2"]
for k in ("top_gun_extend", "rear_gun_extend"): root[k] = 1.0
for k in ("top_gun_traverse", "rear_gun_traverse", "game_start", "explode"): root[k] = 0.0
root.update_tag(); bpy.context.view_layer.update()
cams = [o for o in bpy.data.objects if o.get("pixie_role") == "camera"]
keep = set()
for o in cams:
    p = o
    while p: keep.add(p); p = p.parent
bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0); me = bpy.data.meshes.new("Fixture_Reference"); bm.to_mesh(me); bm.free()
ref = bpy.data.objects.new("Fixture_Reference", me); bpy.context.scene.collection.objects.link(ref); ref["note"] = "1 m reference cube at the origin, only so the engine accepts the file"
keep.add(ref)
for o in bpy.data.objects: o.select_set(o in keep)
bpy.ops.export_scene.gltf(filepath=out, export_format='GLB', use_selection=True, export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False)
print("FIXTURE cameras", len(cams), "| nodes", len(keep))
