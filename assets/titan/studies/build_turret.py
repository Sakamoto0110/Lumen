"""Analog main turret of the Titan: base, turntable, N guns and the drive chain, as separate moving parts.

    python build_turret.py                                          numbers only, also written to turret_spec.json
    blender -b --factory-startup --python build_turret.py -- --render   views for the sheet, and titan_turret.blend
Inside Blender it builds the scene "Titan_Turret" and touches nothing else.

Metres, kilograms, seconds. Local +Z is the traverse axis and points out of the hull; the guns point along +X at
elevation 0 and along +Z (straight out of the flank) at elevation 90. Every size and density here is an assumption.
"""
import json, math, os, sys

GUNS = 3                       # N guns, normally up to 3
SPACING = 75.0                 # between gun centre lines
BARREL, R_OUT, R_BORE = 560.0, 20.0, 8.0
TRUNNION_Z, RECOIL = 50.0, 40.0
TABLE_R, TABLE_DEPTH = 185.0, 150.0
BASE_R, BASE_DEPTH = 230.0, 300.0
RING_TEETH, PINION_TEETH, GEARBOX = 72, 12, 40.0     # total reduction = 72 / 12 * 40 = 240
STEEL, MACHINERY = 7800.0, 5000.0
MU, BEARING_R = 0.002, 188.0   # rolling friction of the main bearing
SHIP_PITCH = (math.radians(30), 17.42)               # the fast pitch from fuso_layout.py: 30 degrees, rest to rest
G = 9.81
HERE = os.path.dirname(os.path.abspath(__file__))


def ring(r1, r0, h): return math.pi * (r1 * r1 - r0 * r0) * h


def masses(n=GUNS):
    barrel = ring(R_OUT, R_BORE, BARREL) * STEEL; breech = 85 * 50 * 50 * MACHINERY
    table = dict(drum=ring(TABLE_R, 165, TABLE_DEPTH) * STEEL, floor=ring(165, 0, 15) * STEEL, gunhouse=149e3 * 15 * STEEL,
                 ring_gear=ring(124, 100, 28) * STEEL, internal_modules=ring(165, 0, 135) * 800)
    base = dict(wall=ring(BASE_R, 195, BASE_DEPTH) * STEEL, floor=ring(195, 0, 30) * STEEL, hull_flange=ring(270, BASE_R, 40) * STEEL,
                motor_and_gearbox=(math.pi * 35 ** 2 * 110 + 70 * 70 * 60) * STEEL)
    return dict(gun=barrel + breech, barrel=barrel, breech=breech, table=table, base=base,
                turntable=sum(table.values()), base_total=sum(base.values()), rotating=sum(table.values()) + n * (barrel + breech))


def inertia(n, elev):
    """About the traverse axis, and the horizontal offset of the guns' mass from it (kg m)."""
    m = masses(n); t = m["table"]; c = math.cos(math.radians(elev))
    I = t["drum"] * (TABLE_R ** 2 + 165 ** 2) / 2 + (t["floor"] + t["internal_modules"]) * 165 ** 2 / 2 + t["gunhouse"] * 135 ** 2 + t["ring_gear"] * 112 ** 2
    x0, x1 = -20.0, BARREL - 20; rod2 = (x0 * x0 + x0 * x1 + x1 * x1) / 3; offs = [(i - (n - 1) / 2) * SPACING for i in range(n)]
    for y in offs: I += m["barrel"] * (rod2 * c * c + y * y) + m["breech"] * ((52 * c) ** 2 + y * y)
    return I, n * (m["barrel"] * (x0 + x1) / 2 - m["breech"] * 52) * c


def loads(n, elev):
    """What the motor has to deliver to keep the aim still while the ship makes its fast pitch with the main drives at 1 g."""
    I, off = inertia(n, elev); th, t = SHIP_PITCH; al = 4 * th / t ** 2; om = al * t / 2; M = masses(n)["rotating"]
    inert, fric, unbal = I * al, MU * M * G * BEARING_R, off * G
    ratio = RING_TEETH / PINION_TEETH * GEARBOX
    return dict(guns=n, elevation=elev, rotating_kt=M / 1e6, inertia=I, pitch_rate_deg_s=math.degrees(om), torque_pitch=inert, torque_friction=fric,
                torque_unbalance=unbal, torque_total=inert + fric + unbal, peak_power_W=(inert + fric + unbal) * om, peak_power_balanced_W=(inert + fric) * om,
                motor_rpm=om * ratio * 60 / (2 * math.pi), motor_torque=(inert + fric + unbal) / ratio)


def spec():
    m = masses()
    return dict(note="Illustrative sizes and densities for the 10 km ship", guns=GUNS, reduction=RING_TEETH / PINION_TEETH * GEARBOX,
                mass_kt=dict(base=m["base_total"] / 1e6, turntable_without_guns=m["turntable"] / 1e6, gun_each=m["gun"] / 1e6,
                             base_parts={k: v / 1e6 for k, v in m["base"].items()}, turntable_parts={k: v / 1e6 for k, v in m["table"].items()}),
                loads=[loads(n, e) for n in (1, 2, 3) for e in (0, 45, 70, 90)])


try:
    import bpy, bmesh
    from mathutils import Matrix, Vector
except ImportError:
    bpy = None

if not bpy:
    s = spec(); json.dump(s, open(os.path.join(HERE, "turret_spec.json"), "w"), indent=1)
    print({k: (round(v, 1) if not isinstance(v, dict) else {a: round(b, 1) for a, b in v.items()}) for k, v in s["mass_kt"].items()}, "reduction", s["reduction"])
    for l in s["loads"]:
        print("N=%d elev %2d | rotating %.1f kt | I %.2e | torque pitch %.2e friction %.2e unbalance %.2e | peak %.0f GW, balanced %.0f GW | motor %.0f rpm" % (
            l["guns"], l["elevation"], l["rotating_kt"], l["inertia"], l["torque_pitch"], l["torque_friction"], l["torque_unbalance"],
            l["peak_power_W"] / 1e9, l["peak_power_balanced_W"] / 1e9, l["motor_rpm"]))
    sys.exit()

# ================================================================ Blender
NAME = "Titan_Turret"
sc = bpy.data.scenes.get(NAME) or bpy.data.scenes.new(NAME)
old = bpy.data.collections.get(NAME)
if old:
    objs = list(old.all_objects); subs = list(old.children_recursive); ms = [o.data for o in objs if o.type == 'MESH']
    for o in objs: bpy.data.objects.remove(o, do_unlink=True)
    for q in ms:
        if q.users == 0: bpy.data.meshes.remove(q)
    for c in subs: bpy.data.collections.remove(c)
    bpy.data.collections.remove(old)
TOP = bpy.data.collections.new(NAME); sc.collection.children.link(TOP); COL = {}


def col(n):
    if n not in COL: COL[n] = bpy.data.collections.new("Turret_" + n); TOP.children.link(COL[n])
    return COL[n]


def lin(h):
    v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v]


def mat(n, hexcol, rough=0.5, metal=0.4, alpha=1.0, emit=0.0):
    m = bpy.data.materials.get("TR_" + n) or bpy.data.materials.new("TR_" + n)
    if m.node_tree is None: m.use_nodes = True
    b = next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); rgb = lin(hexcol)
    for k, v in (('Base Color', (*rgb, 1)), ('Roughness', rough), ('Metallic', metal), ('Alpha', alpha), ('Emission Color', (*rgb, 1)), ('Emission Strength', emit)):
        b.inputs[k].default_value = v
    m.diffuse_color = (*rgb, alpha)
    if alpha < 1: m.surface_render_method = 'BLENDED'
    return m


M = dict(base=mat("Base", "66707c"), table=mat("Turntable", "a8b2bd"), house=mat("Gunhouse", "4d565f", 0.6), gun=mat("Gun", "68727d", 0.35, 0.7), breech=mat("Breech", "b8483f", 0.5),
         motor=mat("Motor", "2f86d6", 0.4), shaft=mat("Shaft", "e9eef4", 0.25, 0.9), box=mat("Gearbox", "e0a22e", 0.45), gear=mat("Gear", "d9a441", 0.35, 0.8),
         bearing=mat("Bearing", "dfe6ee", 0.2, 0.9), inner=mat("Internal_Modules", "86b542", 0.7, 0, 0.35), hull=mat("Hull", "3a424b", 0.7, 0.2))


def empty(n, parent=None, loc=(0, 0, 0), c="Rig"):
    o = bpy.data.objects.new(n, None); o.empty_display_size = 40; col(c).objects.link(o); o.parent = parent; o.location = loc
    return o


ROOT = empty("TURRET")
for k, v, lo, hi, d in (("traverse_deg", -35.0, -360.0, 360.0, "Turntable rotation; the pinion, shaft and motor follow through the gear ratios"),
                        ("elevation_deg", 28.0, 0.0, 90.0, "90 = straight out of the flank, along the traverse axis"),
                        ("cutaway", 1.0, 0.0, 1.0, "1 = base and turntable opened to show the drive chain")):
    ROOT[k] = v; ROOT.id_properties_ui(k).update(min=lo, max=hi, soft_min=lo, soft_max=hi, description=d)
for i in range(GUNS):
    ROOT["recoil_%d" % (i + 1)] = 0.0; ROOT.id_properties_ui("recoil_%d" % (i + 1)).update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0)


def drive(o, path, idx, prop, expr):
    d = (o.driver_add(path, idx) if idx is not None else o.driver_add(path)).driver; d.type = 'SCRIPTED'
    v = d.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'; v.targets[0].id = ROOT; v.targets[0].data_path = '["%s"]' % prop
    d.expression = expr


def add(n, bm, m, c, parent, smooth=False, **props):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.001); bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
    o = bpy.data.objects.new(n, me); col(c).objects.link(o); o.parent = parent
    if smooth: me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(35))
    for k, v in props.items(): o[k] = v
    return o


def revolve(prof, a0=0.0, a1=360.0, seg=72, axis='Z'):
    """Closed (radius, height) profile swept about an axis; open sweeps get end caps."""
    bm = bmesh.new(); full = abs(a1 - a0 - 360) < 1e-6; n = max(3, round(seg * (a1 - a0) / 360)); rows = []
    for i in range(n if full else n + 1):
        t = math.radians(a0 + (a1 - a0) * i / n); cs, sn = math.cos(t), math.sin(t)
        rows.append([bm.verts.new((r * cs, r * sn, z) if axis == 'Z' else (z, r * cs, r * sn)) for r, z in prof])
    k = len(prof)
    for i in range(len(rows) if full else len(rows) - 1):
        a, b = rows[i], rows[(i + 1) % len(rows)]
        for j in range(k):
            q = [a[j], a[(j + 1) % k], b[(j + 1) % k], b[j]]
            if prof[j][0] < 1e-6 and prof[(j + 1) % k][0] < 1e-6: continue
            bm.faces.new(q)
    if not full: bm.faces.new(rows[0]); bm.faces.new(rows[-1][::-1])
    return bm


def slab(poly, y0, y1):
    bm = bmesh.new(); a = [bm.verts.new((x, y0, z)) for x, z in poly]; b = [bm.verts.new((x, y1, z)) for x, z in poly]
    bm.faces.new(a); bm.faces.new(b[::-1])
    for i in range(len(poly)): j = (i + 1) % len(poly); bm.faces.new((a[i], b[i], b[j], a[j]))
    return bm


def boxm(x0, x1, y0, y1, z0, z1): return slab([(x0, z0), (x1, z0), (x1, z1), (x0, z1)], y0, y1)


def gear(n, r, r_in, z0, z1, phase=0.0):
    bm = bmesh.new(); p = []; h = 2 * math.pi * r / n * .38
    for i in range(n):
        for f, rr in ((-.25, r - h * 1.3), (-.11, r + h), (.11, r + h), (.25, r - h * 1.3)):
            t = 2 * math.pi * (i + f) / n + phase; p.append((rr * math.cos(t), rr * math.sin(t)))
    for z in (z0, z1):
        o = [bm.verts.new((x, y, z)) for x, y in p]; q = [bm.verts.new((r_in * math.cos(math.atan2(y, x)), r_in * math.sin(math.atan2(y, x)), z)) for x, y in p]
        for i in range(len(p)): j = (i + 1) % len(p); bm.faces.new((o[i], o[j], q[j], q[i]))
        if z == z0: lo = (o, q)
    for a, b in zip(lo, (o, q)):
        for i in range(len(p)): j = (i + 1) % len(p); bm.faces.new((a[i], a[j], b[j], b[i]))
    return bm


ms_ = masses()
CUT = (15.0, 244.0)                                 # what stays when the parts are opened
pair_ = []


def both(n, prof, m, c, parent, **props):
    """A full part and its opened version; the cutaway slider swaps them."""
    f = add(n, revolve(prof), m, c, parent, True, **props); o = add(n + "_Cut", revolve(prof, *CUT), m, "Cutaway", parent, True)
    for ob, e in ((f, "v>0.5"), (o, "v<=0.5")):
        drive(ob, "hide_viewport", None, "cutaway", e); drive(ob, "hide_render", None, "cutaway", e)


# ---- base: fixed to the hull, the heaviest part
B = empty("BASE", ROOT); B["mass_kt"] = ms_["base_total"] / 1e6
both("Base_Wall", [(BASE_R, 0), (195, 0), (195, -270), (0, -270), (0, -300), (BASE_R, -300)], 'base', "Base", B)
both("Base_Hull_Flange", [(270, 0), (BASE_R, 0), (BASE_R, -40), (270, -40)], 'base', "Base", B)
both("Hull_Plate", [(420, -4), (270, -4), (270, -24), (420, -24)], 'hull', "Hull_Context", B)
bm = bmesh.new()
for i in range(48):
    q = bmesh.new(); t = 2 * math.pi * i / 48
    bmesh.ops.create_uvsphere(bm, u_segments=10, v_segments=6, radius=5, matrix=Matrix.Translation((190 * math.cos(t), 190 * math.sin(t), -12))); q.free()
add("Main_Bearing", bm, 'bearing', "Base", B, True)

# ---- turntable: turns on the traverse axis
TT = empty("TURNTABLE", ROOT); TT["mass_kt"] = ms_["turntable"] / 1e6
drive(TT, "rotation_euler", 2, "traverse_deg", "v*%r" % math.radians(1))
both("Turntable_Drum", [(TABLE_R, 0), (165, 0), (165, -135), (0, -135), (0, -150), (TABLE_R, -150)], 'table', "Turntable", TT)
def prism(poly, z0, z1):
    bm = bmesh.new(); a = [bm.verts.new((x, y, z0)) for x, y in poly]; b = [bm.verts.new((x, y, z1)) for x, y in poly]
    bm.faces.new(a[::-1]); bm.faces.new(b)
    for i in range(len(poly)): j = (i + 1) % len(poly); bm.faces.new((a[i], a[j], b[j], b[i]))
    return bm


def arc(a0, a1, n=24): return [(TABLE_R * math.cos(a0 + (a1 - a0) * i / n), TABLE_R * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]


ye = (GUNS - 1) / 2 * SPACING + 35; xf, xb = 42, -145                  # opening for the breeches, covered everywhere else
for n, poly in (("Front", arc(-math.acos(xf / TABLE_R), math.acos(xf / TABLE_R))), ("Back", arc(math.acos(xb / TABLE_R), 2 * math.pi - math.acos(xb / TABLE_R))),
                ("Left", [(xb, ye), (xf, ye)] + arc(math.acos(xf / TABLE_R), math.acos(xb / TABLE_R))),
                ("Right", [(xf, -ye), (xb, -ye)] + arc(-math.acos(xb / TABLE_R), -math.acos(xf / TABLE_R)))):
    o = add("Turntable_Deck_" + n, prism(poly, -10, 0), 'table', "Turntable", TT)
    drive(o, "hide_viewport", None, "cutaway", "v>0.5"); drive(o, "hide_render", None, "cutaway", "v>0.5")
add("Ring_Gear", gear(RING_TEETH, 120, 98, -178, -150), 'gear', "Drive_Chain", TT, teeth=RING_TEETH)
offs = [(i - (GUNS - 1) / 2) * SPACING for i in range(GUNS)]; edge = max(offs) + 35
side = [(-100, 0), (-92, 62), (-55, 92), (45, 92), (88, 50), (100, 0)]; full_ = [(-168, 0), (-150, 66), (-95, 98), (40, 98), (118, 52), (150, 0)]
for s, f in ((1, "L"), (-1, "R")): add("Gunhouse_Cheek_" + f, slab(side, *sorted((s * edge, s * 152))), 'house', "Turntable", TT)
for i in range(GUNS - 1):
    y = (offs[i] + offs[i + 1]) / 2; add("Gunhouse_Divider_%d" % (i + 1), slab(full_, y - 5, y + 5), 'house', "Turntable", TT)
add("Gunhouse_Back", slab([(-168, 0), (-162, 80), (-130, 98), (-95, 98), (-95, 88), (-126, 88), (-150, 74), (-156, 0)], -78, 78), 'house', "Turntable", TT)
# inner modules: mass for the simulation, normally not rendered
for n, bm in (("Ammo_Buffer", revolve([(160, -20), (118, -20), (118, -80), (160, -80)], 60, 250)), ("Preloader", boxm(-105, -45, -70, 70, -132, -90)), ("Cooling", revolve([(160, -88), (125, -88), (125, -130), (160, -130)], 80, 230))):
    o = add("Internal_" + n, bm, 'inner', "Internal_Modules", TT, render_in_game=False)
    drive(o, "hide_viewport", None, "cutaway", "v<=0.5"); drive(o, "hide_render", None, "cutaway", "v<=0.5")

# ---- guns: each one elevates on its own trunnion and recoils along its own axis
for i, y in enumerate(offs):
    E = empty("GUN_%d_ELEVATION" % (i + 1), TT, (0, y, TRUNNION_Z)); drive(E, "rotation_euler", 1, "elevation_deg", "v*%r" % -math.radians(1))
    E["mass_kt"] = ms_["gun"] / 1e6
    add("Gun_%d_Cradle" % (i + 1), revolve([(30, -8), (30, 105), (24, 118), (21, 118), (21, -8)], axis='X', seg=24), 'table', "Guns", E, True)
    add("Gun_%d_Trunnion" % (i + 1), slab([(9 * math.cos(math.pi * k / 8), 9 * math.sin(math.pi * k / 8)) for k in range(16)], -33, 33), 'shaft', "Guns", E)
    Rr = empty("GUN_%d_RECOIL" % (i + 1), E); drive(Rr, "location", 0, "recoil_%d" % (i + 1), "v*%g" % -RECOIL)
    add("Gun_%d_Barrel" % (i + 1), revolve([(R_OUT, -20), (R_OUT, 250), (16, 262), (14, 520), (17, 526), (17, 540), (R_BORE, 540), (R_BORE, 420), (0, 420), (0, -20)], axis='X', seg=24), 'gun', "Guns", Rr, True)
    add("Gun_%d_Breech" % (i + 1), slab([(-95, -18), (-86, -25), (-12, -25), (-12, 25), (-86, 25), (-95, 18)], -25, 25), 'breech', "Guns", Rr)

# ---- drive chain in the base: motor, driveshaft, gearbox, pinion, ring gear
PH = math.radians(-92); D = empty("DRIVE_CHAIN", B); D.rotation_euler = (0, 0, PH)
add("Gearbox", boxm(104, 176, -34, 34, -262, -204), 'box', "Drive_Chain", D, ratio=GEARBOX)
P = empty("PINION_AXIS", D, (140, 0, 0)); drive(P, "rotation_euler", 2, "traverse_deg", "v*%r" % (-math.radians(1) * RING_TEETH / PINION_TEETH))
# a pinion tooth gap must face the ring gear where a ring tooth points at it
ring_phase = (PH / (2 * math.pi / RING_TEETH)) % 1.0
add("Pinion", gear(PINION_TEETH, 20, 6, -178, -150, math.pi + (0.5 + ring_phase) * 2 * math.pi / PINION_TEETH), 'gear', "Drive_Chain", P, teeth=PINION_TEETH)
add("Pinion_Shaft", revolve([(7, -146), (0, -146), (0, -206), (7, -206)], seg=20), 'shaft', "Drive_Chain", P, True)
S = empty("MOTOR_AXIS", D, (0, 0, -232)); drive(S, "rotation_euler", 0, "traverse_deg", "v*%r" % (math.radians(1) * RING_TEETH / PINION_TEETH * GEARBOX))
add("Driveshaft", slab([(9 * math.cos(math.pi * k / 4 + .39), 9 * math.sin(math.pi * k / 4 + .39)) for k in range(8)], 0, 1), 'shaft', "Drive_Chain", S)
o = bpy.data.objects["Driveshaft"]; me = o.data
for v in me.vertices: v.co = (48 + v.co.y * 58, v.co.x, v.co.z)
add("Shaft_Coupling", revolve([(17, 66), (0, 66), (0, 84), (17, 84)], axis='X', seg=6), 'shaft', "Drive_Chain", S)
add("Motor", revolve([(36, -62), (36, 38), (26, 48), (0, 48), (0, -70), (28, -70)], axis='X', seg=32), 'motor', "Drive_Chain", D, True)
bpy.data.objects["Motor"].location = (0, 0, -232)
add("Motor_Mount", boxm(-58, 34, -30, 30, -270, -258), 'base', "Drive_Chain", D)

# ---------------------------------------------------------------- light and camera
env = col("Preview")
for nm, rot, e in (("TR_Key", (45, 0, 20), 3.4), ("TR_Fill", (62, 0, -70), 1.5), ("TR_Rim", (70, 0, 190), 1.6)):
    l = bpy.data.lights.get(nm) or bpy.data.lights.new(nm, 'SUN'); l.energy = e; l.angle = .1
    o = bpy.data.objects.new(nm, l); env.objects.link(o); o.rotation_euler = [math.radians(a) for a in rot]
wd = bpy.data.worlds.get("TR_World") or bpy.data.worlds.new("TR_World")
if wd.node_tree is None: wd.use_nodes = True
bg = next(q for q in wd.node_tree.nodes if q.type == 'BACKGROUND'); bg.inputs['Color'].default_value = (0.10, 0.12, 0.15, 1)
sc.world = wd; sc.view_settings.view_transform = 'Standard'
cd = bpy.data.cameras.get("TR_Camera") or bpy.data.cameras.new("TR_Camera"); cd.lens = 50; cd.clip_start = 5; cd.clip_end = 20000
cam = bpy.data.objects.new("TR_Camera", cd); env.objects.link(cam); sc.camera = cam


def look(loc, target): cam.location = loc; cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


def setp(**k):
    for a, b in k.items(): ROOT[a] = b
    ROOT.update_tag(); sc.view_layers[0].update()


look((840, -1230, 420), (130, 0, -50))
if "--render" in sys.argv:
    from bpy_extras.object_utils import world_to_camera_view
    out = os.path.join(HERE, "renders", "work", "turret"); os.makedirs(out, exist_ok=True)
    sc.render.film_transparent = True; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    try: sc.render.engine = 'BLENDER_EEVEE'
    except TypeError as e: print(e)
    if bpy.context.window: bpy.context.window.scene = sc
    for name, res, p, v in (("cut", (1800, 1300), dict(traverse_deg=-5.0, elevation_deg=26.0, cutaway=1.0, recoil_2=0.0), ((690, -1010, 330), (150, 0, -35))),
                            ("outside", (1300, 1000), dict(traverse_deg=-8.0, elevation_deg=30.0, cutaway=0.0, recoil_2=1.0), ((900, -1150, 330), (120, -60, 30)))):
        setp(**p); look(*v); sc.view_layers[0].update(); sc.render.resolution_x, sc.render.resolution_y = res
        sc.render.filepath = os.path.join(out, name + ".png"); bpy.ops.render.render(write_still=True, scene=sc.name)
        if name == "cut":
            d = sc.view_layers[0].depsgraph if hasattr(sc.view_layers[0], "depsgraph") else bpy.context.evaluated_depsgraph_get(); pts = {}
            W_ = lambda n, l=(0, 0, 0): bpy.data.objects[n].matrix_world @ Vector(l)
            for k, q in dict(motor=W_("Motor", (8, 22, -26)), shaft=W_("MOTOR_AXIS", (75, 0, 0)), gearbox=W_("Gearbox", (150, 34, -232)), pinion=bpy.data.objects["DRIVE_CHAIN"].matrix_world @ Vector((148, 12, -164)),
                             ring=Vector((120 * math.cos(-.75), 120 * math.sin(-.75), -164)), table=Vector((175 * math.cos(math.radians(10)), 175 * math.sin(math.radians(10)), -90)),
                             base=Vector((213 * math.cos(math.radians(244)), 213 * math.sin(math.radians(244)), -200)), bearing=Vector((190 * math.cos(math.radians(-41)), 190 * math.sin(math.radians(-41)), -12)),
                             gun=W_("GUN_3_RECOIL", (300, 0, 0)), breech=W_("GUN_1_RECOIL", (-60, 0, 0)), house=W_("TURNTABLE", (0, -130, 80)), inner=W_("TURNTABLE", (-75, -60, -112))).items():
                c = world_to_camera_view(sc, cam, q); pts[k] = (c.x, 1 - c.y)
            json.dump(pts, open(os.path.join(out, "labels.json"), "w"))
    sc.render.film_transparent = False; sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
    setp(traverse_deg=-5.0, elevation_deg=26.0, cutaway=1.0, recoil_2=0.0); look((840, -1230, 420), (130, 0, -50))
print("objects", len(TOP.all_objects))
if bpy.app.background:
    if bpy.context.window: bpy.context.window.scene = sc
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "titan_turret.blend"), compress=True)
