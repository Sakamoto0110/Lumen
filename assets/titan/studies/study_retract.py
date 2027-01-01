"""Study: can every weapon of the Titan sink into the hull and hide behind a closed armor door? Nothing here is decided.

It reads the current layout, ../source/fuso_layout.py, and changes nothing in the ship. Each weapon folds its barrels, sinks until all of it is
under the armor, and the script lists the modules it would run into. Sizes are the ones drawn in ../source/build.py; the barrels of the PDCs and
interceptors are simplified. How the doors move is not modelled.

    python study_retract.py                                                                        the table, and renders/study_retract/stats.json
    blender -b --factory-startup --python-exit-code 1 --python study_retract.py -- --render --save        also the views and study_retract.blend
Then sheet_retract.py puts the views together. In the .blend, frame 0 is ready to fire and frame 100 is hidden.
"""
import importlib.util, json, math, os, sys

HERE = os.path.dirname(os.path.abspath(__file__)); OUT = os.path.join(HERE, "renders", "study_retract")
sys.dont_write_bytecode = True
sp_ = importlib.util.spec_from_file_location("fuso_layout_now", os.path.join(HERE, "..", "source", "fuso_layout.py")); F = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(F)
ST = F.stations(); XT = F.A + F.T; GAP = 5.0             # clearance under the inside of the armor
TG = F.TOP_GUN


def at(x): return F.at(ST, x)


# Each kind in its own frame: Z out of the hull, X where the barrels point when folded, origin on the skin.
# body: revolved profile (z, radius). barrels: pivot (x, y, z), profile along the barrel, angle ready and folded. own: modules made for the weapon
gz = TG["rise"]
KIND = {
    "top": dict(body=[(gz - 123, 190), (gz - 70, 190)], hood=TG["hood"], hood_z=gz, barrels=[((0, 0, gz), TG["barrel"], 10, -4.5)], own=("Top_Gun_Well",)),
    "main": dict(body=[(-30, 205), (40, 190), (40, 165), (120, 95)], barrels=[((0, y, 70), [(0, 34), (190, 34), (191, 24), (560, 20)], 56, 0) for y in (-75, 0, 75)], own=("Turret_Well",)),
    "front": dict(body=[(-25, 85), (20, 78), (45, 50)], barrels=[((0, 0, 25), [(0, 20), (120, 20), (121, 14), (330, 12)], 35, 0)], own=("Front_Weapons_Deck",)),
    "icp": dict(body=[(0, 46), (44, 38)], barrels=[((-20, 0, 22), [(0, 16), (72, 13)], 50, 0)], own=()),
    "pdc": dict(body=[(-4, 24), (26, 20)], barrels=[((-12, 0, 14), [(0, 10), (44, 9)], 40, 0)], own=("Front_Weapons_Deck",)),
}


def unit(v): l = math.sqrt(sum(c * c for c in v)); return tuple(c / l for c in v)
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def slope(x, i): return (at(x + 5)[i] - at(x - 5)[i]) / 10


def weapons():
    """name, kind, place on the skin, outward normal, folding direction."""
    W = [("Top_Gun", "top", (TG["x"], 0, at(TG["x"])[1]), (0, 0, 1), (-1, 0, 0))]
    for s, f in ((1, "R"), (-1, "L")):
        W += [("Main_Turret_" + f, "main", (XT, s * at(XT)[0], 0), (0, s, 0), (-1, 0, 0)), ("Front_Gun_" + f, "front", (-2775, s * at(-2775)[0], 0), (0, s, 0), (-1, 0, 0))]
        W += [("ICP_%s_%d" % (f, i + 1), "icp", (XT + dx, s * at(XT + dx)[0], 0), (0, s, 0), (1, 0, 0)) for i, dx in enumerate(F.INTERCEPTORS)]
    for i, x in enumerate(F.PDC_X):
        w, h, c = at(x)
        for s in (1, -1):
            for g in (1, -1): W.append(("PDC_%02d_%s%s" % (i + 1, "TB"[g < 0], "RL"[s < 0]), "pdc", (x, s * (w - c / 2), g * (h - c / 2)), unit((0, s, g)), (1, 0, 0)))
    for i, (k, p, n) in enumerate(F.rear_weapons()): W.append(("Rear_%s_%02d" % (k.upper(), i + 1), k, p, unit(n), (1, 0, 0) if abs(n[0]) < .01 else unit((n[2], 0, -n[0]))))
    return W


BOX = []
for n_, x0_, x1_, y0_, y1_, z_, *_ in F.blocks():
    a_, b_ = F.zr(z_); BOX += [(n_, x0_, x1_, p, q, a_, b_) for p, q in (((y0_, y1_),) if y0_ < 0 else ((y0_, y1_), (-y1_, -y0_)))]


def frame(p, n, u):
    v = cross(n, u); return lambda q, sink=0.0: tuple(p[i] + u[i] * q[0] + v[i] * q[1] + n[i] * (q[2] - sink) for i in range(3))


def ring(o, d, r, k=24):
    """Points on and inside a circle around o, across d (both in the weapon's frame)."""
    a = unit(cross(d, (0, 1, 0)) if abs(d[1]) < .9 else (1, 0, 0)); b = cross(d, a)
    return [tuple(o[j] + f * r * (a[j] * math.cos(2 * math.pi * i / k) + b[j] * math.sin(2 * math.pi * i / k)) for j in range(3)) for f in (1, .5, 0) for i in range(k)]


def solid(kind, part=None):
    """Sample points of the folded weapon."""
    K = KIND[kind]; P = []

    def tube(o, d, prof):
        for (a, r1), (b, r2) in zip(prof, prof[1:]):
            m = max(1, int(abs(b - a) / 10))
            for i in range(m + 1): t = i / m; P.extend(ring(tuple(o[j] + d[j] * (a + (b - a) * t) for j in range(3)), d, r1 + (r2 - r1) * t))
    tube((0, 0, 0), (0, 0, 1), K["body"])
    if "hood" in K:
        for (x0, w0, z0), (x1, w1, z1) in zip(K["hood"], K["hood"][1:] + K["hood"][:1]):
            P.extend((-(x0 + (x1 - x0) * i / 12), (w0 + (w1 - w0) * i / 12) * j / 8, K["hood_z"] + z0 + (z1 - z0) * i / 12) for i in range(13) for j in range(-8, 9))
    if part != "body":
        for o, prof, _, e in K["barrels"]: e = math.radians(e); tube(o, (math.cos(e), 0, math.sin(e)), prof)
    return P


def room(q):
    """How far a point is inside the armor."""
    w, h, c = F.inner(q[0]); y, z = abs(q[1]), abs(q[2]); return min(w - y, h - z, (w + h - c - y - z) / math.sqrt(2))


def touches(P, own):
    H = {}
    for x, y, z in P:
        for n, x0, x1, y0, y1, z0, z1 in BOX:
            if x0 < x < x1 and y0 < y < y1 and z0 < z < z1: H[n] = max(H.get(n, 0), min(x - x0, x1 - x, y - y0, y1 - y, z - z0, z1 - z))
    return {n: round(v) for n, v in sorted(H.items(), key=lambda t: -t[1]) if v > 1 and not n.startswith(own or ("\0",))}


SHAPE = {k: solid(k) for k in KIND}; BODY = {k: solid(k, "body") for k in KIND}


def study(name, kind, p, n, u):
    """How far the weapon sinks, what it runs into, and the free depth left under it for its lift and motors."""
    G = frame(p, n, u); K = KIND[kind]
    if p[0] > F.COLLAR["x0"]: return dict(state="none", sink=None, hits={}, below=0)      # on the recess around the nozzles: a wall 26 m thick, with the nozzles behind it
    s = 0.0
    while min(room(G(q, s)) for q in SHAPE[kind]) < GAP: s += 1; assert s < 400, name
    hits = touches([G(q, s) for q in SHAPE[kind]], K["own"]); foot = min(z for z, _ in K["body"]); r = K["body"][0][1]; d = 0
    W = [b for b in BOX if b[0].startswith(K["own"] or ("\0",))]; water = ("Water_Belt",)
    while d < 500:                                            # down from the foot of the folded weapon, inside its own well or through what is free
        P = [G(q, s) for q in ring((0, 0, foot - d - 5), (0, 0, 1), r)]
        if kind in ("top", "main", "front") and not all(any(b[1] <= x <= b[2] and b[3] <= y <= b[4] and b[5] <= z <= b[6] for b in W) for x, y, z in P): break
        if [h for h in touches(P, K["own"]) if not h.startswith(water)]: break
        d += 5
    return dict(state="none" if any(h.startswith("Drive") for h in hits) else "change" if hits else "fits", sink=s, hits=hits, below=d)      # a drive cannot make room


def moved(dx):
    """An interceptor mount beside a main turret, dx from it: what it touches, for the proposal."""
    return study("", "icp", (XT + dx, at(XT + dx)[0], 0), (0, 1, 0), (1, 0, 0))


W = weapons(); R = {}; done = {}
for n, k, p, v, u in W:                                       # left and right are the same
    q = (k, p[0], abs(p[1]), p[2]); done[q] = done.get(q) or study(n, k, p, v, u); R[n] = dict(done[q])
tip = max(o[0] + prof[-1][0] for o, prof, *_ in KIND["main"]["barrels"]); SLOT = 74      # reach of the folded main barrels, and half width of an interceptor's slot
near = [dx for dx in F.INTERCEPTORS if dx < 0 and -dx - SLOT < tip + 15]                  # front mounts in the way of the barrels
MOVE = {dx: dx - 100 for dx in F.INTERCEPTORS if dx < 0}                                   # proposal: both front mounts 100 m forward
for dx in near:
    for f in "RL": R["ICP_%s_%d" % (f, F.INTERCEPTORS.index(dx) + 1)].update(state="change", barrels=True)
assert all(-v - SLOT >= tip + 10 for v in MOVE.values()) and all(set(moved(v)["hits"]) and all(h.startswith("Water_Belt") for h in moved(v)["hits"]) for v in MOVE.values())

try: import bpy, bmesh
except ImportError: bpy = None
if not bpy:
    seen = {}
    for n, k, p, *_ in W: r = R[n]; seen.setdefault((k, r["state"], r["sink"], r["below"], json.dumps(r["hits"]), r.get("barrels", False)), []).append(n)
    for (k, st, s, b, h, t), ns in seen.items(): print("%-6s %-7s sinks %-5s below %-4s %s %s%s" % (k, st, s, b, h, "in the way of the main barrels " if t else "", ", ".join(ns[:6]) + (" ... %d" % len(ns) if len(ns) > 6 else "")))
    count = {k: {q: sum(1 for w in W if w[1] == k and R[w[0]]["state"] == q) for q in ("fits", "change", "none")} for k in KIND}; print(count)
os.makedirs(OUT, exist_ok=True)
json.dump(dict(weapons=[dict(name=n, kind=k, at=[round(c, 1) for c in p], **R[n]) for n, k, p, *_ in W], barrel_tip=tip, move=[[a, b] for a, b in MOVE.items()], stations=[list(s) for s in ST], recess=[F.COLLAR[k] for k in ("x0", "x1", "w", "h")]), open(os.path.join(OUT, "stats.json"), "w", encoding="utf-8"), indent=1)

if not bpy: sys.exit(0)
from mathutils import Matrix, Vector

NAME = "Titan_Retract"; sc = bpy.data.scenes.new(NAME)
if bpy.app.background:
    for s in [s for s in bpy.data.scenes if s != sc]: bpy.data.scenes.remove(s)
    if bpy.context.window: bpy.context.window.scene = sc
COL = {}


def col(n):
    if n not in COL: COL[n] = bpy.data.collections.new(n); sc.collection.children.link(COL[n])
    return COL[n]


def mat(n, h, a=1.0):
    m = bpy.data.materials.new("SR_" + n); rgb = [((c / 255 + .055) / 1.055) ** 2.4 for c in bytes.fromhex(h)]; m.diffuse_color = (*rgb, a)
    b = next((q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'), None) if m.node_tree else None
    if b: b.inputs['Base Color'].default_value = (*rgb, 1); b.inputs['Alpha'].default_value = a
    return m


M = dict(fits=mat("Fits", "3fbf7f"), change=mat("Needs_A_Change", "f2a33a"), none=mat("No_Room", "e5484d"), gun=mat("Gun", "ff5a4f"), other=mat("Other_Weapon", "ffd34d"), armor=mat("Armor", "b4bfca"), door=mat("Door", "f4f7fa"), around=mat("Around", "6f95c4"), hit=mat("In_The_Way", "ffa62e"), hull=mat("Hull", "8fa3b8", .12))


def obj(n, bm, m, c, parent=None):
    if isinstance(bm, bmesh.types.BMesh): bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free()
    else: me = bm
    if not me.materials: me.materials.append(None)
    o = bpy.data.objects.new(n, me); col(c).objects.link(o); o.material_slots[0].link = 'OBJECT'; o.material_slots[0].material = M[m]; o.parent = parent; return o


def tube_mesh(n, prof, seg=32):
    bm = bmesh.new(); R_ = [[bm.verts.new((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)] for z, r in prof]
    for a, b in zip(R_, R_[1:]):
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    bm.faces.new(R_[0]); bm.faces.new(R_[-1]); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); return me


def hood_mesh(K):
    bm = bmesh.new(); rows = [[bm.verts.new((-x, s * y, K["hood_z"] + z)) for x, y, z in K["hood"]] for s in (1, -1)]; n = len(K["hood"]); bm.faces.new(rows[0]); bm.faces.new(rows[1])
    for i in range(n): j = (i + 1) % n; bm.faces.new((rows[0][i], rows[0][j], rows[1][j], rows[1][i]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new("Hood"); bm.to_mesh(me); bm.free(); return me


MESH = {k: dict(body=tube_mesh(k + "_Body", K["body"], 12 if k in ("icp", "pdc") else 8 if k != "top" else 24), barrels=[tube_mesh(k + "_Barrel", prof, 16) for _, prof, *_ in K["barrels"]], hood=hood_mesh(K) if "hood" in K else None) for k, K in KIND.items()}


def place(p, n, u): n, u = Vector(n), Vector(u); return Matrix.Translation(p) @ Matrix((u, n.cross(u), n)).transposed().to_4x4()


def arm(name, kind, p, n, u, sink, m, c):
    """The weapon, with its movement on the timeline: barrels fold (0 to 40), then it sinks (40 to 85)."""
    K = KIND[kind]; base = bpy.data.objects.new(name, None); base.empty_display_size = 20; col(c).objects.link(base); base.matrix_basis = place(p, n, u)
    lift = bpy.data.objects.new(name + "_Lift", None); lift.empty_display_size = 10; col(c).objects.link(lift); lift.parent = base
    obj(name + "_Body", MESH[kind]["body"], m, c, lift)
    if MESH[kind]["hood"]: obj(name + "_Hood", MESH[kind]["hood"], m, c, lift)
    for i, ((x, y, z), _, ready, folded) in enumerate(K["barrels"]):
        o = obj("%s_Barrel_%d" % (name, i + 1), MESH[kind]["barrels"][i], m, c, lift); o.location = (x, y, z)
        for f, a in ((0, ready), (40, folded if sink is not None else ready)): o.rotation_euler = (0, math.radians(90 - a), 0); o.keyframe_insert("rotation_euler", frame=f)
    for f, s in ((40, 0), (85, sink or 0)): lift.location = (0, 0, -s); lift.keyframe_insert("location", frame=f)
    return base


def shell(n, x0, x1, c):
    """The armor between x0 and x1, as a solid."""
    bm = bmesh.new(); xs = sorted({x0, x1, *[s[0] for s in ST if x0 < s[0] < x1]}); rows = []
    for x in xs:
        rows.append([[bm.verts.new((x, y, z)) for y, z in ((w, h - k), (w - k, h), (k - w, h), (-w, h - k), (-w, k - h), (k - w, -h), (w - k, -h), (w, k - h))] for w, h, k in (at(x), F.inner(x))])
    for a, b in zip(rows, rows[1:]):
        for t in (0, 1):
            for k in range(8): j = (k + 1) % 8; bm.faces.new((a[t][k], a[t][j], b[t][j], b[t][k]))
    for e in (rows[0], rows[-1]):
        for k in range(8): j = (k + 1) % 8; bm.faces.new((e[0][k], e[0][j], e[1][j], e[1][k]))
    return obj(n, bm, "armor", c)


def box(n, b, m, c):
    bm = bmesh.new(); p = [bm.verts.new((x, y, z)) for x in b[:2] for y in b[2:4] for z in b[4:]]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([p[i] for i in f])
    return obj(n, bm, m, c)


def solve(o, tools):
    """Applies booleans to o: (operation, object), and removes the tools."""
    for op, t in tools: q = o.modifiers.new("b", 'BOOLEAN'); q.operation = op; q.object = t; q.solver = 'EXACT'
    bpy.context.view_layer.update(); me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); o.modifiers.clear(); o.data = me
    if not me.materials: me.materials.append(None)


def opening(kind, w, c):
    """The hole in the armor: round for the body and long for the folded barrels, in the weapon's frame."""
    K = KIND[kind]; r = max(q for _, q in K["body"]) + 6; parts = []; deep, high = (-260, 160) if kind in ("top", "main") else (-70, 60)
    if kind == "top": x0, x1 = -max(h[0] for h in K["hood"]) - 8, -min(h[0] for h in K["hood"]) + 8; parts.append((x0, x1, -138, 138))
    else: parts.append(r)
    o, prof, *_ = K["barrels"][0]; half = max(abs(q[0][1]) for q in K["barrels"]) + max(q[1] for q in prof) + 6; parts.append((0, o[0] + prof[-1][0] + 10, -half, half)); out = []
    for i, q in enumerate(parts):
        t = obj("cut", tube_mesh("cut", [(deep, q), (high, q)], 48), "door", c) if isinstance(q, (int, float)) else box("cut", (*q, deep, high), "door", c); t.matrix_basis = place(*w[2:]); out.append(t)
    return out


def section(tag, w, x0, x1, keep, skip=()):
    """Cutaway around one weapon: the armor with its opening, its closed door, and the modules inside the box keep (y0, y1, z0, z1)."""
    c = "Cut_" + tag; region = (x0, x1, *keep); P = R[w[0]]; holes = opening(w[1], w, c); cut = box("cut", (x0 - 1, x1 + 1, *keep), "armor", c); a = shell(c + "_Armor", x0, x1, c); d = shell(c + "_Door", x0, x1, c)
    both = obj("cut", tube_mesh("cut", [(0, 1), (1, 1)], 3), "door", c); solve(both, [('UNION', h) for h in holes]); bm = bmesh.new(); bm.from_mesh(both.data)
    tri = [v for v in bm.verts if (both.matrix_world @ v.co).length < 3]; bmesh.ops.delete(bm, geom=tri, context='VERTS'); bm.to_mesh(both.data); bm.free()
    solve(a, [('INTERSECT', cut), ('DIFFERENCE', both)]); solve(d, [('INTERSECT', cut), ('INTERSECT', both)]); d.material_slots[0].link = 'OBJECT'; d.material_slots[0].material = M["door"]
    for o in (a,): o.material_slots[0].link = 'OBJECT'; o.material_slots[0].material = M["armor"]
    for o in [*holes, cut, both]: bpy.data.objects.remove(o, do_unlink=True)
    for f, hide in ((0, True), (90, False)): d.hide_render = d.hide_viewport = hide; d.keyframe_insert("hide_render", frame=f); d.keyframe_insert("hide_viewport", frame=f)
    for n, *b in BOX:
        if n.startswith(KIND[w[1]]["own"] or ("\0",)) or n in skip: continue
        q = [max(b[0], x0), min(b[1], x1), max(b[2], keep[0]), min(b[3], keep[1]), max(b[4], keep[2]), min(b[5], keep[3])]
        if all(q[i + 1] - q[i] > 1 for i in (0, 2, 4)): box(c + "_" + n, q, "hit" if n in P["hits"] else "around", c)
    arm(c + "_Gun", w[1], *w[2:], P["sink"], "gun", c); return c


def rear(x0, x1):
    """The outer drive and the side of the nozzle recess, with the four kinds of mounts that have no room behind them. Cut at the middle of L3."""
    c = "Cut_Rear"; C = F.COLLAR; q = (560, 960, -240, 0); a = shell(c + "_Armor", x0, C["x0"], c); cut = box("cut", (x0 - 1, C["x1"], *q), "armor", c); solve(a, [('INTERSECT', cut)])
    e = C["x0"] - 10; k = F.DRIVES[-1]; nozzle = obj(c + "_Nozzle", tube_mesh("Nozzle", [(0, 58), (60, 62), (170, 88), (320, 124), (510, 160)], 48), "hit", c); nozzle.matrix_basis = place((e, k, 0), (1, 0, 0), (0, 1, 0)); solve(nozzle, [('INTERSECT', cut)])
    for o, m in ((a, "armor"), (nozzle, "hit")): o.material_slots[0].link = 'OBJECT'; o.material_slots[0].material = M[m]
    bpy.data.objects.remove(cut, do_unlink=True); box(c + "_Recess", (C["x0"], C["x1"], C["w"] - C["wall"], C["w"], -C["h"], 0), "armor", c)
    for n, *b in BOX:
        v = [max(b[0], x0), min(b[1], C["x1"]), max(b[2], q[0]), min(b[3], q[1]), max(b[4], q[2]), min(b[5], q[3])]
        if all(v[i + 1] - v[i] > 1 for i in (0, 2, 4)): box(c + "_" + n, v, "hit" if n == "Drive_Outer" else "around", c)
    for w in W:
        if w[0].startswith("Rear_") and R[w[0]]["state"] == "none" and w[2][1] > 860 and w[2][2] <= 0: arm(c + "_" + w[0], *w[1:], R[w[0]]["sink"], "gun", c)
    return c


BY = {w[0]: w for w in W}
for w in W: arm(*w, R[w[0]]["sink"], R[w[0]]["state"], "All_Weapons")
bm = bmesh.new(); rows = [[bm.verts.new((x, y, z)) for y, z in ((w, h - k), (w - k, h), (k - w, h), (-w, h - k), (-w, k - h), (k - w, -h), (w - k, -h), (w, k - h))] for x, w, h, k in ST]
for a, b in zip(rows, rows[1:]):
    for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
bm.faces.new(rows[0]); bm.faces.new(rows[-1]); obj("Hull", bm, "hull", "Hull_Outline")
gx = TG["x"]; fx = -2775; px = BY["PDC_13_TR"][2][0]
VIEWS = {      # tag: cutaway, camera from, towards, width of the view in metres
    "top": (section("Top_Gun", BY["Top_Gun"], -2260, -420, (-460, 0, -20, 600)), (gx - 400, 3000, 900), (gx - 400, 0, 290), 1850),
    "main": (section("Main_Turret", BY["Main_Turret_R"], XT - 1000, XT + 420, (430, 1000, -330, 0)), (XT - 250, 3000, 2200), (XT - 250, 960, 0), 1560),
    "front": (section("Front_Gun", BY["Front_Gun_R"], -3260, -2480, (400, 800, -180, 0)), (fx - 110, 2400, 1700), (fx - 110, 690, 0), 900),
    "icp": (section("Interceptor", BY["ICP_R_3"], XT + 380, XT + 740, (740, 960, -150, 0)), (XT + 560, 1900, 1000), (XT + 560, 890, 0), 430),
    "pdc": (section("PDC", BY["PDC_13_TR"], px, px + 150, (700, 960, 190, 450)), (px - 900, 1150, 640), (px, 866, 366), 330),
    "rear": (rear(3480, 5060), (4270, 3000, 2000), (4270, 780, -20), 1720),
}
arm("Cut_Main_Turret_Interceptor", *BY["ICP_R_2"][1:], R["ICP_R_2"]["sink"], "other", "Cut_Main_Turret")      # where it stands today, in the way of the folded barrels
sc.frame_start, sc.frame_end = 0, 100; sc.render.resolution_x, sc.render.resolution_y = 1500, 900; sc.render.image_settings.file_format = 'PNG'; sc.render.film_transparent = False
sc.render.engine = 'BLENDER_WORKBENCH'; sh = sc.display.shading; sh.light = 'STUDIO'; sh.color_type = 'MATERIAL'; sh.show_cavity = True; sh.cavity_type = 'BOTH'; sh.show_object_outline = True; sh.show_shadows = True; sh.shadow_intensity = .25; sh.show_specular_highlight = False; sh.background_type = 'VIEWPORT'; sh.background_color = (.013, .018, .027); sc.display.render_aa = '16'
sc.view_settings.view_transform = 'Standard'; cd = bpy.data.cameras.new("Camera"); cd.type = 'ORTHO'; cd.clip_start, cd.clip_end = 10, 60000; cam = bpy.data.objects.new("Camera", cd); sc.collection.objects.link(cam); sc.camera = cam
if "--render" in sys.argv:
    for tag, (c, loc, to, width) in VIEWS.items():
        for n, q in COL.items(): q.hide_render = n != c
        cam.location = loc; cam.rotation_euler = (Vector(to) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); cd.ortho_scale = width
        for f, s in ((0, "ready"), (100, "hidden")): sc.frame_set(f); sc.render.filepath = os.path.join(OUT, "%s_%s.png" % (tag, s)); bpy.ops.render.render(write_still=True)
for n, q in COL.items(): q.hide_render = q.hide_viewport = n.startswith("Cut_")
cam.location = (-7900, 8000, 4700); cam.rotation_euler = (Vector((-350, 0, -60)) - cam.location).to_track_quat('-Z', 'Y').to_euler(); cd.ortho_scale = 11500; sc.frame_set(0)
if "--save" in sys.argv: bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "study_retract.blend"), compress=True)
