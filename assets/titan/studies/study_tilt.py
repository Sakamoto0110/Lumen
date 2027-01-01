"""STUDY ONLY, not a decision: the main turret with its base tilted towards the front of the ship.

Builds two scenes from the parts of build_turret.py and the hull of fuso_layout.py, and changes neither:
  Tilt_Study_Compare   the same turret at 0, 15 and 25 degrees, guns straight out of the flank
  Tilt_Study_Ship      both turrets at 25 degrees on the 10 km hull
Headless:  blender -b --factory-startup --python study_tilt.py -- --study
"""
import importlib.util, math, os, sys
import bpy, bmesh
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__)); TILTS = (0, 15, 25); SHIP_TILT = 25; FLANGE = 270.0
RENDER = "--study" in sys.argv
if "Titan_Turret" not in bpy.data.scenes:
    p = os.path.join(HERE, "build_turret.py"); exec(compile(open(p, encoding="utf-8").read(), p, "exec"), {"__name__": "turret", "__file__": p})
SRC = bpy.data.objects["TURRET"]; TC = bpy.data.collections["Titan_Turret"]
skip = {"Turret_Preview", "Turret_Hull_Context", "Turret_Cutaway", "Turret_Internal_Modules"}
PARTS = [o for c in TC.children if c.name not in skip for o in c.objects if not o.name.startswith("Base_Hull")] + [bpy.data.objects["Base_Hull_Flange"]]


def fresh(name):
    s = bpy.data.scenes.get(name)
    if s:
        for o in list(s.collection.all_objects): bpy.data.objects.remove(o, do_unlink=True)
        for c in list(s.collection.children_recursive): bpy.data.collections.remove(c)
    s = s or bpy.data.scenes.new(name)
    s.world = bpy.data.worlds["TR_World"]; s.view_settings.view_transform = 'Standard'; s.render.film_transparent = RENDER
    s.render.image_settings.file_format = 'PNG'; s.render.image_settings.color_mode = 'RGBA'
    try: s.render.engine = 'BLENDER_EEVEE'
    except TypeError: pass
    return s


def col(s, n): c = bpy.data.collections.new(n); s.collection.children.link(c); return c


def mesh(n, verts, faces, m, c, parent=None):
    me = bpy.data.meshes.new(n); me.from_pydata(verts, [], faces); bm = bmesh.new(); bm.from_mesh(me)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); me.materials.append(m)
    o = bpy.data.objects.new(n, me); c.objects.link(o); o.parent = parent
    return o


def hinge(tilt): return Matrix.Translation((FLANGE, 0, 0)) @ Matrix.Rotation(math.radians(tilt), 4, 'Y') @ Matrix.Translation((-FLANGE, 0, 0))


def turret(c, tag, tilt, place, aim):
    """Copy of the turret with its own sliders. place: mount frame (+X to the front, +Z out of the hull). aim: direction in that frame."""
    mp = {}
    for o in PARTS: q = o.copy(); c.objects.link(q); q.name = "%s_%s" % (tag, o.name); mp[o] = q
    for o, q in mp.items():
        if o.parent in mp: q.parent = mp[o.parent]
        if q.animation_data:
            for path in ("hide_viewport", "hide_render"): q.driver_remove(path)
            for fc in q.animation_data.drivers:
                for v in fc.driver.variables:
                    if v.targets[0].id == SRC: v.targets[0].id = mp[SRC]
        q.hide_viewport = q.hide_render = False
    r = mp[SRC]; r.matrix_basis = place @ hinge(tilt)
    d = Matrix.Rotation(-math.radians(tilt), 3, 'Y') @ Vector(aim).normalized()
    r["elevation_deg"] = math.degrees(math.asin(max(-1, min(1, d.z)))); r["traverse_deg"] = math.degrees(math.atan2(d.y, d.x)) if abs(d.z) < .9999 else 0.0
    r["recoil_1"] = r["recoil_2"] = r["recoil_3"] = 0.0; r.update_tag()
    return r


HM = bpy.data.materials["TR_Hull"]; FM = bpy.data.materials.get("TS_Fairing") or bpy.data.materials.new("TS_Fairing")
if FM.node_tree is None: FM.use_nodes = True
b = next(q for q in FM.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); b.inputs['Base Color'].default_value = (0.16, 0.115, 0.07, 1); b.inputs['Roughness'].default_value = .55; b.inputs['Metallic'].default_value = .3


def fairing(c, tag, tilt, place, half=1e9):
    """Faceted armour between the hull and the raised rim; half limits its width on the ship's side wall."""
    if not tilt: return
    H = hinge(tilt); n = 20; top = []; foot = []
    for i in range(n):
        t = 2 * math.pi * (i + .5) / n; u = H @ Vector((272 * math.cos(t), 272 * math.sin(t), -1)); top.append(u)
        k = 8 + .55 * u.z; foot.append(Vector((u.x + k * math.cos(t) * (1.5 if math.cos(t) < 0 else 1), max(-half, min(half, u.y + k * math.sin(t))), -2)))
    vs = [place @ v for v in foot + top]; mesh(tag + "_Fairing", vs, [(i, (i + 1) % n, n + (i + 1) % n, n + i) for i in range(n)], FM, c)


def lights(c, tag):
    for nm, rot, e in (("Key", (45, 0, 20), 3.4), ("Fill", (62, 0, -70), 1.5), ("Rim", (70, 0, 190), 1.6)):
        l = bpy.data.lights.get("TS_" + nm) or bpy.data.lights.new("TS_" + nm, 'SUN'); l.energy = e; l.angle = .1
        o = bpy.data.objects.new(tag + nm, l); c.objects.link(o); o.rotation_euler = [math.radians(a) for a in rot]


def camera(s, c, n, lens): cd = bpy.data.cameras.get(n) or bpy.data.cameras.new(n); cd.lens = lens; cd.clip_start = 5; cd.clip_end = 60000; o = bpy.data.objects.new(n, cd); c.objects.link(o); s.camera = o; return o


def look(o, loc, target): o.location = loc; o.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


win = bpy.context.window_manager.windows[0] if bpy.context.window_manager.windows else None
# ---------------------------------------------------------------- 1: three tilts side by side
A = fresh("Tilt_Study_Compare")
if win: win.scene = A
for i, t in enumerate(TILTS):
    c = col(A, "Tilt_%d" % t); P = Matrix.Translation((0, -1500 * i, 0))
    turret(c, "T%d" % t, t, P, (0, 0, 1)); fairing(c, "T%d" % t, t, P)
    n = 8; R = 560
    ring = [(R * math.cos(2 * math.pi * (k + .5) / n), R * math.sin(2 * math.pi * (k + .5) / n)) for k in range(n)]
    hole = [(268 * math.cos(2 * math.pi * (k + .5) / 48), 268 * math.sin(2 * math.pi * (k + .5) / 48)) for k in range(48)]
    if t:        # the rim rises, so the hole only has to clear the cylinder; the fairing hides its edge
        vs = [P @ Vector((x, y, -4)) for x, y in ring] + [P @ Vector((x, y, -40)) for x, y in ring]
        mesh("Hull_%d" % t, vs, [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))] + [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)], HM, c)
    else:
        vs = [P @ Vector((x, y, -4)) for x, y in hole] + [P @ Vector((x, y, -4)) for x, y in ring]; fs = []
        for k in range(48):
            a = round((k + .5) / 48 * n - .5) % n; b_ = round((k + 1.5) / 48 * n - .5) % n
            fs.append((k, (k + 1) % 48, 48 + a)); 
            if a != b_: fs.append(((k + 1) % 48, 48 + b_, 48 + a))
        mesh("Hull_0", vs, fs, HM, c)
E = col(A, "Study_Preview_A"); lights(E, "A_"); ca = camera(A, E, "TS_Compare", 50); look(ca, (2300, -5200, 1500), (0, -1500, 130))

# ---------------------------------------------------------------- 2: on the ship
sp = importlib.util.spec_from_file_location("fl", os.path.join(HERE, "fuso_layout.py")); F = importlib.util.module_from_spec(sp); sp.loader.exec_module(F)
B = fresh("Tilt_Study_Ship")
if win: win.scene = B
c = col(B, "Ship"); ST = F.stations(); vs = []
for x, w, h, k in ST: vs += [(x, y, z) for y, z in ((w, h - k), (w - k, h), (k - w, h), (-w, h - k), (-w, k - h), (k - w, -h), (w - k, -h), (w, k - h))]
fs = [(8 * i + j, 8 * i + (j + 1) % 8, 8 * i + 8 + (j + 1) % 8, 8 * i + 8 + j) for i in range(len(ST) - 1) for j in range(8)]
mesh("Hull", vs, fs + [tuple(range(8)), tuple(range(len(vs) - 8, len(vs)))], HM, c)
XT = F.A + F.T; W = F.at(ST, XT)[0]; ROOTS = {}
for s, tag in ((1, "R"), (-1, "L")):
    # mount frame on the flank: +X to the front (-X of the ship), +Z out of the hull
    P = Matrix(((-1, 0, 0, XT), (0, 0, s, s * W), (0, s, 0, 0), (0, 0, 0, 1)))
    ROOTS[tag] = turret(c, "Ship_" + tag, SHIP_TILT, P, (0, 0, 1)); fairing(c, "Ship_" + tag, SHIP_TILT, P, 306)
for i, y in enumerate(F.DRIVES):
    n = 24; pr = [(4490, 58), (4660, 90), (5000, 160)]; v = [(x, y + r * math.cos(2 * math.pi * k / n), r * math.sin(2 * math.pi * k / n)) for x, r in pr for k in range(n)]
    mesh("Nozzle_%d" % (i + 1), v, [(a * n + k, a * n + (k + 1) % n, (a + 1) * n + (k + 1) % n, (a + 1) * n + k) for a in range(2) for k in range(n)], bpy.data.materials["TR_Gear"], c)
E = col(B, "Study_Preview_B"); lights(E, "B_"); cb = camera(B, E, "TS_Ship", 45); look(cb, (-2000, -4300, 2100), (XT - 120, -250, -60))


def aim(tag, d):
    r = ROOTS[tag]; v = Matrix.Rotation(-math.radians(SHIP_TILT), 3, 'Y') @ Vector(d).normalized()
    r["elevation_deg"] = math.degrees(math.asin(v.z)); r["traverse_deg"] = math.degrees(math.atan2(v.y, v.x)); r.update_tag()


if RENDER:
    out = os.path.join(HERE, "renders", "work", "study_tilt"); os.makedirs(out, exist_ok=True)

    def shot(s, name, res):
        if win: win.scene = s
        s.view_layers[0].update(); s.render.resolution_x, s.render.resolution_y = res; s.render.filepath = os.path.join(out, name + ".png"); bpy.ops.render.render(write_still=True, scene=s.name)
    for i, t in enumerate(TILTS):
        for q in TILTS: bpy.data.collections["Tilt_%d" % q].hide_render = q != t
        look(ca, (560, -1500 * i - 1750, 420), (-20, -1500 * i, 190)); shot(A, "tilt_%d" % t, (900, 900))
    for q in TILTS: bpy.data.collections["Tilt_%d" % q].hide_render = False
    look(ca, (2300, -5200, 1500), (0, -1500, 130))
    shot(B, "ship_side", (1500, 900))
    for tag in "RL": aim(tag, (1, 0, 0))
    look(cb, (-3600, 0, 2500), (XT - 150, 0, -60)); shot(B, "ship_front", (1500, 900))
    for tag in "RL": aim(tag, (0, 0, 1))
    look(cb, (-2000, -4300, 2100), (XT - 120, -250, -60))
    for s in (A, B): s.render.film_transparent = False; s.render.resolution_x, s.render.resolution_y = 1920, 1080
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "study_tilt.blend"), compress=True)
print("study ready", [len(s.collection.all_objects) for s in (A, B)])
