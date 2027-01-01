"""The hull as armor with slots.

The skin is the outside of the armor. Sensor panels and hangar doors sit a little inside it, and every interceptor mount stands on the
floor of its own slot. Since generation 2.6 every PDC folds into a well under two doors, and the top gun lies in a pit and a channel when closed.
Nothing lies on the skin, so nothing is exposed there and no two surfaces flicker against each other.
L0 (top) and L6 (underneath) are the armor decks; the flanks and the slanted edges have a constant thickness. Sizes come from fuso_layout.py.
"""
import math
import re

import bmesh
import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree


def height(points):
    a, b, c = points; side = max((b - a).length, (c - b).length, (a - c).length)
    return (b - a).cross(c - a).length / side if side else 0.0


def slots(F, CP, objects, skin):
    """Name, corners in order on the skin, outward normal, depth, whether it needs a floor, and the sides with no wall. Also sinks what stands in it. All of them are direct children of the root, which never moves."""
    panel, deep = F.SLOTS["panel"], F.SLOTS["deep"]
    for o in objects:
        place = o.matrix_basis; normal = (place.to_3x3() @ Vector((0, 0, 1))).normalized(); n = o.name
        if n.startswith("Sensor_Passive_"):
            xs, ys, _ = zip(*o.bound_box); box = ((min(xs), min(ys)), (max(xs), min(ys)), (max(xs), max(ys)), (min(xs), max(ys)))
            for v in o.data.vertices: v.co.z -= panel + 4                     # the panel is the floor of its slot
            yield n, [place @ Vector((x, y, 0)) for x, y in box], normal, panel + 2, False, ()
        elif n.startswith("Hangar_") and "_Door_" in n:
            c = [o.data.vertices[i].co.copy() for i in o.data.polygons[0].vertices]; m = (c[1] - c[0]).cross(c[2] - c[0]).normalized()
            for v in o.data.vertices: v.co.z += 12 + panel
            yield n, c, m if m.z < 0 else -m, panel + 8, False, ()
        elif o.type == 'EMPTY' and re.fullmatch(r"(Rear_)?PDC_\d+", n) and place.translation.x < 4500:      # generation 2.6: the PDC's well, as its empty describes it. The ones farther back are in the nozzle recess's walls
            x0, x1, half, depth = o["well"]
            yield n, [place @ Vector(q) for q in ((x0, -half, 0), (x1, -half, 0), (x1, half, 0), (x0, half, 0))], normal, depth, True, ()
        elif n in ("Top_Gun_Mount", "Rear_Gun_Mount"):                  # generation 2.6: the closed top gun's pit and channel, on the top of the hull; 2.7: the rear gun's too
            for name, pts, depth, floor, open_ in F.top_gun_cut(next(g for g in F.GUNS if g["name"] + "_Mount" == n)):
                mx = sum(p[0] for p in pts) / len(pts); k = (F.at(F.stations(), mx + 5)[1] - F.at(F.stations(), mx - 5)[1]) / 10; up = Vector((-k, 0, 1)).normalized()      # the slope in its middle: a piece of the rear gun's channel starts on a bend
                yield name, [Vector((x, y, F.at(F.stations(), x)[1])) for x, y in pts], up, depth, floor, open_
        elif n.startswith("Camera_"):                                   # generation 2.6: a camera sits sunk in a small slot, behind its shutter
            top = max(v.co.z for v in o.data.vertices); r = max(v.co.x for v in o.data.vertices) + 3
            for v in o.data.vertices: v.co.z -= top + 2
            yield n, [place @ Vector((x, y, 0)) for x, y in CP.octagon(r)], normal, top + 4, True, ()
        elif re.fullmatch(r"Side_Set_[RL]_\d", n) and o.type == 'EMPTY':      # generation 2.8: the mouth of a side set's well, open into it, under two doors
            yield n, [place @ Vector((x, y, 0)) for x, y in CP.octagon(F.TRI["table"])], normal, 50, False, ()
        elif n.startswith("HP_ICP_") and o.type == 'EMPTY' and place.translation.x < 4500:
            yield n, [place @ Vector((x, y, 0)) for x, y in CP.octagon(74)], normal, deep, True, ()


def cut(bm, walls, corners, normal, depth, floor, open_=()):
    """Opens the skin bm inside the corners and adds the sides of the slot to walls, except the sides listed in open_. Returns False when it does not fit on one facet."""
    mid = sum(corners, Vector()) / len(corners); edges = list(zip(corners, corners[1:] + corners[:1])); asked = sum((b - mid).cross(a - mid).length / 2 for a, b in edges); sides = []
    for a, b in edges: out = (b - a).cross(normal).normalized(); sides.append((a, out if out.dot(a - mid) > 0 else -out))

    def under(f): return f.normal.dot(normal) > .999 and abs((f.calc_center_median() - mid).dot(normal)) < 25 and all(min((v.co - a).dot(o) for v in f.verts) < -1e-3 for a, o in sides)
    for a, o in sides:
        G = {i for f in bm.faces if under(f) for i in (f, *f.edges, *f.verts)}; bmesh.ops.bisect_plane(bm, geom=list(G), dist=1e-3, plane_co=a, plane_no=o)
    inside = [f for f in bm.faces if under(f)]
    if abs(sum(f.calc_area() for f in inside) - asked) > .01 * asked: return False
    on, n = inside[0].calc_center_median(), inside[0].normal.copy(); bmesh.ops.delete(bm, geom=inside, context='FACES')
    rim = [c - n * (c - on).dot(n) for c in corners]; top, low = [walls.verts.new(p) for p in rim], [walls.verts.new(p - n * depth) for p in rim]
    for i in range(len(rim)):
        if i in open_: continue
        j = (i + 1) % len(rim); f = walls.faces.new((top[i], top[j], low[j], low[i])); f.normal_update()
        if f.normal.dot(mid - f.calc_center_median()) < 0: f.normal_flip()
    if floor:
        f = walls.faces.new(low); f.normal_update()
        if f.normal.dot(n) < 0: f.normal_flip()
    return True


def open_slots(F, CP, hull, objects):
    """Cuts every slot into the hull. Returns the mesh of their sides and what got a slot."""
    bm = bmesh.new(); bm.from_mesh(hull.data); bm.normal_update(); walls = bmesh.new(); done, missing = [], []
    for n, *slot in list(slots(F, CP, objects, BVHTree.FromBMesh(bm))):
        if n in done: continue
        if cut(bm, walls, *slot): done.append(n)
        elif n not in missing: missing.append(n)
    missing = [n for n in missing if n not in done]
    assert not missing, "no room for a slot: " + ", ".join(missing)
    bmesh.ops.triangulate(bm, faces=bm.faces); bmesh.ops.delete(bm, geom=[f for f in bm.faces if height([v.co for v in f.verts]) < 1e-3], context='FACES_ONLY')      # the engine refuses flat triangles
    bm.to_mesh(hull.data); bm.free(); hull.data.update(); me = bpy.data.meshes.new("Hull_Slots"); walls.to_mesh(me); walls.free(); return me, done


def inner_faces(F, stations):
    """The inside of the armor: corners of each face, for L0, L6 and the flanks with the slanted edges."""
    R = [[(x, y, z) for y, z in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))] for x, *_ in stations for w, h, c in (F.inner(x),)]
    out = {"L0": [], "L6": [], "Flanks": []}
    for a, b in zip(R, R[1:]):
        for k in range(8): out[{1: "L0", 5: "L6"}.get(k, "Flanks")].append((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
    return out
