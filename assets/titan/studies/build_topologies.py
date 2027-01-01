"""Three hull topology proposals for the Titan class at 10 km, with the same turret, drives and thrusters.

Run it inside Blender: it builds the scene "Titan_Topologies" and touches nothing else.
Headless, it also renders the views used by the comparison sheet:
    blender -b --factory-startup --python build_topologies.py -- --render
Units are metres. Front is -X, the right flank is +Y, up is +Z. Every size is a proposal.
"""
import json, math, os, sys
import bpy, bmesh
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
G = 9.81
THRUST_G = 0.5                 # assumption: the pitch thrusters together push with half the ship's weight at 1 g
PITCH_DEG = 30.0

# ---------------------------------------------------------------- the three hulls: (x, half width, half height, chine)
K, KX = 20 / 9, 10000 / 2130   # drawing pixels to metres at 10 km


def px(x): return (x - 1105) * KX


A_T = [(px(x), w * K, h * K, c * K) for x, w, h, c in (
    (40, 80, 50, 13), (360, 260, 150, 40), (417.6, 260, 168, 58), (1180, 260, 168, 58), (1240, 230, 143, 51), (1700, 230, 143, 51),
    (1750, 264, 176, 60), (1924, 264, 176, 60), (1960, 264, 158, 42), (2020, 204, 128, 34))]
B_T = [(-5000, 130, 60, 25), (-4600, 230, 115, 45), (-3200, 430, 205, 70), (-1250, 840, 440, 130), (1250, 840, 440, 130),
       (3000, 520, 250, 80), (3500, 540, 300, 90), (4500, 500, 280, 90)]
C_T = [(-5000, 120, 80, 30), (-4800, 260, 190, 70), (-4200, 260, 190, 70), (-4050, 150, 110, 40), (-1750, 150, 110, 40),
       (-1400, 860, 430, 130), (1400, 860, 430, 130), (1750, 190, 140, 50), (3100, 190, 140, 50), (3300, 520, 290, 90), (4500, 500, 280, 90)]


def pod(x0, x1, w, h, c): return [(x0, w * .45, h * .6, c * .5), (x0 + 220, w, h, c), (x1 - 220, w, h, c), (x1, w * .45, h * .6, c * .5)]


VAR = {
    "A": dict(hull=A_T, pods=[], turret=px(970), thr=((-3900, -3300), (3300, 3900))),
    "B": dict(hull=B_T, pods=[], turret=0, thr=((-4500, -3900), (3800, 4400))),
    "C": dict(hull=C_T, pods=[(s * 330, pod(-3900, -1900, 150, 110, 35)) for s in (1, -1)] + [(s * 370, pod(1900, 3050, 160, 140, 40)) for s in (1, -1)],
              turret=0, thr=((-4780, -4220), (3800, 4400))),
}


def at(t, x):
    for a, b in zip(t, t[1:]):
        if a[0] <= x <= b[0]:
            f = (x - a[0]) / (b[0] - a[0]); return [p + (q - p) * f for p, q in zip(a[1:], b[1:])]
    return [0, 0, 0]


def stats(v):
    """Uniform density: good for comparing the shapes, not for absolute values."""
    dx = 10; V = S1 = S2 = P = I2 = 0
    for i in range(1000):
        x = -5000 + dx * (i + .5); a = iz = 0; hmax = 0
        for t in [v["hull"]] + [p for _, p in v["pods"]]:
            w, h, c = at(t, x)
            if w: a += 4 * w * h - 2 * c * c; iz += (4 * w * h - 2 * c * c) * h * h / 3; hmax = max(hmax, h)
        V += a * dx; S1 += a * x * dx; S2 += a * x * x * dx; I2 += iz * dx; P += 2 * hmax * dx
    com = S1 / V; k2 = S2 / V - com * com + I2 / V
    arm = sum(abs(sum(b) / 2 - com) for b in v["thr"]) / 2
    alpha = THRUST_G * G * arm / k2
    t = 2 * math.sqrt(math.radians(PITCH_DEG) / alpha)
    w, h, c = at(v["hull"], v["turret"])
    return dict(volume_km3=V / 1e9, flank_km2=P / 1e6, com=com, gyration_km=math.sqrt(k2) / 1000, pitch_s=t,
                nose_g=alpha * (5000 + com) / G, half_width=w, height=2 * h, turret_off=v["turret"] - com)


# ---------------------------------------------------------------- scene
name = "Titan_Topologies"
sc = bpy.data.scenes.get(name) or bpy.data.scenes.new(name)
old = bpy.data.collections.get(name)
if old:
    objs = list(old.all_objects); subs = list(old.children_recursive); ms = [o.data for o in objs if o.type == 'MESH']
    for o in objs: bpy.data.objects.remove(o, do_unlink=True)
    for m in ms:
        if m.users == 0: bpy.data.meshes.remove(m)
    for c in subs: bpy.data.collections.remove(c)
    bpy.data.collections.remove(old)
TOP = bpy.data.collections.new(name); sc.collection.children.link(TOP)


def lin(h):
    v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v]


def mat(n, hexcol, alpha=1.0, emit=0.0, rough=0.6):
    m = bpy.data.materials.get("TP_" + n) or bpy.data.materials.new("TP_" + n)
    if m.node_tree is None: m.use_nodes = True
    b = next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); rgb = lin(hexcol)
    b.inputs['Base Color'].default_value = (*rgb, 1); b.inputs['Roughness'].default_value = rough
    b.inputs['Alpha'].default_value = alpha
    b.inputs['Emission Color'].default_value = (*rgb, 1); b.inputs['Emission Strength'].default_value = emit
    m.diffuse_color = (*rgb, alpha)
    if alpha < 1: m.surface_render_method = 'BLENDED'; m.use_backface_culling = True
    return m


M = dict(hull=mat("Hull", "8fa3b8", 0.16), line=mat("Line", "a9bccf", 1, 0.7), turret=mat("Turret", "d8453f", 1, 0.1), gun=mat("Gun", "ff6a5e", 1, 0.25),
         ammo=mat("Ammunition", "e8983a", 1, 0.1), cdc=mat("CDC", "ffd34d", 1, 0.6), hangar=mat("Hangar", "5b9bea", 1, 0.1), door=mat("Door", "f2f6fa", 1, 0.5),
         tank=mat("Tanks", "3bb3a3", 1, 0.1), drive=mat("Drive", "9a56bd", 1, 0.1), eng=mat("Engineering", "86b542", 1, 0.1),
         thr=mat("Thruster", "27d3ff", 1, 0.8), plume=mat("Plume", "5fe0ff", 0.30, 1.2), pdc=mat("Defense", "ffffff", 1, 0.9),
         armor=mat("CitadelArmor", "ff8f86", 1, 0.8))


def build(key, v, oy):
    col = bpy.data.collections.new("Topology_" + key); TOP.children.link(col)
    root = bpy.data.objects.new("TITAN_" + key, None); root.empty_display_size = 300; col.objects.link(root); root.location = (0, oy, 0)

    def add(n, bm, m, parent=None):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
        o = bpy.data.objects.new("%s_%s" % (key, n), me); col.objects.link(o); o.parent = root
        return o

    def loft(n, t, y0, m):
        bm = bmesh.new(); rows = []
        for x, w, h, c in t:
            rows.append([bm.verts.new((x, y0 + y, z)) for y, z in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))])
        for a, b in zip(rows, rows[1:]):
            for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
        bm.faces.new(rows[0]); bm.faces.new(rows[-1])
        return add(n, bm, m)

    def skin(n, t, y0):
        loft(n, t, y0, 'hull')
        e = loft(n + "_Lines", t, y0, 'line'); q = e.modifiers.new("Wire", 'WIREFRAME'); q.thickness = 13; q.use_even_offset = False

    def block(n, x0, x1, y0, y1, z0, z1, m):
        bm = bmesh.new(); p = [bm.verts.new((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([p[i] for i in f])
        return add(n, bm, m)

    def both(n, x0, x1, y0, y1, z0, z1, m):
        block(n + "_R", x0, x1, y0, y1, z0, z1, m); block(n + "_L", x0, x1, -y1, -y0, z0, z1, m)

    def cone(n, loc, d, r0, r1, ln, m, seg=20):
        bm = bmesh.new(); a, b = ([bm.verts.new((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)] for r, z in ((r0, 0), (r1, ln)))
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
        bm.faces.new(a); bm.faces.new(b)
        o = add(n, bm, m); o.matrix_basis = Matrix.Translation(loc) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4()
        return o

    H = v["hull"]; xt = v["turret"]; w, h, c = at(H, xt)
    skin("Hull", H, 0)
    for i, (y0, t) in enumerate(v["pods"]): skin("Pod_%d" % (i + 1), t, y0)
    # the turret, one per flank, and the machinery behind it
    for s, f in ((1, "R"), (-1, "L")):
        cone("Main_Turret_" + f, (xt, s * (w - 30), 0), (0, s, 0), 205, 190, 70, 'gun', 8)
        cone("Main_Turret_Dome_" + f, (xt, s * (w + 40), 0), (0, s, 0), 165, 95, 80, 'gun', 8)
        cone("Main_Turret_Barrel_" + f, (xt, s * (w + 70), 0), (-.55, s * .83, 0), 24, 20, 560, 'gun', 12)
    # drives and nozzles, the same in all three
    xe = H[-1][0]
    if key == "A":
        both("Drive", px(1720), px(2000), 31, 298, -200, 200, 'drive'); block("Reactor", px(1555), px(1695), -178, 178, -165, 165, 'drive')
        both("Tanks", px(1555), px(1695), 200, 470, -225, 225, 'tank')
    else:
        both("Drive", 3560, 4470, 30, 420, -190, 190, 'drive'); block("Reactor", 3200 if key == "C" else 3050, 3530, -170, 170, -120, 120, 'drive')
    for s, f in ((1, "A"), (-1, "B")):
        cone("Nozzle_" + f, (xe, s * (165 if key == "A" else 240), 0), (1, 0, 0), 75, 150 if key == "A" else 205, 5000 - xe, 'drive', 28)
    # the citadel: turret machinery, magazines, power and the CDC in one armored box
    if key == "A":
        both("Turret_Machinery", xt - 215, xt + 215, 190, 545, -200, 200, 'turret'); block("CDC_Crew", px(815), px(1135), -150, 150, -190, 190, 'cdc')
        both("Hangar_Front", px(815), xt - 240, 200, 413, -65, 200, 'hangar'); both("Hangar_Back", xt + 240, px(1125), 200, 413, -65, 200, 'hangar')
        both("Magazine_Feeders", px(1195), px(1355), 333, 489, -165, 165, 'ammo'); both("Cargo", px(1195), px(1355), 67, 315, -165, 165, 'hangar')
        block("Magazine_PDC", px(590), px(740), -530, 530, -200, 200, 'ammo'); both("Modular_Bays", px(380), px(570), 33, 530, -200, 200, 'hangar')
        block("Engineering", px(1375), px(1535), -480, 480, -165, 165, 'eng')
        for a, b in ((818, 918), (1022, 1122)): both("Hangar_Door_%d" % a, px(a), px(b), w - 4, w + 10, -62, 195, 'door')
        box = (px(815) - 60, px(1135) + 60, 560, 300)
    else:
        both("Turret_Machinery", -330, 330, 300, 790, -300, 300, 'turret'); block("CDC_Crew", -170, 170, -150, 150, -110, 110, 'cdc')
        for a, b, f in ((-1130, -380, "Front"), (380, 1130, "Back")): block("Magazine_" + f, a, b, -560, 560, -280, 280, 'ammo')
        both("Citadel_Power", -300, 300, 20, 260, 160, 320, 'eng'); both("Citadel_Cooling", -300, 300, 20, 260, -320, -160, 'eng')
        box = (-1210, 1210, 800, 375)
        if key == "B":
            both("Hangar", -3150, -1400, 40, 370, -130, 130, 'hangar'); both("Workshop_Foundry", 1400, 2150, 40, 560, -220, 220, 'hangar')
            both("Tanks", 2220, 2960, 40, 470, -180, 180, 'tank')
            dx = ((-3050, -2350), (-2250, -1550)); dy = (60, 350)
        else:
            both("Hangar", -3650, -2150, 215, 445, -75, 75, 'hangar'); both("Tanks", 2150, 2800, 250, 490, -105, 105, 'tank')
            block("Spine", -4050, -1450, -60, 60, -45, 45, 'eng'); block("Spine_Back", 1450, 3200, -60, 60, -45, 45, 'eng')
            dx = ((-3600, -2950), (-2850, -2200)); dy = (235, 425)
        for i, (a, b) in enumerate(dx):                                    # exits face down, away from the line of fire
            for s in (1, -1):
                bm = bmesh.new(); z = (lambda x: -at(H, x)[1] - 12) if key == "B" else (lambda x: -122)
                bm.faces.new([bm.verts.new((x, s * y, z(x))) for x, y in ((a, dy[0]), (b, dy[0]), (b, dy[1]), (a, dy[1]))])
                o = add("Hangar_Door_%d_%s" % (i + 1, "R" if s > 0 else "L"), bm, 'door'); o.modifiers.new("T", 'SOLIDIFY').thickness = 16
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
    bm.transform(Matrix.Translation(((box[0] + box[1]) / 2, 0, 0)) @ Matrix.Diagonal((box[1] - box[0], 2 * box[2], 2 * box[3], 1)))
    o = add("Citadel_Armor", bm, 'armor'); q = o.modifiers.new("Wire", 'WIREFRAME'); q.thickness = 24
    # pitch thrusters: four banks at the ends; shown pitching the nose up (front pushes down, back pushes up)
    for bi, (x0, x1) in enumerate(v["thr"]):
        for sg in (1, -1):
            fire = (bi == 0 and sg < 0) or (bi == 1 and sg > 0)
            for i in range(4):
                x = x0 + (x1 - x0) * (i + .5) / 4; ww, hh, cc = at(H, x)
                for s in (1, -1):
                    y = s * min((ww - cc) * .55, 260)
                    cone("Pitch_%s%s_%d%s" % ("FB"[bi], "TB"[sg < 0], i, "RL"[s < 0]), (x, y, sg * (hh - 12)), (0, 0, sg), 42, 58, 34, 'thr', 16)
                    if fire: cone("Pitch_Plume_%d%d%s" % (bi, i, "RL"[s < 0]), (x, y, sg * (hh + 24)), (0, 0, sg), 46, 105, 620, 'plume', 16)
    # yaw thrusters: few and small, on the side walls
    for x in (v["thr"][0][0] + 60, v["thr"][0][0] + 200, v["thr"][1][1] - 60, v["thr"][1][1] - 200):
        ww = at(H, x)[0]
        for s in (1, -1): cone("Yaw_%d_%s" % (x, "RL"[s < 0]), (x, s * (ww - 8), 0), (0, s, 0), 18, 25, 24, 'thr', 12)
    # defense hardpoints along the four edges, so every direction is covered from several places
    n = 0; x = -4700
    while x < xe - 100:
        ww, hh, cc = at(H, x); near = at(H, x + 40)
        if abs(near[1] - hh) < 25:
            for s in (1, -1):
                for sg in (1, -1):
                    cone("PDC_%03d" % n, (x, s * (ww - cc / 2 - 5), sg * (hh - cc / 2 - 5)), (0, s, sg), 24, 13, 42, 'pdc', 8); n += 1
        x += 420
    for dx_ in (-900, -560, 560, 900):
        for s in (1, -1):
            ww, hh, cc = at(H, xt + dx_)
            cone("Interceptor_%d_%s" % (dx_, "RL"[s < 0]), (xt + dx_, s * (ww - 5), -.45 * hh), (0, s, 0), 42, 26, 50, 'gun', 8)
    return n


GAP = 4200
RES = {}
for i, (k, v) in enumerate(VAR.items()):
    n = build(k, v, -i * GAP); RES[k] = stats(v); RES[k]["pdc"] = n
for k, r in RES.items(): print(k, {a: round(b, 3) for a, b in r.items()})

# ---------------------------------------------------------------- light and cameras
env = bpy.data.collections.new("Topology_Preview"); TOP.children.link(env)
for nm, rot, e in (("TP_Key", (48, 0, -38), 3.0), ("TP_Fill", (60, 0, 130), 1.3)):
    l = bpy.data.lights.get(nm) or bpy.data.lights.new(nm, 'SUN'); l.energy = e; l.use_shadow = False
    o = bpy.data.objects.new(nm, l); env.objects.link(o); o.rotation_euler = [math.radians(a) for a in rot]
wd = bpy.data.worlds.get("TP_World") or bpy.data.worlds.new("TP_World")
if wd.node_tree is None: wd.use_nodes = True
bg = next(q for q in wd.node_tree.nodes if q.type == 'BACKGROUND'); bg.inputs['Color'].default_value = (0.03, 0.038, 0.052, 1)
sc.world = wd; sc.view_settings.view_transform = 'Standard'
cd = bpy.data.cameras.get("TP_Camera") or bpy.data.cameras.new("TP_Camera"); cd.lens = 42; cd.clip_start = 50; cd.clip_end = 200000
cam = bpy.data.objects.new("TP_Camera", cd); env.objects.link(cam); sc.camera = cam


def look(loc, target): cam.location = loc; cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


if "--render" in sys.argv:
    out = os.path.join(HERE, "renders", "work", "topologies"); os.makedirs(out, exist_ok=True)
    json.dump(RES, open(os.path.join(out, "stats.json"), "w"), indent=1)
    sc.render.film_transparent = True; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    try: sc.render.engine = 'BLENDER_EEVEE'
    except TypeError as e: print(e)
    for i, k in enumerate(VAR):
        for j in VAR: bpy.data.collections["Topology_" + j].hide_render = j != k
        y = -i * GAP
        for view, rx, ry in (("flank", 1240, 280), ("top", 1240, 350), ("persp", 1000, 560)):
            sc.render.resolution_x, sc.render.resolution_y = rx * 3 // 2, ry * 3 // 2
            if view == "persp":
                cd.type = 'PERSP'; look((-8300, y - 9400, 5200), (-250, y, -100))
            else:
                cd.type = 'ORTHO'; cd.ortho_scale = 10400
                cam.location = (0, y - 20000, 0) if view == "flank" else (0, y, 20000)
                cam.rotation_euler = (math.pi / 2, 0, 0) if view == "flank" else (0, 0, 0)
            sc.render.filepath = os.path.join(out, "%s_%s.png" % (k, view))
            bpy.ops.render.render(write_still=True, scene=sc.name)
    for j in VAR: bpy.data.collections["Topology_" + j].hide_render = False
    sc.render.film_transparent = False; sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
cd.type = 'PERSP'; look((-11500, -18500, 9500), (200, -GAP, -300))
if bpy.app.background:
    bpy.context.window.scene = sc if bpy.context.window else None
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, "titan_topologies.blend"), compress=True)
