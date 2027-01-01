"""Builds the console bench for the game from CDC_Console_Bench.blend, without changing that file.

It adds three screens, the weapon selectors, more free sockets and the annunciators, and takes out the test buttons, so every socket is
empty. Sockets, screens and annunciators share one convention: origin in the middle, +Y out of the panel and +X to the operator's right
(glTF axes). tools/export-cdc.ps1 runs it:
    blender -b CDC_Console_Bench.blend --python build_runtime_bench.py -- OUTPUT.glb [PREVIEW_FOLDER]
"""
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

UP = Vector((0, .8944, .4472))             # along the control panels, away from the operator
SCREEN = Vector((0, -.958, .287)).normalized()      # out of the upright panels
SCREEN_UP = Vector((0, .287, .958)).normalized()
RIGHT = Vector((1, 0, 0))
OBJ = bpy.data.objects
ROOT = OBJ["CDC_Console_Bench"]


def material(name, colour, emission=0.0, roughness=.35):
    m = bpy.data.materials.new(name)
    if m.node_tree is None: m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    for k, v in (("Base Color", (*colour, 1)), ("Roughness", roughness), ("Emission Color", (*colour, 1)), ("Emission Strength", emission)): b.inputs[k].default_value = v
    return m


def world(o):
    """Place in the scene without waiting for an update: nothing here is animated, rotated parents included."""
    return (world(o.parent) @ o.matrix_parent_inverse if o.parent else Matrix.Identity(4)) @ o.matrix_basis


def socket(source, name, right, up, use):
    """A free socket: a copy of an existing one, moved across and along its panel."""
    old = OBJ[source]; outline = next(c for c in old.children if c.name.endswith(".Outline")); new = old.copy(); new.name = name; ROOT.users_collection[0].objects.link(new)
    new.parent = old.parent; new.matrix_parent_inverse = old.matrix_parent_inverse.copy(); m = world(old); m.translation += RIGHT * right + UP * up
    new.matrix_basis = (world(old.parent) @ old.matrix_parent_inverse).inverted() @ m
    new["pixie_id"] = name.lower(); new["suggested_use"] = use
    ring = outline.copy(); ring.name = name + ".Outline"; ROOT.users_collection[0].objects.link(ring); ring.parent = new; return new


def upright(x, y, z):
    """Frame on the upright panels: local +Z out of the panel, so +Y in the GLB."""
    m = Matrix((RIGHT, SCREEN_UP, SCREEN)).transposed().to_4x4(); m.translation = (x, y, z); return m


def plate(name, w, h, place, mat, depth=0.0, inset=0.0):
    """A flat face, or a low box when depth is given, with UV 0..1 over the front: u to the right, v = 0 at the top in the GLB."""
    a, b = w / 2, h / 2; front = [(-a + inset, -b + inset, depth), (a - inset, -b + inset, depth), (a - inset, b - inset, depth), (-a + inset, b - inset, depth)]; verts, faces = list(front), [(0, 1, 2, 3)]
    if depth: verts += [(-a, -b, 0), (a, -b, 0), (a, b, 0), (-a, b, 0)]; faces += [(4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2), (7, 4, 0, 3)]
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces); uv = me.uv_layers.new(name="UVMap")
    for p in me.polygons:
        for i, c in zip(p.loop_indices, ((0, 0), (1, 0), (1, 1), (0, 1))): uv.data[i].uv = c if p.index == 0 else (.5, .5)
    me.materials.append(mat); o = bpy.data.objects.new(name, me); ROOT.users_collection[0].objects.link(o); o.parent = ROOT; o.matrix_basis = world(ROOT).inverted() @ place; return o


def recess(x0, x1):
    """Finds the opening of a screen in the bezel between x0 and x1, by looking into it: limits in x and along the panel, and the depth of its floor."""
    dg = bpy.context.evaluated_depsgraph_get(); base = Vector((0, .08, .92)); hits = []
    for i in range(int((x1 - x0) / .004) + 1):
        for j in range(60, 160):
            x, s = x0 + i * .004, j * .004; p = base + RIGHT * x + SCREEN_UP * s; ok, q, *_ = bpy.context.scene.ray_cast(dg, p + SCREEN * .3, -SCREEN, distance=.6)
            if ok and (p - q).dot(SCREEN) > .012: hits.append((x, s, (p - q).dot(SCREEN)))
    floor = sorted(h[2] for h in hits)[len(hits) // 2]; flat = [h for h in hits if abs(h[2] - floor) < .004]
    return min(h[0] for h in flat), max(h[0] for h in flat), min(h[1] for h in flat), max(h[1] for h in flat), floor


bpy.context.view_layer.update()
for o in [o for o in OBJ if o.name.endswith((".Base", ".Cap"))]: OBJ.remove(o, do_unlink=True)      # test buttons; the game installs its own

# sockets: the eleven old ones keep their names and places
for i in range(4): socket("SLOT_SQR_C_01", "SLOT_SQR_WEAPON_%02d" % (i + 1), .019 + (i - 1.5) * .031, .052, "select_weapon_%d" % (i + 1))
for name, right, up, use in (("SLOT_RECT_R_02", -.040, .052, "external_view"), ("SLOT_RECT_R_03", .034, .052, "acknowledge"), ("SLOT_RECT_R_04", -.040, -.052, "next_screen"), ("SLOT_RECT_R_05", .034, -.052, "blackout")): socket("SLOT_RECT_R_01", name, right, up, use)
for source, name, right, up in (("SLOT_RND_C_01", "SLOT_RND_C_02", 0, -.052), ("SLOT_SQR_C_01", "SLOT_SQR_C_02", 0, -.052), ("SLOT_RECT_C_01", "SLOT_RECT_C_02", 0, -.052), ("SLOT_RND_L_01", "SLOT_RND_L_03", 0, .031), ("SLOT_SQR_L_01", "SLOT_SQR_L_03", 0, .031)): socket(source, name, right, up, "free")

# screens: two in the recesses of the bezel, one on the middle annunciator panel
for side, x0, x1 in (("Left", -.6, -.005), ("Right", .005, .6)):
    a, b, c, d, deep = recess(x0, x1); m = Vector((0, .08, .92)) + RIGHT * (a + b) / 2 + SCREEN_UP * (c + d) / 2 - SCREEN * (deep - .004)
    o = plate("Display_" + side, b - a + .002, d - c + .002, upright(*m), material("Display_" + side, (.010, .014, .018), .0)); o["pixie_role"], o["pixie_id"] = "display", "display_" + side.lower(); print("SCREEN", o.name, "%.3f x %.3f m, %.1f mm deep" % (b - a, d - c, deep * 1000))
mid = Vector((0, .110, 1.055)); frame = material("Display_Frame", (.02, .022, .025), 0, .5); plate("Display_Center_Frame", .372, .192, upright(*(mid + SCREEN * .0005)), frame, .006, .004)
o = plate("Display_Center", .348, .168, upright(*(mid + SCREEN * .0085)), material("Display_Center", (.010, .014, .018), 0)); o["pixie_role"], o["pixie_id"] = "display", "display_center"

# annunciators: each lamp has its own mesh and material, dark until the game lights it
OFF = dict(normal=(.10, .13, .11), warning=(.16, .10, .02), critical=(.16, .03, .02))
for panel, x, lamps in (("L", -.403, (("READY", "normal"), ("WARNING", "warning"), ("FAULT", "critical"))), ("R", .403, (("SENSORS", "normal"), ("RADIATORS", "normal"), ("DRIVE_SHIELDS", "normal")))):
    for i, (name, level) in enumerate(lamps):
        c = Vector((x, .110, 1.055)) + RIGHT * (i - 1) * .112 + SCREEN_UP * .060 + SCREEN * .0005; plate("Annunciator_%s_Bezel" % name.title(), .092, .034, upright(*c), frame, .005, .003)
        o = plate("Annunciator_" + name.title(), .078, .022, upright(*(c + SCREEN * .005)), material("Annunciator_" + name.title(), OFF[level], .05), .003, .002)
        o["pixie_role"], o["pixie_id"], o["level"] = "annunciator", "annunciator_" + name.lower(), level
        if panel == "R": o["reserved"] = True

args = sys.argv[sys.argv.index("--") + 1:]; here = os.path.dirname(bpy.data.filepath)
for name in ("CDC_BaseColor", "CDC_Normal", "CDC_ORM"): i = bpy.data.images[name]; i.filepath = os.path.join(here, "textures_2k", name + ".png"); i.reload()      # the game uses the 2K set
bpy.context.view_layer.update()
for o in OBJ: o.select_set(False)
keep = [ROOT, *ROOT.children_recursive]
for o in keep: o.hide_set(False); o.hide_viewport = False; o.select_set(True)
for o in keep:                                             # the engine refuses a whole GLB for one triangle without height
    if o.type != 'MESH': continue
    bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces)
    flat = [f for f in bm.faces if 2 * f.calc_area() / max(e.calc_length() for e in f.edges) < 1e-6]
    if flat: print("CLEANED", o.name, len(flat)); bmesh.ops.delete(bm, geom=flat, context='FACES_ONLY'); bm.to_mesh(o.data)
    bm.free()
ids = [o["pixie_id"] for o in keep if "pixie_id" in o]; assert len(ids) == len(set(ids)), "repeated pixie_id"
bpy.ops.export_scene.gltf(filepath=args[0], export_format='GLB', use_selection=True, export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False, export_image_format='JPEG', export_jpeg_quality=85, export_draco_mesh_compression_enable=False)
print("BENCH sockets", sum(o.get("pixie_role") == "socket" for o in keep), "| screens", sum(o.get("pixie_role") == "display" for o in keep), "| annunciators", sum(o.get("pixie_role") == "annunciator" for o in keep))
if len(args) > 1:
    sc = bpy.context.scene; sc.render.engine = 'BLENDER_EEVEE'; sc.render.resolution_x, sc.render.resolution_y = 1300, 1000; cam = bpy.data.objects.new("Preview", bpy.data.cameras.new("Preview")); sc.collection.objects.link(cam); sc.camera = cam
    for o in keep:
        if o.get("pixie_role") in ("display", "annunciator"): n = next(q for q in o.data.materials[0].node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); n.inputs["Emission Color"].default_value = dict(normal=(.5, 1, .6, 1), warning=(1, .55, .05, 1), critical=(1, .08, .04, 1)).get(o.get("level"), (.12, .35, .45, 1)); n.inputs["Emission Strength"].default_value = 1.2 if "level" in o else .5
    for name, p, t, lens in (("bench_front", (0, -2.5, 1.5), (0, 0, .98), 42), ("bench_operator", (0, -.80, 1.42), (0, .06, 1.03), 24)):
        p, t = Vector(p), Vector(t); cam.data.lens = lens; cam.matrix_world = Matrix.Translation(p) @ (t - p).to_track_quat('-Z', 'Y').to_matrix().to_4x4(); sc.render.filepath = os.path.join(args[1], name + ".png"); bpy.ops.render.render(write_still=True)
