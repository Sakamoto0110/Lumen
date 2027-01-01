"""Builds the greybox of the bridge for the game, as the owner approved it on 2026-12-30. Metres, floor at 0.

The bridge is three floors of 4 m. The second and third floors are scaffolding rings along the walls, around an open middle where the map
floats. The two consoles that work stand on the second floor, one against each side wall, facing outward: V2 on the left and Kestrel on
the right. Neither is part of the room. The empty CDC_Console_Anchor says where V2 goes, and src/LumenProject.cpp places Kestrel.

The ship's front is +X here and its right side is -Y. draw_plans.py draws the plans and holds the sizes that are not below, in the plans'
own axes: u toward the back and v toward the right, so x = -u and y = -v. Functions that take u and v say so. furniture.py puts a raw
stand-in at every post. In the GLB, +X is still the front, +Y is up and the right side is +Z. Change the sizes and run tools/export-cdc.ps1:
    blender -b --factory-startup --python build_room.py -- OUTPUT.glb [PREVIEW_FOLDER BENCH.glb [ROOM.blend]]
Beside OUTPUT.glb it writes OUTPUT-collision.glb, a plain mesh of what the player stands on and bumps into, in the same space.
Lamps are separate meshes, and every light the game should create has an empty that points along its own -Z in the GLB.
The last argument saves the preview scene, consoles and lamps included, for walking through it in Blender.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import draw_plans as P      # noqa: E402  the approved plans: it reads the sizes below, and has all the others
import furniture            # noqa: E402

W, D, H = 32.0, 24.0, 12.0                 # inside width, depth and height: three floors
LEVEL = 4.0                                # height of a floor: the rings of the second and third floors are at 4 and 8 m
RING = 4.0                                 # depth of the rings, from the wall
X, Y = W / 2, D / 2; IX, IY = X - RING, Y - RING      # half sizes of the room and of its open middle
V2 = os.environ.get("CDC_CONSOLE", "v1").lower() == "v2"      # tools/export-cdc.ps1 -ConsoleVersion V2: the console of assets/cdc_console_v2
CONSOLE = Vector((0, P.RAIL_V + (.97 if V2 else .78), LEVEL))      # against the left wall, facing it, with its chair on the room's rail
KESTREL = Vector((0, -P.RAIL_V - 1.45, LEVEL))                 # against the right wall, facing it, with its chair on the other rail. The same place is in src/LumenProject.cpp
DOOR = dict(w=2.0, h=2.2)                  # the entrance: a double door in the middle of the front wall, on the second floor
WORKSHOP = dict(v=(-9.6, -8.2), h=2.1)     # a door to the engineering room, in the front wall of the first floor: a suggestion, still closed
STAIRS = dict(width=1.2, risers=22, tread=.27, landing=1.3)      # the diagonal stairs, two flights over each other. draw_plans.py says where
CAPTAIN = dict(window=(-11.0, -3.2), sill=.9, head=3.3, door=(-2.6, -1.5), door_h=2.05, ends=(-11.6, -.9), height=3.4, depth=3.0, post=(-17.1, -6.6), edge=.012)
# The captain's room, behind the back wall (-X) on the second floor: plain glass with a hairline edge, and a door onto the ring.
# Along that wall: the window and the door (y). Above the captain's floor: the window's sill and head, and the room's height. Then the room's
# ends and depth, where the captain stands, and the width of the window's edge. From the Titan's generation 2.6 proposal, where the captain
# stands against the CDC, one floor above its floor
RAIL = (1.1, .55, .15)                     # top rail, middle rail and toe board of the railings
POSTS = 4.0                                # spacing of the scaffolding posts along the open edge of the rings
PLATE = 1.0                                # width of a wall plate
SC = bpy.context.scene
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
ROOT = bpy.data.objects.new("CDC_Room", None); SC.collection.objects.link(ROOT)
RNG = np.random.default_rng(7)


def image(name, rgb):
    n = rgb.shape[0]; px = np.ones((n, n, 4), np.float32); px[..., :3] = np.clip(rgb, 0, 1); i = bpy.data.images.new(name, n, n); i.pixels.foreach_set(px.ravel()); i.pack(); return i


def noise(n, cells):
    """Smooth random field that repeats without a seam."""
    g = RNG.uniform(-1, 1, (cells, cells)); t = np.arange(n) * cells / n; a = t.astype(int); f = t - a; f = f * f * (3 - 2 * f); b = (a + 1) % cells
    r = g[a][:, a] * (1 - f)[:, None] * (1 - f) + g[b][:, a] * f[:, None] * (1 - f) + g[a][:, b] * (1 - f)[:, None] * f + g[b][:, b] * f[:, None] * f; return r


def paint(name, base, n=512):
    """Matt paint over steel: faint stains and grain."""
    s = 1 + .07 * noise(n, 4) + .05 * noise(n, 16) + .025 * RNG.uniform(-1, 1, (n, n)); return image(name, s[..., None] * np.array(base))


def tread(name, base, n=512):
    """Anti-slip floor: short raised bars in alternating directions."""
    y, x = np.mgrid[0:n, 0:n]; c = n // 8; u, v = (x % c) / c - .5, (y % c) / c - .5; alt = ((x // c + y // c) % 2) * 2 - 1; a, b = (u + alt * v) / math.sqrt(2), (u - alt * v) / math.sqrt(2)
    bar = np.clip(1.6 - np.maximum(np.abs(a) / .30, np.abs(b) / .07), 0, 1); s = .86 + .34 * bar + .06 * noise(n, 8) + .02 * RNG.uniform(-1, 1, (n, n)); return image(name, s[..., None] * np.array(base))


def material(name, colour, rough=.6, metal=0.0, img=None, emission=0.0):
    m = bpy.data.materials.new(name)
    if m.node_tree is None: m.use_nodes = True
    t = m.node_tree; b = next(q for q in t.nodes if q.type == 'BSDF_PRINCIPLED')
    for k, v in (("Base Color", (*colour, 1)), ("Roughness", rough), ("Metallic", metal), ("Emission Color", (*colour, 1)), ("Emission Strength", emission)): b.inputs[k].default_value = v
    if img: q = t.nodes.new("ShaderNodeTexImage"); q.image = img; t.links.new(q.outputs["Color"], b.inputs["Base Color"])
    return m


M = dict(wall=material("Room_Wall_Plate", (1, 1, 1), .72, .1, paint("Room_Wall_Paint", (.43, .455, .485))), dark=material("Room_Structure", (1, 1, 1), .65, .2, paint("Room_Structure_Paint", (.25, .265, .285))),
         ceiling=material("Room_Ceiling_Plate", (1, 1, 1), .8, .05, paint("Room_Ceiling_Paint", (.50, .52, .545))), floor=material("Room_Floor_Tread", (1, 1, 1), .7, .3, tread("Room_Floor_Pattern", (.36, .39, .42))),
         grate=material("Room_Grating", (.05, .055, .06), .6, .5), steel=material("Room_Bare_Steel", (.42, .44, .46), .4, .8), lamp=material("Room_Lamp_Glass", (1.0, .97, .92), .4, 0, None, 1.0), rubber=material("Room_Rubber", (.025, .027, .03), .9))
M.update(glass=material("Room_Window_Glass", (.58, .82, .95), .05), uniform=material("Captain_Uniform", (.06, .08, .13), .7), skin=material("Captain_Skin", (.52, .43, .36), .8), braid=material("Captain_Braid", (.62, .5, .2), .45, .6),
         scaffold=material("Room_Scaffold_Steel", (.56, .58, .6), .35, .9), collision=material("Room_Collision", (.9, .2, .6)))
_g = next(q for q in M["glass"].node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); _g.inputs["Alpha"].default_value = .12; M["glass"].surface_render_method = 'BLENDED'      # exported as a blended glTF material
M.update(floor_glass=material("Room_Floor_Glass", (.42, .70, .85), .08), gate=material("Room_Rail_Gate", (.80, .50, .05), .5))
_g = next(q for q in M["floor_glass"].node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); _g.inputs["Alpha"].default_value = .26; M["floor_glass"].surface_render_method = 'BLENDED'      # easier to see than the window's, because people walk on it
FACES = ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3))


class Mesh:
    """Boxes and other plain solids gathered into one object, with UVs in metres so that the textures keep their size."""
    flat = False      # words lie on a surface: they have no inside, so their faces stay as they come

    def __init__(s, name, mat): s.name, s.mat, s.v, s.f = name, mat, [], []

    def box(s, x0, x1, y0, y1, z0, z1):
        n = len(s.v); s.v += [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        s.f += [tuple(n + i for i in q) for q in FACES]; return s

    def bar(s, p, q, w, h=None):
        """A beam w wide and h deep from p to q, for the diagonals."""
        p, q = Vector(p), Vector(q); a = (q - p).normalized(); u = a.cross(Vector((0, 0, 1)))
        u = (u if u.length > 1e-6 else Vector((1, 0, 0))).normalized(); v = a.cross(u).normalized(); h = w if h is None else h
        n = len(s.v); s.v += [tuple(e + i * u * w / 2 + j * v * h / 2) for e in (p, q) for i in (-1, 1) for j in (-1, 1)]
        s.f += [tuple(n + i for i in q) for q in FACES]; return s

    def slope(s, a, b, y0, y1, low, high):
        """A slanted slab between y0 and y1, from a to b (x, z), reaching from low to high around that line."""
        return s.loft([(x, y0, z + h) for x, z, h in ((*a, low), (*b, low), (*b, high), (*a, high))], [(x, y1, z + h) for x, z, h in ((*a, low), (*b, low), (*b, high), (*a, high))])

    def loft(s, p, q):
        """A solid between two outlines with the same number of points."""
        n, k = len(s.v), len(p); s.v += [tuple(c) for c in (*p, *q)]
        s.f += [tuple(range(n, n + k)), tuple(range(n + 2 * k - 1, n + k - 1, -1))] + [(n + i, n + i + k, n + (i + 1) % k + k, n + (i + 1) % k) for i in range(k)]; return s

    def lathe(s, c, profile, n, caps=True):
        """A round solid around an upright axis at c. profile: (radius, height) from the bottom to the top."""
        m = len(s.v); s.v += [(c[0] + r * math.cos(2 * math.pi * i / n), c[1] + r * math.sin(2 * math.pi * i / n), c[2] + z) for r, z in profile for i in range(n)]
        s.f += [(m + k * n + i, m + k * n + (i + 1) % n, m + (k + 1) * n + (i + 1) % n, m + (k + 1) * n + i) for k in range(len(profile) - 1) for i in range(n)]
        if caps: s.f += [tuple(range(m + n - 1, m - 1, -1)), tuple(range(m + (len(profile) - 1) * n, m + len(profile) * n))]
        return s

    def hoop(s, c, e1, e2, radius, w, h, a0=0.0, a1=2 * math.pi, n=48):
        """A square bar bent around c in the plane of e1 and e2: w across the radius and h across the plane. All of the circle, or from a0 to a1."""
        c, e1, e2 = Vector(c), Vector(e1).normalized(), Vector(e2).normalized(); up = e1.cross(e2); full = a1 - a0 > 2 * math.pi - 1e-6; m = len(s.v); k = n if full else n + 1
        for i in range(k):
            t = a0 + (a1 - a0) * i / n; d = e1 * math.cos(t) + e2 * math.sin(t); s.v += [tuple(c + d * (radius + p * w / 2) + up * q * h / 2) for p, q in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        s.f += [(m + 4 * i + j, m + 4 * i + (j + 1) % 4, m + 4 * ((i + 1) % k) + (j + 1) % 4, m + 4 * ((i + 1) % k) + j) for i in range(n) for j in range(4)]
        if not full: s.f += [(m + 3, m + 2, m + 1, m), tuple(m + 4 * n + j for j in range(4))]
        return s

    def disc(s, c, axis, radius, depth, n):
        """A flat round plate, from c along its axis."""
        c, a = Vector(c), Vector(axis).normalized(); e = a.orthogonal().normalized(); g = a.cross(e); ring = [e * radius * math.cos(2 * math.pi * i / n) + g * radius * math.sin(2 * math.pi * i / n) for i in range(n)]
        return s.loft([c + p for p in ring], [c + p + a * depth for p in ring])

    def done(s, **extras):
        me = bpy.data.meshes.new(s.name); me.from_pydata(s.v, [], s.f); me.validate(); uv = me.uv_layers.new(name="UVMap")
        if not s.flat: import bmesh; bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
        uv = me.uv_layers[0]
        for p in me.polygons:
            a = max(range(3), key=lambda i: abs(p.normal[i])); i, j = ((1, 2), (0, 2), (0, 1))[a]
            for l in p.loop_indices: c = me.vertices[me.loops[l].vertex_index].co; uv.data[l].uv = (c[i], c[j])
        me.materials.append(M[s.mat]); o = bpy.data.objects.new(s.name, me); SC.collection.objects.link(o); o.parent = ROOT
        for k, v in extras.items(): o[k] = v
        return o


def marker(name, place, role, look=None, **extras):
    """An empty. look: a point it faces along its -Z in the GLB, like a glTF camera or light. That is +Y here, because the exporter turns the axes."""
    o = bpy.data.objects.new(name, None); o.empty_display_size = .2; o.empty_display_type = 'ARROWS'; SC.collection.objects.link(o); o.parent = ROOT; p = Vector(place)
    o.matrix_basis = Matrix.Translation(p) @ ((Vector(look) - p).to_track_quat('Y', 'Z').to_matrix().to_4x4() if look is not None else Matrix.Identity(4)); o["pixie_role"], o["pixie_id"] = role, name.lower()
    for k, v in extras.items(): o[k] = v
    return o


def light(name, place, look, group, cone, reach, mount, size, intensity=1.0):
    """A lamp mesh and its light marker. mount: height of the lamp's face; size: its length along x and y.
    The brightness is set for the game, not for the previews. A light there fades as (1 - distance / range) squared, and the result goes to the
    screen without a display curve, so it needs more light and lighter paint than Blender does."""
    x, y = place[:2]; a, b = size[0] / 2, size[1] / 2
    Mesh("Lamp_%s_Housing" % name, "dark").box(x - a - .03, x + a + .03, y - b - .03, y + b + .03, mount + .007, mount + .085).done()
    Mesh("Lamp_" + name, "lamp").box(x - a, x + a, y - b, y + b, mount, mount + .007).done(pixie_role="lamp", pixie_id="lamp_" + name.lower(), light="light_" + name.lower())
    return marker("Light_" + name, place, "light", look, kind="spot", color=(1.0, .97, .92), suggested_intensity=intensity, outer_angle_deg=cone, range_m=reach, group=group)


def plan(u0, u1, v0, v1):
    """A rectangle of the plans as x0, x1, y0, y1."""
    return (*sorted((-u0, -u1)), *sorted((-v0, -v1)))


gap = .012; back = .04; L, Z3 = LEVEL, 2 * LEVEL
# floor: anti-slip plates between cable channels with gratings. The channels run along the room on both sides of the middle
channels = (-6.0, 6.0); cw = .16; edges = [-X, *[v for c in channels for v in (c - cw / 2, c + cw / 2)], X]
floor = Mesh("Floor_Plates", "floor"); sub = Mesh("Floor_Base", "dark").box(-X - .2, X + .2, -Y - .2, Y + .2, -.16, -.08); rows_ = round(D / 1.5)
for x0, x1 in zip(edges[::2], edges[1::2]):
    n = max(1, round((x1 - x0) / 1.5))
    for i in range(n):
        for j in range(rows_): a, b = x0 + (x1 - x0) * i / n, x0 + (x1 - x0) * (i + 1) / n; c, d = -Y + D * j / rows_, -Y + D * (j + 1) / rows_; floor.box(a + gap / 2, b - gap / 2, c + gap / 2, d - gap / 2, -.08, 0)
grate = Mesh("Floor_Channel_Gratings", "grate")
for c in channels:
    for j in range(int(D / .05)): y = -Y + .025 + j * .05; grate.box(c - cw / 2 + .004, c + cw / 2 - .004, y - .009, y + .009, -.03, -.004)
    for s in (-1, 1): grate.box(c + s * .05 - .006, c + s * .05 + .006, -Y, Y, -.034, -.012)
floor.done(); sub.done(); grate.done()

# walls: a dark shell, plates in three rows a floor in front of it, and ribs every two plates. The doors and the window leave their openings free
shell, plates, ribs, trim = Mesh("Wall_Shell", "dark"), Mesh("Wall_Plates", "wall"), Mesh("Structure_Ribs", "dark"), Mesh("Wall_Skirting", "rubber")
rows = [(f * L + a, f * L + b) for f in range(3) for a, b in ((.14 if f == 0 else 0, 1.12), (1.12, 2.14), (2.14, L))]
dy, dh = DOOR["w"] / 2, DOOR["h"]


def cut_out(p, h):
    """What is left of the rectangle p (a0, a1, z0, z1) around the hole h."""
    a, b, z0, z1 = p; h0, h1, g0, g1 = h
    if h1 <= a or h0 >= b or g1 <= z0 or g0 >= z1: return [p]
    return [q for q in ((a, h0, z0, z1), (h1, b, z0, z1), (max(a, h0), min(b, h1), z0, g0), (max(a, h0), min(b, h1), g1, z1)) if q[1] - q[0] > .05 and q[3] - q[2] > .05]


def cut_all(p, holes):
    pieces = [p]
    for h in holes: pieces = [q for r in pieces for q in cut_out(r, h)]
    return pieces


def wall(length, put, holes=()):
    """Plates, ribs and skirting of one wall. holes: openings (a0, a1, z0, z1) along it."""
    n = round(length / PLATE)
    for i in range(n):
        a, b = -length / 2 + i * length / n, -length / 2 + (i + 1) * length / n
        for z0, z1 in rows:
            for p in cut_all((a, b, z0, z1), holes): put(plates, p[0] + gap / 2, p[1] - gap / 2, p[2] + gap / 2, p[3] - gap / 2, 0, back - .012)
    for i in range(0, n + 1, 2):
        a = -length / 2 + i * length / n; a = min(max(a, -length / 2 + .06), length / 2 - .06)
        if any(h[0] - .2 < a < h[1] + .2 for h in holes): continue
        put(ribs, a - .045, a + .045, 0, H, -.07, 0); put(ribs, a - .075, a + .075, 0, H, -.085, -.07)
    for p in cut_all((-length / 2, length / 2, 0, .14), holes): put(trim, *p, -.015, back)


C = CAPTAIN; E = C["edge"]; FW = .08
WO = (*C["window"], L + C["sill"], L + C["head"]); DO = (*C["door"], L, L + C["door_h"])      # the captain's window and door
back_holes = [(WO[0] - E, WO[1] + E, WO[2] - E, WO[3] + E), (DO[0] - FW, DO[1] + FW, DO[2], DO[3] + FW)]
wy = sorted(-v for v in WORKSHOP["v"]); front_holes = [(-dy - .1, dy + .1, L, L + dh + .1), (wy[0] - .1, wy[1] + .1, 0, WORKSHOP["h"] + .1)]
for s in (1, -1): wall(W, lambda m, a, b, z0, z1, d0, d1, s=s: m.box(a, b, *sorted((s * (Y + d0), s * (Y + d1))), z0, z1))
for s in (1, -1): wall(D, lambda m, a, b, z0, z1, d0, d1, s=s: m.box(*sorted((s * (X + d0), s * (X + d1))), a, b, z0, z1), front_holes if s > 0 else back_holes)
shell.box(-X - .2, X + .2, Y + back, Y + .2, -.08, H + .1).box(-X - .2, X + .2, -Y - .2, -Y - back, -.08, H + .1)
for p in cut_all((-Y - back, Y + back, -.08, H + .1), back_holes): shell.box(-X - .2, -X - back, *p)
for p in cut_all((-Y - back, Y + back, -.08, H + .1), front_holes): shell.box(X + back, X + .2, *p)
for m in (shell, plates, ribs, trim): m.done()


def door(name, y0, y1, z, h, leaves, control):
    """A door in the front wall: its frame, the leaves that slide sideways, each with a handle, and its control box at y = control."""
    x = X; fr = Mesh(name + "_Frame", "steel"); fr.box(x - .05, x + .2, y0 - .1, y0, z, z + h + .1).box(x - .05, x + .2, y1, y1 + .1, z, z + h + .1).box(x - .05, x + .2, y0, y1, z + h, z + h + .1).box(x - .02, x + .2, y0, y1, z - .08, z + .012).done()
    for i, (tag, q) in enumerate(leaves):
        w = (y1 - y0) / len(leaves); a, b = y0 + i * w, y0 + (i + 1) * w; leaf = Mesh(name + "_Leaf" + tag, "wall").box(x + .07, x + .13, a + .004, b - .004, z + .016, z + h - .004)
        for z0, z1 in ((.15, .95), (1.1, h - .15)): leaf.box(x + .05, x + .07, a + .12, b - .12, z + z0, z + z1)
        leaf.done(pixie_role="sim_joint", pixie_id=(name + tag).lower(), joint="slide", axis=(0.0, 0.0, -float(q)), travel_m=w - .05)
        y = a + .07 if q > 0 else b - .07; Mesh(name + "_Handle" + tag, "steel").box(x + .015, x + .05, y - .0175, y + .0175, z + .92, z + 1.22).done(pixie_id=(name + "_handle" + tag).lower())
    Mesh(name + "_Control_Box", "dark").box(x - .05, x, control - .07, control + .07, z + 1.15, z + 1.37).done()


door("CDC_Door", -dy, dy, L, dh, (("_Right", -1), ("_Left", 1)), -dy - .31)                              # the entrance
door("Workshop_Door", *wy, 0, WORKSHOP["h"], (("", 1),), wy[0] - .31)

# the rings of the second and third floors: deck plates on joists, an edge beam, railings, and scaffolding posts down to the floor
S = STAIRS; rise = L / S["risers"]; U0, U1, U2 = IX - .2, P.TOP, P.TOP - S["landing"]; LANE = P.LANE      # the diagonal stairs, in u: where a flight starts, where it arrives, and the end of its landing
G = P.CAPTAIN_STAIRS; half, foot = G["half"], P.FOOT; BR, DECK = P.BRIDGE, P.BRIDGE_DECK; HOLE, RIM = P.HOLE, P.RIM; WK = P.WALKWAY
HATCH = .72; RAILS = (.39, .06); LADDERS = [(e * P.LADDER[0], q * P.LADDER[1]) for e in (1, -1) for q in (1, -1)]                # half of the chair's hatch; the rails over the map, from the middle, and half of one
deck, joists, edge, posts, rails, toes = (Mesh("Ring_Deck_Plates", "floor"), Mesh("Ring_Joists", "dark"), Mesh("Ring_Edge_Beams", "dark"), Mesh("Scaffold_Posts", "scaffold"),
                                          Mesh("Scaffold_Rails", "scaffold"), Mesh("Ring_Toe_Boards", "dark"))


def flr(z, x0, x1, y0, y1, tile=2.0):
    """Deck plates over the rectangle, on joists across its short side."""
    n, m = max(1, round((x1 - x0) / tile)), max(1, round((y1 - y0) / tile))
    for i in range(n):
        for j in range(m): deck.box(x0 + (x1 - x0) * i / n + gap / 2, x0 + (x1 - x0) * (i + 1) / n - gap / 2, y0 + (y1 - y0) * j / m + gap / 2, y0 + (y1 - y0) * (j + 1) / m - gap / 2, z - .06, z)
    if x1 - x0 < .4 or y1 - y0 < .4: return
    if x1 - x0 >= y1 - y0:
        for i in range(n + 1): x = min(max(x0 + (x1 - x0) * i / n, x0 + .05), x1 - .05); joists.box(x - .05, x + .05, y0, y1, z - .26, z - .06)
    else:
        for j in range(m + 1): y = min(max(y0 + (y1 - y0) * j / m, y0 + .05), y1 - .05); joists.box(x0, x1, y - .05, y + .05, z - .26, z - .06)


def post_row(points, z):
    for x, y in points: rails.box(x - .025, x + .025, y - .025, y + .025, z, z + RAIL[0])


def railing(z, *pts, beam=True):
    """A railing along an open edge, from point to point (u, v), with the edge beam under the deck."""
    pts = [(-u, -v) for u, v in pts]
    for a, b in zip(pts, pts[1:]):
        n = max(1, math.ceil(math.dist(a, b) / 2.0)); seg = lambda m, w, z0, z1: m.bar((*a, (z0 + z1) / 2), (*b, (z0 + z1) / 2), w, z1 - z0)
        if beam: seg(edge, .16, z - .36, z - .06)
        seg(toes, .02, z, z + RAIL[2])
        for h in RAIL[:2]: seg(rails, .045, z + h - .045, z + h)
        post_row([(a[0] + (b[0] - a[0]) * i / n, a[1] + (b[1] - a[1]) * i / n) for i in range(n + 1)], z)


def arc_railing(z, r, t0, t1):
    """A railing around the map, from angle t0 to t1 of the plans, which start at the back and turn to the right side."""
    n = max(4, round((t1 - t0) * 11)); k = max(1, round((t1 - t0) * r / 1.5)); e = ((-1, 0, 0), (0, -1, 0))
    for h in RAIL[:2]: rails.hoop((0, 0, z + h - .0225), *e, r, .045, .045, t0, t1, n)
    toes.hoop((0, 0, z + .05), *e, r, .02, .10, t0, t1, n); post_row([(-r * math.cos(t), -r * math.sin(t)) for t in (t0 + (t1 - t0) * i / k for i in range(k + 1))], z)


def both(z, *pts):
    """The same railing on the two sides: turned half around the room, as the stairs are."""
    return [(z, *[(e * u, e * v) for u, v in pts]) for e in (1, -1)]


SIDE = P.TOWERS[0]; assert P.TOWERS == ((-1, 1), (1, -1)), "the stairs are not opposite each other"
DECKS = [(z, *r) for z in (L, Z3) for r in ((-X, X, -Y, -IY), (-X, X, IY, Y), (-X, -IX, -IY, IY), (IX, X, -IY, IY))]
for e, q in P.TOWERS: DECKS += [(z, *plan(e * U1, e * U2, q * LANE[0], q * IY)) for z in (L, Z3)] + [(L, *plan(e * U0, e * IX, q * LANE[0], q * LANE[1]))]      # the landings, and the step from the ring to the second flight
BALCONIES = [(Z3, *plan(-2.8, 2.8, q * (IY - 1.5), q * IY)) for q in (1, -1)]                       # to walk around the globes
FOOTBRIDGES = [(L, *plan(-BR, BR, q * math.sqrt(RIM ** 2 - BR ** 2), q * IY)) for q in (1, -1)]
top_e = math.sqrt(RIM ** 2 - BR ** 2); w0, w1 = (math.sqrt(RIM ** 2 - v * v) for v in WK)            # where the footbridges and the captain's walkway meet the glass ring
RAILINGS = [(L, (-IX, -IY), (-IX, LANE[0]), (-U0, LANE[0])), (L, (IX, IY), (IX, WK[1])), (L, (IX, WK[0]), (IX, half)), (L, (IX, -half), (IX, -LANE[0]), (U0, -LANE[0]))]      # the front edge, and the back one with the walkway and the captain's stair
RAILINGS += both(L, (-IX, IY), (-U1, IY)) + both(L, (-U1, LANE[0]), (-U2, LANE[0]), (-U2, IY), (-BR, IY)) + both(L, (BR, IY), (IX, IY))
RAILINGS += both(Z3, (-IX, -IY), (-IX, IY), (-U1, IY)) + both(Z3, (-U1, LANE[0]), (-U2, LANE[0]), (-U2, IY), (-2.8, IY), (-2.8, IY - 1.5), (2.8, IY - 1.5), (2.8, IY), (IX, IY))
LIGHT_RAILINGS = both(L, (-BR, IY), (-BR, top_e)) + both(L, (BR, top_e), (BR, IY)) + [(L, (IX, WK[1]), (w1, WK[1])), (L, (w0, WK[0]), (IX, WK[0]))]      # beside the footbridges and the captain's walkway, which bring their own thin frames
t_ = math.asin(BR / RIM); q_ = math.pi / 2; ARCS = [(RIM, math.asin(WK[1] / RIM), q_ - t_), (RIM, q_ + t_, 3 * q_ - t_), (RIM, 3 * q_ + t_, 4 * q_ + math.asin(WK[0] / RIM))]      # the ring's outer railing, between its ways in
t_ = math.asin((RAILS[0] + .16) / HOLE); ARCS += [(HOLE, -q_ + t_, q_ - t_), (HOLE, q_ + t_, 3 * q_ - t_)]            # the inner one, open where the chair goes over the map
for z, *r in DECKS + BALCONIES:
    holes = [(-HATCH, HATCH, *sorted((s * (P.RAIL_V - HATCH), s * (P.RAIL_V + HATCH)))) for s in (1, -1)] + [(-u - .4, -u + .4, -v - .4, -v + .4) for u, v in LADDERS] if z == Z3 else []
    for p in cut_all(tuple(r), holes): flr(z, *p)
for r in RAILINGS: railing(*r)
for r in LIGHT_RAILINGS: railing(*r, beam=False)
for r in ARCS: arc_railing(L, *r)
top = Z3 + RAIL[0]
ring_posts = [(s * u, q * IY) for q in (1, -1) for u in (IX, 8.0, 3.2) for s in (1, -1)] + [(IX, -2.7), (IX, 2.7)] + [(-IX, -v) for v in (-4.6, -1.25, 1.25, 4.6)]      # clear of the entrance, the captain's stair and the walkway
for x, y in ring_posts: posts.box(x - .045, x + .045, y - .045, y + .045, 0, top)
braces = [((-e * IX, -q * IY), (-e * 8.0, -q * IY)) for e, q in P.TOWERS] + [((IX, 2.7), (IX, IY)), ((-IX, -4.6), (-IX, -IY))]      # under the second floor, where nobody walks through
for a, b in braces: rails.bar((*a, .35), (*b, L - .45), .06)

# the chair's hatches and the ladders, both between the second and the third floor. The ladders wait under closed lids, because nobody can climb yet
collar, lids = Mesh("Hatch_Collars", "steel"), Mesh("Ladder_Hatch_Lids", "grate"); ladders = Mesh("Ladders", "scaffold")
for s in (1, -1):
    c = (0, s * P.RAIL_V); collar.hoop((*c, Z3 + .02), (1, 0, 0), (0, 1, 0), HATCH + .03, .06, .10, n=40)
    for i in range(4):                                                                              # the hatch is round: these close the corners of the square cut
        t = [q_ * i + q_ * j / 8 for j in range(9)]; k = (HATCH * (1 if i in (0, 3) else -1), HATCH * (1 if i < 2 else -1)); arc = [(c[0] + HATCH * math.cos(a), c[1] + HATCH * math.sin(a)) for a in t]
        for a, b in zip(arc, arc[1:]): deck.loft([(*a, Z3 - .06), (*b, Z3 - .06), (c[0] + k[0], c[1] + k[1], Z3 - .06)], [(*a, Z3), (*b, Z3), (c[0] + k[0], c[1] + k[1], Z3)])
for u, v in LADDERS:
    x, y = -u, -v; s = 1 if x > 0 else -1; lx = x + s * .3                                            # against the side of its hatch nearer the end wall
    for q in (-1, 1): ladders.box(lx - .025, lx + .025, y + q * .24 - .02, y + q * .24 + .02, L, Z3 - .06)
    for i in range(1, 13): ladders.box(lx - .015, lx + .015, y - .24, y + .24, L + i * .3 - .015, L + i * .3 + .015)
    lids.box(x - .39, x + .39, y - .39, y + .39, Z3 - .04, Z3 - .012)
    for i in range(9): lids.box(x - .37 + i * .0925 - .012, x - .37 + i * .0925 + .012, y - .38, y + .38, Z3 - .012, Z3 + .002)
for m in (collar, lids, ladders): m.done()

# the diagonal stairs: at the front on the right and at the back on the left, a flight from each floor over the one below
steps, stringers = Mesh("Stair_Treads", "floor"), Mesh("Stair_Stringers", "dark"); lane_posts = [(-e * u, -q * (LANE[0] - .06)) for e, q in P.TOWERS for u in (U0, (U0 + U1) / 2, U1, U2)]
for e, q in P.TOWERS:
    y0, y1 = sorted((-q * LANE[0], -q * LANE[1])); a, b = -e * U0, -e * U1; d = 1 if b > a else -1
    for z in (0, L):
        for i in range(1, S["risers"]): steps.box(*sorted((a + d * (i - 1) * S["tread"], a + d * i * S["tread"])), y0, y1, z + i * rise - .04, z + i * rise)
        for y in (y0 + .03, y1 - .03):
            stringers.bar((a, y, z - .12), (b, y, z + L - .12), .05, .26)
            for h in (.9, .45): rails.bar((a, y, z + h), (b, y, z + L + h), .045)
            for t in (0, .5, 1): x, w = a + (b - a) * t, z + L * t; rails.box(x - .022, x + .022, y - .022, y + .022, w, w + .9)
for x, y in lane_posts: posts.box(x - .045, x + .045, y - .045, y + .045, 0, top)

# the captain's stair: straight, on the axis of the map, from the ring outside his door down to the pilots
gr, gt = L / G["risers"], G["tread"]
for i in range(1, G["risers"]): steps.box(-IX + (i - 1) * gt, -IX + i * gt + .02, -half, half, L - i * gr - .05, L - i * gr)
for s in (1, -1):
    y = s * (half - .04); stringers.bar((-IX, y, L - .10), (-foot, y, .10), .08, .34); stringers.box(-IX - .02, -IX + .06, *sorted((s * (half - .08), s * half)), L - .36, L)
    for h in (.95, .48): rails.bar((-IX, y, L + h), (-foot - .12, y, gr + h), .045)
    for t in (0, .25, .5, .75, 1): x = -IX + (IX - foot - .12) * t; w = L - (L - gr) * t; rails.box(x - .025, x + .025, y - .025, y + .025, w - .1, w + .95)

# the captain's ring: glass around the open middle, his walkway from the ring outside his door, and two steel footbridges beside the chair's rail
glass, hoops = Mesh("Captain_Ring_Glass", "floor_glass"), Mesh("Captain_Ring_Frame", "steel"); flat = ((-1, 0, 0), (0, -1, 0)); mid_z = L - DECK / 2
glass.hoop((0, 0, mid_z), *flat, (HOLE + RIM) / 2, RIM - HOLE, DECK - .01, n=96)
arc = [(RIM * math.cos(t), RIM * math.sin(t)) for t in (math.asin(WK[0] / RIM) + (math.asin(WK[1] / RIM) - math.asin(WK[0] / RIM)) * i / 6 for i in range(7))]
way = [(IX, WK[0]), *arc, (IX, WK[1])]; glass.loft([(-u, -v, L - DECK + .005) for u, v in way], [(-u, -v, L - .005) for u, v in way])
for r in (HOLE, RIM): hoops.hoop((0, 0, mid_z), *flat, r, .07, DECK + .03, n=96)
for i in range(16): t = math.pi * (i + .5) / 8; hoops.bar((-HOLE * math.cos(t), -HOLE * math.sin(t), L - DECK - .03), (-RIM * math.cos(t), -RIM * math.sin(t), L - DECK - .03), .05, .06)
for v, u in zip(WK, (w0, w1)): hoops.box(*plan(u, IX, v - .035, v + .035), L - DECK - .015, L + .003)
for i in range(1, 5): u = w0 + (IX - w0) * i / 5; hoops.box(*plan(u - .025, u + .025, *WK), L - DECK - .06, L - DECK)
for z, x0, x1, y0, y1 in FOOTBRIDGES:
    n = 2
    for i in range(n): deck.box(x0 + .02, x1 - .02, y0 + (y1 - y0) * i / n + gap / 2, y0 + (y1 - y0) * (i + 1) / n - gap / 2, L - .05, L)
    for x in (x0, x1): hoops.box(x - .035, x + .035, y0, y1, L - DECK - .015, L + .003)
    for i in range(1, 4): y = y0 + (y1 - y0) * i / 4; hoops.box(x0, x1, y - .03, y + .03, L - DECK, L - .05)
glass.done(pixie_id="captain_ring_glass"); hoops.done()

# the chair's rails: one beside the consoles on each side, and one across the room, which goes over the map alone. Bars close the ring where it crosses
track, gates = Mesh("Chair_Rails", "steel"), Mesh("Chair_Rail_Gates", "gate"); RZ = L + .02
for s in (1, -1):
    y = -s * P.RAIL_V; inner = 3.3 if s < 0 and V2 else .62                                           # V2 brings the middle of its own rail, 12 cm wide and 2 cm high, and this one goes on from it
    for q in (1, -1):
        track.box(*sorted((q * inner, q * P.RAIL_END)), y - .06, y + .06, L, RZ).box(*sorted((q * P.RAIL_END, q * (P.RAIL_END + .08))), y - .12, y + .12, L, L + .14)
        track.box(q * P.STOP - .12, q * P.STOP + .12, y - .12, y + .12, L, L + .012).box(*sorted((q * (RAILS[0] - RAILS[1]), q * (RAILS[0] + RAILS[1]))), *sorted((-s * HOLE, -s * (P.RAIL_V - .55))), L, RZ)
    track.disc((0, y, L), (0, 0, 1), .62, .012, 40); g0 = math.sqrt(HOLE ** 2 - (RAILS[0] + .16) ** 2)
    for h in (1.08, .55): gates.box(-RAILS[0] - .16, RAILS[0] + .16, -s * g0 - .02, -s * g0 + .02, L + h - .04, L + h)
for q in (1, -1): track.box(*sorted((q * (RAILS[0] - RAILS[1]), q * (RAILS[0] + RAILS[1]))), -HOLE, HOLE, L - DECK, RZ)
for m in (track, gates): m.done()
if V2: Mesh("Console_Cable_Trunk", "dark").box(-4.2, 4.2, CONSOLE.y + .68, Y - .09, L, L + .95).done()      # between the back of V2 and the wall
for m in (deck, joists, edge, posts, rails, toes, steps, stringers): m.done()

# the captain's room behind the back wall: a plain window with a hairline edge, a door onto the ring, the room, its lamp, and a stand-in captain
fr = Mesh("Captain_Door_Frame", "steel"); a0, a1, z0, z1 = DO; x0w, x1w = -X - .2, -X + .02
fr.box(x0w, x1w, a0 - FW, a0, z0, z1 + FW).box(x0w, x1w, a1, a1 + FW, z0, z1 + FW).box(x0w, x1w, a0, a1, z1, z1 + FW).done()
a0, a1, z0, z1 = WO; ge = Mesh("Captain_Window_Edge", "steel"); gx = (-X - .135, -X - .105)
ge.box(*gx, a0 - E, a0, z0 - E, z1 + E).box(*gx, a1, a1 + E, z0 - E, z1 + E).box(*gx, a0, a1, z0 - E, z0).box(*gx, a0, a1, z1, z1 + E).done()
Mesh("Captain_Window", "glass").box(-X - .13, -X - .11, *WO).done(pixie_id="captain_window")
bx0, bx1 = -X - .2 - C["depth"], -X - .2; e0, e1 = C["ends"]; ct = L + C["height"]; bs, bp = Mesh("Captain_Room_Shell", "dark"), Mesh("Captain_Room_Plates", "wall")
bs.box(bx0 - .2, bx1, e0 - .2, e1 + .2, L - .2, L - .08).box(bx0 - .2, bx0, e0 - .2, e1 + .2, L - .2, ct + .15).box(bx0 - .2, bx1, e0 - .2, e1 + .2, ct, ct + .15)
for a, b in ((e0 - .2, e0), (e1, e1 + .2)): bs.box(bx0 - .2, bx1, a, b, L - .2, ct + .15)
zr = (L, L + 1.12, L + 2.14, ct); np_ = round((e1 - e0) / PLATE)
for j in range(np_):
    a, b = e0 + j * (e1 - e0) / np_, e0 + (j + 1) * (e1 - e0) / np_
    for z0, z1 in zip(zr, zr[1:]): bp.box(bx0, bx0 + .028, a + gap / 2, b - gap / 2, z0 + gap / 2, z1 - gap / 2)
for a in (e0, e1 - .028):
    for z0, z1 in zip(zr, zr[1:]): bp.box(bx0 + gap, bx1, a, a + .028, z0 + gap / 2, z1 - gap / 2)
bp.box(bx0, bx1, e0, e1, ct - .03, ct - .001).done(); bs.done()
Mesh("Captain_Room_Floor", "floor").box(bx0, bx1, e0, e1, L - .08, L).done(); Mesh("Captain_Room_Skirting", "rubber").box(bx0, bx0 + .04, e0, e1, L, L + .14).done()
cx, cy = C["post"]; mid = sum(C["window"]) / 2; ly = (cy + mid) / 2
light("Captain", (-X - .48, ly, ct - .12), (cx, cy, L + 1.45), "captain", 110.0, 6.0, ct - .093, (.22, 1.34), 3.0)
seat = CONSOLE + (Vector((0, -.87, 1.20)) if V2 else Vector((0, -.78, 1.24))); post = Vector((cx, cy, L)); gaze = Vector((0, 0, L))      # he looks at the map
cap = Mesh("Captain_Placeholder", "uniform"); head, braid = Mesh("Captain_Placeholder_Head", "skin"), Mesh("Captain_Placeholder_Braid", "braid")      # a stand-in, standing with crossed arms
for sx in (-1, 1): cap.box(*sorted((sx * .04, sx * .17)), -.09, .09, 0, .88).box(*sorted((sx * .22, sx * .32)), -.08, .1, 1.08, 1.47)
cap.box(-.22, .22, -.12, .12, .86, 1.47).box(-.25, .25, -.1, .1, 1.4, 1.5).box(-.24, .24, .1, .22, 1.12, 1.24).box(-.13, .13, -.14, .17, 1.78, 1.87).box(-.13, .13, .17, .24, 1.78, 1.8)
head.box(-.05, .05, -.05, .05, 1.5, 1.58).box(-.1, .1, -.11, .11, 1.58, 1.8); braid.box(-.131, .131, -.141, .171, 1.79, 1.81).box(.09, .2, .1, .125, 1.36, 1.4)
turn = Matrix.Translation(post) @ Matrix.Rotation(math.atan2(-(gaze - post).x, (gaze - post).y), 4, 'Z')      # its +Y toward the map
for m_, ex in ((cap, dict(pixie_role="placeholder", pixie_id="captain_placeholder")), (head, {}), (braid, {})):
    m_.v = [tuple(turn @ Vector(q)) for q in m_.v]; m_.done(**ex)
marker("Captain_Post", post, "post", gaze); marker("Captain_Ring", (-P.POST, 0, L), "post", gaze)      # during operations he walks on the glass ring

# ceiling: plates, beams across the room and cable trays over the third-floor rings at the front and at the back
ceil, beams, trays = Mesh("Ceiling_Plates", "ceiling"), Mesh("Structure_Beams", "dark"), Mesh("Ceiling_Cable_Trays", "steel"); Mesh("Ceiling_Shell", "dark").box(-X - .2, X + .2, -Y - .2, Y + .2, H + .1, H + .2).done()
for i in range(round(W / 2)):
    for j in range(round(D / 2)): ceil.box(-X + i * 2 + gap / 2, -X + (i + 1) * 2 - gap / 2, -Y + j * 2 + gap / 2, -Y + (j + 1) * 2 - gap / 2, H, H + .03)
for x in np.arange(-X + 2, X - 1, 4): beams.box(x - .05, x + .05, -Y, Y, H - .3, H - .001).box(x - .14, x + .14, -Y, Y, H - .33, H - .3)
for x in (-X + 2, X - 2):
    for s in (-1, 1): trays.box(x + s * .2 - .008, x + s * .2 + .008, -Y + .1, Y - .1, H - .62, H - .52)
    for j in range(round((D - .6) / .4)): y = -Y + .3 + j * .4; trays.box(x - .2, x + .2, y - .015, y + .015, H - .62, H - .608)
    for dx, r in ((-.08, .035), (0, .025), (.08, .04)): trays.box(x + dx - r, x + dx + r, -Y + .05, Y - .05, H - .607, H - .607 + 2 * r)
for m in (ceil, beams, trays): m.done()

# lamps: two rows on the ceiling over the middle, one under each ring along every wall, and one over the bench
k = 0
for x in (-12.0, -4.0, 4.0, 12.0):
    for y in (-4.0, 4.0): k += 1; light("Ceiling_%02d" % k, (x, y, H - .14), (x, y, 0), "ceiling", 176.0, 30.0, H - .093, (.3, 2.4), 2.6)
UNDER = ((-X + 2, -4.0), (-X + 2, 4.0), (X - 2, -4.0), (X - 2, 4.0), (-6.0, -Y + 2), (6.0, -Y + 2), (-6.0, Y - 2), (6.0, Y - 2))
for f, z in ((1, L), (2, Z3)):                                                                     # under the deck above floor f, lighting floor f
    for i, (x, y) in enumerate(UNDER, 1): light("Floor%d_%02d" % (f, i), (x, y, z - .40), (x, y, z - L), "under", 160.0, 9.0, z - .26 - .085, (1.2, .22), 1.8)      # hung from the joists
cy_ = P.RAIL_V + HATCH + .2; Mesh("Lamp_Console_Arm", "steel").box(-.02, .02, cy_ - .02, cy_ + .02, L + 2.36, Z3 - .26).done()      # over the desk, out of the chair's way up to the globe
Mesh("Lamp_Console_Housing", "dark").box(-.42, .42, cy_ - .07, cy_ + .07, L + 2.28, L + 2.36).done()
Mesh("Lamp_Console", "lamp").box(-.39, .39, cy_ - .045, cy_ + .045, L + 2.272, L + 2.279).done(pixie_role="lamp", pixie_id="lamp_console", light="light_console")
marker("Light_Console", (0, cy_, L + 2.25), "light", (0, CONSOLE.y - .08, L + .86), kind="spot", color=(1.0, .95, .88), suggested_intensity=6.0, outer_angle_deg=70.0, range_m=4.0, group="console")


def new_text(string, size):
    """The points (x, y) and the triangles of a word, centred, in Blender's own typeface."""
    c = bpy.data.curves.new("word", 'FONT'); c.body, c.size, c.align_x, c.align_y, c.resolution_u = string, size, 'CENTER', 'CENTER', 2; o = bpy.data.objects.new("word", c); SC.collection.objects.link(o); bpy.context.view_layer.update()
    me = bpy.data.meshes.new_from_object(o.evaluated_get(bpy.context.evaluated_depsgraph_get())); me.calc_loop_triangles(); points = [(v.co.x, v.co.y) for v in me.vertices]
    area = lambda t: abs((points[t[1]][0] - points[t[0]][0]) * (points[t[2]][1] - points[t[0]][1]) - (points[t[2]][0] - points[t[0]][0]) * (points[t[1]][1] - points[t[0]][1]))
    faces = [tuple(t.vertices) for t in me.loop_triangles if area(t.vertices) > 1e-8]; bpy.data.objects.remove(o, do_unlink=True); bpy.data.curves.remove(c); bpy.data.meshes.remove(me); return points, faces      # the engine refuses triangles without area


solids = furniture.furnish(Mesh, material, M, marker, new_text)

marker("CDC_Console_Anchor", CONSOLE, "anchor"); marker("OperatorView", seat, "view", seat + Vector((0, 1, 0)) if V2 else CONSOLE + Vector((0, .07, 1.06)), vertical_fov_deg=60.0)      # V2: level, like its seat_eye marker, with the FOV the runtime tested
marker("Second_Console_Anchor", KESTREL, "anchor").matrix_basis = Matrix.Translation(KESTREL) @ Matrix.Rotation(math.pi, 4, 'Z')
marker("CDC_Entry", (X - .75, 0, L), "spawn", (0, 0, L))                                             # inside the entrance, facing the map

args = sys.argv[sys.argv.index("--") + 1:]; objs = [ROOT, *ROOT.children_recursive]; ids = [o["pixie_id"] for o in objs if "pixie_id" in o]; assert len(ids) == len(set(ids)), "repeated pixie_id"
bpy.context.view_layer.update()
bpy.ops.export_scene.gltf(filepath=args[0], export_format='GLB', export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False, export_image_format='JPEG', export_jpeg_quality=85, export_draco_mesh_compression_enable=False)
far = max((Vector((x, y, z)) - seat).length for x in (-X, X) for y in (-Y, Y) for z in (0, H))
print("ROOM meshes", sum(o.type == 'MESH' for o in objs), "| lights", sum(o.get("pixie_role") == "light" for o in objs), "| markers", [o.name for o in objs if o.get("pixie_role") in ("view", "spawn", "anchor", "station")])
print("ROOM stairs: %d risers of %.3f m, treads %.2f m, flight %.2f m | captain %.1f m from the seat | farthest corner %.1f m from the seat" % (S["risers"], rise, S["tread"], P.RUN, (post + Vector((0, 0, 1.6)) - seat).length, far))

# collision, in a file of its own: one mesh for what never moves, and one each for the closed door and the stand-in captain, which can leave
walk = Mesh("CDC_Collision", "collision").box(-X - .2, X + .2, -Y - .2, Y + .2, -.2, 0).box(-X - .2, X + .2, Y, Y + .2, 0, H).box(-X - .2, X + .2, -Y - .2, -Y, 0, H).box(-X - .2, X + .2, -Y - .2, Y + .2, H, H + .2)
for p in cut_all((-Y, Y, 0, H), [DO]): walk.box(-X - .2, -X, *p)                                     # the window is solid here
for p in cut_all((-Y, Y, 0, H), [(-dy, dy, L, L + dh)]): walk.box(X, X + .2, *p)                     # and so is the door to the engineering room
for z, x0, x1, y0, y1 in DECKS + BALCONIES: walk.box(x0, x1, y0, y1, z - .26, z)                     # the hatches are closed: the globes stand over two, and lids cover the others
for z, x0, x1, y0, y1 in [*FOOTBRIDGES, (L, *plan(HOLE + .4, IX, *WK))]: walk.box(x0, x1, y0, y1, z - DECK, z)
walk.hoop((0, 0, mid_z), *flat, (HOLE + RIM) / 2, RIM - HOLE, DECK, n=96)
for low, group in ((.26, RAILINGS), (DECK, LIGHT_RAILINGS)):                                        # solid panels, so that the player does not catch on the tubes
    for z, *pts in group:
        for a, b in zip(pts, pts[1:]): m = z + (RAIL[0] - low) / 2; walk.bar((-a[0], -a[1], m), (-b[0], -b[1], m), .06, RAIL[0] + low)
for r_, t0, t1 in ARCS: walk.hoop((0, 0, L + (RAIL[0] - DECK) / 2), *flat, r_, .06, RAIL[0] + DECK, t0, t1, max(4, round((t1 - t0) * 11)))
for s in (1, -1): walk.box(-RAILS[0] - .16, RAILS[0] + .16, s * g0 - .03, s * g0 + .03, L - DECK, L + RAIL[0])      # the bars where the chair crosses
for x, y in ring_posts + lane_posts: walk.box(x - .045, x + .045, y - .045, y + .045, 0, top)
for a, b in braces:                                                                                 # a diagonal brace blocks the way only where it is below head height
    a, b = Vector(a), Vector(b); c = a + (b - a) * 1.5 / (L - .8); walk.box(*[v + d for i in (0, 1) for v, d in zip(sorted((a[i], c[i])), (-.03, .03))], 0, 2)
for u, v in LADDERS: x = -u + (.3 if u < 0 else -.3); walk.box(x - .05, x + .05, -v - .26, -v + .26, L, Z3)
for e, q in P.TOWERS:                                                                               # the steps, with closed risers, and a panel for each handrail
    y0, y1 = sorted((-q * LANE[0], -q * LANE[1])); a, b = -e * U0, -e * U1; d = 1 if b > a else -1; tr = S["tread"]
    for z in (0, L):
        for i in range(1, S["risers"]): walk.box(*sorted((a + d * (i - 1) * tr, a + d * i * tr)), y0, y1, z + i * rise - .2, z + i * rise)
        for y in (y0 + .03, y1 - .03): walk.slope((a, z + rise), (b, z + L), y - .025, y + .025, -.3, .95)
for i in range(1, G["risers"]): walk.box(-IX + (i - 1) * gt, -IX + i * gt, -half, half, L - i * gr - .2, L - i * gr)
for s in (1, -1): walk.slope((-IX, L), (-foot, gr), s * (half - .04) - .025, s * (half - .04) + .025, -.3, .95)
if V2: walk.box(-4.2, 4.2, CONSOLE.y - .22, Y, L, L + 1.80)                                         # the V2 bench: three sectors, 8.4 m wide and 1.78 m tall, and the trunk behind it
else: walk.box(-.655, .655, CONSOLE.y - .5, Y, L, L + 1.6)                                          # the first bench. Kestrel brings its own collision mesh
for outline, z0, z1 in solids: walk.loft([(*q, z0) for q in outline], [(*q, z1) for q in outline])
walk.lathe((0, 0, 0), [(P.TABLE, 0), (P.TABLE, .95)], 24)
for s in (1, -1): walk.lathe((0, s * P.RAIL_V, P.GLOBE_Z), [(P.GLOBE * math.cos(t), P.GLOBE * math.sin(t)) for t in (math.radians(k) for k in range(-80, 81, 20))], 20)
walk.box(bx0 - .2, bx1, e0 - .2, e1 + .2, L - .2, L).box(bx0 - .2, bx0, e0 - .2, e1 + .2, L, ct).box(bx0 - .2, bx1, e0 - .2, e1 + .2, ct, ct + .15)      # the captain's room
for a, b in ((e0 - .2, e0), (e1, e1 + .2)): walk.box(bx0 - .2, bx1, a, b, L, ct)
walk.box(-X - .2, -X, DO[0], DO[1], L - .2, L)                                                      # the sill of his door
solid = [walk.done(pixie_role="collision", pixie_id="cdc_collision"), Mesh("CDC_Door_Collision", "collision").box(X, X + .2, -dy, dy, L, L + dh).done(pixie_role="collision", pixie_id="cdc_door_collision"),
         Mesh("Captain_Collision", "collision").box(cx - .3, cx + .3, cy - .3, cy + .3, L, L + 1.87).done(pixie_role="collision", pixie_id="captain_collision")]
bpy.ops.object.select_all(action='DESELECT')
for o in solid: o.parent = None; o.select_set(True)
bpy.context.view_layer.update()
bpy.ops.export_scene.gltf(filepath=os.path.splitext(args[0])[0] + "-collision.glb", use_selection=True, export_format='GLB', export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False, export_texcoords=False, export_draco_mesh_compression_enable=False)
print("ROOM collision: %d triangles in %d meshes" % (sum(len(q.vertices) - 2 for o in solid for q in o.data.polygons), len(solid)))
for o in solid: bpy.data.objects.remove(o, do_unlink=True)
if len(args) > 2:
    FACING = Matrix.Rotation(math.pi / 2, 4, 'X')          # Blender cameras and lamps look along their -Z, the markers along +Y
    bpy.ops.import_scene.gltf(filepath=args[2])
    bench = list(bpy.context.selected_objects)
    for o in bench:
        if o.parent is None: o.location = CONSOLE
    second = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "models", "kestrel.glb")
    if os.path.isfile(second):
        bpy.ops.import_scene.gltf(filepath=second); turn = Matrix.Translation(KESTREL) @ Matrix.Rotation(math.pi, 4, 'Z')
        for o in bpy.context.selected_objects:
            if o.parent is None: o.matrix_world = turn @ o.matrix_world
    for o in bench:
        if o.get("pixie_role") == "display": n = next(q for q in o.data.materials[0].node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); n.inputs["Emission Color"].default_value = (.12, .35, .45, 1); n.inputs["Emission Strength"].default_value = .6
    for o in objs:
        if o.get("pixie_role") != "light": continue
        l = bpy.data.lights.new(o.name, 'SPOT'); l.energy = dict(ceiling=3000, under=200, captain=30).get(o["group"], 45); l.spot_size = math.radians(o["outer_angle_deg"]); l.spot_blend = .8; l.color = o["color"]; l.shadow_soft_size = .3; q = bpy.data.objects.new("Preview_" + o.name, l); SC.collection.objects.link(q); q.matrix_world = o.matrix_world @ FACING
    w = bpy.data.worlds.new("W"); SC.world = w
    if w.node_tree is None: w.use_nodes = True
    b = next(q for q in w.node_tree.nodes if q.type == 'BACKGROUND'); b.inputs['Color'].default_value = (.5, .55, .6, 1); b.inputs['Strength'].default_value = .10
    pool = [i.identifier for i in bpy.types.SceneEEVEE.bl_rna.properties["shadow_pool_size"].enum_items]; SC.eevee.shadow_pool_size = pool[-1]      # room for the shadows of 26 lamps
    SC.render.engine = 'BLENDER_EEVEE'; SC.render.resolution_x, SC.render.resolution_y = 1400, 850; c = bpy.data.cameras.new("C"); c.sensor_fit = 'VERTICAL'; c.clip_start = .02; c.clip_end = 200; cam = bpy.data.objects.new("C", c); SC.collection.objects.link(cam); SC.camera = cam; bpy.context.view_layer.update()
    look_ = lambda a, b: Matrix.Translation(a) @ (Vector(b) - Vector(a)).to_track_quat('-Z', 'Y').to_matrix().to_4x4()
    eye = 1.7; at = lambda u, v, z: (-u, -v, z)                                                       # the places below are in the plans' axes
    for name, m, fov in (("room_entry", look_(at(-15.2, 0, L + eye), at(0, 0, L - .4)), 72), ("room_operator", bpy.data.objects["OperatorView"].matrix_world @ FACING, 60), ("room_operator_turned", look_(tuple(seat), at(3.9, 0, L + 1.2)), 68),
                         ("room_captain", look_(at(3.9, 0, L + eye), at(-9, 0, 1.6)), 78), ("room_window", look_(at(X - .1, 6.6, L + eye), at(0, 0, 3.0)), 60), ("room_overview", look_(at(-14.6, -7.2, Z3 + eye), at(4, 3, 2.2)), 78),
                         ("room_pilots", look_(at(-9.4, -4.8, eye), at(4, 1.2, 2.2)), 78), ("room_navigator", look_(at(10.4, 6.4, eye), at(14.6, 10.6, 1.1)), 75), ("room_motor", look_(at(.9, 7.5, eye), at(-.2, 11.4, 1.2)), 78), ("room_engineering", look_(at(9.4, -3.6, eye), at(15.2, 1.6, 1.25)), 78), ("room_breakers", look_(at(12.9, -2.6, eye), at(15.6, -4.0, 1.45)), 70),
                         ("room_third_floor", look_(at(8.4, 8.5, Z3 + eye), at(-3.5, 11.0, Z3 + .7)), 78), ("room_top_gun", look_(at(-12.4, 3.3, Z3 + eye), at(-15.4, -.6, Z3 + .7)), 75), ("room_above", look_(at(.01, 0, H - .5), at(0, 0, 0)), 100)):
        c.angle_y = math.radians(fov); cam.matrix_world = m; SC.render.filepath = os.path.join(args[1], name + ".png"); bpy.ops.render.render(write_still=True)
    if len(args) > 3:
        cam.matrix_world = look_(at(-15.2, 0, L + eye), at(0, 0, L - .4)); c.angle_y = math.radians(72); c.clip_end = 200      # the camera starts at the door, at eye height
        bpy.ops.wm.save_as_mainfile(filepath=args[3])
