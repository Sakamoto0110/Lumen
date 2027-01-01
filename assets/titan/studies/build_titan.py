"""Titan class blockout, built from titan-zones.svg (top view) and titan-decks.svg (deck sections).

Run it inside Blender. It rebuilds only what it made before (collection "Titan" in the scene "Titan").
Units are metres. Front is -X, the right flank is +Y, up is +Z, so Blender's top view matches the drawing.

Plan positions come from the drawings in pixels: x from the top view, y from its centre line (320).
The drawings are schematic, so the sizes below are parameters, not measurements.
"""
import math
import bpy, bmesh
from mathutils import Matrix, Vector

# ---------------------------------------------------------------- parameters
SHIP_SCALE = 2.0     # whole-ship growth; the live slider is "ship_scale" on the TITAN object. 1.0 = the sizes below
LENGTH = 3000.0      # nose to the end of the nozzle recess (proposed in the design document)
DECK = 40.0          # main deck height in the middle of the ship
ARMOR = 12.0         # pseudo deck thickness: OPEN, illustrative only
WIDTH_SCALE = 1.0    # 1.0 = same scale as the deck height, as in the cross-section drawing
SHELL = 4.0          # hull plate thickness, illustrative
# ---------------------------------------------------------------------------

PX0, PX1, PYC = 40.0, 2170.0, 320.0
SX = LENGTH / (PX1 - PX0)
SZ = DECK / 60.0
SY = SZ * WIDTH_SCALE
XMID = (PX0 + PX1) / 2


def X(px): return (px - XMID) * SX


def interp(x, table):
    if x <= table[0][0]: return table[0][1]
    for (x0, v0), (x1, v1) in zip(table, table[1:]):
        if x <= x1: return v0 + (v1 - v0) * (x - x0) / (x1 - x0)
    return table[-1][1]


# half width, half height of the five decks, and the deck lines (all in drawing pixels)
T_W = [(40, 80), (360, 260), (1180, 260), (1240, 230), (1700, 230), (1750, 264), (1960, 264), (2020, 204)]
T_H = [(40, 50), (360, 150), (1180, 150), (1240, 125), (1700, 125), (1750, 158), (1960, 158), (2020, 128)]
T_D = [(40, 150), (1180, 150), (1240, 125), (1700, 125), (1750, 158), (2020, 158)]
A_PX = ARMOR / SZ
XA = 360 + A_PX / 0.3125       # the nose slope carries on into the pseudo deck
XB = 1960 - A_PX / 0.5         # and so does the slope at the back


def W(x): return interp(x, T_W)
def H(x): return interp(x, T_H)
def D(x): return interp(x, T_D)
def C(x): return 40.0 * H(x) / 150.0                      # chine height
def HO(x): return interp(x, [(360, 150), (XA, 150 + A_PX), (1180, 150 + A_PX), (1240, 125 + A_PX), (1700, 125 + A_PX),
                             (1750, 158 + A_PX), (XB, 158 + A_PX), (1960, 158)])


def zmax(x, y, margin=4.0):
    """Highest point inside the five decks at a plan position (pixels)."""
    return max(2.0, min(H(x), H(x) - C(x) + (W(x) - abs(y))) - margin)


# ---------------------------------------------------------------- scene
win = bpy.context.window_manager.windows[0]
sc = bpy.data.scenes.get("Titan") or bpy.data.scenes.new("Titan")
win.scene = sc
old = bpy.data.collections.get("Titan")
if old:
    objs = list(old.all_objects)
    subs = list(old.children_recursive)
    meshes = [o.data for o in objs if o.type == 'MESH']
    for o in objs: bpy.data.objects.remove(o, do_unlink=True)
    for m in meshes:
        if m.users == 0: bpy.data.meshes.remove(m)
    for c in subs: bpy.data.collections.remove(c)
    bpy.data.collections.remove(old)
TOP = bpy.data.collections.new("Titan")
sc.collection.children.link(TOP)
COL = {}


def col(name):
    if name not in COL:
        c = bpy.data.collections.new("Titan_" + name)
        TOP.children.link(c)
        COL[name] = c
    return COL[name]


def lin(h):
    v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v]


def mat(name, hexcol, rough=0.6, metal=0.0, alpha=1.0, emit=0.0):
    m = bpy.data.materials.get("TT_" + name) or bpy.data.materials.new("TT_" + name)
    if m.node_tree is None: m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    rgb = lin(hexcol)
    b.inputs['Base Color'].default_value = (*rgb, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    b.inputs['Alpha'].default_value = alpha
    b.inputs['Emission Color'].default_value = (*rgb, 1)
    b.inputs['Emission Strength'].default_value = emit
    m.diffuse_color = (*rgb, alpha)
    if alpha < 1 and hasattr(m, "surface_render_method"): m.surface_render_method = 'BLENDED'
    return m


M = dict(
    armor=mat("Armor", "8c949d", 0.5, 0.5), hull=mat("Hull", "4a5058", 0.55, 0.4), deck=mat("DeckPlate", "c8ced6", 0.8, 0, 0.10),
    wep=mat("Weapons", "c24a45"), bay=mat("HangarCargo", "9aa1a8"), hangar=mat("Hangar", "aeb9c4", 0.8, 0, 0.20), ref=mat("Reference", "19c3f0", 0.5, 0.1, emit=0.15), hab=mat("Habitable", "4d8fdc"), core=mat("Core", "b9d4f7"),
    ammo=mat("Ammunition", "e8983a"), buf=mat("Buffer", "3bb3a3"), hot=mat("Hot", "9a56bd"), sen=mat("Sensors", "f5d63c"),
    eng=mat("Engineering", "86b542"), commons=mat("Commons", "ffb300", emit=0.25), gun=mat("Gun", "6b1a1a", 0.4, 0.5),
    icp=mat("Interceptor", "962c2c", 0.4, 0.4), pdc=mat("PDC", "3c3f44", 0.4, 0.6), exit=mat("HangarExit", "c9ced4"),
    nozzle=mat("Nozzle", "5b3173", 0.35, 0.6), coil=mat("Coil", "dcc2ea", 0.3, 0.3, emit=0.4), rad=mat("Radiator", "2a9585", 0.5, 0.3),
    grow=mat("Growth", "d9534f", 0.8, 0, 0.22), cam=mat("Camera", "101214", 0.2))

root = bpy.data.objects.new("TITAN", None)
root.empty_display_size = 120
TOP.objects.link(root)
root["open_hull"] = 0.0
root.id_properties_ui("open_hull").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0,
                                          description="0 = closed, 1 = armor and hull sides moved away")


root["ship_scale"] = SHIP_SCALE
root.id_properties_ui("ship_scale").update(min=0.5, max=10.0, soft_min=1.0, soft_max=5.0,
                                           description="Grows the whole ship. The reference destroyers keep their real size")


def scale_driver(target, path, expr, index=-1):
    d = target.driver_add(path, index).driver if index >= 0 else target.driver_add(path).driver
    d.type = 'SCRIPTED'
    v = d.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'
    v.targets[0].id = root
    v.targets[0].data_path = '["ship_scale"]'
    d.expression = expr


for i_ in range(3): scale_driver(root, "scale", "v", i_)


def add(name, bm, c, m, parent=None, zone=None, deck=None):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me); bm.free()
    me.materials.append(M[m])
    o = bpy.data.objects.new(name, me)
    col(c).objects.link(o)
    o.parent = parent or root
    if zone: o["zone"] = zone
    if deck: o["deck"] = deck
    return o


def drive(o, axis, dist):
    d = o.driver_add("location", axis).driver
    d.type = 'SCRIPTED'
    v = d.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'
    v.targets[0].id = root
    v.targets[0].data_path = '["open_hull"]'
    d.expression = "v*%g" % dist


# ---------------------------------------------------------------- hull and armor
def hull_half(side, name):
    xs = [40, 360, 1180, 1240, 1700, 1750, 1960, 2020]
    bm = bmesh.new(); rows = []
    for x in xs:
        w, h, c = W(x), H(x), C(x)
        sec = [(0, h), (w - c, h), (w, h - c), (w, c - h), (w - c, -h), (0, -h)]
        rows.append([bm.verts.new((X(x), side * y * SY, z * SZ)) for y, z in sec])
    for i in range(len(xs) - 1):
        a, b = rows[i], rows[i + 1]
        strips = [1, 2, 3] + ([0, 4] if xs[i] in (40, 1960) else [])     # armor covers the rest
        for k in strips: bm.faces.new((a[k], a[k + 1], b[k + 1], b[k]))
    bm.faces.new(rows[0]); bm.faces.new(rows[-1])
    # outward normals: compare with the direction from the centre line
    for f in bm.faces:
        f.normal_update()
        ctr = f.calc_center_median()
        ref = Vector((-1, 0, 0)) if all(abs(v.co.x - X(40)) < 1e-3 for v in f.verts) else \
            Vector((1, 0, 0)) if all(abs(v.co.x - X(2020)) < 1e-3 for v in f.verts) else Vector((0, ctr.y, ctr.z))
        if f.normal.dot(ref) < 0: f.normal_flip()
    bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts) == 4])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    me.materials.append(M['hull'])
    o = bpy.data.objects.new(name, me); col("Hull").objects.link(o); o.parent = root
    s = o.modifiers.new("Plate", 'SOLIDIFY'); s.thickness = SHELL; s.offset = -1
    drive(o, 1, side * 260); drive(o, 2, -150)      # the sides open outwards and down
    return o


def pseudo_deck(sign, name):
    xs = [360, XA, 1180, 1240, 1700, 1750, XB, 1960]
    bm = bmesh.new(); rows = []
    for x in xs:
        b = W(x) - C(x); t = b - (HO(x) - H(x))
        rows.append([bm.verts.new((X(x), y * SY, sign * z * SZ)) for y, z in ((-b, H(x)), (-t, HO(x)), (t, HO(x)), (b, H(x)))])
    for a, b in zip(rows, rows[1:]):
        for k in range(4): bm.faces.new((a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.01)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=0.01)
    o = add(name, bm, "Armor", 'armor', zone="armor", deck="pseudo")
    drive(o, 2, sign * 230)
    return o


HULL = {1: hull_half(1, "Hull_Side_R"), -1: hull_half(-1, "Hull_Side_L")}
pseudo_deck(1, "Pseudo_Deck_Top"); pseudo_deck(-1, "Pseudo_Deck_Bottom")


def box(name, x0, x1, y0, y1, z0, z1, c, m, **k):
    """Box from drawing pixels; y and z measured from the centre."""
    bm = bmesh.new()
    v = [bm.verts.new((X(x), y * SY, z * SZ)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[i] for i in f])
    return add(name, bm, c, m, **k)


# nozzle recess at the back, and the sliding shield in its closed position (hidden)
for n, a in (("Top", (-160, 160, 63, 73)), ("Bottom", (-160, 160, -73, -63)), ("R", (148, 160, -63, 63)),
             ("L", (-160, -148, -63, 63)), ("Divider", (-4, 4, -63, 63))):
    rc = box("Nozzle_Recess_" + n, 2020, 2170, *a, "Hull", 'hull')
    if n in ("Top", "Bottom"): drive(rc, 2, 230 if n == "Top" else -230)
    elif n in ("R", "L"): drive(rc, 1, 260 if n == "R" else -260); drive(rc, 2, -150)
sh = box("Rear_Shield_Closed", 2176, 2188, -160, 160, -73, 73, "Hull", 'armor')
sh.hide_set(True, view_layer=sc.view_layers[0]); sh.hide_render = True

# deck plates
for i, k in enumerate((0.6, 0.2, -0.2, -0.6)):
    bm = bmesh.new(); l = []; r = []
    for x in (max(40, 40 + (150 * abs(k) - 50) / 0.3125) + 12, 360, 1180, 1240, 1700, 1750, 1960, 2005):
        z = D(x) * k
        w = W(x) - max(0, abs(z) - (H(x) - C(x))) - 8
        l.append(bm.verts.new((X(x), -w * SY, z * SZ))); r.append(bm.verts.new((X(x), w * SY, z * SZ)))
    for j in range(len(l) - 1): bm.faces.new((l[j], l[j + 1], r[j + 1], r[j]))
    add("Deck_Plate_L%d_L%d" % (i + 1, i + 2), bm, "Decks", 'deck')

# ---------------------------------------------------------------- modules
MODULES = []


def module(name, pts, d0, d1, c, m, zone, gap=2.0, z=None):
    """Prism over a plan polygon (pixels, y from the top view), from deck d0 down to deck d1, trimmed to the hull."""
    cx = sum(p[0] for p in pts) / len(pts)
    d = D(cx)
    hi, lo = z or (d * (1 - 0.4 * (d0 - 1)) - gap, d * (1 - 0.4 * d1) + gap)
    bm = bmesh.new(); up = []; dn = []
    for px, py in pts:
        y = PYC - py; lim = zmax(px, y)
        up.append(bm.verts.new((X(px), y * SY, min(hi, lim) * SZ)))
        dn.append(bm.verts.new((X(px), y * SY, max(lo, -lim) * SZ)))
    bm.faces.new(up); bm.faces.new(dn[::-1])
    for i in range(len(pts)):
        j = (i + 1) % len(pts)
        bm.faces.new((up[i], dn[i], dn[j], up[j]))
    o = add(name, bm, c, m, zone=zone, deck="L%d" % d0 if d0 == d1 else "L%d-L%d" % (d0, d1))
    MODULES.append(o)
    return o


def rect(name, x0, y0, x1, y1, d0, d1, c, m, zone, **k):
    return module(name, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)], d0, d1, c, m, zone, **k)


def pair(name, x0, y0, x1, y1, *a, names=("R", "L"), **k):
    """The right flank as drawn, and its mirror on the left."""
    rect("%s_%s" % (name, names[0]), x0, y0, x1, y1, *a, **k)
    rect("%s_%s" % (name, names[1]), x0, 2 * PYC - y1, x1, 2 * PYC - y0, *a, **k)


def mirror(pts): return [(x, 2 * PYC - y) for x, y in pts][::-1]


A = math.radians(29.4)


def diag(lx, ly): return (78.4 + lx * math.cos(A) + ly * math.sin(A), 218.4 - lx * math.sin(A) + ly * math.cos(A))


# front
rect("Nose_Sensors", 62, 290, 197, 350, 3, 3, "Sensors", 'sen', "front")
rect("Front_Magazine", 215, 285, 350, 355, 3, 3, "Ammunition", 'ammo', "front")
rect("Front_Cooling_L2", 215, 285, 350, 355, 2, 2, "Engineering", 'eng', "front")
rect("Front_Cooling_L4", 215, 285, 350, 355, 4, 4, "Engineering", 'eng', "front")
for s, f in (("R", lambda p: p), ("L", mirror)):
    module("Capacitor_Bank_" + s, f([(215, 277), (350, 277), (350, 201)]), 3, 3, "Engineering", 'eng', "front")
    module("Front_Weapons_Deck_" + s, f([diag(30, 4), diag(305, 4), diag(245, 94), diag(90, 94)]), 2, 4, "Weapons", 'wep', "front")
pair("Modular_Bay_Front", 380, 80, 570, 305, 2, 4, "Hangar_Cargo", 'bay', "modular")
for i, (y0, y1) in enumerate(((80, 232), (244, 396), (408, 560))):
    rect("PDC_Magazine_%d" % (i + 1), 590, y0, 740, y1, 2, 4, "Ammunition", 'ammo', "modular")
rect("PDC_Distributor", 748, 262, 806, 378, 2, 4, "Ammunition", 'ammo', "middle")

# lateral weapons decks: end hardpoints, turret well with the interceptors, hangar exits between them
pair("Lateral_Hardpoint_Front", 765, 64, 815, 124, 2, 4, "Weapons", 'wep', "lateral")
pair("Lateral_Hardpoint_Back", 1125, 64, 1175, 124, 2, 4, "Weapons", 'wep', "lateral")
pair("Main_Turret_Well", 921, 64, 1019, 124, 2, 4, "Weapons", 'wep', "lateral")
pair("Hangar_Exit_Front", 818, 64, 918, 130, 2, 3, "Hangar_Cargo", 'hangar', "lateral")
pair("Hangar_Exit_Back", 1022, 64, 1122, 130, 2, 3, "Hangar_Cargo", 'hangar', "lateral")
# hangars: two sections around the turret's motor and transmission, as the document decides
pair("Hangar_Front", 815, 134, 953, 230, 2, 3, "Hangar_Cargo", 'hangar', "middle")
pair("Hangar_Back", 987, 134, 1125, 230, 2, 3, "Hangar_Cargo", 'hangar', "middle")
pair("Main_Turret_Machinery", 956, 128, 984, 230, 2, 3, "Weapons", 'wep', "middle")
pair("Hangar_Workshop", 815, 134, 1125, 230, 4, 4, "Hangar_Cargo", 'bay', "middle")
pair("PDC_Feeder_Front", 775, 134, 811, 230, 2, 4, "Ammunition", 'ammo', "middle")
pair("PDC_Feeder_Back", 1129, 134, 1165, 230, 2, 4, "Ammunition", 'ammo', "middle")
pair("Main_Turret_Growth", 830, 110, 1110, 198, 1, 1, "Growth", 'grow', "middle")

# crew core; the commons follow the side view, the cross-section and the text (the top view differs)
rect("Life_Support", 815, 245, 910, 395, 2, 2, "Habitable", 'hab', "habitable")
rect("CDC_Equipment", 915, 245, 1055, 395, 2, 2, "Habitable", 'hab', "habitable")
rect("Medical", 1060, 245, 1135, 395, 2, 2, "Habitable", 'hab', "habitable")
rect("Engineering_Control", 830, 275, 905, 365, 3, 3, "Habitable", 'core', "habitable")
rect("CDC", 915, 290, 1025, 350, 3, 3, "Habitable", 'core', "habitable")
rect("Captain", 1030, 290, 1055, 350, 3, 3, "Habitable", 'core', "habitable")
rect("Crew_Commons", 815, 245, 980, 395, 4, 4, "Habitable", 'commons', "habitable")
rect("Quarters", 985, 245, 1135, 395, 4, 4, "Habitable", 'hab', "habitable")
rect("Crew_Corridors", 815, 245, 1135, 395, 3, 3, "Habitable", 'core', "habitable", z=(6, -6))
rect("Central_Corridor_Front", 350, 314, 815, 326, 3, 3, "Habitable", 'core', "habitable", z=(6, -6))
rect("Central_Corridor_Back", 1135, 314, 1205, 326, 3, 3, "Habitable", 'core', "habitable", z=(6, -6))

# ammunition, cargo, engineering
pair("Ammo_Feeder", 1195, 100, 1355, 170, 2, 4, "Ammunition", 'ammo', "ammunition")
pair("Cargo_Bay", 1195, 178, 1355, 290, 2, 4, "Hangar_Cargo", 'bay', "cargo")
rect("Central_Magazine", 1205, 296, 1345, 344, 3, 3, "Ammunition", 'ammo', "ammunition")
pair("Battery_Bank", 1375, 100, 1535, 185, 2, 4, "Engineering", 'eng', "engineering", names=("A", "B"))
rect("Cooling_Plant", 1375, 193, 1535, 283, 2, 4, "Engineering", 'eng', "engineering")
rect("Power_Distribution", 1375, 291, 1535, 349, 3, 3, "Engineering", 'eng', "engineering")
rect("Hydraulic_Plant", 1375, 357, 1535, 447, 2, 4, "Engineering", 'eng', "engineering")

# buffer, reactor, drives, rear weapons (the owner will still revise the rear deck)
pair("Reaction_Mass_Tank", 1555, 100, 1695, 230, 1, 5, "Buffer", 'buf', "buffer")
rect("Fusion_Reactor", 1555, 240, 1695, 400, 2, 4, "Hot", 'hot', "hot")
pair("Drive", 1720, 186, 2000, 306, 2, 4, "Hot", 'hot', "hot", names=("A", "B"))
L = [(1705, 96), (1750, 96), (1750, 154), (1960, 154), (1960, 180), (1705, 180)]
module("Rear_Ammo_R", L, 2, 4, "Ammunition", 'ammo', "rear"); module("Rear_Ammo_L", mirror(L), 2, 4, "Ammunition", 'ammo', "rear")
pair("Rear_Weapons_Deck", 1760, 64, 1960, 150, 2, 4, "Weapons", 'wep', "rear")


# ---------------------------------------------------------------- nozzles
def revolve(name, prof, yc, m, closed=False, seg=48):
    bm = bmesh.new()
    rings = [[bm.verts.new((x, yc + r * math.cos(t), r * math.sin(t))) for t in [2 * math.pi * k / seg for k in range(seg)]] for x, r in prof]
    n = len(rings)
    for i in range(n if closed else n - 1):
        a, b = rings[i], rings[(i + 1) % n]
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    o = add(name, bm, "Hot", m, zone="hot")
    o.data.shade_smooth()
    return o


BELL = [(2000, 25), (2025, 25), (2045, 27), (2065, 31.5), (2082, 37), (2108, 44.5), (2135, 52), (2160, 60)]
for s, yc in (("A", 74 * SY), ("B", -74 * SY)):
    n = revolve("Nozzle_" + s, [(X(x), r * SZ) for x, r in BELL], yc, 'nozzle')
    md = n.modifiers.new("Wall", 'SOLIDIFY'); md.thickness = 1.5; md.offset = -1
    for i, x in enumerate((2045, 2082, 2135)):
        R = interp(x, BELL) * SZ + 0.8
        revolve("Nozzle_%s_Coil_%d" % (s, i + 1),
                [(X(x) + 2.2 * math.cos(t), R + 2.2 * math.sin(t)) for t in [2 * math.pi * k / 10 for k in range(10)]], yc, 'coil', True)


# ---------------------------------------------------------------- turrets
def cyl(bm, r0, r1, z0, z1, seg, cx=0.0, cy=0.0):
    a, b = ([bm.verts.new((cx + r * math.cos(t), cy + r * math.sin(t), z)) for t in [2 * math.pi * (k + .5) / seg for k in range(seg)]]
            for r, z in ((r0, z0), (r1, z1)))
    bm.faces.new(a[::-1]); bm.faces.new(b)
    for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))


def turret(name, loc, normal, r, h, blen, brad, m, aim=None, barrels=1):
    normal = Vector(normal).normalized(); aim = Vector(aim or normal).normalized()
    bm = bmesh.new(); cyl(bm, r, r * .95, -h * .5, h * .25, 8); cyl(bm, r * .9, r * .55, h * .25, h, 8)
    o = add(name, bm, "Weapons", m)
    o.matrix_basis = Matrix.Translation(loc) @ normal.to_track_quat('Z', 'Y').to_matrix().to_4x4()
    bm = bmesh.new()
    if barrels == 1:
        cyl(bm, brad, brad, 0, blen, 12); cyl(bm, brad * 1.5, brad * 1.5, blen * .25, blen * .5, 12)
    else:
        for k in range(barrels):
            t = 2 * math.pi * k / barrels
            cyl(bm, brad * .3, brad * .3, 0, blen, 6, brad * math.cos(t), brad * math.sin(t))
    b = add(name + "_Barrel", bm, "Weapons", m, parent=o)
    b.matrix_parent_inverse = o.matrix_basis.inverted()
    b.matrix_basis = Matrix.Translation(Vector(loc) + normal * h * .6) @ aim.to_track_quat('Z', 'Y').to_matrix().to_4x4()
    return o


def wall(px, side, z=0.0): return Vector((X(px), side * W(px) * SY, z * SZ))


NOSE_N = Vector((-180 * SY, 320 * SX, 0)).normalized()          # normal of the front diagonal, right flank
for side, s in ((1, "R"), (-1, "L")):
    out = (0, side, 0)
    turret("Main_Turret_" + s, wall(970, side), out, 24 * SZ, 18 * SZ, 60 * SZ, 4 * SZ, 'gun')
    for i, x in enumerate((939.5, 1000.5)):
        turret("Interceptor_%s_%d" % (s, i + 1), wall(x, side, -60), out, 9 * SZ, 8 * SZ, 18 * SZ, 1.6 * SZ, 'icp')
    # PDCs on the chines, where the cross-section draws them
    for end, xs in (("Front", (782, 804)), ("Back", (1136, 1158))):
        for lv, x, sg in (("High", xs[0], 1), ("Low", xs[1], -1)):
            t = turret("PDC_%s_%s_%s" % (s, end, lv), (X(x), side * 240 * SY, sg * 130 * SZ), (0, side, sg), 8 * SZ, 7 * SZ, 14 * SZ, 1.8 * SZ, 'pdc', barrels=8)
            t.parent = HULL[side]                                  # they sit in the chine, so they move with the hull
    n = Vector((NOSE_N.x, side * NOSE_N.y, 0)); aim = (-math.sin(A), side * math.cos(A), 0)
    turret("Front_Gun_" + s, wall(diag(167.5, 0)[0], side), n, 24 * SZ, 20 * SZ, 54 * SZ, 5.5 * SZ, 'gun', aim)
    for i, lx in enumerate((53, 281)):
        turret("PDC_Front_%s_%d" % (s, i + 1), wall(diag(lx, 0)[0], side), n, 8 * SZ, 7 * SZ, 14 * SZ, 1.8 * SZ, 'pdc', aim, 8)
    for i, x in enumerate((1775, 1832, 1889, 1946)):
        turret("PDC_Rear_%s_%d" % (s, i + 1), wall(x, side), out, 8 * SZ, 7 * SZ, 14 * SZ, 1.8 * SZ, 'pdc', barrels=8)
    for i, x in enumerate((1803.5, 1860.5, 1917.5)):
        turret("Interceptor_Rear_%s_%d" % (s, i + 1), wall(x, side), out, 9 * SZ, 8 * SZ, 18 * SZ, 1.6 * SZ, 'icp')


# ---------------------------------------------------------------- skin: everything fixed to a hull side moves with it
def plate(name, x0, x1, side, z0, z1, c, m, t=2.0, sink=1.0):
    a, b = wall(x0, side), wall(x1, side)
    n = Vector((-(b.y - a.y), b.x - a.x, 0)).normalized()
    if n.y * side < 0: n = -n
    bm = bmesh.new()
    v = [bm.verts.new((p.x + n.x * e, p.y + n.y * e, z * SZ)) for p in (a, b) for e in (-sink, t) for z in (z0, z1)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[i] for i in f])
    return add(name, bm, c, m, parent=HULL[side])


for side, s in ((1, "R"), (-1, "L")):
    plate("Hangar_Door_Front_" + s, 818, 918, side, -28, 88, "Hull", 'exit')
    plate("Hangar_Door_Back_" + s, 1022, 1122, side, -28, 88, "Hull", 'exit')
    plate("Search_Array_Front_" + s, 600, 720, side, -22, 22, "Sensors", 'sen')
    plate("Search_Array_Back_" + s, 1240.5, 1360, side, -22, 22, "Sensors", 'sen')
    plate("Search_Array_Rear_" + s, 1965.7, 2013.7, side, -22, 22, "Sensors", 'sen')
    plate("Passive_Array_" + s, diag(55, 0)[0], diag(180, 0)[0], side, 30, 42, "Sensors", 'sen')
    for n_, x in (("Lateral_1", 901), ("Lateral_2", 1039), ("Rear", 1776), ("Front", diag(211, 0)[0])):
        plate("Fire_Control_%s_%s" % (n_, s), x - 5, x + 5, side, 92 if "Lat" in n_ else 44, 102 if "Lat" in n_ else 54, "Sensors", 'sen', t=5)
    for i in range(9):
        x = 1565 + 15 * i
        p = wall(x, side)
        bm = bmesh.new()
        v = [bm.verts.new((p.x + dx, p.y + side * dy, z * SZ)) for dx in (-.6, .6) for dy in (-1, 12 * SY) for z in (-70, 70)]
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[j] for j in f])
        add("Radiator_%s_%d" % (s, i + 1), bm, "Engineering", 'rad', parent=HULL[side])
    for i, x in enumerate((540, 1210, 1745)):
        bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=8, radius=3)
        bm.transform(Matrix.Translation(wall(x, side, 60)))
        add("Camera_%s_%d" % (s, i + 1), bm, "Sensors", 'cam', parent=HULL[side])
bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=16, v_segments=8, radius=3)
bm.transform(Matrix.Translation((X(40), 0, 20 * SZ)))
add("Camera_Nose", bm, "Sensors", 'cam')

# ---------------------------------------------------------------- reference craft, always at real size
def destroyer(name, px, y, z):
    """200 x 35 m, the example in the design document. The 28 m height is only illustrative."""
    bm = bmesh.new(); rows = []
    for x, w, h0, h1 in ((-100, 3, 10, 16), (-45, 17.5, 0, 24), (70, 17.5, 0, 28), (100, 12, 4, 24)):
        c = min(w * .5, 6)
        rows.append([bm.verts.new((x, a, b)) for a, b in ((-w, h0 + c), (-w, h1 - c), (-w + c, h1), (w - c, h1), (w, h1 - c), (w, h0 + c), (w - c, h0), (-w + c, h0))
                     ] if h1 - h0 > 2 * c else [bm.verts.new((x, a, b)) for a, b in ((-w, 12), (-w, 14), (-w + 1, 16), (w - 1, 16), (w, 14), (w, 12), (w - 1, 10), (-w + 1, 10))])
    for a, b in zip(rows, rows[1:]):
        for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
    bm.faces.new(rows[0]); bm.faces.new(rows[-1])
    o = add(name, bm, "Reference", 'ref')
    o.location = (X(px), y * SY, z * SZ)
    for i_ in range(3): scale_driver(o, "scale", "1/max(v,0.01)", i_)
    return o


for i, y in enumerate((114, 162)): destroyer("Ref_Destroyer_200m_Hangar_%d" % (i + 1), 884, y, -27)
destroyer("Ref_Destroyer_200m_Exit", 868, W(868) + 45, -10)

# ---------------------------------------------------------------- light, world, camera
env = col("Preview")
for name, rot, e in (("Titan_Sun_Key", (42, 0, 205), 3.6), ("Titan_Sun_Fill", (70, 0, 140), 1.6), ("Titan_Sun_Back", (55, 0, 20), 1.2)):
    ld = bpy.data.lights.get(name) or bpy.data.lights.new(name, 'SUN')
    ld.energy = e; ld.angle = 0.05
    o = bpy.data.objects.new(name, ld); env.objects.link(o)
    o.rotation_euler = [math.radians(a) for a in rot]
ld = bpy.data.lights.get("Titan_Sun_Section") or bpy.data.lights.new("Titan_Sun_Section", 'SUN')
ld.energy = 0.8; ld.use_shadow = False                      # reaches the inside for the section view
o = bpy.data.objects.new("Titan_Sun_Section", ld); env.objects.link(o); o.rotation_euler = (math.pi / 2, 0, math.pi / 2)
cd = bpy.data.cameras.get("Titan_Camera") or bpy.data.cameras.new("Titan_Camera")
cd.lens = 50; cd.clip_start = 10; cd.clip_end = 150000
cam = bpy.data.objects.new("Titan_Camera", cd); env.objects.link(cam); cam.parent = root
cam.location = (-2700, 3700, 2000)
cam.rotation_euler = (Vector((-120, 0, 0)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
sc.camera = cam
# flat views that match the drawings; the section camera cuts the ship at the main turrets
for name, loc, rot, scale, near in (("Titan_View_Top", (0, 0, 2000), (0, 0, 0), 3150, 10), ("Titan_View_Side", (0, -3000, 0), (90, 0, 0), 3150, 10),
                                    ("Titan_View_Section", (X(970) + 1000, 0, 0), (90, 0, 90), 620, 1000)):
    c2 = bpy.data.cameras.get(name) or bpy.data.cameras.new(name)
    c2.type = 'ORTHO'; c2.ortho_scale = scale; c2.clip_end = 60000; c2.driver_remove("ortho_scale"); c2.driver_remove("clip_start")
    scale_driver(c2, "ortho_scale", "v*%g" % scale); scale_driver(c2, "clip_start", "v*%g" % near)
    o = bpy.data.objects.new(name, c2); env.objects.link(o); o.parent = root
    o.location = loc; o.rotation_euler = [math.radians(a) for a in rot]
wd = bpy.data.worlds.get("Titan_World") or bpy.data.worlds.new("Titan_World")
if wd.node_tree is None: wd.use_nodes = True
bg = next(n for n in wd.node_tree.nodes if n.type == 'BACKGROUND')
bg.inputs['Color'].default_value = (0.045, 0.055, 0.075, 1); bg.inputs['Strength'].default_value = 1.0
sc.world = wd
sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
sc.view_settings.view_transform = 'Standard'
for area in win.screen.areas:
    if area.type == 'VIEW_3D':
        area.spaces.active.clip_start = 5; area.spaces.active.clip_end = 150000

# ---------------------------------------------------------------- checks
bad = []
for o in MODULES:
    for v in o.data.vertices:
        px = v.co.x / SX + XMID; y = abs(v.co.y) / SY; z = abs(v.co.z) / SZ
        if y > W(px) + .01 or z > H(px) + .01 or z > H(px) - C(px) + W(px) - y + .01: bad.append(o.name); break
print("modules", len(MODULES), "| outside the hull:", sorted(set(bad)) or "none")
for k in sorted({1.0, 1.56, 2.0, 3.0, SHIP_SCALE}):
    print("x%-4g length %5.0f  width %4.0f  height %4.0f  deck %3.0f | hangar section %3.0f x %3.0f x %3.0f, exit %3.0f wide | CDC %3.0f x %3.0f x %3.0f" % (
        k, LENGTH * k, 2 * 264 * SY * k, 2 * (158 + A_PX) * SZ * k, DECK * k,
        138 * SX * k, 96 * SY * k, 116 * SZ * k, 100 * SX * k, 110 * SX * k, 60 * SY * k, 56 * SZ * k))
print("objects", len(TOP.all_objects))
