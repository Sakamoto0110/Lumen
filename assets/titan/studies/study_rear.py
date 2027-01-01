"""STUDY: four ways to protect the back of the Titan. Not a decision; it changes neither the ship model nor the blueprints.

Same five drives, same number of rear weapons (16 PDCs, 8 interceptors) and one sliding shield in every option:
  A  collar:    the armored collar around the nozzles carries the weapons on its rim
  B  side pods: armored pods outside the outer drives carry the weapons and cover the drives from the flanks
  C  shoulder:  most weapons stay on the slope behind the citadel and shoot over the drives; a light collar holds the shield
  D  mix:       the light collar of C, the separate shutters of B, and half of the PDCs on the side walls
Scene "Rear_Study". Headless:  blender -b --factory-startup --python study_rear.py -- --study
Metres; front -X, right +Y, up +Z. Plate thicknesses and densities are assumptions.
"""
import importlib.util, json, math, os, sys
import bpy, bmesh
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__)); RENDER = "--study" in sys.argv
sp = importlib.util.spec_from_file_location("fuso_layout", os.path.join(HERE, "fuso_layout.py")); F = importlib.util.module_from_spec(sp); sp.loader.exec_module(F)
ST = F.stations(); at = lambda x: F.at(ST, x); X0, XE, XC = 1500.0, 4500.0, 5060.0
CW, CH = 900.0, 232.0                                   # collar, half width and half height
S2 = (1, -1)


def slope_normal(x, s): d = (at(x + 5)[1] - at(x - 5)[1]) / 10; v = Vector((-d, 0, 1)).normalized(); return (v.x, 0, s * v.z)


def weapons(o):
    """(kind, position, outward normal)"""
    W = []
    if o == "A":
        for s in S2:
            W += [("pdc", (4985, y, s * CH), (0, 0, s)) for y in (-750, -450, -150, 150, 450, 750)] + [("pdc", (4985, s * CW, z), (0, s, 0)) for z in (-110, 110)]
            W += [("icp", (4700, y, s * CH), (0, 0, s)) for y in (-600, 600)] + [("icp", (x, s * CW, 0), (0, s, 0)) for x in (4640, 4860)]
    if o == "B":
        for s in S2:
            W += [("pdc", (x, y, s * 150), (0, 0, s)) for x in (3650, 4150, 4650) for y in (-1000, 1000)] + [("pdc", (4780, s * 1000, z), (1, 0, 0)) for z in (-95, 95)]
            W += [("icp", (x, s * 1110, 0), (0, s, 0)) for x in (3800, 4450)] + [("icp", (4780, s * 1000, 0), (1, 0, 0)), ("icp", (4150, 0, s * at(4150)[1]), (0, 0, s))]
    if o == "C":
        for s in S2:
            W += [("pdc", (2900, y, s * at(2900)[1]), slope_normal(2900, s)) for y in (-450, -150, 150, 450)] + [("pdc", (4985, y, s * CH), (0, 0, s)) for y in (-750, 0, 750)] + [("pdc", (4985, s * CW, 0), (0, s, 0))]
            W += [("icp", (2350, y, s * at(2350)[1]), slope_normal(2350, s)) for y in (-600, -200, 200, 600)]
    if o == "D":
        for s in S2:
            W += [("pdc", (2900, y, s * at(2900)[1]), slope_normal(2900, s)) for y in (-300, 300)] + [("pdc", (4985, y, s * CH), (0, 0, s)) for y in (-450, 450)]
            W += [("pdc", (4985, s * CW, z), (0, s, 0)) for z in (-110, 110)] + [("pdc", (4250, s * at(4250)[0], z), (0, s, 0)) for z in (-90, 90)]
            W += [("icp", (2350, y, s * at(2350)[1]), slope_normal(2350, s)) for y in (-400, 400)] + [("icp", (x, s * (CW if x > XE else at(x)[0]), 0), (0, s, 0)) for x in (3700, 4680)]
    return W


OPT = dict(A=dict(wall=10, shield=8, pods=False), B=dict(wall=7, shield=8, pods=True), C=dict(wall=5, shield=8, pods=False), D=dict(wall=5, shield=8, pods=False))


def extra_mass(o):
    """(x0, x1, tonnes) added behind the approved layout."""
    p = OPT[o]; st = 7.8; m = [(XE, XC, 2 * (2 * CW + 2 * CH) * (XC - XE) * p["wall"] * st + 4 * 2 * CH * (XC - XE) * 4 * st), (XC - 60, XC, 2 * CW * 2 * CH * p["shield"] * st)]
    if p["pods"]: L = 4780 - 3450; m.append((3450, 4780, 2 * ((2 * 220 + 300) * L * 8 + 2 * 220 * 300 * 8) * st + 2 * L * 200 * 280 * .12))
    return m


def pitch(o=None):
    base = F.mass(); force = F.THRUST_G * F.G * sum(q for _, q, _ in base); M = dict((x, [q, h]) for x, q, h in base)
    for x0, x1, t in (extra_mass(o) if o else []):
        n = max(1, round((x1 - x0) / F.DX))
        for i in range(n): x = x0 + (i + .5) * (x1 - x0) / n; M[x + 1e-4 * (len(M) % 97 + 1)] = [t / n, 150]
    r = F.pitch([(x, q, h) for x, (q, h) in M.items()], force); r["added_Mt"] = sum(t for *_, t in extra_mass(o)) / 1e6 if o else 0
    return r


# ---------------------------------------------------------------- scene
NAME = "Rear_Study"; sc = bpy.data.scenes.get(NAME)
if sc:
    for o in list(sc.collection.all_objects): bpy.data.objects.remove(o, do_unlink=True)
    for c in list(sc.collection.children_recursive): bpy.data.collections.remove(c)
sc = sc or bpy.data.scenes.new(NAME)


def lin(h):
    v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v]


def mat(n, hexcol, rough=.55, metal=.3, emit=0.0):
    m = bpy.data.materials.get("RS_" + n) or bpy.data.materials.new("RS_" + n)
    if m.node_tree is None: m.use_nodes = True
    b = next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); rgb = (*lin(hexcol), 1)
    for k, v in (('Base Color', rgb), ('Roughness', rough), ('Metallic', metal), ('Emission Color', rgb), ('Emission Strength', emit)): b.inputs[k].default_value = v
    m.diffuse_color = rgb
    return m


M = dict(hull=mat("Hull", "56606b"), collar=mat("Collar", "a98d66"), shield=mat("Shield", "d9b36a", .4, .5), noz=mat("Nozzle", "7a45a0", .35, .5), coil=mat("Coil", "dcc2ea", .3, .3, .5),
         pdc=mat("PDC", "f2f4f7", .5, .1, .35), icp=mat("Interceptor", "e8443a", .5, .1, .25), thr=mat("Thruster", "27b9e0", .5, .1, .4), inner=mat("Recess", "20252b", .8, .1))


def add(n, bm, m, c, smooth=False):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
    o = bpy.data.objects.new(n, me); c.objects.link(o)
    if smooth: me.shade_smooth(); me.set_sharp_from_angle(angle=math.radians(35))
    return o


def box(n, x0, x1, y0, y1, z0, z1, m, c):
    bm = bmesh.new(); p = [bm.verts.new((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([p[i] for i in f])
    return add(n, bm, m, c)


def loft(n, rows, m, c):
    bm = bmesh.new(); R = [[bm.verts.new(v) for v in r] for r in rows]; k = len(rows[0])
    for a, b in zip(R, R[1:]):
        for i in range(k): bm.faces.new((a[i], a[(i + 1) % k], b[(i + 1) % k], b[i]))
    bm.faces.new(R[0]); bm.faces.new(R[-1]); return add(n, bm, m, c)


def octa(x, w, h, c, y0=0.0): return [(x, y0 + y, z) for y, z in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))]


def spin(n, loc, d, prof, m, c, seg=20, caps=True, smooth=False):
    bm = bmesh.new(); R = [[bm.verts.new((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)] for z, r in prof]
    for a, b in zip(R, R[1:]):
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    if caps: bm.faces.new(R[0]); bm.faces.new(R[-1])
    o = add(n, bm, m, c, smooth); o.matrix_world = Matrix.Translation(loc) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4(); return o


GAP = 4200.0; COL = {}; SHUT = {}; STAT = {}
for oi, (o, p) in enumerate(OPT.items()):
    c = bpy.data.collections.new("Rear_" + o); sc.collection.children.link(c); COL[o] = c; solid = []
    xs = [X0] + [q[0] for q in ST if q[0] > X0]; solid.append(loft(o + "_Hull", [octa(x, *at(x)) for x in xs], 'hull', c))
    for i, y in enumerate(F.DRIVES):
        n = spin("%s_Nozzle_%d" % (o, i + 1), (XE - 10, y, 0), (1, 0, 0), [(0, 58), (60, 62), (170, 88), (320, 124), (510, 160)], 'noz', c, 36, False, True); n.modifiers.new("W", 'SOLIDIFY').thickness = 6
        for x, r in ((60, 67), (190, 99), (400, 146)): spin("%s_Coil_%d_%d" % (o, i + 1, x), (XE - 10 + x, y, 0), (1, 0, 0), [(-7, r), (-7, r + 10), (7, r + 10), (7, r), (-7, r)], 'coil', c, 36, False)
    # collar: one wide recess with dividers between the nozzles, so that one hit does not reach them all
    t = 26
    for s in S2:
        solid.append(box("%s_Collar_%s" % (o, "Top" if s > 0 else "Bottom"), XE, XC, -CW, CW, *sorted((s * (CH - t), s * CH)), 'collar', c)); solid.append(box("%s_Collar_%s" % (o, "R" if s > 0 else "L"), XE, XC, *sorted((s * (CW - t), s * CW)), -CH + t, CH - t, 'collar', c))
    for y in (-525, -175, 175, 525): solid.append(box("%s_Divider_%d" % (o, y), XE, XC - 30, y - 7, y + 7, -CH + t, CH - t, 'inner', c))
    # shield: A and C close with two segmented lids from the roof and the floor; B has one shutter per nozzle
    shut = []
    if o in "BD":
        for i, y in enumerate(F.DRIVES): shut.append(box("%s_Shutter_%d" % (o, i + 1), XC - 24, XC - 4, y - 166, y + 166, -CH + t, CH - t, 'shield', c))
    else:
        n = 4; hgt = (CH - t) / n
        for s in S2:
            for k in range(n): shut.append(box("%s_Lid_%s_%d" % (o, "Top" if s > 0 else "Bottom", k + 1), XC - 24, XC - 4, -CW + t, CW - t, *sorted((s * (k * hgt + 2), s * ((k + 1) * hgt - 2))), 'shield', c))
    SHUT[o] = shut
    if p["pods"]:
        for s in S2: solid.append(loft("B_Pod_" + "RL"[s < 0], [octa(3200, 40, 60, 10, s * 880), octa(3450, 110, 150, 40, s * 1000), octa(4780, 110, 150, 40, s * 1000)], 'collar', c))
    for x0, x1 in (F.THR[1],):
        for i in range(4):
            x = x0 + (x1 - x0) * (i + .5) / 4; w_, h_, ch_ = at(x)
            for fr in (.3, .75):
                for sy in S2:
                    for s in S2: spin("%s_Pitch_%d_%d_%d_%d" % (o, i, fr * 100, sy, s), (x, sy * fr * (w_ - ch_), s * (h_ - 10)), (0, 0, s), [(0, 42), (32, 58)], 'thr', c, 16)
    W = weapons(o)
    for i, (k, pos, nrm) in enumerate(W):
        if k == "pdc": spin("%s_PDC_%02d" % (o, i), pos, nrm, [(-4, 34), (34, 30), (34, 12), (74, 11)], 'pdc', c, 10)
        else: spin("%s_Interceptor_%02d" % (o, i), pos, nrm, [(-4, 52), (46, 44), (46, 18), (104, 15)], 'icp', c, 10)
    # ------------------------------------------------------------ coverage: which weapons reach a point 2 km from the nozzles, the last stretch of a missile
    vs, fs = [], []
    for ob in solid:
        b0 = len(vs); vs += [ob.matrix_world @ v.co for v in ob.data.vertices]; fs += [tuple(b0 + i for i in q.vertices) for q in ob.data.polygons]
    tree = BVHTree.FromPolygons(vs, fs); D = Vector((4780, 0, 0)); R = 2000.0; N = 2600; grid = []; who = []
    for i in range(N):                                                    # even points on the half sphere behind the ship
        u = (i + .5) / N; az = math.pi * (1 + 5 ** .5) * i; th = math.acos(1 - u); d = Vector((math.cos(th), math.sin(th) * math.cos(az), math.sin(th) * math.sin(az))); P = D + d * R; hit = [0, 0]; mine = []
        for wi, (k, pos, nrm) in enumerate(W):
            n_ = Vector(nrm); a = Vector(pos) + n_ * 60; v = P - a
            if v.normalized().dot(n_) < math.sin(math.radians(-3)): continue
            if tree.ray_cast(a, v.normalized(), v.length)[0] is None:
                hit[k == "icp"] += 1
                if k == "pdc": mine.append(wi)
        grid.append((math.degrees(th), math.degrees(az) % 360, hit[0], hit[1])); who.append((math.degrees(th), mine))
    free = [g for g in grid if g[0] > 12]                                  # inside 12 degrees the exhaust does the job
    STAT[o] = dict(pitch=pitch(o), pdc_avg=sum(g[2] for g in free) / len(free), icp_avg=sum(g[3] for g in free) / len(free), none=sum(g[2] + g[3] == 0 for g in free) / len(free), pdc_min=min(g[2] for g in free),
                   two_pdc=sum(g[2] >= 2 for g in free) / len(free), three_pdc=sum(g[2] >= 3 for g in free) / len(free), both=sum(g[2] >= 2 and g[3] >= 1 for g in free) / len(free),
                   behind=min([g[2] for g in grid if g[0] < 30]), flank_w=[g[2] for g in free if g[0] > 75 and min(abs(g[1]), abs(g[1] - 180), abs(g[1] - 360)) < 15],
                   grid=[(round(a, 1), round(b, 1), x, y) for a, b, x, y in grid])
    pd = [i for i, w in enumerate(W) if w[0] == "pdc"]; near = {i: {j for j in pd if (Vector(W[i][1]) - Vector(W[j][1])).length <= 320} for i in pd}; seen = [m for t_, m in who if t_ > 12]
    worst = min(near, key=lambda i: sum(sum(1 for j in m if j not in near[i]) for m in seen)); gone = near[worst]
    level = [(len(m)) for (t_, m), g in zip(who, grid) if t_ > 12 and abs(math.sin(math.radians(g[0])) * math.sin(math.radians(g[1]))) < math.sin(math.radians(6))]      # the band level with the ship
    STAT[o].update(level_avg=sum(level) / len(level), level_min=min(level), level_weak=sum(v < 2 for v in level) / len(level)); STAT[o].update(one_hit=max(len(v) for v in near.values()), after_avg=sum(sum(1 for j in m if j not in gone) for m in seen) / len(seen), after_min=min(sum(1 for j in m if j not in gone) for m in seen),
                   distance=sum((Vector(W[i][1]) - D).length for i in pd) / len(pd))
    q = STAT[o]["flank_w"]; STAT[o]["flank_avg"] = sum(q) / len(q); del STAT[o]["flank_w"]
    for ob in list(c.objects): ob.matrix_world = Matrix.Translation((0, -oi * GAP, 0)) @ ob.matrix_world
STAT["base"] = dict(pitch=pitch())
for o, q in STAT.items(): print(o, {k: ({a: round(b, 3) for a, b in v.items()} if isinstance(v, dict) else round(v, 3)) for k, v in q.items() if k != "grid"})

env = bpy.data.collections.new("Rear_Preview"); sc.collection.children.link(env)
for nm, rot, e in (("RS_Key", (48, 0, 62), 3.2), ("RS_Fill", (65, 0, 150), 1.4), ("RS_Back", (80, 0, 95), 1.0)):
    l = bpy.data.lights.get(nm) or bpy.data.lights.new(nm, 'SUN'); l.energy = e; l.angle = .1; ob = bpy.data.objects.new(nm, l); env.objects.link(ob); ob.rotation_euler = [math.radians(a) for a in rot]
wd = bpy.data.worlds.get("RS_World") or bpy.data.worlds.new("RS_World")
if wd.node_tree is None: wd.use_nodes = True
next(q for q in wd.node_tree.nodes if q.type == 'BACKGROUND').inputs['Color'].default_value = (0.10, 0.12, 0.15, 1); sc.world = wd; sc.view_settings.view_transform = 'Standard'
cd = bpy.data.cameras.get("RS_Camera") or bpy.data.cameras.new("RS_Camera"); cd.lens = 45; cd.clip_start = 20; cd.clip_end = 60000; cam = bpy.data.objects.new("RS_Camera", cd); env.objects.link(cam); sc.camera = cam


def look(loc, tgt): cam.location = loc; cam.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


def shield(closed):
    for q in SHUT.values():
        for ob in q: ob.hide_render = not closed; ob.hide_viewport = not closed


if RENDER:
    out = os.path.join(HERE, "renders", "work", "study_rear"); os.makedirs(out, exist_ok=True); json.dump(STAT, open(os.path.join(out, "stats.json"), "w"))
    try: sc.render.engine = 'BLENDER_EEVEE'
    except TypeError: pass
    sc.render.film_transparent = True; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    if bpy.context.window: bpy.context.window.scene = sc
    for oi, o in enumerate(OPT):
        for q in OPT: COL[q].hide_render = q != o
        for closed, loc, tgt, res, nm in ((False, (7900, -2500, 1500), (3650, -60, -20), (1260, 820), "open"), (True, (7900, -2500, 1500), (3650, -60, -20), (1260, 820), "closed")):
            shield(closed); look((loc[0], loc[1] - oi * GAP, loc[2]), (tgt[0], tgt[1] - oi * GAP, tgt[2])); sc.render.resolution_x, sc.render.resolution_y = res
            sc.render.filepath = os.path.join(out, "%s_%s.png" % (o, nm)); bpy.ops.render.render(write_still=True, scene=sc.name)
    for q in OPT: COL[q].hide_render = False
    sc.render.film_transparent = False; sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
shield(False); look((15500, -15500, 8200), (3400, -GAP * 1.5, -100))
if RENDER: bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "study_rear.blend"), compress=True)
