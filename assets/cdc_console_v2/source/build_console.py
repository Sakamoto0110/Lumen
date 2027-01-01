"""CDC console, second version: a greybox built around what the runtime needs (Codex's list of 2026-12-25), first pass.

It replaces nothing: the game's room, bench, bindings and collision stay as they are. Run it with Blender 5.3:
    blender -b --factory-startup --python build_console.py -- OUTPUT.glb [PREVIEW_FOLDER]
then  python glb_inventory.py OUTPUT.glb  reads the export back and writes the inventory, with the screens' real UV corners.

Blender axes: +X to the operator's right, +Y away from the operator, toward the screens, +Z up. Metres. The floor is z = 0 and the front
edge of the desk is y = 0. In the GLB (+Y up) the operator therefore looks along -Z, as in the game's CDC room.

Every screen, socket, control and lamp shares the convention of the first bench: origin in the middle, local +Z out of the panel and +X
to the operator's right, which the exporter turns into glTF +Y out of the panel. Sizes are provisional: this pass is for the runtime.
"""
import json
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
SC = bpy.context.scene; COL = SC.collection
SECTOR = 2.8                                      # width of one sector: V2.1's whole bench (2026-12-26)
W = 3 * SECTOR                                    # V2.2: three sectors side by side, 8.4 m
X = Vector((1, 0, 0))
# the profile of the bench, seen from the operator's left: (y, z) of the top of each surface
A, B, C, D = Vector((0, -.22, .745)), Vector((0, .22, .80)), Vector((0, .42, 1.04)), Vector((0, .58, 1.78))
SEAT = dict(point=Vector((0, -.97, .48)), eye=Vector((0, -.87, 1.20)), stand=Vector((0, -1.65, 0)), width=.56, depth=.52)      # 2026-12-27: 0.35 m farther back, with a 60 degree view instead of 76: the owner found the camera too close


def mat(name, rgb, alpha=1.0, emit=0.0, rough=.5):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    if m.node_tree is None: m.use_nodes = True
    b = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    for k, v in (("Base Color", (*rgb, 1)), ("Roughness", rough), ("Alpha", alpha), ("Emission Color", (*rgb, 1)), ("Emission Strength", emit)): b.inputs[k].default_value = v
    if alpha < 1: m.surface_render_method = 'BLENDED'
    return m


M = dict(bench=mat("Console_Bench", (.30, .33, .37)), panel=mat("Console_Panel", (.20, .22, .25)), module=mat("Console_Module", (.16, .18, .21)),
         screen=mat("Screen_Face", (.010, .014, .018)), bezel=mat("Screen_Bezel", (.03, .035, .04), rough=.6), glass=mat("Screen_Glass", (.6, .75, .85), .12, rough=.05),
         outline=mat("Slot_Outline", (1, 1, 1), emit=.6), lamp=mat("Lamp_Label", (.75, .78, .70), emit=.3), chair=mat("Chair", (.12, .13, .15)), rail=mat("Rail", (.45, .48, .52)),
         guard=mat("Guard", (.75, .12, .08), .85), stick=mat("Stick", (.07, .07, .08)), cap_base=mat("Button_Base", (.05, .05, .06)), cap_side=mat("Button_CapSide", (.25, .27, .30)),
         cap_top=mat("Button_CapTop", (.92, .92, .90)), marker=mat("Marker", (.2, .8, .3), emit=.5))


def obj(name, me, parent=None, m=None):
    o = bpy.data.objects.new(name, me); COL.objects.link(o)
    if parent: o.parent = parent
    if m is not None: o.matrix_basis = m
    return o


def empty(name, parent=None, m=None, size=.05, kind='ARROWS'):
    o = obj(name, None, parent, m); o.empty_display_type = kind; o.empty_display_size = size; return o


def mesh(name, verts, faces, mats, uv=None):
    me = bpy.data.meshes.new(name); me.from_pydata(verts, [], faces)
    for m in mats: me.materials.append(M[m] if isinstance(m, str) else m)
    if uv:
        lay = me.uv_layers.new(name="UVMap")
        for p in me.polygons:
            for i, c in zip(p.loop_indices, uv[p.index]): lay.data[i].uv = c
    me.validate(); me.update(); return me


def box(name, x0, x1, y0, y1, z0, z1, m, parent=None):
    v = [(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    f = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    return obj(name, mesh(name, v, f, [m]), parent)


def slab(name, p, q, x0, x1, thick, m, parent=None):
    """A panel from profile point p to q, across x0..x1, thick below its top surface."""
    d = (q - p).normalized(); n = Vector((0, -d.z, d.y))                 # the surface's normal, toward the operator and up
    if n.y > 0 and n.z < 0: n = -n
    v = []
    for x in (x0, x1):
        for a in (p, q):
            v += [Vector((x, a.y, a.z)), Vector((x, a.y, a.z)) - n * thick]
    f = [(0, 2, 6, 4), (1, 5, 7, 3), (0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6)]
    return obj(name, mesh(name, v, f, [m]), parent)


def frame_on(p, q, s, x, lift=0.0):
    """A frame on the surface from p to q: s metres from p along it, x across. Local X to the operator's right, Y up the surface, Z out."""
    up = (q - p).normalized(); out = X.cross(up)
    if out.y > 0: out = -out
    o = p + up * s + X * x + out * lift; mt = Matrix((X, up, out)).transposed().to_4x4(); mt.translation = o; return mt


def plate(name, w, h, mt, m, parent, depth=0.0):
    """A flat face, or a low box when depth is given, in the frame mt. UV 0..1 over the front, u to the right and v up in Blender."""
    a, b = w / 2, h / 2; v = [(-a, -b, depth), (a, -b, depth), (a, b, depth), (-a, b, depth)]; f = [(0, 1, 2, 3)]; uv = [((0, 0), (1, 0), (1, 1), (0, 1))]
    if depth: v += [(-a, -b, 0), (a, -b, 0), (a, b, 0), (-a, b, 0)]; f += [(4, 5, 1, 0), (5, 6, 2, 1), (6, 7, 3, 2), (7, 4, 0, 3)]; uv += [((.5, .5),) * 4] * 4
    o = obj(name, mesh(name, v, f, [m], uv), parent); o.matrix_basis = (parent.matrix_basis.inverted() if parent else Matrix.Identity(4)) @ mt if parent is None else rel(parent, mt); return o


WORLD = {}


def rel(parent, mt):
    """mt, given in the console's frame, as a transform under parent."""
    return WORLD[parent.name].inverted() @ mt


def place(o, mt):
    WORLD[o.name] = mt; o.matrix_basis = rel(o.parent, mt) if o.parent else mt; return o


def group(name, parent, mt=None, role=None, pid=None):
    e = empty(name, parent); place(e, mt if mt is not None else (WORLD[parent.name] if parent else Matrix.Identity(4)))
    if role: e["pixie_role"] = role
    if pid: e["pixie_id"] = pid
    return e


# ---------------------------------------------------------------- the bench: fixed geometry
ROOT = group("CDC_Console_V2", None, Matrix.Identity(4), "console", "cdc_console_v2")
ROOT["note"] = "Greybox V2.2 of 2026-12-26: three sectors of 2.8 m, six screens, every socket and control available or reserved, the chair in its own file. Sizes provisional. Mirror it on the other flank by turning it 180 degrees about +Y, never by scaling."
BENCH = group("Bench", ROOT)
for name, x0, x1 in (("Pedestal_L", -W / 2, -W / 2 + .16), ("Pedestal_ML", -SECTOR / 2 - .08, -SECTOR / 2 + .08), ("Pedestal_MR", SECTOR / 2 - .08, SECTOR / 2 + .08), ("Pedestal_R", W / 2 - .16, W / 2)): box(name, x0, x1, -.20, .60, 0, A.z - .04, 'bench', BENCH)      # V2.2: also between the sectors
box("Knee_Panel", -W / 2 + .16, W / 2 - .16, .40, .48, 0, .70, 'bench', BENCH)
box("Body", -W / 2, W / 2, .48, .66, 0, C.z - .02, 'bench', BENCH)
SHELF = group("Panel_Shelf", BENCH); slab("Shelf", A, B, -W / 2, W / 2, .04, 'panel', SHELF)
BAND = group("Panel_Systems", BENCH); slab("Systems_Band", B, C, -W / 2, W / 2, .04, 'panel', BAND)
for k in (BENCH, SHELF, BAND): k.matrix_basis = Matrix.Identity(4); WORLD[k.name] = Matrix.Identity(4)

# ---------------------------------------------------------------- the screens: one array, so it can follow the rails apart from the bench
ARRAY = group("Screen_Array", ROOT, None, "screen_array", "screen_array"); slab("Screen_Panel", C, D, -W / 2, W / 2, .05, 'panel', ARRAY)
SCREENS = (("camera_main", "Main camera: the selected exterior feed, with room for a picture-in-picture inset", C, D, .30, -.47, .88, .495),
           ("radar", "Shared radar and the selected contact", C, D, .30, .40, .50, .50),
           ("camera_aux_left", "Auxiliary camera, left: a second exterior feed, switched on and off with the camera_aux_toggle button. In the middle of the left sector", C, D, .30, -SECTOR, .80, .45),
           ("camera_aux_right", "Auxiliary camera, right: a third exterior feed, switched on and off with the camera_aux_toggle button. In the middle of the right sector", C, D, .30, SECTOR, .80, .45),
           ("status", "Status strip: reactor stage, lock state, readiness and critical alerts, always visible", C, D, .66, 0.0, 1.60, .07),
           ("systems", "Systems display with tabs: thermal, drive, power, damage", B, C, .156, 0.0, .52, .26))
for sid, what, p, q, s, x, w, h in SCREENS:
    mt = frame_on(p, q, s, x, .004); host = ARRAY if p is C else BAND
    bz = plate("Screen_%s_Bezel" % sid, w + .04, h + .04, mt, M['bezel'], host, .012); WORLD[bz.name] = mt
    face = plate("Screen_" + sid, w, h, frame_on(p, q, s, x, .0125), M['screen'], host); WORLD[face.name] = frame_on(p, q, s, x, .0125)
    face.data.materials[0] = mat("Screen_%s_Face" % sid, (.010, .014, .018))      # its own material, for the engine to draw into
    for k, v in (("pixie_role", "screen"), ("pixie_id", sid), ("width_m", w), ("height_m", h), ("aspect", round(w / h, 4)), ("use", what)): face[k] = v
    gl = plate("Screen_%s_Glass" % sid, w, h, frame_on(p, q, s, x, .0145), M['glass'], host); WORLD[gl.name] = frame_on(p, q, s, x, .0145)

# ---------------------------------------------------------------- swappable modules on the shelf, each with its own plate and sockets
SOCK = {"round": .022, "square": .022, "rect": (.060, .022)}


def outline(name, shape, parent):
    r = SOCK[shape]; w, h = (r, r) if shape != "rect" else r; a, b = w / 2 + .002, h / 2 + .002; c, d = a - .002, b - .002
    v = [(-a, -b, .0006), (a, -b, .0006), (a, b, .0006), (-a, b, .0006), (-c, -d, .0006), (c, -d, .0006), (c, d, .0006), (-c, d, .0006)]
    f = [(0, 1, 5, 4), (1, 2, 6, 5), (2, 3, 7, 6), (3, 0, 4, 7)]; o = obj(name + ".Outline", mesh(name + "_Outline", v, f, ['outline']), parent); return o


def socket(name, shape, module, s, x, use, pid=None):
    mt = frame_on(A, B, s, x, .0002); e = empty(name, module, size=.015); place(e, mt)
    for k, v in (("pixie_role", "socket"), ("pixie_id", pid or name.lower()), ("button_shape", shape), ("suggested_use", use)): e[k] = v
    outline(name, shape, e); return e


def button(sock, shape):
    """One working test button in the socket, like the first bench's: Base with the shape, Cap with its travel, the cap's top lit on its own."""
    w, h = ((.019, .019) if shape != "rect" else (.057, .019)); seg = 24 if shape == "round" else 4
    def prism(n, w, h, z0, z1, mats):
        if shape == "round": v = [(w / 2 * math.cos(2 * math.pi * i / seg), w / 2 * math.sin(2 * math.pi * i / seg), z) for z in (z0, z1) for i in range(seg)]
        else: v = [(x, y, z) for z in (z0, z1) for x, y in ((-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h / 2), (-w / 2, h / 2))]
        n_ = len(v) // 2; f = [tuple(range(n_ - 1, -1, -1)), tuple(range(n_, 2 * n_))] + [(i, (i + 1) % n_, n_ + (i + 1) % n_, n_ + i) for i in range(n_)]
        me = mesh(n, v, f, mats); me.polygons[1].material_index = len(mats) - 1; return me
    base = obj(sock.name + ".Base", prism(sock.name + "_Base", w + .0024, h + .0024, 0, .006, ['cap_base']), sock); base["button_shape"] = shape; base["pixie_role"] = "button_preview"
    cap = obj(sock.name + ".Cap", prism(sock.name + "_Cap", w, h, .0045, .0115, ['cap_side', 'cap_top']), base); cap["press_travel_m"] = .003; cap["pixie_role"] = "lamp"; cap["pixie_id"] = sock["pixie_id"] + "_cap"


def module(name, x0, x1, s0, s1, pid):
    mt = frame_on(A, B, (s0 + s1) / 2, (x0 + x1) / 2, .001); g = group("Module_" + name, SHELF, mt, "module", pid)
    plate("Module_%s_Plate" % name, x1 - x0, s1 - s0, mt, M['module'], g, .003); return g


def lamp(name, w, h, module_, s, x, pid):
    o = plate(name, w, h, frame_on(A, B, s, x, .0042), M['lamp'], module_); o["pixie_role"] = "lamp"; o["pixie_id"] = pid; return o


def control(name, kind, module_, s, x, extras, build):
    """A control that is not a button: its node is the pivot, with the rest pose as it is exported. Ranges in degrees for turns, metres for slides."""
    mt = frame_on(A, B, s, x, .004); e = empty(name, module_, size=.03); place(e, mt)
    e["pixie_role"] = "control"; e["pixie_id"] = name.lower(); e["control_kind"] = kind; e["pivot"] = [0.0, 0.0, 0.0]; e["rest"] = [0.0, 0.0, 0.0, 1.0]
    for k, v in extras.items(): e[k] = v
    build(e); return e


def part(name, parent, verts, faces, m):
    return obj(name, mesh(name, verts, faces, [m]), parent)


def cyl(n, r0, r1, z0, z1, seg=16):
    v = [(r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg), z) for r, z in ((r0, z0), (r1, z1)) for i in range(seg)]
    return v, [tuple(range(seg - 1, -1, -1)), tuple(range(seg, 2 * seg))] + [(i, (i + 1) % seg, seg + (i + 1) % seg, seg + i) for i in range(seg)]


def knob(e, r=.016, h=.022):
    v, f = cyl(0, r, r * .9, 0, h); part(e.name + "_Knob", e, v, f, 'stick'); part(e.name + "_Pointer", e, [(-.0015, 0, h), (.0015, 0, h), (.0015, r * .9, h), (-.0015, r * .9, h), (-.0015, 0, h + .001), (.0015, 0, h + .001), (.0015, r * .9, h + .001), (-.0015, r * .9, h + .001)], [(0, 1, 2, 3), (4, 7, 6, 5), (0, 4, 5, 1), (1, 5, 6, 2), (2, 6, 7, 3), (3, 7, 4, 0)], 'outline')


def toggle(e):
    v, f = cyl(0, .006, .006, 0, .004); part(e.name + "_Collar", e, v, f, 'cap_base'); v, f = cyl(0, .0025, .002, .004, .030, 8); part(e.name + "_Lever", e, v, f, 'cap_side')


def guard(e, w=.05, d=.05):
    a = w / 2; part(e.name + "_Cover", e, [(-a, 0, 0), (a, 0, 0), (a, -d, 0), (-a, -d, 0), (-a, 0, .022), (a, 0, .022), (a, -d, .022), (-a, -d, .022)],
                    [(0, 3, 2, 1), (4, 5, 6, 7), (0, 1, 5, 4), (2, 3, 7, 6), (1, 2, 6, 5), (0, 4, 7, 3)], 'guard')


def stick(e, second=False):
    v, f = cyl(0, .045, .040, 0, .02, 20); part(e.name + "_Boot", e, v, f, 'stick')
    if second: return
    v, f = cyl(0, .012, .012, .02, .12); part(e.name + "_Shaft", e, v, f, 'stick'); v, f = cyl(0, .022, .019, .12, .25); part(e.name + "_Grip", e, v, f, 'stick')


SHELF_L = (B - A).length
MODS = {}
# V2.2 (2026-12-26): three sectors of 2.8 m, side by side, and a chair that rides a rail along the console's X with a stop in front of each.
# Each sector's commands sit in its back row, within 0.5 m of the sector's middle, so the level seated view at that stop shows them all.
# Left: the cameras. Middle: stations, the return to the exterior view, the weapon. Right: the radar. The reserved systems are elsewhere
L_, R_ = -SECTOR, SECTOR
for name, x0, x1, s0, s1, pid in (("Camera", L_ - .50, L_ + .20, .26, .40, "module_camera"), ("Maneuver", L_ - .60, L_ + .30, .04, .22, "module_maneuver"),
                                   ("Stations", -.24, .08, .26, .40, "module_stations"), ("Weapon", .12, .52, .26, .40, "module_weapon"), ("Sticks", -.44, .44, .02, .24, "module_sticks"),
                                   ("Sensors", R_ - .30, R_ + .30, .26, .40, "module_sensors"), ("Sensors_Reserved", R_ + .40, R_ + 1.30, .26, .40, "module_sensors_reserved"), ("Drive", R_ - .60, R_ + .60, .04, .22, "module_drive")):
    MODS[name] = module(name, x0, x1, s0, s1, pid)
RESERVED = "reserved: no system behind it yet"


def avail(e, ok=True):
    """Every socket and control says whether the runtime can use it now. Reserved ones are not usable weapons."""
    e["status"] = "available" if ok else "reserved"
    if not ok: e["reserved"] = True; e["note"] = RESERVED
    return e


# left sector, the cameras: main, previous, next, the auxiliary screens on or off; picture-in-picture and zoom reserved
m = MODS["Camera"]; lamp("Lamp_Label_Camera", .30, .012, m, .385, L_ - .15, "lamp_label_camera")
avail(socket("SLOT_RECT_CAM_MAIN", "rect", m, .33, L_ - .40, "camera_main"))
for i, use in enumerate(("previous", "next")):
    sk = avail(socket("SLOT_SQR_CAM_%s" % use.upper(), "square", m, .33, L_ - .30 + i * .05, "camera_" + use))
    if use == "next": button(sk, "square")
avail(socket("SLOT_RECT_CAM_AUX", "rect", m, .33, L_ - .12, "camera_aux_toggle"))
avail(socket("SLOT_RECT_CAM_PIP", "rect", m, .29, L_ - .12, "camera_pip"), False)
avail(control("Knob_Camera_Zoom", "rotary", m, .33, L_ + .05, dict(axis=[0, 1, 0], range=[-135.0, 135.0], use="camera_zoom"), lambda e: knob(e, .012, .016)), False)
# left sector, front row: maneuver requests and alerts, all reserved
m = MODS["Maneuver"]; lamp("Lamp_Label_Maneuver", .40, .012, m, .205, L_, "lamp_label_maneuver")
avail(control("Knob_Maneuver_Request", "rotary", m, .12, L_ - .40, dict(axis=[0, 1, 0], range=[-90.0, 90.0], detents=[-90.0, -45.0, 0.0, 45.0, 90.0], positions=["roll_left", "course", "none", "clearance", "roll_right"], use="maneuver_request"), knob), False)
for i, use in enumerate(("confirm", "cancel")): avail(socket("SLOT_RECT_MANEUVER_%s" % use.upper(), "rect", m, .12, L_ - .25 + i * .08, "maneuver_" + use), False)
avail(socket("SLOT_RECT_ACK", "rect", m, .12, L_ + .15, "alert_acknowledge"), False)
# middle sector: six stations, the return to the exterior view under them, and the weapon
m = MODS["Stations"]; lamp("Lamp_Label_Stations", .28, .012, m, .385, -.08, "lamp_label_stations")
for i in range(6):
    sk = avail(socket("SLOT_SQR_STATION_%02d" % (i + 1), "square", m, .33, -.205 + i * .05, "select_station_%d" % (i + 1)))
    if i == 0: button(sk, "square")
sk = avail(socket("SLOT_RECT_RETURN_EXTERIOR", "rect", m, .29, -.08, "return_exterior")); button(sk, "rect")
m = MODS["Weapon"]; lamp("Lamp_Label_Weapon", .30, .012, m, .385, .32, "lamp_label_weapon")
for i, use in enumerate(("extend", "stow")):
    sk = avail(socket("SLOT_RECT_WEAPON_%s" % use.upper(), "rect", m, .33, .21 + i * .08, "weapon_" + use))
    if use == "extend": button(sk, "rect")
avail(socket("SLOT_RECT_WEAPON_INSTALL_DEV", "rect", m, .29, .25, "weapon_install_dev"))
avail(socket("SLOT_RND_WEAPON_READY", "round", m, .33, .40, "weapon_ready_indicator"), False)
avail(socket("SLOT_RECT_DELEGATE", "rect", m, .33, .47, "top_gun_delegation"), False)
# middle sector, front row: the sticks and the guarded master fire between them
m = MODS["Sticks"]; lamp("Lamp_Label_Sticks", .60, .012, m, .225, 0.0, "lamp_label_sticks")
ms = avail(control("Stick_Main", "stick", m, .12, .26, dict(axes=[dict(name="elevation", axis=[1, 0, 0], range=[-20.0, 20.0]), dict(name="traverse", axis=[0, 0, 1], range=[-20.0, 20.0])], use="turret_stick"), stick))
for name, kind, loc, ex in (("Stick_Main_Thumb", "trigger", (0, -.012, .245), dict(axis=[0, 0, 1], range=[0.0, .004])), ("Stick_Main_Rear", "trigger", (0, .021, .19), dict(axis=[0, 0, -1], range=[0.0, .006])),
                            ("Stick_Main_Safety", "toggle", (.022, 0, .21), dict(axis=[0, 0, 1], range=[0.0, 40.0], positions=["safe", "armed"]))):
    e = empty(name, ms, size=.01); e.location = loc; e["pixie_role"] = "control"; e["pixie_id"] = name.lower(); e["control_kind"] = kind; e["pivot"] = [0.0, 0.0, 0.0]; e["rest"] = [0.0, 0.0, 0.0, 1.0]
    for k, v in ex.items(): e[k] = v
    avail(e, False); v, f = cyl(0, .005, .005, -.004, .004, 8); part(name + "_Body", e, v, f, 'guard' if kind == "toggle" else 'cap_side')
avail(control("Stick_Second", "stick_socket", m, .12, -.26, dict(axes=[dict(name="pitch", axis=[1, 0, 0], range=[-20.0, 20.0]), dict(name="brake", axis=[0, 0, 1], range=[-20.0, 20.0])], use="second_stick_reserved"), lambda e: stick(e, True)), False)
avail(socket("SLOT_RND_FIRE_MASTER", "round", m, .10, 0.0, "master_fire"), False)
avail(control("Guard_Fire_Master", "guard", m, .125, 0.0, dict(axis=[1, 0, 0], range=[0.0, 110.0], use="master_fire_guard"), guard), False)
# right sector, the radar: select, interrogate, clear; the rest of the sensors reserved beside it
m = MODS["Sensors"]; lamp("Lamp_Label_Sensors", .30, .012, m, .385, R_, "lamp_label_sensors")
for i, use in enumerate(("select", "interrogate", "clear")):
    sk = avail(socket("SLOT_SQR_RADAR_%s" % use.upper(), "square", m, .33, R_ - .08 + i * .08, "radar_" + use))
    if i == 0: button(sk, "square")
m = MODS["Sensors_Reserved"]; lamp("Lamp_Label_Sensors_Reserved", .40, .012, m, .385, R_ + .85, "lamp_label_sensors_reserved")
avail(socket("SLOT_SQR_SENSOR_STARE", "square", m, .33, R_ + .50, "stare"), False)
avail(control("Toggle_Radar_Power", "toggle", m, .33, R_ + .62, dict(axis=[1, 0, 0], range=[-30.0, 30.0], positions=["off", "on"], use="radar_power"), toggle), False)
avail(control("Knob_Lock_Mode", "rotary", m, .33, R_ + .76, dict(axis=[0, 1, 0], range=[-45.0, 45.0], detents=[-45.0, 0.0, 45.0], positions=["release", "target", "solution"], use="lock_mode"), knob), False)
avail(control("Toggle_Keep_Expired", "toggle", m, .33, R_ + .90, dict(axis=[1, 0, 0], range=[-30.0, 30.0], positions=["hide", "keep"], use="keep_expired_solution"), toggle), False)
avail(socket("SLOT_RECT_SENSOR_SPARE", "rect", m, .33, R_ + 1.10, "free"), False)
# right sector, front row: drive, all reserved
m = MODS["Drive"]; lamp("Lamp_Label_Drive", .40, .012, m, .205, R_, "lamp_label_drive")
avail(control("Knob_Injection", "rotary", m, .12, R_ - .40, dict(axis=[0, 1, 0], range=[0.0, 270.0], use="fuel_injection", note="0 at rest: no injection"), lambda e: knob(e, .022, .026)), False)
avail(control("Toggle_Overload", "toggle", m, .12, R_ - .20, dict(axis=[1, 0, 0], range=[-30.0, 30.0], positions=["locked", "released"], use="transmission_overload"), toggle), False)
avail(control("Guard_Overload", "guard", m, .145, R_ - .20, dict(axis=[1, 0, 0], range=[0.0, 110.0], use="overload_guard"), guard), False)
avail(socket("SLOT_RECT_GEAR", "rect", m, .12, R_ + .05, "gear_select_reserved"), False)
avail(socket("SLOT_RECT_THERMAL", "rect", m, .12, R_ + .25, "thermal_quick_view"), False)
# middle sector, systems screen tabs, on the band beside it
for i, use in enumerate(("thermal", "drive", "power", "damage")):
    mt = frame_on(B, C, .20 - (i % 2) * .09, -.36 if i < 2 else .36, .0002)
    e = empty("SLOT_RECT_PAGE_%s" % use.upper(), BAND, size=.015); place(e, mt)
    for k, v in (("pixie_role", "socket"), ("pixie_id", "slot_rect_page_" + use), ("button_shape", "rect"), ("suggested_use", "systems_page_" + use)): e[k] = v
    avail(e); outline(e.name, "rect", e)

# ---------------------------------------------------------------- V2.3 (2026-12-26): a small instrument pod in the right sector, for detailed thermal metrics
# It stands on its own standoffs over the band of the right sector, below camera_aux_right and right of the radar's buttons, seen from the +2.8 stop.
# Its screen, thermal_metrics, is large enough for four gauges; the runtime draws them. It moves nothing else.
POD = dict(s=.08, x=SECTOR + .46, lift=.06, screen=(.65, .35), depth=.05)      # on standoffs over the band of the right sector, below camera_aux_right and right of the radar's buttons, facing up toward the seated eye
pod_mt = frame_on(B, C, POD["s"], POD["x"], POD["lift"])
PODG = group("Instrument_Pod", ROOT, pod_mt, "instrument_pod", "instrument_pod"); PODG["note"] = "A small instrument console of its own on standoffs over the band of the right sector, seen from the +2.8 stop. Its screen is thermal_metrics."
w_, h_ = POD["screen"]
plate("Instrument_Pod_Body", w_ + .08, h_ + .10, pod_mt @ Matrix.Translation((0, 0, -POD["depth"])), M['module'], PODG, POD["depth"])
for i, (fx, fy) in enumerate(((-.30, -.15), (.30, -.15), (-.30, .15), (.30, .15))):      # four standoffs down to the band
    p0 = pod_mt @ Vector((fx, fy, -POD["depth"])); p1 = frame_on(B, C, POD["s"] + fy, POD["x"] + fx, 0).translation; box("Instrument_Pod_Standoff_%d" % (i + 1), p0.x - .015, p0.x + .015, min(p0.y, p1.y) - .015, max(p0.y, p1.y) + .015, min(p0.z, p1.z), max(p0.z, p1.z), 'module', PODG)
for o in [c for c in PODG.children if c.name.startswith("Instrument_Pod_Standoff")]: WORLD[o.name] = Matrix.Identity(4); o.matrix_basis = rel(PODG, Matrix.Identity(4))
bz = plate("Screen_thermal_metrics_Bezel", w_ + .04, h_ + .04, pod_mt @ Matrix.Translation((0, 0, .004)), M['bezel'], PODG, .012)
face = plate("Screen_thermal_metrics", w_, h_, pod_mt @ Matrix.Translation((0, 0, .0125)), M['screen'], PODG); face.data.materials[0] = mat("Screen_thermal_metrics_Face", (.010, .014, .018))
for k, v in (("pixie_role", "screen"), ("pixie_id", "thermal_metrics"), ("width_m", w_), ("height_m", h_), ("aspect", round(w_ / h_, 4)), ("use", "Detailed drivetrain heat on the instrument pod: four gauges, the traverse motor and transmission and the elevation motor and transmission. No barrels or reactor yet")): face[k] = v
plate("Screen_thermal_metrics_Glass", w_, h_, pod_mt @ Matrix.Translation((0, 0, .0145)), M['glass'], PODG)
lamp_ = plate("Lamp_Label_Thermal_Metrics", .30, .012, pod_mt @ Matrix.Translation((0, -(h_ + .06) / 2, .002)), M['lamp'], PODG); lamp_["pixie_role"] = "lamp"; lamp_["pixie_id"] = "lamp_label_thermal_metrics"

# ---------------------------------------------------------------- the chair on its carriage, in a file of its own, and the rail in the bench
CARRIAGE = group("Carriage", ROOT, Matrix.Translation((0, SEAT["point"].y, 0)), "carriage", "carriage")
CARRIAGE["rail_axis"] = [1.0, 0.0, 0.0]; CARRIAGE["note"] = "The chair rides the rail along the console's X, glTF +X. Exported alone, with its origin where it meets the rail."
sw, sd = SEAT["width"] / 2, SEAT["depth"] / 2; cy = SEAT["point"].y
box("Chair_Base", -.20, .20, cy - .20, cy + .20, .02, .08, 'chair', CARRIAGE); box("Chair_Post", -.04, .04, cy - .04, cy + .04, .08, SEAT["point"].z - .08, 'chair', CARRIAGE)
box("Chair_Seat", -sw, sw, cy - sd, cy + sd, SEAT["point"].z - .08, SEAT["point"].z, 'chair', CARRIAGE); box("Chair_Back", -sw, sw, cy - sd - .06, cy - sd, SEAT["point"].z, SEAT["point"].z + .62, 'chair', CARRIAGE)
for o in [c for c in CARRIAGE.children if c.type == 'MESH']: WORLD[o.name] = Matrix.Identity(4); o.matrix_basis = rel(CARRIAGE, Matrix.Identity(4))
RAIL_HALF = SECTOR + .45                                           # the fixed rail, flush with the floor, a little past the two end stops
box("Rail", -RAIL_HALF, RAIL_HALF, cy - .06, cy + .06, 0, .02, 'rail', ROOT)


def marker(name, p, parent, use, role="marker"):
    """Facing the screens: glTF -Z is the console's +Y."""
    e = empty(name, parent, size=.08, kind='SINGLE_ARROW'); place(e, Matrix.Translation(p)); e["pixie_role"] = role; e["pixie_id"] = name.lower(); e["use"] = use; return e


marker("Seat_Eye", SEAT["eye"], CARRIAGE, "seated operator eye, looking at the screens")
marker("Seat_Point", SEAT["point"], CARRIAGE, "seat reference point: where the player sits down, and the interaction anchor for sitting")
marker("Rail_Attach", Vector((0, cy, 0)), CARRIAGE, "where the carriage meets the rail")
for tag, x in (("Left", -SECTOR), ("Center", 0.0), ("Right", SECTOR)):
    e = marker("Rail_Stop_" + tag, Vector((x, cy, 0)), ROOT, "a stop of the chair on the rail, in front of the %s sector" % tag.lower(), "rail_stop"); e["offset_m"] = x
    marker("Stand_Point" + ("" if tag == "Center" else "_" + tag), SEAT["stand"] + Vector((x, 0, 0)), ROOT, "floor-level place to stand up to, behind the %s stop" % tag.lower())
ROOT["rail_axis"] = [1.0, 0.0, 0.0]; ROOT["rail_stops_m"] = [-SECTOR, 0.0, SECTOR]; ROOT["rail_limits_m"] = [-SECTOR, SECTOR]
ROOT["bench_footprint_m"] = [-W / 2, W / 2, -.22, .66]      # x and the console's depth (glTF -Z) of the fixed bench, metres
ROOT["chair_footprint_m"] = [-sw, sw, cy - sd - .06, cy + sd]

# ---------------------------------------------------------------- export, the plan and elevation, previews
bpy.context.view_layer.update()
ids = [o["pixie_id"] for o in bpy.data.objects if "pixie_id" in o]; assert len(ids) == len(set(ids)), "repeated pixie_id: %s" % [i for i in ids if ids.count(i) > 1]
CHAIR = {CARRIAGE, *CARRIAGE.children_recursive}
if ARGS:                                                          # V2.2: the bench without the chair, then the chair alone, with its origin where it meets the rail
    for o in bpy.data.objects: o.select_set(o not in CHAIR)
    bpy.ops.export_scene.gltf(filepath=ARGS[0], export_format='GLB', use_selection=True, export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False)
    rest = CARRIAGE.matrix_basis.copy(); CARRIAGE.parent = None; CARRIAGE.matrix_basis = Matrix.Identity(4); bpy.context.view_layer.update()
    for o in bpy.data.objects: o.select_set(o in CHAIR)
    bpy.ops.export_scene.gltf(filepath=os.path.splitext(ARGS[0])[0] + "-chair.glb", export_format='GLB', use_selection=True, export_yup=True, export_extras=True, export_animations=False, export_cameras=False, export_lights=False)
    CARRIAGE.parent = ROOT; CARRIAGE.matrix_basis = rest; bpy.context.view_layer.update()
    print("CONSOLE screens", sum(o.get("pixie_role") == "screen" for o in bpy.data.objects), "| sockets", sum(o.get("pixie_role") == "socket" for o in bpy.data.objects),
          "| controls", sum(o.get("pixie_role") == "control" for o in bpy.data.objects), "| lamps", sum(o.get("pixie_role") == "lamp" for o in bpy.data.objects))
if len(ARGS) > 1:
    out = ARGS[1]; os.makedirs(out, exist_ok=True)
    # 2D: plan from above and elevation from the operator's left, from the world positions of everything
    def wb(o):
        mw = o.matrix_world; return [mw @ Vector(c) for c in o.bound_box]
    K = 400; svg = ['<svg xmlns="http://www.w3.org/2000/svg" width="1900" height="1050" font-family="Segoe UI, sans-serif"><rect width="100%" height="100%" fill="#fff"/>',
                    '<text x="20" y="30" font-size="18" font-weight="700">CDC console, second version: greybox, first pass (2026-12-25)</text>',
                    '<text x="20" y="52" font-size="12" fill="#555">Left: plan from above, operator at the bottom. Right: elevation from the operator\'s left, operator on the left. Metres, to scale. Sizes provisional.</text>']
    cols = dict(screen="#1b2a38", control="#b3261e", socket="#2f5f9e", lamp="#c9a400", marker="#2a8a3a")
    def poly(pts, fill, stroke="#333", op=1.0): return '<polygon points="%s" fill="%s" fill-opacity="%.2f" stroke="%s" stroke-width=".8"/>' % (" ".join("%.1f,%.1f" % p for p in pts), fill, op, stroke)
    P = lambda v: (470 + v.x * K, 560 - v.y * K)          # plan
    E = lambda v: (1260 + v.y * K, 980 - v.z * K)          # elevation
    for o in bpy.data.objects:
        if o.type != 'MESH' or o.name.endswith("Outline"): continue
        b = wb(o); xs, ys, zs = [c.x for c in b], [c.y for c in b], [c.z for c in b]; role = o.get("pixie_role") or (o.parent.get("pixie_role") if o.parent else None)
        fill = cols.get(role, "#c8ced6" if "Chair" not in o.name else "#7d838c"); op = .9 if role == "screen" else .5
        svg.append(poly([P(Vector((min(xs), min(ys), 0))), P(Vector((max(xs), min(ys), 0))), P(Vector((max(xs), max(ys), 0))), P(Vector((min(xs), max(ys), 0)))], fill, op=op))
        svg.append(poly([E(Vector((0, min(ys), min(zs)))), E(Vector((0, max(ys), min(zs)))), E(Vector((0, max(ys), max(zs)))), E(Vector((0, min(ys), max(zs))))], fill, op=op * .6))
    for o in bpy.data.objects:
        r = o.get("pixie_role")
        if r in ("socket", "control", "marker"):
            p = o.matrix_world.translation; svg.append('<circle cx="%.1f" cy="%.1f" r="3" fill="%s"/>' % (*P(p), cols[r]))
            if r == "marker": svg.append('<circle cx="%.1f" cy="%.1f" r="5" fill="none" stroke="%s" stroke-width="2"/><text x="%.1f" y="%.1f" font-size="11" fill="#2a8a3a">%s</text>' % (*E(p), cols[r], E(p)[0] + 7, E(p)[1] - 6, o.name))
        if r == "screen":
            p = o.matrix_world.translation; svg.append('<text x="%.1f" y="%.1f" font-size="11" text-anchor="middle" fill="#fff">%s</text>' % (P(p)[0], P(p)[1] + 4, o["pixie_id"]))
    e_, s_ = SEAT["eye"], SC.objects.get("Screen_camera_main").matrix_world.translation
    svg.append('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#2a8a3a" stroke-dasharray="6 4"/>' % (*E(e_), *E(s_)))
    for i in range(0, 21):
        svg.append('<line x1="%.1f" y1="980" x2="%.1f" y2="986" stroke="#999"/>' % (1260 + (-1.4 + i * .1) * K, 1260 + (-1.4 + i * .1) * K))
    svg.append('<text x="1260" y="1004" font-size="11" fill="#555">0.1 m ticks; floor at the bottom line</text><line x1="680" y1="980" x2="1880" y2="980" stroke="#555"/>')
    leg = [("screen", "Screen face"), ("control", "Control pivot"), ("socket", "Button socket"), ("lamp", "Lit label"), ("marker", "Marker")]
    for i, (k, t) in enumerate(leg): svg.append('<rect x="%d" y="1018" width="12" height="12" fill="%s"/><text x="%d" y="1029" font-size="12">%s</text>' % (20 + i * 170, cols[k], 38 + i * 170, t))
    open(os.path.join(out, "console_v2_plan.svg"), "w", encoding="utf-8").write("\n".join(svg + ["</svg>"]))
    try: SC.render.engine = 'BLENDER_EEVEE'
    except TypeError as e: print(e)
    SC.render.resolution_x, SC.render.resolution_y = 1600, 1000; SC.view_settings.view_transform = 'Standard'
    wd = bpy.data.worlds.new("W"); wd.use_nodes = True; next(n for n in wd.node_tree.nodes if n.type == 'BACKGROUND').inputs['Color'].default_value = (.05, .06, .08, 1); SC.world = wd
    for rot, en in (((50, 0, -30), 3.0), ((60, 0, 150), 1.5)): l = bpy.data.objects.new("L", bpy.data.lights.new("L", 'SUN')); l.data.energy = en; l.rotation_euler = [math.radians(a) for a in rot]; COL.objects.link(l)
    for o in bpy.data.objects:
        if o.get("pixie_role") == "screen": n = next(q for q in o.data.materials[0].node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); n.inputs["Emission Color"].default_value = (.10, .30, .40, 1); n.inputs["Emission Strength"].default_value = .8
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam")); COL.objects.link(cam); SC.camera = cam
    for name, p, t, lens in (("console_v2_seated", SEAT["eye"], (0, .45, 1.08), 13), ("console_v2_front", (-4.2, -6.5, 3.4), (0, .2, .9), 30), ("console_v2_top", (0, -.3, 9.0), (0, .05, 0), 30), ("console_v2_seated_left", SEAT["eye"] + Vector((-SECTOR, 0, 0)), (-SECTOR, .45, 1.08), 13), ("console_v2_seated_right", SEAT["eye"] + Vector((SECTOR, 0, 0)), (SECTOR, .45, 1.08), 13)):
        p, t = Vector(p), Vector(t); cam.data.lens = lens; cam.data.clip_start = .02; cam.matrix_world = Matrix.Translation(p) @ (t - p).to_track_quat('-Z', 'Y').to_matrix().to_4x4()
        SC.render.filepath = os.path.join(out, name + ".png"); bpy.ops.render.render(write_still=True)
    if len(ARGS) > 2: bpy.ops.wm.save_as_mainfile(filepath=ARGS[2], compress=True)
