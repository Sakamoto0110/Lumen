"""The standard docking coupler: two concentric octagonal rings on one axis, with one airlock behind them, all hidden inside the hull.

Nothing is outside the ship until it docks. The order is always the same:
  1. the two halves of the armored hatch slide apart, under the hull's skin;
  2. the whole coupler slides out of its well. The outer ring is for stations and ports;
  3. only for another ship, the inner ring slides out of the outer one.
The airlock does not move: it stays on the floor of the well, against the dock hall, and a telescopic tunnel keeps the passage whole.
Every ship and station uses the same coupler, so build() takes only a place to put it. Change the numbers here: the model, the GLB and
the drawing titan-docking-port.svg all read them.

Local axes: the origin is on the hull surface, on the docking axis, and +Z points out of the hull (+Y in the GLB).
A part is a closed outline of (z, a) points that goes around the axis, where a is the distance from the axis to the middle of a flat side.

    blender -b --factory-startup --python-exit-code 1 --python coupler.py -- [--render] [--glb]
It always runs check(). --render writes ../renders/docking_*.png, and --glb writes ../models/docking_coupler.glb.
"""
import math, os, sys

PASSAGE = 5.0         # clear half width of the pressurized passage, the same from the airlock to the other ship
OUTER = (9.6, 12.0)   # outer ring: half width of its opening and of the whole ring
INNER = (5.0, 7.8)    # inner ring. It has to stay smaller than the opening of the outer ring
HOLE = 12.5           # half width of the opening in the hull and of the well
STOWED, DEPLOYED = -7.2, 10.0      # face of the outer ring: hidden under the hatch, and out of the hull
RETRACTED = -0.5      # face of the inner ring when retracted, from the face of the outer ring: just behind it, so a port touches only the outer ring
STROKE = 24.0         # travel of the inner ring
HATCH = (-6.0, -0.3)  # bottom and top of the armored hatch, under the hull's skin
HATCH_W, HATCH_OPEN = 13.2, 13.0   # half width of the closed hatch, and how far each half slides
BACK, DEEP = -45.0, -57.0      # front and back walls of the airlock. DEEP is the floor of the dock hall
MIN_GAP = 0.35        # smallest clearance allowed between parts that move against each other


def box(z0, z1, a0, a1): return [(z0, a0), (z0, a1), (z1, a1), (z1, a0)]


# name, material, outline
FIXED = [
    ("Docking_Well", "structure", box(BACK, HATCH[0] - .4, HOLE, HOLE + 1)),
    ("Docking_Tunnel_Sleeve", "structure", box(BACK, -11.8, PASSAGE, 5.4)),
    ("Docking_Airlock", "airlock", [(BACK, PASSAGE), (BACK, HOLE + 1), (DEEP, HOLE + 1), (DEEP, PASSAGE), (DEEP + 1.2, PASSAGE), (DEEP + 1.2, HOLE - .2), (BACK - 1.2, HOLE - .2), (BACK - 1.2, PASSAGE)]),
]
DOORS = [("Docking_Airlock_Door_Outer", BACK - 1.0, BACK - .3), ("Docking_Airlock_Door_Inner", DEEP + .3, DEEP + 1.0)]      # solid plates inside the two openings of the airlock, always closed
DOOR_A = PASSAGE - .05
PADS = (10.95, 11.3, 2.4)      # eight alignment pads on the outer ring's face: from, to, length along the flat side
CARRIAGE = [                   # slides out as one piece; measured from the face of the outer ring
    ("Docking_Outer_Ring", "structure", [(-9, OUTER[0]), (-9, OUTER[1]), (-.6, OUTER[1]), (0, OUTER[1] - .6), (0, OUTER[0] + .3), (-.3, OUTER[0])]),
    ("Docking_Outer_Seal", "seal", box(0, .3, 10.05, 10.65)),
    ("Docking_Outer_Housing", "structure", [(-9, 10.8), (-9, OUTER[1]), (-36.6, OUTER[1]), (-36.6, 5.8), (-4.6, 5.8), (-4.6, 6.2), (-35.4, 6.2), (-35.4, 10.8)]),      # outer wall, back wall and the middle stage of the tunnel
]
MOVING = [                     # slides out of the carriage; measured from the face of the inner ring
    ("Docking_Inner_Ring", "moving", [(-3.6, INNER[0]), (-3.6, INNER[1]), (-.5, INNER[1]), (0, INNER[1] - .5), (0, INNER[0])]),
    ("Docking_Inner_Seal", "seal", box(0, .3, 5.6, 6.3)),
    ("Docking_Inner_Tunnel", "moving", box(-33, -3.6, 6.6, 7.1)),
]
PAD_P = ("Docking_Outer_Pads", "structure", box(0, .2, PADS[0], PADS[1]))
DOOR_P = [(n, "door", box(a, b, 0, DOOR_A)) for n, a, b in DOORS]
TRAVEL = DEPLOYED - STOWED


def segments(p): return list(zip(p, p[1:] + p[:1]))


def distance(p, q):
    """Smallest distance between two outlines, 0 when they cross or one is inside the other."""
    def inside(pt, poly):
        r = False
        for (x0, y0), (x1, y1) in segments(poly):
            if (y0 > pt[1]) != (y1 > pt[1]) and pt[0] < (x1 - x0) * (pt[1] - y0) / (y1 - y0) + x0: r = not r
        return r

    def cross(a, b, c): return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])

    def near(pt, a, b):
        dx, dy = b[0] - a[0], b[1] - a[1]; t = max(0, min(1, ((pt[0] - a[0]) * dx + (pt[1] - a[1]) * dy) / (dx * dx + dy * dy))); return math.hypot(pt[0] - a[0] - t * dx, pt[1] - a[1] - t * dy)
    if inside(p[0], q) or inside(q[0], p): return 0.0
    best = 1e9
    for a, b in segments(p):
        for c, d in segments(q):
            if cross(a, b, c) * cross(a, b, d) < 0 and cross(c, d, a) * cross(c, d, b) < 0: return 0.0
            best = min(best, near(a, c, d), near(b, c, d), near(c, a, b), near(d, a, b))
    return best


def clearances(steps=40):
    """Smallest gap over the whole travel between parts that move against each other: what, gap."""
    at = lambda p, d: [(z + d, a) for z, a in p]; car, inn = [q[2] for q in CARRIAGE + [PAD_P]], [q[2] for q in MOVING]; fix = [q[2] for q in FIXED + DOOR_P]; R = [i / steps for i in range(steps + 1)]
    return [("coupler in its well", min(distance(at(p, STOWED + TRAVEL * t), q) for t in R for p in car for q in fix)),
            ("inner ring in the coupler", min(distance(at(p, RETRACTED + STROKE * t), q) for t in R for p in inn for q in car)),
            ("inner ring and tunnel sleeve", min(distance(at(p, STOWED + RETRACTED + TRAVEL * t), q) for t in R for p in inn for q in fix)),
            ("stowed coupler under the hatch", HATCH[0] - STOWED - .3), ("coupler between the open halves", HATCH_OPEN + .02 - OUTER[1])]


# ---------------------------------------------------------------- Blender
COLORS = dict(structure=("64748b", .55, .35), airlock=("94a3b8", .6, .2), door=("d5dde8", .5, .2), moving=("0d9488", .45, .3), seal=("1b222c", .95, 0), armor=("8a6f3c", .5, .4), lock=("e11dff", .4, 0), passive=("f5d63c", .35, .1), hull=("3b4654", .7, .2))
T8 = math.tan(math.pi / 8)      # half of a flat side, as a share of its distance to the axis


def octagon(a): return [(a * math.cos(math.radians(22.5 + 45 * k)) / math.cos(math.pi / 8), a * math.sin(math.radians(22.5 + 45 * k)) / math.cos(math.pi / 8)) for k in range(8)]


def materials():
    import bpy
    out = {}
    for n, (h, rough, metal) in COLORS.items():
        m = bpy.data.materials.get("Dock_" + n) or bpy.data.materials.new("Dock_" + n)
        if m.node_tree is None: m.use_nodes = True
        v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]; rgb = [c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in v]
        b = next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED')
        for k, x in (('Base Color', (*rgb, 1)), ('Roughness', rough), ('Metallic', metal), ('Emission Color', (*rgb, 1)), ('Emission Strength', .25)): b.inputs[k].default_value = x
        m.diffuse_color = (*rgb, 1); out[n] = m
    return out


def drive(O, root):
    """Two sliders on root. dock_extend: the hatch opens in the first 35%, then the coupler comes out. dock_inner: the inner ring, which cannot leave before the coupler does."""
    text = dict(dock_extend="0 = docking port hidden behind its hatch; 1 = hatch open and coupler out, for stations and ports", dock_inner="0 = inner docking ring retracted; 1 = extended, for other ships. It only moves once the coupler is coming out")
    for k, t in text.items(): root[k] = 0.0; root.id_properties_ui(k).update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description=t)
    out = "max(0,(v-.35)/.65)"
    for n, axis, e in (("Docking_Hatch_A", 0, "%g*min(1,v/.35)" % HATCH_OPEN), ("Docking_Hatch_B", 0, "-%g*min(1,v/.35)" % HATCH_OPEN), ("Docking_Outer_Ring", 2, "%g+%g*%s" % (STOWED, TRAVEL, out)), ("Docking_Inner_Ring", 2, "%g+%g*w*%s" % (RETRACTED, STROKE, out))):
        d = O[n].driver_add("location", axis).driver; d.type = 'SCRIPTED'
        for q, k in (("v", "dock_extend"), ("w", "dock_inner")): v = d.variables.new(); v.name = q; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % k
        d.expression = e


def pose(O, hatch, out, inner):
    """Moves the undriven parts, each from 0 to 1."""
    O["Docking_Hatch_A"].location.x = HATCH_OPEN * hatch; O["Docking_Hatch_B"].location.x = -HATCH_OPEN * hatch
    O["Docking_Outer_Ring"].location.z = STOWED + TRAVEL * out; O["Docking_Inner_Ring"].location.z = RETRACTED + STROKE * inner


def build(collection, parent=None, matrix=None):
    """Adds one coupler, stowed, and returns its objects by name. Four of them move, each along one of its own axes: the two halves of
    the hatch, Docking_Outer_Ring (which carries the whole coupler) and Docking_Inner_Ring (which rides on it)."""
    import bpy, bmesh
    M = materials(); O = {}

    def add(n, bm, m, par):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
        o = bpy.data.objects.new(n, me); collection.objects.link(o); o.parent = par; O[n] = o; return o

    def around(n, m, p, par):
        bm = bmesh.new(); R = [[bm.verts.new((x, y, z)) for x, y in octagon(a)] for z, a in p]
        for a, b in zip(R, R[1:] + R[:1]):
            for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
        return add(n, bm, m, par)

    def boxes(n, m, L, par):
        """Boxes given as x, y and z limits, each with an angle around the axis."""
        bm = bmesh.new()
        for x0, x1, y0, y1, z0, z1, t in L:
            c, s = math.cos(t), math.sin(t); v = [bm.verts.new((x * c - y * s, x * s + y * c, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
            for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[i] for i in f])
        return add(n, bm, m, par)

    e = bpy.data.objects.new("Docking_Coupler", None); e.empty_display_type = 'ARROWS'; e.empty_display_size = 20; collection.objects.link(e); e.parent = parent; O[e.name] = e
    if matrix is not None: e.matrix_basis = matrix
    for n, m, p in FIXED: around(n, m, p, e)
    for n, z0, z1 in DOORS:
        bm = bmesh.new(); a, b = ([bm.verts.new((x, y, z)) for x, y in octagon(DOOR_A)] for z in (z0, z1))
        bm.faces.new(a); bm.faces.new(b)
        for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
        add(n, bm, "door", e)
    W = HATCH_W; X = W + HATCH_OPEN + .4
    boxes("Docking_Hatch_Rails", "structure", [(-X, X, *sorted((q * (W + .4), q * (W + 1.4))), HATCH[0] - .4, -.1, 0) for q in (1, -1)], e)      # on both sides of the hatch
    boxes("Docking_Hatch_A", "armor", [(.02, W, -W, W, *HATCH, 0)], e); boxes("Docking_Hatch_B", "armor", [(-W, -.02, -W, W, *HATCH, 0)], e)
    ring = around(*CARRIAGE[0], e)
    for n, m, p in CARRIAGE[1:]: around(n, m, p, ring)
    boxes("Docking_Outer_Pads", "structure", [(PADS[0], PADS[1], -PADS[2] / 2, PADS[2] / 2, 0, .2, math.pi / 4 * k) for k in range(8)], ring)
    inner = around(*MOVING[0], ring)
    for n, m, p in MOVING[1:]: around(n, m, p, inner)
    pose(O, 0, 0, 0); return O


def check(O):
    """Measures the meshes that were built, not the numbers above."""
    import bpy, bmesh
    from mathutils import Vector
    from mathutils.bvhtree import BVHTree
    root = O["Docking_Coupler"]; bad = []; mesh = [o for o in O.values() if o.type == 'MESH']; doors = {n for n, *_ in DOORS}
    for o in mesh:
        bm = bmesh.new(); bm.from_mesh(o.data)
        if any(not e.is_manifold or not e.is_contiguous for e in bm.edges): bad.append("%s is not closed" % o.name)
        if bm.calc_volume(signed=True) <= 0: bad.append("%s has its normals inside out" % o.name)
        if any(abs(s - 1) > 1e-6 for s in o.scale) or max(abs(a) for a in o.rotation_euler) > 1e-6: bad.append("%s has a scale or a rotation" % o.name)
        if not o.data.materials: bad.append("%s has no material" % o.name)
        bm.free()
    for n in ("Docking_Outer_Ring", "Docking_Inner_Ring"):
        if max(abs(q) for q in O[n].location[:2]) > 1e-6: bad.append("the pivot of %s is off the axis" % n)

    def group(o):
        while o is not root:
            if o.name in ("Docking_Hatch_A", "Docking_Hatch_B", "Docking_Outer_Ring", "Docking_Inner_Ring"): return o.name
            o = o.parent
        return "fixed"
    G = {o.name: group(o) for o in mesh}; N = 20; states = [(i / N, 0, 0) for i in range(N + 1)] + [(1, i / N, j / 10) for i in range(N + 1) for j in range(11)]; hit = set(); top = 0

    def trees():
        bpy.context.view_layer.update(); inv = root.matrix_world.inverted(); out = {}
        for o in mesh: bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(inv @ o.matrix_world); out[o.name] = BVHTree.FromBMesh(bm); bm.free()
        return out
    for st in states:
        pose(O, *st); T = trees(); names = list(T)
        for i, a in enumerate(names):
            for b in names[i + 1:]:
                if G[a] != G[b] and (a, b) not in hit and T[a].overlap(T[b]): hit.add((a, b)); bad.append("%s crosses %s at hatch %.2f, coupler %.2f, inner ring %.2f" % (a, b, *st))
        if st[0] == 1 and st[1] == 1 and st[2] in (0, 1):                                     # rays along the passage, from the airlock's door outwards
            for x, y in [(0, 0)] + [(q * .98, w * .98) for q, w in octagon(PASSAGE)]:
                for n, t in T.items():
                    if n not in doors and t.ray_cast(Vector((x, y, BACK - .2)), Vector((0, 0, 1)), 120)[0]: bad.append("%s blocks the passage" % n)
        if st == (0, 0, 0): top = max((root.matrix_world.inverted() @ o.matrix_world @ v.co).z for o in mesh for v in o.data.vertices)
    pose(O, 0, 0, 0); bpy.context.view_layer.update(); gaps = clearances()
    bad += ["only %.2f m: %s" % (g, n) for n, g in gaps if g < MIN_GAP]
    if top >= 0: bad.append("something sticks out of the hull when stowed")
    first = -11.8 - (DEPLOYED + CARRIAGE[2][2][2][0]); second = -4.6 - (RETRACTED + STROKE + MOVING[2][2][0][0])
    if min(first, second) < 2: bad.append("a stage of the tunnel leaves the one before it")
    print("COUPLER parts %d | positions tested %d | gaps: %s | highest point when stowed %.1f m | tunnel stages keep %.1f and %.1f m together | problems: %s" % (
        len(mesh), len(states), ", ".join("%s %.2f" % q for q in gaps), top, first, second, bad or "none"))
    return bad


def main(args):
    import bpy, bmesh
    from mathutils import Matrix, Vector
    here = os.path.dirname(os.path.abspath(__file__)); sc = bpy.context.scene
    for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
    O = build(sc.collection); bad = check(O)
    if bad: raise SystemExit(1)
    if "--glb" in args:
        out = os.path.join(here, "..", "models", "docking_coupler.glb"); os.makedirs(os.path.dirname(out), exist_ok=True); sc.render.fps = 1; sc.frame_start, sc.frame_end = 0, 6      # one key per second is enough for straight moves
        for clip, n, axis, a, b, end in (("Dock_Hatch_Open", "Docking_Hatch_A", 0, 0, HATCH_OPEN, 3), ("Dock_Hatch_Open", "Docking_Hatch_B", 0, 0, -HATCH_OPEN, 3), ("Dock_Extend", "Docking_Outer_Ring", 2, STOWED, DEPLOYED, 5), ("Dock_Inner_Extend", "Docking_Inner_Ring", 2, RETRACTED, RETRACTED + STROKE, 6)):
            o = O[n]
            for f, v in ((0, a), (end, b)): o.location[axis] = v; o.keyframe_insert("location", frame=f)
            act = o.animation_data.action; act.name = clip + "_" + n
            for k in [k for l in act.layers for st in l.strips for bag in st.channelbags for c in bag.fcurves for k in c.keyframe_points]: k.interpolation = 'LINEAR'
            t = o.animation_data.nla_tracks.new(); t.name = clip; t.strips.new(clip, 0, act); o.animation_data.action = None
        pose(O, 0, 0, 0)
        bpy.ops.export_scene.gltf(filepath=out, export_format='GLB', export_yup=True, export_animations=True, export_animation_mode='NLA_TRACKS', export_force_sampling=False, export_cameras=False, export_lights=False)
        for o in O.values(): o.animation_data_clear()
        pose(O, 0, 0, 0)
    if "--render" in args:
        sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 24; sc.cycles.use_denoising = False; sc.render.threads_mode = 'FIXED'; sc.render.threads = max(1, (os.cpu_count() or 4) // 2)
        sc.view_settings.view_transform = 'Standard'; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGB'
        w = bpy.data.worlds.new("W"); sc.world = w
        if w.node_tree is None: w.use_nodes = True
        bg = next(q for q in w.node_tree.nodes if q.type == 'BACKGROUND'); bg.inputs['Color'].default_value = (.05, .06, .08, 1); bg.inputs['Strength'].default_value = 1
        for rot, e in (((40, 20, -30), 2.6), ((65, 0, 120), 1.0)): l = bpy.data.lights.new("L", 'SUN'); l.energy = e; o = bpy.data.objects.new("L", l); o.rotation_euler = [math.radians(a) for a in rot]; sc.collection.objects.link(o)
        cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); sc.collection.objects.link(cam); sc.camera = cam; cam.data.type = 'ORTHO'
        bm = bmesh.new(); H = 60; o8 = [bm.verts.new((x, y, 0)) for x, y in octagon(HOLE)]; c4 = [bm.verts.new(q) for q in ((H, H, 0), (-H, H, 0), (-H, -H, 0), (H, -H, 0))]      # a piece of hull around the port, only for the pictures
        for k in range(4): bm.faces.new((c4[k], c4[(k + 1) % 4], o8[(2 * k + 2) % 8], o8[2 * k + 1], o8[2 * k]))
        me = bpy.data.meshes.new("Hull_Piece"); bm.to_mesh(me); bm.free(); hull = bpy.data.objects.new("Hull_Piece", me); sc.collection.objects.link(hull); me.materials.append(materials()["hull"])

        def shot(name, d, target, size, res, up):
            t = Vector(target); f = Vector(d).normalized(); r = Vector(dict(X=(-1, 0, 0), Y=(0, 1, 0), Z=(0, 0, 1))[up]).cross(f).normalized(); u = f.cross(r)
            cam.matrix_world = Matrix.Translation(t + f * 200) @ Matrix((r, u, f)).transposed().to_4x4(); cam.data.ortho_scale = size
            sc.render.resolution_x, sc.render.resolution_y = res; sc.render.filepath = os.path.join(here, "..", "renders", name + ".png"); bpy.ops.render.render(write_still=True)
        STATES = (("1_hidden", (0, 0, 0)), ("2_station", (1, 1, 0)), ("3_ship", (1, 1, 1)))
        for n, st in STATES: pose(O, *st); shot("docking_" + n, (-.75, -.65, .6), (0, 0, 13), 84, (1500, 1000), 'Z')
        pose(O, 1, 1, 0); shot("docking_front", (0, 0, 1), (0, 0, 0), 36, (900, 900), 'Y')
        cut = bpy.data.objects.new("Cut", bpy.data.meshes.new("Cut")); bm = bmesh.new(); bmesh.ops.create_cube(bm, size=200); bm.to_mesh(cut.data); bm.free(); cut.location = (0, -100, 0); sc.collection.objects.link(cut); cut.hide_render = True; hull.hide_render = True
        for o in [o for o in O.values() if o.type == 'MESH']: q = o.modifiers.new("Cut", 'BOOLEAN'); q.operation = 'DIFFERENCE'; q.object = cut; q.solver = 'EXACT'
        for n, st in STATES: pose(O, *st); shot("docking_cut_" + n, (0, -1, 0), (0, 0, -10), 104, (1500, 800), 'X')


if __name__ == "__main__": main(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
