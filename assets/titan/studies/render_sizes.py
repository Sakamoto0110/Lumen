"""Renders renders/titan_sizes.png: the ship at several sizes, seen from above, next to a 200 m destroyer.
Run it inside Blender after build_titan.py. It works in a temporary scene and removes it at the end."""
import math, os
import bpy

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "renders", "titan_sizes.png")
SIZES = ((1, "3 km  (x1): destróier não cabe"),
         (1.56, "4,7 km  (x1,56): passa na porta com 10 m de folga de cada lado"),
         (2, "6 km  (x2): passa com 41 m de folga de cada lado"),
         (3, "9 km  (x3): cabem dois na mesma porta, um atrás do outro"))

win = bpy.context.window_manager.windows[0]
sc = bpy.data.scenes["Titan"]; r = bpy.data.objects["TITAN"]
keep = (r["ship_scale"], r["open_hull"])
r["ship_scale"] = 1.0; r["open_hull"] = 0.0; r.update_tag(); bpy.context.view_layer.update()

tmp = bpy.data.scenes.new("tmp_compare"); made = []
src = bpy.data.collections.new("tmp_ship")
for c in list(bpy.data.collections["Titan"].children):
    if c.name not in ("Titan_Preview", "Titan_Reference", "Titan_Growth"): src.children.link(c)
tmp.world = sc.world; tmp.view_settings.view_transform = 'Standard'; tmp.render.engine = sc.render.engine
tmp.render.resolution_x, tmp.render.resolution_y = 1920, 1080
tmp.render.image_settings.file_format = 'PNG'
tm = bpy.data.materials.new("tmp_text")
if tm.node_tree is None: tm.use_nodes = True
b = next(n for n in tm.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
b.inputs['Base Color'].default_value = (0, 0, 0, 1)
b.inputs['Emission Color'].default_value = (1, 1, 1, 1); b.inputs['Emission Strength'].default_value = 1


def obj(data):
    o = bpy.data.objects.new("tmp", data); tmp.collection.objects.link(o); made.append(o)
    return o


def text(t, x, y, size=190):
    c = bpy.data.curves.new("tmp_text", 'FONT'); c.body = t; c.size = size; c.materials.append(tm)
    obj(c).location = (x, y, 900)


y = 0
for k, label in SIZES:
    h = 352 * k; y -= h / 2
    e = obj(None); e.instance_type = 'COLLECTION'; e.instance_collection = src
    e.scale = (k, k, k); e.location = (1500 * k, y, 0)
    y -= h / 2 + 60 * k; text(label, 0, y - 200); y -= 520
obj(bpy.data.objects["Ref_Destroyer_200m_Exit"].data).location = (4500, -150, 800)
text("destróier, 200 m", 4700, -215)
cd = bpy.data.cameras.new("tmp_cam"); cd.type = 'ORTHO'; cd.ortho_scale = 9700; cd.clip_end = 20000
cam = obj(cd); cam.location = (4560, y / 2 + 120, 5000); tmp.camera = cam
for rot, en in (((35, 0, -30), 2.6), ((60, 0, 150), 1.2)):
    l = bpy.data.lights.new("tmp_sun", 'SUN'); l.energy = en; l.use_shadow = False
    obj(l).rotation_euler = [math.radians(a) for a in rot]
tmp.render.filepath = OUT
bpy.ops.render.render(write_still=True, scene=tmp.name)

datas = [(type(o.data).__name__, o.data) for o in made if o.data and o.data.name.startswith("tmp")]
for o in list(made): bpy.data.objects.remove(o, do_unlink=True)
bpy.data.scenes.remove(tmp); bpy.data.collections.remove(src); bpy.data.materials.remove(tm)
for kind, x in datas:
    {'TextCurve': bpy.data.curves, 'Camera': bpy.data.cameras, 'SunLight': bpy.data.lights}[kind].remove(x)
win.scene = sc
r["ship_scale"], r["open_hull"] = keep; r.update_tag(); bpy.context.view_layer.update()
print("ok", OUT, keep)
