"""The Titan, in the generation that TITAN_GEN names (see fuso_layout.py): 2.7 by default, or 2.8.
Generation 2.8 (approved on 2026-12-30): "side_extend" brings the side guns out of their wells, "side_turn" turns the turntables, "side_spin" the weapons of 2 and of 1 on
their own rings, and "side_loadout" chooses what stands on every set: 0 as drawn, 3 a weapon of 3, 2 one of 2 and one of 1, 1 three of 1. "radiators" also opens the ones on top.
Its renders and lists go to ../renders/gen2.8, preserving the earlier 2.7 renders.

Titan generation 2.7 (approved on 2026-12-25, with 2.6 in it), built from the fuso_layout.py and networks.py beside this file (all positions, densities and lines live there).
Generation 2.7: "rear_gun_extend" and "rear_gun_traverse" do for the rear gun what the top gun's sliders do. "game_start" shows the ship as the
game starts: the big guns gone and their openings under plain plates, the interceptor hardpoints empty. Every weapon position has an empty
"Slot_..." in G2_Slots, with its kind and its state at the start; --render also writes them to ../renders/slots.json.

Run it inside Blender: it builds the scene "Titan_Gen2" and touches nothing else.
"explode" on TITAN_GEN2 pulls the whole ship apart (see explode.py), and "crew_explode" only the three levels of the crew district. The room names are in the collection G2_Crew_Labels.
"networks" shows the lines, the nodes and the rail, and "pressure" the pressure zones: green with air, amber empty until needed, grey never.
"top_gun_extend" brings the top gun out of its pit, and only then does "top_gun_traverse" turn it. "pdc_extend" opens every PDC's doors, raises
its lift and stands its gun up; "pdc_aim" then swings them all on their gimbals, only to show that they turn freely.
Headless, it also renders the views in ../renders. --save writes a clean file with only this scene. titan.blend is the working
file with the owner's edits, so never save over it:
    blender -b --factory-startup --python build.py -- --render --save PATH
"""
import importlib.util, json, math, os, sys
import bpy, bmesh
from mathutils import Matrix, Vector
from mathutils.geometry import tessellate_polygon
from mathutils.bvhtree import BVHTree

HERE = os.path.dirname(os.path.abspath(__file__))
sp_ = importlib.util.spec_from_file_location("fuso_layout_gen2", os.path.join(HERE, "fuso_layout.py"))
F = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(F)
sp_ = importlib.util.spec_from_file_location("docking_coupler", os.path.join(HERE, "coupler.py")); CP = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(CP)
sp_ = importlib.util.spec_from_file_location("cargo_port", os.path.join(HERE, "cargo_port.py")); CARGO = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(CARGO)
sp_ = importlib.util.spec_from_file_location("titan_sensors", os.path.join(HERE, "sensors.py")); SENS = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(SENS)
sp_ = importlib.util.spec_from_file_location("titan_lights", os.path.join(HERE, "lights.py")); LIT = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(LIT)
sp_ = importlib.util.spec_from_file_location("titan_armor", os.path.join(HERE, "armor.py")); ARM = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(ARM)
sp_ = importlib.util.spec_from_file_location("titan_networks", os.path.join(HERE, "networks.py")); NET = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(NET)
ST = F.stations(); XT = F.A + F.T; XE = ST[-1][0]


def at(x): return F.at(ST, x)


NAME = "Titan_Gen2"
sc = bpy.data.scenes.get(NAME) or bpy.data.scenes.new(NAME)
old = bpy.data.collections.get(NAME)
if old:
    objs = list(old.all_objects); subs = list(old.children_recursive); ms = [o.data for o in objs if o.type == 'MESH']
    for o in objs: bpy.data.objects.remove(o, do_unlink=True)
    for m in ms:
        if m.users == 0: bpy.data.meshes.remove(m)
    for c in subs: bpy.data.collections.remove(c)
    bpy.data.collections.remove(old)
TOP = bpy.data.collections.new(NAME); sc.collection.children.link(TOP); COL = {}


def col(n):
    if n not in COL: COL[n] = bpy.data.collections.new("G2_" + n); TOP.children.link(COL[n])
    return COL[n]


def lin(h):
    v = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return [c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4 for c in v]


def mat(n, hexcol, alpha=1.0, emit=0.0, rough=0.6):
    m = bpy.data.materials.get("T2_" + n) or bpy.data.materials.new("T2_" + n)
    if m.node_tree is None: m.use_nodes = True
    b = next(q for q in m.node_tree.nodes if q.type == 'BSDF_PRINCIPLED'); rgb = lin(hexcol)
    for k, v in (('Base Color', (*rgb, 1)), ('Roughness', rough), ('Alpha', alpha), ('Emission Color', (*rgb, 1)), ('Emission Strength', emit)): b.inputs[k].default_value = v
    m.diffuse_color = (*rgb, alpha)
    if alpha < 1: m.surface_render_method = 'BLENDED'; m.use_backface_culling = True
    return m


M = dict(hull=mat("Hull", "8fa3b8", 0.14), line=mat("Line", "a9bccf", 1, 0.7), turret=mat("Turret", "d8453f", 1, 0.1), gun=mat("Gun", "ff6a5e", 1, 0.25),
         ammo=mat("Ammunition", "e8983a", 1, 0.1), cdc=mat("CDC", "ffd34d", 1, 0.45), quarters=mat("Quarters", "8fd0ff", 1, 0.2), commons=mat("Commons", "ff7ac8", 1, 0.35), support=mat("Crew_Support", "e9eef2", 1, 0.15), armory=mat("Armory", "8e2f4a", 1, 0.2),
         engroom=mat("Engineering_Rooms", "c9ee4f", 1, 0.25), mech=mat("Mechanical_Maintenance", "c77a4a", 1, 0.2), elec=mat("Electrical_Maintenance", "f3a72b", 1, 0.2), label=mat("Label", "10151d", 1, 0.0), hangar=mat("Hangar", "5b9bea", 1, 0.1), cargo=mat("Cargo", "b08d6a", 1, 0.1),
         spare=mat("Spare", "dfe6ee", 0.30, 0.15), workshop=mat("Workshops", "8ea6c9", 1, 0.2), transfer=mat("Transfer", "fff1a8", 0.35, 0.4), rad=mat("Radiators", "ff7a3c", 1, 0.5), slot=mat("Armor_Slots", "59636f", 0.75, 0.15), plate=mat("Armor_Plate", "b9a27a", 0.07, 0.1), dock=mat("Dock_Hall", "8f86ff", 1, 0.5), sensor=mat("Sensors", "f5d63c", 1, 0.2), door=mat("Door", "f2f6fa", 1, 0.5), tank=mat("Tanks", "3bb3a3", 1, 0.1), drive=mat("Drive", "9a56bd", 1, 0.1),
         eng=mat("Engineering", "86b542", 1, 0.1), thr=mat("Thruster", "27d3ff", 1, 0.8), pdc=mat("Defense", "ffffff", 1, 0.9),
         armor=mat("CitadelArmor", "ff8f86", 1, 0.8), path=mat("Corridor", "fff1a8", 1, 1.0), coil=mat("Coil", "dcc2ea", 1, 0.6), collar=mat("Collar", "b08f5e", 0.34, 0.1), shield=mat("Shield", "e0b763", 1, 0.15), cover=mat("Hardpoint_Cover", "5a636e", 1, 0.0), outline=mat("Hardpoint_Outline", "ffffff", 1, 1.0))
M.update(lift=mat("Lift", "3f6fb5", 1, 0.3), gate=mat("Ammo_Gate", "f4f4f4", 1, 0.7), camera=mat("Camera", "1b2230", 1, 0.0), lens=mat("Lens", "7fd3ff", 1, 1.2), fuel=mat("Fusion_Fuel", "b03fd0", 1, 0.3), air=mat("Air_Reserve", "bfe9ff", 1, 0.15), node=mat("Node", "6b7c93", 1, 0.1),
         airlock=mat("Airlock", "e9fff0", 1, 0.8), rail=mat("Rail", "3a3f47", 1, 0.0), stop=mat("Rail_Stop", "c9d3df", 1, 0.3), stair=mat("Stairs", "fff1a8", 1, 0.6))
M.update(gimbal=mat("Gimbal", "9aa7b5", 1, 0.3), hatch=mat("PDC_Door", "77828f", 1, 0.1), glass=mat("Window", "9fdcff", 0.45, 0.9))      # generation 2.6
M.update({"net_" + k: mat("Net_" + k.title(), v[0][1:], 1, 0.7) for k, v in NET.KINDS.items()})
M.update({"zone_" + k: mat("Zone_" + k.title(), v[0][1:], 0.5, 0.3) for k, v in NET.ZONES.items()})
root = bpy.data.objects.new("TITAN_GEN2", None); root.empty_display_size = 300; TOP.objects.link(root)
root["interceptors"] = 0.0; root.id_properties_ui("interceptors").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = empty hardpoints, as at the start of the game; 1 = interceptors installed")
root["networks"] = 1.0; root.id_properties_ui("networks").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="1 = show the lines (power, hydraulics, coolant, reaction mass, fusion fuel, monoprop, air), the nodes and the rail")
root["pressure"] = 0.0; root.id_properties_ui("pressure").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="1 = show the pressure zones: green with air by default, amber empty until someone needs it, grey never filled")
root["crew_explode"] = 0.0; root.id_properties_ui("crew_explode").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = as built; 1 = the three crew decks pulled apart, only to look at the rooms")
for key, v, lo, d in (("top_gun_extend", 1.0, 0.0, "0 = top gun closed: back and low in its pit and channel, the barrels under the skin, locked; 1 = forward and up, out of the hull, free to turn"),
                      ("top_gun_traverse", 0.0, -1.0, "turns the top gun up to %d degrees to each side, only while it is fully out" % F.TOP_GUN["traverse"]),
                      ("pdc_extend", 1.0, 0.0, "0 = every PDC folded in its well under closed doors; 1 = doors open, lift up, gun standing out of the hull"),
                      ("pdc_aim", 0.0, 0.0, "swings every PDC around on its gimbal, only while they are fully out: to show that they turn freely"),      # generation 2.6
                      ("rear_gun_extend", 1.0, 0.0, "generation 2.7: 0 = rear gun closed, forward and low in its pit and channel, locked; 1 = back and up, out of the hull, free to turn"),
                      ("rear_gun_traverse", 0.0, -1.0, "turns the rear gun up to %d degrees to each side, only while it is fully out" % F.REAR_GUN["traverse"]),
                      ("game_start", 0.0, 0.0, "generation 2.7: 1 = the ship as the game starts: no top gun or rear gun, only plates over their openings, and the interceptor hardpoints empty. 2.8: the side sets empty too, one gun on each main turret, and only some of the PDCs")):
    root[key] = v; root.id_properties_ui(key).update(min=lo, max=1.0, soft_min=lo, soft_max=1.0, description=d)


def drive(o, path, idx, expr, keys):
    """A driver on o from sliders of the root. keys: (variable, slider)."""
    dr = (o.driver_add(path, idx) if idx is not None else o.driver_add(path)).driver; dr.type = 'SCRIPTED'
    for q, k in keys: v = dr.variables.new(); v.name = q; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % k
    assert len(expr) < 250; dr.expression = expr


def add(n, bm, m, c):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
    o = bpy.data.objects.new(n, me); col(c).objects.link(o); o.parent = root
    return o


def block(n, x0, x1, y0, y1, z0, z1, m, c):
    bm = bmesh.new(); p = [bm.verts.new((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([p[i] for i in f])
    return add(n, bm, m, c)


def cone(n, loc, d, prof, m, c, seg=20, caps=True):
    """Revolved profile [(distance, radius), ...] along direction d."""
    bm = bmesh.new(); R = [[bm.verts.new((r * math.cos(2 * math.pi * k / seg), r * math.sin(2 * math.pi * k / seg), z)) for k in range(seg)] for z, r in prof]
    for a, b in zip(R, R[1:]):
        for k in range(seg): bm.faces.new((a[k], a[(k + 1) % seg], b[(k + 1) % seg], b[k]))
    if caps: bm.faces.new(R[0]); bm.faces.new(R[-1])
    o = add(n, bm, m, c); o.matrix_basis = Matrix.Translation(loc) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4()
    return o


def hardpoint(n, loc, d, prof, seg=8):
    """Empty mount for an interceptor: a socket like the ones on the CDC console, with an outline while nothing is installed.
    The socket's local +Z points out of the hull (glTF +Y). The interceptor is there too, shown by the "interceptors" slider."""
    e = bpy.data.objects.new(n, None); e.empty_display_type = 'ARROWS'; e.empty_display_size = 60; col("Hardpoints").objects.link(e); e.parent = root
    e.matrix_basis = Matrix.Translation(loc) @ Vector(d).to_track_quat('Z', 'Y').to_matrix().to_4x4()
    for k, v in (("pixie_role", "ship_hardpoint"), ("pixie_id", n.lower()), ("module_type", "interceptor")): e[k] = v      # 2026-12-25: the role the game export already gives them; "socket" is a button socket to the engine
    r = max(q for _, q in prof)
    for suffix, p, m, show in (("Cover", [(-6, r + 4), (5, r + 4), (9, r - 6)], 'cover', "v<=9"), ("Outline", [(2, r + 22), (9, r + 22), (9, r + 10), (2, r + 10), (2, r + 22)], 'outline', "v>0.5 and s<0.5"), ("Interceptor", prof, 'gun', "v<=0.5 or s>0.5")):
        o = cone("%s_%s" % (n, suffix), (0, 0, 0), (0, 0, 1), p, m, "Hardpoints", seg, caps=suffix != "Outline"); o.matrix_basis = Matrix.Identity(4); o.parent = e
        if suffix == "Cover": continue
        for path in ("hide_viewport", "hide_render"): drive(o, path, None, show, (("v", "interceptors"), ("s", "game_start")))      # generation 2.7: at the start of the game they are always empty
    return e


def tube(bm, r0, r1, z0, z1, seg, ox=0.0, oy=0.0, mi=0):
    g = bmesh.ops.create_cone(bm, cap_ends=True, segments=seg, radius1=r0, radius2=r1, depth=z1 - z0)["verts"]; bmesh.ops.translate(bm, verts=g, vec=(ox, oy, (z0 + z1) / 2))
    for f in {f for v in g for f in v.link_faces}: f.material_index = mi


def ring(bm, r0, r1, z0, z1, seg, mi=0):
    """An annulus around Z: inside and outside radius, from z0 to z1."""
    P = [[bm.verts.new((r * math.cos(2 * math.pi * i / seg), r * math.sin(2 * math.pi * i / seg), z)) for i in range(seg)] for r, z in ((r0, z0), (r1, z0), (r1, z1), (r0, z1))]
    for a, b in zip(P, P[1:] + P[:1]):
        for i in range(seg): j = (i + 1) % seg; bm.faces.new((a[i], a[j], b[j], b[i])).material_index = mi


def box(bm, x0, x1, y0, y1, z0, z1, mi=0):
    g = bmesh.ops.create_cube(bm, size=1)["verts"]; bmesh.ops.transform(bm, verts=g, matrix=Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)) @ Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1)))
    for f in {f for v in g for f in v.link_faces}: f.material_index = mi


def mdata(n, bm, mats):
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free()
    for m in mats: me.materials.append(M[m])
    return me


def obj(n, me, parent, c="Weapons"):
    o = bpy.data.objects.new(n, me); col(c).objects.link(o); o.parent = parent; return o


PDC_MESH = {}


def pdc_meshes(k, lie):
    """Shared by every PDC of one size: the lift with its gimbal yoke, the gun, and the two doors. Sizes from fuso_layout.PDC."""
    W = F.PDC; T = W["trunnion"] * k; half = W["width"] / 2 * k; x0, x1 = (W["x"] if lie > 0 else (-W["x"][1], -W["x"][0])); out = {}
    bm = bmesh.new(); tube(bm, 13 * k, 13 * k, 0, 2 * k, 8); ring(bm, 5 * k, 10.5 * k, 2 * k, 3.5 * k, 24)      # the lift's platform, and the bearing the yoke turns on
    for s in (1, -1): box(bm, -4 * k, 4 * k, *sorted((s * 8.5 * k, s * 10.5 * k)), 3.5 * k, T + 2 * k)      # the two arms of the yoke, holding the gimbal ring at its axis
    out["lift"] = mdata("PDC_Lift_%g" % k, bm, ['gimbal'])
    bm = bmesh.new(); box(bm, -4.8 * k, 4.8 * k, -4.8 * k, 4.8 * k, -8 * k, 6 * k, 0); tube(bm, 3 * k, 3 * k, -10 * k, -8 * k, 12, mi=1)      # the receiver and the motor behind it
    ring(bm, 7 * k, 8.5 * k, -1 * k, 1.5 * k, 24, 2)                       # the gimbal ring around the receiver
    tube(bm, 1.1 * k, 1.1 * k, 6 * k, 40 * k, 8, mi=1)
    for i in range(8): a = 2 * math.pi * i / 8; tube(bm, .9 * k, .9 * k, 6 * k, 40 * k, 8, 3.2 * k * math.cos(a), 3.2 * k * math.sin(a), 1)      # eight long barrels around the spindle
    for z0, z1 in ((7, 8.5), (22, 23.5)): tube(bm, 4.6 * k, 4.6 * k, z0 * k, z1 * k, 16, mi=1)      # clamps
    ring(bm, 2.2 * k, 4.6 * k, 37.5 * k, 39 * k, 16, 1)                    # the muzzle clamp, with the barrels through it
    out["gun"] = mdata("PDC_Gun_%g" % k, bm, ['pdc', 'cover', 'gimbal'])
    for s, f in ((1, "R"), (-1, "L")):
        bm = bmesh.new(); box(bm, x0 * k, x1 * k, *sorted((0, -s * half)), 0, 2 * k); out["door_" + f] = mdata("PDC_Door_%g_%d_%s" % (k, lie, f), bm, ['hatch'])
    return out


def pdc(n, frame, k=1.0, lie=1):
    """Generation 2.6: a PDC, an 8-barrel rotary cannon on a gimbal, with no sensors of its own: the ship gives it its targets. The empty n stands on
    the skin with +Z out of the hull and +X along it, and describes the well (armor.py cuts it). Closed, the gun lies flat on the lift with its
    barrels toward -X (+X when lie is -1), under two doors. pdc_extend opens the doors, which fold down against the walls, raises the lift, then
    stands the gun up; pdc_aim swings it on its gimbal once it is out."""
    W = F.PDC; half, D, E, T, t = W["width"] / 2 * k, W["depth"] * k, W["lift"] * k, W["trunnion"] * k, 2 * k; x0, x1 = (W["x"] if lie > 0 else (-W["x"][1], -W["x"][0]))
    if (k, lie) not in PDC_MESH: PDC_MESH[(k, lie)] = pdc_meshes(k, lie)
    me = PDC_MESH[(k, lie)]; e = bpy.data.objects.new(n, None); e.empty_display_type = 'PLAIN_AXES'; e.empty_display_size = 12 * k; col("Weapons").objects.link(e); e.parent = root; e.matrix_basis = frame
    e["well"] = (x0 * k, x1 * k, half, D); e["lie"] = lie
    lift = obj(n + "_Lift", me["lift"], e); lift.location.z = E - D
    drive(lift, "location", 2, "%.2f+%.2f*min(max((v-.3)/.4,0),1)" % (-D, E), (("v", "pdc_extend"),)); drive(lift, "rotation_euler", 2, "6.2832*a*(v>.999)", (("v", "pdc_extend"), ("a", "pdc_aim")))
    gun = obj(n + "_Gun", me["gun"], lift); gun.location.z = T
    drive(gun, "rotation_euler", 1, "%.4f*(1-min(max((v-.7)/.3,0),1))-1.05*sin(3.1416*a)*(v>.999)" % (-1.5708 * lie), (("v", "pdc_extend"), ("a", "pdc_aim")))
    for s, f in ((1, "R"), (-1, "L")):
        d = obj("%s_Door_%s" % (n, f), me["door_" + f], e); d.location = (0, s * half, -t); d.rotation_euler.x = s * 1.5708
        drive(d, "rotation_euler", 0, "%.4f*min(v/.3,1)" % (s * 1.5708), (("v", "pdc_extend"),))
    return e


def lie_for(frame, k):
    """Which way the barrels lie when closed, so that the well stays on one facet of the hull."""
    for lie in (1, -1):
        x0, x1 = (F.PDC["x"] if lie > 0 else (-F.PDC["x"][1], -F.PDC["x"][0])); xs = [(frame @ Vector((q * k, s * F.PDC["width"] / 2 * k, 0))).x for q in (x0, x1) for s in (1, -1)]
        if not any(min(xs) - 2 < q[0] < max(xs) + 2 for q in ST): return lie
    raise AssertionError("no room for a PDC well")


def skin_frame(pos, nrm):
    """A frame on the skin for a rear weapon: +Z out, +X along the ship. On the hull it snaps onto the skin; on the nozzle recess it stays where it is."""
    p, n = Vector(pos), Vector(nrm).normalized()
    if p.x < F.COLLAR["x0"]: q, m, _, _ = SKIN.find_nearest(p); p, n = q, (m if m.dot(n) > 0 else -m)
    u = (Vector((1, 0, 0)) - n * n.x).normalized(); return Matrix.Translation(p) @ Matrix((u, n.cross(u), n)).transposed().to_4x4()




def em_gun(n, start, d, parts, c="Weapons"):
    """An electromagnetic cannon: a breech and two barrels side by side that make the field, with the round between them. parts: from, to, half width, half height, offset to the side."""
    bm = bmesh.new()                                                     # local +Z along the gun, +Y up, like the round barrel it replaces: the same pivot
    for z0, z1, hw, hh, off in parts:
        r = bmesh.ops.create_cube(bm, size=1)["verts"]; bmesh.ops.transform(bm, verts=r, matrix=Matrix.Translation((off, 0, (z0 + z1) / 2)) @ Matrix.Diagonal((2 * hw, 2 * hh, z1 - z0, 1)))
    o = add(n, bm, 'gun', c); o.matrix_basis = Matrix.Translation(start) @ Vector(d).normalized().to_track_quat('Z', 'Y').to_matrix().to_4x4()
    return o


def facet(x, a, side):
    """Place on a facet of the hull, with +Z out of it. side: top or bottom (a is y), right or left (a is z), or nose. X runs across the ship, but along it on the flanks."""
    if side[0] in "ul" and len(side) == 2:                    # a slanted edge: upper or lower, right or left
        sy, sz = 1 if side[1] == "r" else -1, 1 if side[0] == "u" else -1; m = lambda q: Vector((q, sy * (at(q)[0] - at(q)[2] / 2), sz * (at(q)[1] - at(q)[2] / 2)))
        u = (m(x + 5) - m(x - 5)).normalized(); n = u.cross(Vector((0, -sy, sz))).normalized(); p = m(x)
        if n.y * sy < 0: n = -n
    elif side == "nose": n, u, p = Vector((-1, 0, 0)), Vector((0, 1, 0)), (-5000, 0, 0)
    elif side in ("top", "bottom"): sg = 1 if side == "top" else -1; k = (at(x + 5)[1] - at(x - 5)[1]) / 10; n, u, p = Vector((-k, 0, sg)).normalized(), Vector((0, 1, 0)), (x, a, sg * at(x)[1])
    else: sg = 1 if side == "right" else -1; k = (at(x + 5)[0] - at(x - 5)[0]) / 10; n, u, p = Vector((-k, sg, 0)).normalized(), Vector((1, sg * k, 0)).normalized(), (x, sg * at(x)[0], a)
    return Matrix.Translation(p) @ Matrix((u, n.cross(u), n)).transposed().to_4x4()


def port(x, y, sg): return facet(x, y, "top" if sg > 0 else "bottom")


def fins():
    """Every radiator fin: name and place. X runs across the ship."""
    y0, y1 = F.RADIATORS["y"]; out = [("Radiator_%s_%02d" % (f, i + 1), facet(x, s * (y0 + y1) / 2, "bottom"), (y1 - y0) / 2, "bottom") for s, f in ((1, "R"), (-1, "L")) for i, x in enumerate(F.RADIATORS["xs"])]
    return out + [("Radiator_%s_%s_%02d" % (n, f, i + 1), facet(x, s * (a + b) / 2, "top"), (b - a) / 2, "top") for n, xs, a, b in F.RADIATORS_TOP for s, f in ((1, "R"), (-1, "L")) for i, x in enumerate(xs)]      # generation 2.8: on top too


def directors():
    """Every lock director, with its side: name, side, x, a, half width."""
    return [(n + t, sd, x, a, h) for n, f, x, a, h in F.DIRECTORS for t, sd in ((("_R", "right"), ("_L", "left")) if f == "flank" else (("", f),))]


def hull(n, m, hole=False):
    bm = bmesh.new(); rows = []
    for x, w, h, c in ST:
        rows.append([bm.verts.new((x, y, z)) for y, z in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))])
    for a, b in zip(rows, rows[1:]):
        for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
    bm.faces.new(rows[0]); bm.faces.new(rows[-1])
    if hole:                                                  # openings for the docking port and the cargo ports, each closed by its own hatch
        W = [(port(XT + F.DOCK["u"], 0, -1), CP.HOLE, "bottom")] + [(port(x, y, 1), CARGO.sizes(half)["hole"], "top") for _, x, y, half in F.CARGO_PORTS] + [(facet(x, a, sd), SENS.hole(h), sd) for _, sd, x, a, h in directors()]; faces = {}
        W = [(mt, CP.octagon(w), sd) for mt, w, sd in W] + [(mt, [(q * (hw + 1), v * (F.RADIATORS["thick"] + 2) / 2) for q, v in ((1, 1), (-1, 1), (-1, -1), (1, -1))], sd) for _, mt, hw, sd in fins()]
        for mt, w, sd in W:
            c = mt.translation; i = 0 if sd == "nose" else next(i for i, (p, q) in enumerate(zip(ST, ST[1:])) if p[0] <= c.x <= q[0]); faces.setdefault((i, sd), []).append([mt @ Vector((u, v, 0)) for u, v in w])
        for (i, sd), holes in faces.items():
            j = dict(top=1, left=3, bottom=5, right=7, nose=None)[sd]
            q = tuple(rows[0]) if sd == "nose" else (rows[i][j], rows[i][(j + 1) % 8], rows[i + 1][(j + 1) % 8], rows[i + 1][j]); bm.faces.remove(bm.faces.get(q)); V = list(q) + [bm.verts.new(p) for h in holes for p in h]
            tri = [[V[k] for k in t] for t in tessellate_polygon([[v.co for v in q], *holes])]; ar = lambda p: sum(((v - p[0]).cross(w - p[0]) for v, w in zip(p[1:], p[2:])), Vector()).length / 2
            assert abs(sum(ar([v.co for v in t]) for t in tri) + sum(ar(h) for h in holes) - ar([v.co for v in q])) < 1, "the skin covers an opening"
            for t in tri:
                e = [v.co for v in t]; side = max((e[k] - e[k - 1]).length for k in range(3))
                if 2 * ar(e) > 1e-3 * side: bm.faces.new(t)   # openings in line give triangles without height, which the game engine refuses
    return add(n, bm, m, "Hull")


def explode(o, deck):
    """Lets the crew_explode slider move this object: L2 up, L4 down."""
    if deck == 3: return
    dr = o.driver_add("location", 2).driver; dr.type = 'SCRIPTED'; v = dr.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'
    v.targets[0].id = root; v.targets[0].data_path = '["crew_explode"]'; dr.expression = "%.1f+%d*v" % (o.location.z, 560 * (3 - deck))


def room_label(n, text, x0, x1, y0, y1, z, deck):
    """Room name on the ceiling, read from the left flank with the front on the left."""
    c = bpy.data.curves.new("Label_" + n, 'FONT'); words = text.split(" "); best = None
    for i in range(1 << (len(words) - 1)):                    # the line breaks that allow the largest letters
        ls = [[words[0]]]
        for j, q in enumerate(words[1:]):
            if i >> j & 1: ls.append([q])
            else: ls[-1].append(q)
        ls = [" ".join(q) for q in ls]; size = min((x1 - x0) * .88 / (max(map(len, ls)) * .66), (y1 - y0) * .8 / (len(ls) * 1.05), 46)
        if best is None or size > best[0]: best = (size, ls)
    c.body = "\n".join(best[1]); c.size = best[0]; c.space_line = .9; c.align_x = 'CENTER'; c.align_y = 'CENTER'; c.materials.append(M['label'])
    o = bpy.data.objects.new("Label_" + n, c); col("Crew_Labels").objects.link(o); o.parent = root; o.location = ((x0 + x1) / 2, (y0 + y1) / 2, z + 1.5); explode(o, deck)


HULL = hull("Hull", 'hull', True)
_skin = bmesh.new(); _skin.from_mesh(HULL.data); SKIN = BVHTree.FromBMesh(_skin)      # to stand the rear weapons on the skin
q = hull("Hull_Lines", 'line').modifiers.new("Wire", 'WIREFRAME'); q.thickness = 12; q.use_even_offset = False
GROUP = dict(heavy="Heavy", dock="Docking", crew="Crew", hall="Cargo", cargo="Cargo", hangar="Hangars", workshop="Workshops", spare="Spare_Modules", slot="Mission_Slots", weapons="Weapon_Support")
ROOM = {q[0]: q for q in F.ROOMS}
for n, x0, x1, y0, y1, z, d, m, role in F.blocks():
    z0, z1 = F.zr(z)
    if n in ROOM:
        text, deck = ROOM[n][1].replace("★ ", ""), ROOM[n][2]
        if n == "CDC": x1 -= F.WINDOW["wall"] / 2                     # generation 2.6: their common wall, with the window, is drawn on its own
        if n == "Captain": x0 += F.WINDOW["wall"] / 2
        for f, a, b in ((("", y0, y1),) if y0 < 0 else (("_R", y0, y1), ("_L", -y1, -y0))):
            o = block(n + f, x0, x1, a, b, z0, z1, m, "Crew"); o["role"] = role; o["deck"] = "L%d" % deck; explode(o, deck); room_label(n + f, text, x0, x1, a, b, z1, deck)
    elif y0 < 0: block(n, x0, x1, y0, y1, z0, z1, m, GROUP[role])
    else:
        for s, f in ((1, "R"), (-1, "L")):
            o = block("%s_%s" % (n, f), x0, x1, *sorted((s * y0, s * y1)), z0, z1, m, GROUP[role]); o["role"] = role
            if n.startswith("Side_Gun_Well"):                         # generation 2.8: open on the outside, so that the turntable and its hardpoints show
                bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[q for q in bm.faces if abs(abs(q.calc_center_median().y) - y1) < .1], context='FACES_ONLY'); bm.to_mesh(o.data); bm.free()
bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1)
bm.transform(Matrix.Translation((F.A, 0, 0)) @ Matrix.Diagonal((2540, 1830, 770, 1)))
q = add("Citadel_Armor", bm, 'armor', "Heavy").modifiers.new("Wire", 'WIREFRAME'); q.thickness = 22

# corridors (drawn far thicker than real): one spine outside the citadel, two separate routes inside it
for n, b in (("Spine_Front", (-4450, F.A - 1230, -15, 15, -10, 20)), ("Spine_Back", (F.A + 1230, F.SPINE_END, -15, 15, -10, 20)),
             ("Route_A_L1", (F.A - 1245, F.A + 1245, -15, 15, 332, 362)), ("Route_B_L5", (F.A - 1245, F.A + 1245, -15, 15, -362, -332))):
    o = block("Corridor_" + n, *b, 'path', "Corridors")
    if n.startswith("Spine"): o.data.materials[0] = mat("Spine", "fff1a8", 0.25, 0.3)      # see through it: the rail and route C run inside
# corridors between the cells of the large modules, drawn as floors, with their lifts and the armored gates from the hangars to the workshops
for n, ks, x0, x1, y0, y1 in F.aisles():
    for k in ks:
        for f, a, b in ((("", y0, y1),) if y0 < 0 else (("_R", y0, y1), ("_L", -y1, -y0))): z0 = F.deck_z(k)[0]; block("Corridor_%s_L%d%s" % (n, k, f), x0, x1, a, b, z0, z0 + 8, 'path', "Corridors")
for n, x0, x1, y0, y1, z, *_ in [b for b in F.blocks() if b[0].startswith("Transfer")]:
    x = F.A + (1270 if n.endswith("Back") else -1270)
    for s, f in ((1, "R"), (-1, "L")): block("Citadel_Gate_%s_%s" % (n[9:], f), x - 14, x + 14, *sorted((s * (y0 - 4), s * (y1 + 4))), z[0] - 2, z[1] + 4, 'shield', "Heavy")
# crew district: streets between the rooms, drawn as floors on each of the three levels, and the stairs. No lifts
for n, k, u0, u1, y0, y1 in F.streets():
    z0 = F.group_z(k)[0]; explode(block("Crew_Street_L%d_%s" % (k, n), XT + u0, XT + u1, y0, y1, z0 - (1.5 if n.startswith("Cross") else 2), z0 + (.5 if n.startswith("Cross") else 0), 'path', "Corridors"), k)
count_ = {}                                                            # generation 2.6: inside the CDC, rings on its second and third floors, the console's balcony and two stair towers
for kind, u0, u1, y0, y1, z0, z1 in F.cdc_inside():
    if kind == "step": continue
    count_[kind] = count_.get(kind, 0) + 1; o = block("CDC_%s_%d" % (kind.title(), count_[kind]), XT + u0, XT + u1, y0, y1, z0, z1, 'gimbal' if kind == "console" else 'path', "Corridors"); o["deck"] = "L3"
for side, s in (("Captain_Side", 1), ("Front_Side", -1)):
    bm = bmesh.new()
    for kind, u0, u1, y0, y1, z0, z1 in F.cdc_inside():
        if kind == "step" and (u0 > 0) == (s > 0): box(bm, XT + u0, XT + u1, y0, y1, z0, z1)
    o = add("CDC_Stairs_" + side, bm, 'stair', "Corridors"); o["deck"] = "L3"
for kind, m in (("wall", 'cdc'), ("glass", 'glass')):                 # generation 2.6: the wall between the CDC and the captain, with the window and the door
    bm = bmesh.new()
    for k_, u0, u1, y0, y1, z0, z1 in F.captain_wall():
        if k_ == kind: box(bm, XT + u0, XT + u1, y0, y1, z0, z1)
    o = add("Captain_Window" if kind == "glass" else "Captain_Wall", bm, m, "Crew"); o["deck"] = "L3"; o["role"] = "cdc"
for i, (u0, u1, y0, y1) in enumerate(F.CREW_CORES):                    # a lift and, beside it, zigzag stairs for when the power fails
    block("Crew_Lift_%d" % (i + 1), XT + u0, XT + u0 + F.LIFT, *sorted((y0, y1)), F.floor_z(0), F.floor_z(12), 'lift', "Corridors")
    block("Crew_Stair_%d" % (i + 1), XT + u0 + F.LIFT, XT + u1, *sorted((y0, y1)), F.floor_z(0), F.floor_z(12), 'stair', "Corridors")
u0, u1 = F.DOCK["core"]; z0, z1 = F.deck_z(5)[0], F.room_z("Crew_Commons", 4)[0]      # from the floor of the dock hall up into the commons
block("Dock_Lift", XT + u0, XT + u0 + 10, -12, 12, z0, z1, 'lift', "Corridors"); block("Dock_Stairs", XT + u0 + 10, XT + u1, -12, 12, z0, z1, 'stair', "Corridors")

# nodes: a shaft on each side of the spine with the stairs and the risers, a local power distributor and a hydraulic station on L3, airlocks to every deck
for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
    for s, f in ((1, "R"), (-1, "L")):
        block("Node_%s_%s_Lift" % (n, f), x0, x0 + F.LIFT, *sorted((s * y0, s * y1)), z0, z1, 'lift', "Nodes"); block("Node_%s_%s" % (n, f), x0 + F.LIFT, x1, *sorted((s * y0, s * y1)), z0, z1, 'node', "Nodes")
for n, kind, x0, x1, y0, y1, z0, z1 in NET.substations():
    for s, f in ((1, "R"), (-1, "L")): block("Node_%s_%s" % (n, f), x0, x1, *sorted((s * y0, s * y1)), z0, z1, "net_" + kind, "Nodes")
for n, x0, x1, y0, y1, z0, z1 in NET.converters():                      # generation 2.6: the turrets' power converters
    for s, f in ((1, "R"), (-1, "L")): block("%s_%s" % (n, f), x0, x1, *sorted((s * y0, s * y1)), z0, z1, "net_power", "Nodes")
for n, x0, x1, y0, y1, z0, z1 in NET.airlocks():
    for s, f in (((1, "R"), (-1, "L")) if y0 >= 0 else ((1, ""),)): block(n + ("_" + f if f else ""), x0, x1, *sorted((s * y0, s * y1)), z0, z1, 'airlock', "Nodes")


def pipe(n, pts, size, m, c):
    """One line as square tubes from point to point, joined at the corners."""
    bm = bmesh.new()
    for p, q in zip(pts, pts[1:]):
        p, q = Vector(p), Vector(q); d = q - p; L = d.length
        if L < .01: continue
        r = bmesh.ops.create_cube(bm, size=1)["verts"]
        bmesh.ops.transform(bm, verts=r, matrix=Matrix.Translation((p + q) / 2) @ d.to_track_quat('Z', 'Y').to_matrix().to_4x4() @ Matrix.Diagonal((size, size, L + size, 1)))
    return add(n, bm, m, c)


# the lines: one object per line
for n, kind, pts in NET.mirrored(): o = pipe("Net_" + n, pts, NET.KINDS[kind][1], "net_" + kind, "Networks"); o["kind"] = kind
for i, (x, y, z) in enumerate(NET.gates()): block("Net_Gate_%02d" % (i + 1), x - 5, x + 5, y - 5, y + 5, z - 5, z + 5, 'gate', "Networks")      # isolation gates on the PDC ammunition rings
# the rail cart: rails on the floor of the spine, and a platform at each stop
for n, pts in NET.rail().items(): pipe("Rail_" + n, pts, 3, 'rail', "Rail")
for n, x in NET.RAIL_STOPS: block("Rail_Stop_" + n, x - 40, x + 40, -14, -5, NET.Z["rail"] - 2, NET.Z["rail"] + 1, 'stop', "Rail")

# pressure zones: a coloured copy of every block, of the corridors and of the nodes
for n, x0, x1, y0, y1, z, *_ in F.blocks():
    z0, z1 = F.zr(z); zn = NET.zone(n)
    for s, f in (((1, "_R"), (-1, "_L")) if y0 >= 0 else ((1, ""),)): block("Zone_%s%s" % (n, f), x0, x1, *sorted((s * y0, s * y1)), z0, z1, "zone_" + zn, "Pressure")
for n, ks, x0, x1, y0, y1 in F.aisles():
    for k in ks:
        for s, f in (((1, "_R"), (-1, "_L")) if y0 >= 0 else ((1, ""),)): block("Zone_Gallery_%s_L%d%s" % (n, k, f), x0, x1, *sorted((s * y0, s * y1)), *F.deck_z(k), "zone_empty", "Pressure")
for n, k, u0, u1, y0, y1 in F.streets(): block("Zone_Street_L%d_%s" % (k, n), XT + u0, XT + u1, y0, y1, *F.group_z(k), "zone_air", "Pressure")
for n, b in (("Spine_Front", (-4450, F.A - 1230, -15, 15, -10, 20)), ("Spine_Back", (F.A + 1230, F.SPINE_END, -15, 15, -10, 20)), ("Route_A_L1", (F.A - 1245, F.A + 1245, -15, 15, 332, 362)), ("Route_B_L5", (F.A - 1245, F.A + 1245, -15, 15, -362, -332))):
    block("Zone_" + n, *b, "zone_air" if n.startswith("Spine") else "zone_empty", "Pressure")
for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
    for s, f in ((1, "R"), (-1, "L")): block("Zone_Node_%s_%s" % (n, f), x0, x1, *sorted((s * y0, s * y1)), z0, z1, "zone_air", "Pressure")


def toggle(objs, key):
    """Shown while the slider is on, and hidden in the exploded view, where they would only cross the open space."""
    root["explode"] = float(root.get("explode", 0.0))
    for o in objs:
        for path in ("hide_viewport", "hide_render"):
            dr = o.driver_add(path).driver; dr.type = 'SCRIPTED'
            for q, k in (("v", key), ("w", "explode")): v = dr.variables.new(); v.name = q; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % k
            dr.expression = "v<0.5 or w>0.01"


toggle([o for c in ("Networks", "Nodes", "Rail") for o in COL[c].objects], "networks")
toggle(COL["Pressure"].objects, "pressure")

# main turret on each flank, on the centre of mass
w = at(XT)[0]
for s, f in ((1, "R"), (-1, "L")):
    cone("Main_Turret_" + f, (XT, s * (w - 30), 0), (0, s, 0), [(0, 205), (70, 190), (70, 165), (150, 95)], 'gun', "Weapons", 8)
    for i, dz in enumerate((-75, 0, 75)):                     # three guns, as in build_turret.py
        o = cone("Main_Turret_Barrel_%s_%d" % (f, i + 1), (XT, s * (w + 70), dz), (-.55, s * .83, 0), [(0, 34), (190, 34), (191, 24), (560, 20)], 'gun', "Weapons", 12)
        if F.G28 and dz:                                      # at the start of the game only the middle one is there
            for path in ("hide_viewport", "hide_render"): drive(o, path, None, "s>0.5", (("s", "game_start"),))
    for i, dx in enumerate(F.INTERCEPTORS):
        ww, hh, cc = at(XT + dx); hardpoint("HP_ICP_%s_%02d" % (f, i + 1), (XT + dx, s * ww, 0), (0, s, 0), [(0, 46), (44, 38), (44, 16), (96, 13)])

# generation 2.8: four sets of three hardpoints on each flank, each on a turntable at the bottom of its well. Local axes of a set: +Z out of the hull, +X toward the front
if F.G28:
    TR3 = F.TRI; FLOOR_ = TR3["thick"] - TR3["floor"]; J3 = F.joints(); M["joint"] = mat("Side_Joint", "7f77dd", 1, 0.5)
    for key, v, lo, hi, d in (("side_extend", 1.0, 0.0, 1.0, "0 = side guns at the bottom of their wells, barrels straight out, doors closed; 1 = out of the hull"),
                              ("side_turn", 0.0, -1.0, 1.0, "turns every side turntable, half a turn to each side, only while the guns are out"),
                              ("side_spin", 0.0, -1.0, 1.0, "turns the weapons of 2 and of 1 on their own rings, in opposite ways, only while they are out"),
                              ("side_loadout", 0, 0, 3, "0 = as drawn; 3 = a weapon of 3 on every set; 2 = one of 2 and one of 1; 1 = three of 1")):
        root[key] = v; root.id_properties_ui(key).update(min=lo, max=hi, soft_min=lo, soft_max=hi, description=d)
    UP, OUT = "min(1,e/0.6)", "max(0,(e-0.6)/0.4)"                      # first the lifts, then the barrels come down and the weapon of 3 leans forward
    E_ = (("e", "side_extend"),); SM_ = {}

    def shape(n, make, m):
        """A mesh shared by every set."""
        if n not in SM_: bm = bmesh.new(); make(bm); SM_[n] = mdata(n, bm, [m])
        return SM_[n]

    def cyl(r0, r1, z0, z1, seg): return lambda bm: tube(bm, r0, r1, z0, z1, seg)

    def barrels(k):
        g = TR3[k]; b, r = g["bore"], g["barrel"]; ys = (0,) if "apart" not in g else (g["apart"], -g["apart"]); back = -b * 2.2
        return lambda bm: [box(bm, *q) for y in ys for q in ((back, r * .32, y - b * 1.5, y + b * 1.5, -b * 1.5, b * 1.5), (r * .32, r, y - b, y + b, -b, b))]

    for s, f in ((1, "R"), (-1, "L")):
        for i, (x, z) in enumerate(TR3["at"]):
            sid = "Side_Set_%s_%d" % (f, i + 1); mix = TR3["mix"][i]; n_, x_ = Vector((0, s, 0)), Vector((-1, 0, 0)); e = bpy.data.objects.new(sid, None); e.empty_display_type = 'ARROWS'; e.empty_display_size = 60
            col("Weapons").objects.link(e); e.parent = root; e.matrix_basis = Matrix.Translation((x, s * at(x)[0], z)) @ Matrix((x_, n_.cross(x_), n_)).transposed().to_4x4(); e["module_type"] = "triangle"

            def shown(o, load):
                """Only while this loadout is the one on the set."""
                for path in ("hide_viewport", "hide_render"): drive(o, path, None, "s>0.5 or (v>0.5 and abs(v-%d)>0.5) or (v<0.5 and %d)" % (load, load != mix), (("v", "side_loadout"), ("s", "game_start")))      # empty at the start of the game: only the turntable and its hardpoints
                return o
            quarter = "(1.5708 if abs(v-2)<0.5 or (v<0.5 and %d) else 0)" % (mix == 2)      # with one of 2 and one of 1, a quarter turn puts neither in front of the other
            t = obj(sid + "_Turntable", shape("Side_Turntable", lambda bm: (tube(bm, TR3["table"], TR3["table"], -TR3["floor"], FLOOR_, 32), box(bm, TR3["table"] - 16, TR3["table"] - 4, -4, 4, FLOOR_, FLOOR_ + 5)), 'gimbal'), e)
            drive(t, "rotation_euler", 2, "3.14159*t*(e>0.999)+" + quarter, (("t", "side_turn"), ("e", "side_extend"), ("v", "side_loadout")))
            for a, (jx, jy) in zip("ABC", J3): o = obj("%s_Hardpoint_%s" % (sid, a), shape("Side_Hardpoint", cyl(12, 10, 0, 6, 12), 'joint'), t); o.location = (jx, jy, FLOOR_)
            for k, d_ in (("A", 1), ("B", -1)):                          # two doors just under the skin, which slide apart inside the armor
                o = obj("%s_Door_%s" % (sid, k), shape("Side_Door_" + k, lambda bm, d_=d_: box(bm, *sorted((0, d_ * (TR3["table"] + 3))), -TR3["table"] - 3, TR3["table"] + 3, -14, -8), 'hatch'), e)
                drive(o, "location", 0, "%d*min(1,e/0.15)*(s<0.5)" % (d_ * (TR3["table"] + 4)), E_ + (("s", "game_start"),))      # an empty set keeps its doors shut

            def weapon(n, k, where, load, parent):
                """A gunhouse on its own ring and its barrels: straight out while closed, level while out."""
                g = TR3[k]; low = g["base"] + g.get("bridge", 0); body = bpy.data.objects.new(n, None); body.empty_display_size = 10; col("Weapons").objects.link(body); body.parent = parent; body.location = where
                r = g["radius"]; hh = g["top"] - low; shown(obj(n + "_Gunhouse", shape("Side_Gunhouse_" + k, lambda bm: (tube(bm, r, r * .94, 0, hh * .55, 8), tube(bm, r * .94, r * .62, hh * .55, hh, 8)), 'gun'), body), load)
                c = shown(obj(n + "_Barrels", shape("Side_Barrels_" + k, barrels(k), 'gun'), body), load); c.location = (0, 0, g["axis"] - low); drive(c, "rotation_euler", 1, "-1.5708*(1-%s)" % OUT, E_); return body

            def lift(n, xy, k, load, more=0):
                """A lift from its hardpoint up to the weapon: a post that grows with it. more: how much higher it goes."""
                g = TR3[k]; o = shown(obj(n, shape("Side_Lift", cyl(TR3["post"], TR3["post"], 0, 1, 12), 'joint'), t), load); o.location = (*xy, FLOOR_)
                drive(o, "scale", 2, "%.1f-%.1f*(1-%s)" % (g["base"] + more - FLOOR_, g["back"] + more, UP), E_)

            # three of 1, and the one beside a weapon of 2
            for load, spots in ((1, "ABC"), (2, "A")):
                for a in spots:
                    more = TR3["one"]["step"] * spots.index(a); n = "%s_One_%s%d" % (sid, a, load); q = J3["ABC".index(a)]; lift(n + "_Lift", q, "one", load, more); b = weapon(n, "one", (*q, 0), load, t)
                    drive(b, "location", 2, "%.1f-%.1f*(1-%s)" % (TR3["one"]["base"] + more, TR3["one"]["back"] + more, UP), E_); drive(b, "rotation_euler", 2, "-3.14159*p*(e>0.999)-" + quarter, (("p", "side_spin"), ("e", "side_extend"), ("v", "side_loadout")))
            # one of 2: two lifts, a bridge between them, and the weapon on a ring in its middle, higher than the weapon of 1
            g = TR3["two"]; (qx, qy), (rx, ry) = J3[1], J3[2]; n = sid + "_Two"
            for a, q in (("B", J3[1]), ("C", J3[2])): lift("%s_Lift_%s" % (n, a), q, "two", 2)
            br = shown(obj(n + "_Bridge", shape("Side_Bridge", lambda bm: box(bm, -12, 12, -abs(qy) - 12, abs(qy) + 12, 0, g["bridge"]), 'gimbal'), t), 2); br.location = (qx, 0, 0); drive(br, "location", 2, "%.1f-%.1f*(1-%s)" % (g["base"], g["back"], UP), E_)
            b = weapon(n, "two", (0, 0, g["bridge"]), 2, br); drive(b, "rotation_euler", 2, "3.14159*p*(e>0.999)-" + quarter, (("p", "side_spin"), ("e", "side_extend"), ("v", "side_loadout")))
            # one of 3: three legs that carry it up and lean forward, the way it points. It turns with the turntable
            g = TR3["three"]; n = sid + "_Three"; b = weapon(n, "three", (0, 0, 0), 3, t); drive(b, "location", 2, "%.1f-%.1f*(1-%s)" % (g["base"], g["back"], UP), E_); drive(b, "location", 0, "%.1f*%s" % (g["forward"], OUT), E_)
            shown(obj(n + "_Platform", shape("Side_Platform", lambda bm: tube(bm, 72, 72, -8, 0, 3 * 4), 'gimbal'), b), 3)
            for a, (jx, jy) in zip("ABC", J3):
                h_ = bpy.data.objects.new("%s_Foot_%s" % (n, a), None); h_.empty_display_size = 5; col("Weapons").objects.link(h_); h_.parent = b; h_.location = (jx * g["feet"] / TR3["joints"], jy * g["feet"] / TR3["joints"], -8)      # its feet stand closer together, so the front leg clears the mouth of the well
                o = shown(obj("%s_Leg_%s" % (n, a), shape("Side_Leg", lambda bm: (tube(bm, TR3["post"], TR3["post"], 0, 1, 12), bmesh.ops.rotate(bm, verts=bm.verts, cent=(0, 0, 0), matrix=Matrix.Rotation(-math.pi / 2, 3, 'X'))), 'joint'), t), 3); o.location = (jx, jy, FLOOR_)
                c = o.constraints.new('STRETCH_TO'); c.target = h_; c.rest_length = 1.0; c.volume = 'NO_VOLUME'

# front guns on the two narrowing edges, aimed forward and out
for s, f in ((1, "R"), (-1, "L")):
    gw = at(-2775)[0]
    cone("Front_Gun_" + f, (-2775, s * (gw - 25), 0), (-.1, s, 0), [(0, 85), (45, 78), (70, 50)], 'gun', "Weapons", 8)
    cone("Front_Gun_Barrel_" + f, (-2775, s * (gw + 25), 0), (-.57, s * .82, 0), [(0, 20), (120, 20), (121, 14), (330, 12)], 'gun', "Weapons", 12)

# the top gun: one huge EM cannon in front of the citadel, with limited traverse. It looks straight ahead over the nose. Generation 2.6: it retracts.
# Closed, it lies back and low along the slope, in a pit and a channel in the hull, the gunhouse half out and the barrels under the skin, and cannot
# turn. top_gun_extend brings it forward and up, clear of the hull; only then does top_gun_traverse turn it
# Generation 2.7: the rear gun is the same, behind the citadel, turned to look back over the drives. game_start hides both, and shows the plain
# plates that close their openings at the start of the game
M.update(arc=mat("Fire_Arc", "ff6a5e", 0.22, 0.6), start_plate=mat("Start_Plate", "c9a66b", 1, 0.25))
GUN_MOUNT = {}


def big_gun(TG):
    n, s = TG["name"], TG["s"]; key = n.lower(); PO = F.top_gun_poses(TG); (xo, zo, eo), (xc, zc, ec) = PO["open"], PO["closed"]; base_ = 0.0 if s > 0 else math.pi
    TGM = bpy.data.objects.new(n + "_Mount", None); TGM.empty_display_size = 120; col("Weapons").objects.link(TGM); TGM.parent = root; TGM.location = (xo, 0, zo); TGM.rotation_euler.z = base_
    drive(TGM, "location", 0, "%.1f+%.1f*v" % (xc, xo - xc), (("v", key + "_extend"),)); drive(TGM, "location", 2, "%.1f+%.1f*v" % (zc, zo - zc), (("v", key + "_extend"),))
    drive(TGM, "rotation_euler", 2, "%.5f+%.5f*t*(v>.999)" % (base_, math.radians(TG["traverse"])), (("v", key + "_extend"), ("t", key + "_traverse")))
    bm = bmesh.new(); rows = [[bm.verts.new((x, q * y, z)) for x, y, z in TG["hood"]] for q in (1, -1)]
    bm.faces.new(rows[0]); bm.faces.new(rows[1]); n_ = len(TG["hood"])
    for i in range(n_): j = (i + 1) % n_; bm.faces.new((rows[0][i], rows[0][j], rows[1][j], rows[1][i]))
    add(n, bm, 'gun', "Weapons").parent = TGM; bot = min(q[2] for q in TG["hood"]); L_ = TG["column"]["length"]
    cone(n + "_Base", (0, 0, bot - L_), (0, 0, 1), [(0, TG["column"]["r"]), (L_, TG["column"]["r"])], 'turret', "Weapons", 16).parent = TGM      # the lift, always reaching into the well
    TGC = bpy.data.objects.new(n + "_Cradle", None); TGC.empty_display_size = 60; col("Weapons").objects.link(TGC); TGC.parent = TGM; TGC.rotation_euler.y = math.radians(eo)
    drive(TGC, "rotation_euler", 1, "%.5f+%.5f*v" % (math.radians(ec), math.radians(eo - ec)), (("v", key + "_extend"),))      # closed it lies along the slope
    em_gun(n + "_Barrel", (0, 0, 0), (-1, 0, 0), TG["em"]).parent = TGC      # an EM cannon: a flat breech and two wide barrels, the round between them and the coils inside them
    for o in [TGM, *TGM.children_recursive]:
        if o.type == 'MESH':
            for path in ("hide_viewport", "hide_render"): drive(o, path, None, "s>0.5", (("s", "game_start"),))
    bm = bmesh.new()                                                   # the plate over its pit and channel, flush with the skin, following each bend of the hull
    for _, pts, *_ in F.top_gun_cut(TG):
        x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts); y1 = max(abs(p[1]) for p in pts); xs = [x0] + [q[0] for q in ST if x0 < q[0] < x1] + [x1]
        rows = [[bm.verts.new((x, y, at(x)[1] + 1.5)) for y in (-y1, y1)] for x in xs]
        for a, b in zip(rows, rows[1:]): bm.faces.new((a[0], a[1], b[1], b[0]))
    o = add(n + "_Start_Plate", bm, 'start_plate', "Slots"); o.modifiers.new("T", 'SOLIDIFY').thickness = 3
    for path in ("hide_viewport", "hide_render"): drive(o, path, None, "s<0.5", (("s", "game_start"),))
    if "--render" in sys.argv:                                    # field of fire, only for the picture
        bm = bmesh.new(); o0 = bm.verts.new((TG["x"], 0, zo)); R = 2600; gr = []
        for e in (TG["low"], TG["high"]):
            gr.append([bm.verts.new((TG["x"] - s * R * math.cos(math.radians(e)) * math.cos(math.radians(a)), R * math.cos(math.radians(e)) * math.sin(math.radians(a)), zo + R * math.sin(math.radians(e)))) for a in range(-TG["traverse"], TG["traverse"] + 1, 6)])
        for a in gr:
            for p, q in zip(a, a[1:]): bm.faces.new((o0, p, q))
        for i in (0, -1): bm.faces.new((o0, gr[0][i], gr[1][i]))
        add(n + "_Arc", bm, 'arc', "Fire_Arcs"); M["arc"].use_backface_culling = False
    GUN_MOUNT[n] = TGM


for g_ in F.GUNS: big_gun(g_)

# Cameras on the weapons (2026-12-25, asked by the owner through Codex): independent feeds the CDC lists by station. Each one is an empty whose
# local +Y is where it looks and +Z its up, which the exporter turns into a glTF camera's -Z forward and +Y up
CAMERAS = []


def camera(name, parent, loc, look, up, station, fov, when, note):
    y = Vector(look).normalized(); z = (Vector(up) - y * Vector(up).dot(y)).normalized(); x = y.cross(z)
    e = bpy.data.objects.new(name, None); e.empty_display_type = 'CONE'; e.empty_display_size = 12; col("Weapons").objects.link(e); e.parent = parent
    e.matrix_basis = Matrix.Translation(loc) @ Matrix((x, y, z)).transposed().to_4x4()
    for k_, v_ in (("pixie_role", "camera"), ("pixie_id", name.lower()), ("station", station), ("parent", station), ("fov_deg", fov), ("visible_when", when)): e[k_] = v_
    CAMERAS.append(dict(id=name.lower(), node=name, station=station, parent_node=parent.name, fov_deg=fov, visible_when=when, inherits=note, local_position=[round(v, 2) for v in loc], local_look=[round(v, 4) for v in y], local_up=[round(v, 4) for v in z]))


for g_ in F.GUNS:                                                     # two on each big gun, one on each side, on booms off the end of the breech, looking down the barrels
    cr = next(o for o in COL["Weapons"].objects if o.name == g_["name"] + "_Cradle"); half = max(q[2] for q in g_["em"] if q[0] == g_["em"][0][0]) + 6
    for side, q in (("Left", -1), ("Right", 1)):                     # the cradle's -X is the muzzle and +Z up, so +Y is the gun's right, as seen from behind it
        camera("%s_Camera_%s" % (g_["name"], side), cr, (-320, q * 120, 50), (-math.cos(math.radians(4)), q * math.sin(math.radians(4)), 0), (0, 0, 1), g_["name"].lower(), 25.0, "extended",      # 2026-12-26: on short booms off the end of the breech, 120 m out and 50 m up, turned 4 degrees out: the gun fills about 9% of the view instead of 40%
               "the mount (extend and traverse) and the cradle (elevation); closed, it lies in the channel under the skin and sees nothing")
for s, f in ((1, "R"), (-1, "L")):                                   # two on each front gun, above and below its barrel on the casemate's face, looking down the barrel
    gw = at(-2775)[0]; fc = bpy.data.objects.new("Front_Gun_%s_Cameras" % f, None); fc.empty_display_size = 30; col("Weapons").objects.link(fc); fc.parent = root; fc.location = (-2775, s * (gw + 20), 0)
    for tag, z_, look in (("Top", 45, (-.57, s * .82, 0)), ("Bottom", -45, (-.95, -.15 * s, -.15))):      # the top one is the boresight; the bottom one looks ahead along the bow, which fills about 28% of its view
        camera("Front_Gun_%s_Camera_%s" % (f, tag), fc, (-.57 * 110, s * (5 + .82 * 110), z_ * 32 / 45), look, (0, 0, 1), "front_gun_" + f.lower(), 25.0, "always",      # 2026-12-26: 110 m out along the barrel, past the casemate's body, 32 m above and below its axis
               "nothing moves yet: the casemate has no traverse or elevation joint in the model. Once it has, they follow the gun")
for s, f in ((1, "R"), (-1, "L")):                                   # four on each main turret, around the shoulder of its base, at 90 degrees
    w = at(XT)[0]; mt = bpy.data.objects.new("Main_Turret_%s_Cameras" % f, None); mt.empty_display_size = 40; col("Weapons").objects.link(mt); mt.parent = root; mt.location = (XT, s * (w - 30 + 70), 0)
    # 2026-12-26, framed by measuring each view: the front and back ones stand 120 m higher and look along the flank, the ship about half the view;
    # the top one is the boresight, the barrels about 13% of its view; the bottom one looks down the cone of fire, the barrels about 3%
    for tag, off, look, up in (("Front", (-178, 0, 120), (-1, -.05 * s, .35), (0, 0, 1)), ("Top", (0, 0, 178), (-.55, .83 * s, 0), (-1, 0, 0)),
                               ("Back", (178, 0, 120), (1, -.05 * s, .35), (0, 0, 1)), ("Bottom", (0, 0, -178), (-.45, .83 * s, -.25), (1, 0, 0))):
        camera("Main_Turret_%s_Camera_%s" % (f, tag), mt, off, look, up, "main_turret_" + f.lower(), 40.0, "always",
               "nothing moves yet: the turret has no traverse joint in the model. Once it has one, the cameras follow the turntable")

# five drives side by side
for i, y in enumerate(F.DRIVES):
    k = 5 - i                                                 # drive 1 is the outermost on the right flank, as in the blueprints
    o = cone("Nozzle_%d" % k, (XE - 10, y, 0), (1, 0, 0), [(0, 58), (60, 62), (170, 88), (320, 124), (510, 160)], 'drive', "Drives", 36, caps=False)
    md = o.modifiers.new("Wall", 'SOLIDIFY'); md.thickness = 8
    for j, (x, r) in enumerate(((60, 66), (190, 98), (400, 145))):
        bm = bmesh.new(); R = [[bm.verts.new((XE - 10 + x + 9 * math.cos(a), y + (r + 9 * math.sin(a)) * math.cos(t), (r + 9 * math.sin(a)) * math.sin(t)))
                                for a in [2 * math.pi * u / 8 for u in range(8)]] for t in [2 * math.pi * v / 36 for v in range(36)]]
        for a in range(36):
            for b in range(8): bm.faces.new((R[a][b], R[a][(b + 1) % 8], R[(a + 1) % 36][(b + 1) % 8], R[(a + 1) % 36][b]))
        add("Nozzle_%d_Coil_%d" % (k, j + 1), bm, 'coil', "Drives")

# armored recess around the nozzles, and one sliding shutter per nozzle. Each shutter is a chain of slats on a rail that
# curves from the mouth of the recess into its roof; shield_1 to shield_5 on TITAN_GEN2 close them one by one
C = F.COLLAR; CW, CH, WL = C["w"], C["h"], C["wall"]
for s, f in ((1, "Top"), (-1, "Bottom")): block("Collar_" + f, C["x0"], C["x1"], -CW, CW, *sorted((s * (CH - WL), s * CH)), 'collar', "Rear")
for s, f in ((1, "R"), (-1, "L")): block("Collar_" + f, C["x0"], C["x1"], *sorted((s * (CW - WL), s * CW)), -CH + WL, CH - WL, 'collar', "Rear")
for y in F.DIVIDERS: block("Divider_%d" % y, C["x0"], C["x1"] - 30, y - 5, y + 5, -CH + WL, CH - WL, 'collar', "Rear")
IH = CH - WL; SL = 8; hs = 2 * IH / SL; RAD = 30.0; LV = 2 * IH - 22 - RAD; QD = LV + RAD * math.pi / 2; TR = QD + 14; XS = C["x1"] - 18
for i, y in enumerate(F.DRIVES):
    pn = "shield_%d" % (5 - i); root[pn] = 0.0; root.id_properties_ui(pn).update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = open, 1 = closed, over drive %d" % (5 - i))
    for k in range(SL):
        o = block("Shutter_%d_%d" % (5 - i, k + 1), -5, 5, -165, 165, -hs / 2 + .6, hs / 2 - .6, 'shield', "Shield"); o.location.y = y; d = "(%.2f+(1-v)*%.2f)" % (hs * (k + .5), TR); ang = "min(max((%s-%.1f)/%g,0),1.5708)" % (d, LV, RAD)
        for path, idx, e in (("location", 0, "%.1f+%g*cos(%s)-max(0,%s-%.2f)" % (XS - RAD, RAD, ang, d, QD)), ("location", 2, "%.1f+min(%s,%.1f)+%g*sin(%s)" % (-IH, d, LV, RAD, ang)), ("rotation_euler", 1, "-" + ang)):
            assert len(e) < 250, len(e); dr = o.driver_add(path, idx).driver; dr.type = 'SCRIPTED'; v = dr.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % pn; dr.expression = e
hp = 0
for i, (kind, pos, nrm) in enumerate(F.rear_weapons()):
    if kind == "pdc": k_ = 1.0 if pos[0] >= F.COLLAR["x0"] else F.PDC["rear"]; fr = skin_frame(pos, nrm); pdc("Rear_PDC_%02d" % i, fr, k_, lie_for(fr, k_))
    else: hp += 1; hardpoint("HP_ICP_REAR_%02d" % hp, pos, nrm, [(0, 46), (44, 38), (44, 16), (96, 13)])

# pitch thrusters at the ends; small yaw thrusters on the sides
for bi, (x0, x1) in enumerate(F.THR):
    for sg in (1, -1):
        for i in range(4):
            x = x0 + (x1 - x0) * (i + .5) / 4; ww, hh, cc = at(x)
            for fr in (.3, .75):
                for s in (1, -1):
                    y = s * fr * (ww - cc); tag = "%s%s_%d_%d%s" % ("FB"[bi], "TB"[sg < 0], i, fr * 100, "RL"[s < 0])
                    cone("Pitch_" + tag, (x, y, sg * (hh - 12)), (0, 0, sg), [(0, 42), (34, 58)], 'thr', "Thrusters", 16)
for x in (F.THR[0][0] + 60, F.THR[0][0] + 200, F.THR[1][1] - 60, F.THR[1][1] - 200):
    for s in (1, -1): cone("Yaw_%d_%s" % (x, "RL"[s < 0]), (x, s * (at(x)[0] - 8), 0), (0, s, 0), [(0, 18), (24, 25)], 'thr', "Thrusters", 12)

# hangar exits underneath, and the defence points along the four edges
for n, x0, x1, *_ in [b for b in F.blocks() if b[8] == "hangar"]:
    for a, b in ((x0 + 25, x1 - 25),):                                # one exit per bay
        for s in (1, -1):
            bm = bmesh.new(); bm.faces.new([bm.verts.new((x, s * y, -at(x)[1] - 12)) for x, y in ((a, 70), (b, 70), (b, 450), (a, 450))])
            add("%s_Door_%s" % (n, "RL"[s < 0]), bm, 'door', "Hangars").modifiers.new("T", 'SOLIDIFY').thickness = 16
# docking port underneath: the standard coupler, hidden in its well behind an armored hatch, with its airlock against the floor of the dock hall.
# The sliders dock_extend and dock_inner bring it out. Docking_Coupler marks the axis: its local +Z points out of the hull
dx = XT + F.DOCK["u"]; dz = -at(dx)[1]; assert abs(dz - CP.DEEP - F.deck_z(5)[0]) < .01, "the airlock does not reach the dock hall"
DOCKING = CP.build(col("Docking"), root, Matrix.Translation((dx, 0, dz)) @ Vector((0, 0, -1)).to_track_quat('Z', 'Y').to_matrix().to_4x4()); CP.drive(DOCKING, root)

# cargo rings on top: one over the front hold, one over each back cargo bay. Each slider opens the hatch and brings the ring out
for key, tags in (("cargo_front", ("Front",)), ("cargo_back", ("Back_R", "Back_L"))):
    root[key] = 0.0; root.id_properties_ui(key).update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = cargo ring hidden behind its hatch; 1 = hatch open and ring out")
    for n, x, y, half in F.CARGO_PORTS:
        if n not in tags: continue
        top = max(F.zr(b[5])[1] for b in F.blocks() if b[0] == "Loading_Hall_" + n.split("_")[0]); mt = port(x, y, 1); c = mt.col[2].z; Z_ = CARGO.sizes(half)
        depth = (at(x)[1] - top) * c + (Z_["hole"] + 2.5) * math.sqrt(1 - c * c) / c; CARGO.drive(CARGO.build(CP, col("Cargo_Ports"), root, mt, "Cargo_Port_" + n, half, depth), Z_, root, key)

# sensors on the skin: passive arrays, always on, and the lock directors behind their shutters
SM = CP.materials()
for n, f, x0, x1 in F.PASSIVE:
    for t, sd in ((("_R", "right"), ("_L", "left")) if f == "flank" else (("_UR", "ur"), ("_UL", "ul"), ("_LR", "lr"), ("_LL", "ll")) if f == "edge" else (("", f),)):
        e = [at(x0), at(x1)]; hh = min(.75 * (h - c) for w, h, c in e) if f == "flank" else min(.5 * c for w, h, c in e) if f == "edge" else min(.5 * (w - c) for w, h, c in e); nt = max(2, round((x1 - x0) / 130)); st = (x1 - x0) / nt
        def tile(nm, a0, a1, b0, b1, z0, z1): o = block(nm, *((a0, a1, b0, b1) if f in ("flank", "edge") else (b0, b1, a0, a1)), z0, z1, 'sensor', "Sensors"); o.data.materials[0] = SM["passive"]; return o
        SENS.passive(CP, tile, "Sensor_Passive_" + n + t, [(facet(x0 + st * (i + .5), 0, sd), st / 2 - 5) for i in range(nt)], hh)
root["lock_sensors"] = 0.0; root.id_properties_ui("lock_sensors").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = lock directors closed, only passive sensors; 1 = shutters open, ready for an active target lock")
root["radiators"] = 0.0; root.id_properties_ui("radiators").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = radiators inside the hull; 1 = extended underneath")
RD = F.RADIATORS
for n, mt, hw, _ in fins():                                          # each fin slides along its own Z, through a slot in the skin
    e = bpy.data.objects.new(n + "_Slot", None); e.empty_display_size = 10; col("Radiators").objects.link(e); e.parent = root; e.matrix_basis = mt
    o = block(n, -hw, hw, -RD["thick"] / 2, RD["thick"] / 2, -RD["height"], 0, 'rad', "Radiators"); o.parent = e; dr = o.driver_add("location", 2).driver; dr.type = 'SCRIPTED'
    v = dr.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["radiators"]'; dr.expression = "-2+%g*v" % (RD["height"] - 4)
for n, sd, x, a, h in directors(): SENS.drive(SENS.director(CP, SM, col("Sensors"), root, facet(x, a, sd), "Lock_" + n, h), root, "lock_sensors")

k = 0
for x in F.PDC_X:                                                   # the rear deck takes over from here
    for s in (1, -1):
        for sg in (1, -1): fr = facet(x, 0, "ul"[sg < 0] + "rl"[s < 0]); pdc("PDC_%03d" % k, fr, 1.0, lie_for(fr, 1.0)); k += 1

# cameras: stations of two, in small slots behind shutters (the armor cuts them below), and two telescopes
for n, kind, sd, x, a in NET.cameras():
    r = NET.CAMERA_SIZE[kind] - 3; o = cone(n, (0, 0, 0), (0, 0, 1), [(0, r), (r * .5, r), (r * .9, r * .55)], 'lens', "Cameras", 12); o.matrix_basis = facet(x, a, sd); o["kind"] = kind

# generation 2.7: one empty per weapon position, for the game's logic. Its +Z points out of the hull. Role weapon_slot, not socket: the engine reads socket as a button socket
SLOTS = []
for sid, kind, facet_, x, start in F.hardpoints():
    if kind == "big_gun": g_ = next(q for q in F.GUNS if q["name"] == sid); xo, zo, _ = F.top_gun_poses(g_)["open"]; mt = Matrix.Translation((xo, 0, zo))
    else: mt = bpy.data.objects[sid].matrix_basis.copy()
    e = bpy.data.objects.new("Slot_" + sid, None); e.empty_display_type = 'SINGLE_ARROW'; e.empty_display_size = 80; col("Slots").objects.link(e); e.parent = root; e.matrix_basis = mt
    for k_, v_ in (("pixie_role", "weapon_slot"), ("pixie_id", "slot_" + sid.lower()), ("module_type", kind), ("slot_facet", facet_), ("slot_start", start or "undecided")): e[k_] = v_
    SLOTS.append(dict(id=sid, kind=kind, facet=facet_, start=start or "undecided", position=[round(v, 1) for v in mt.translation], out=[round(v, 4) for v in mt.col[2].xyz], **(dict(guns_at_start=F.MAIN_GUNS["start"], most_guns=F.MAIN_GUNS["most"]) if F.G28 and kind == "motor" else {})))

# the armor: slots in the skin for everything above, and the inside of L0, L6 and the flanks
me, done = ARM.open_slots(F, CP, HULL, list(TOP.all_objects)); me.materials.append(M['slot']); o = bpy.data.objects.new("Hull_Slots", me); col("Hull").objects.link(o); o.parent = root
for n, faces in ARM.inner_faces(F, ST).items():
    bm = bmesh.new()
    for f in faces: bm.faces.new([bm.verts.new(p) for p in f])
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=.01); add("Armor_" + n, bm, 'plate', "Hull")
print("armor slots", len(done))
walls = bmesh.new(); n_ = 0                                          # generation 2.6: the PDCs on the nozzle recess fold into wells in its walls
for e in [o for o in COL["Weapons"].objects if o.type == 'EMPTY' and o.get("well") and o.matrix_basis.translation.x >= F.COLLAR["x0"]]:
    mt = e.matrix_basis; nrm = mt.col[2].xyz; tgt = next(o for o in COL["Rear"].objects if o.name == "Collar_" + ("Top" if nrm.z > .5 else "Bottom" if nrm.z < -.5 else "R" if nrm.y > 0 else "L"))
    x0, x1, half, D = e["well"]; bm = bmesh.new(); bm.from_mesh(tgt.data); bm.normal_update()
    assert ARM.cut(bm, walls, [mt @ Vector(q) for q in ((x0, -half, 0), (x1, -half, 0), (x1, half, 0), (x0, half, 0))], nrm, D, True), "no room in the recess for " + e.name
    bm.to_mesh(tgt.data); bm.free(); tgt.data.update(); n_ += 1
me = bpy.data.meshes.new("Collar_Slots"); walls.to_mesh(me); walls.free(); me.materials.append(M['collar']); o = bpy.data.objects.new("Collar_Slots", me); col("Rear").objects.link(o); o.parent = root
print("wells in the nozzle recess", n_)

# exploded view of the whole ship
sp_ = importlib.util.spec_from_file_location("gen2_explode", os.path.join(HERE, "explode.py")); EX = importlib.util.module_from_spec(sp_); sp_.loader.exec_module(EX)
print("exploded view moves", EX.setup(root, TOP.all_objects, XT), "objects")

if F.G28:                                                             # the PDCs that are not there at the start of the game: an empty well under closed doors
    for sid, kind, *_, start in F.hardpoints():
        if kind != "pdc" or start == "occupied": continue
        e = bpy.data.objects[sid]
        for q in e.children_recursive:
            if "_Door_" in q.name:
                fc = next(d for d in q.animation_data.drivers if d.data_path == "rotation_euler"); x_ = fc.driver.expression; q.driver_remove("rotation_euler", 0); drive(q, "rotation_euler", 0, x_ + "*(s<0.5)", (("v", "pdc_extend"), ("s", "game_start")))
                continue
            edge_ = sid.startswith("PDC_")                             # the ones along the edges also hide in the exploded view
            for path in ("hide_viewport", "hide_render"): q.driver_remove(path); drive(q, path, None, "s>0.5 or w>0.01" if edge_ else "s>0.5", (("s", "game_start"),) + ((("w", "explode"),) if edge_ else ()))

# exterior lights. They come after the exploded view, because they hide with it and also have their own switches
for key, t in (("lights_nav", "navigation lights: green right, red left, white at the back, red beacons above and below"), ("lights_white", "white lamps around the hull")):
    root[key] = 1.0; root.id_properties_ui(key).update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = off, 1 = on: " + t)


root["blackout"] = 0.0; root.id_properties_ui("blackout").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="1 = blackout button pressed: every light is off, whatever the other switches say")


def lamp(sd, x, a):
    if sd == "rim": return Matrix.Translation((x, *a)) @ Vector((1, 0, 0)).to_track_quat('Z', 'Y').to_matrix().to_4x4()
    if sd.startswith("collar"): s = 1 if sd[-1] == "r" else -1; return Matrix.Translation((x, s * F.COLLAR["w"], a)) @ Vector((0, s, 0)).to_track_quat('Z', 'Y').to_matrix().to_4x4()
    return facet(x, a, sd)


LIT.build(CP, mat, col("Lights"), root, [(k, lamp(sd, x, a)) for k, sd, x, a in F.lights()])

# ---------------------------------------------------------------- light and camera
env = col("Preview")
for nm, rot, e in (("T2_Key", (48, 0, -38), 3.0), ("T2_Fill", (60, 0, 130), 1.4)):
    l = bpy.data.lights.get(nm) or bpy.data.lights.new(nm, 'SUN'); l.energy = e; l.use_shadow = False
    o = bpy.data.objects.new(nm, l); env.objects.link(o); o.rotation_euler = [math.radians(a) for a in rot]
wd = bpy.data.worlds.get("T2_World") or bpy.data.worlds.new("T2_World")
if wd.node_tree is None: wd.use_nodes = True
next(q for q in wd.node_tree.nodes if q.type == 'BACKGROUND').inputs['Color'].default_value = (0.03, 0.038, 0.052, 1)
sc.world = wd; sc.view_settings.view_transform = 'Standard'
cd = bpy.data.cameras.get("T2_Camera") or bpy.data.cameras.new("T2_Camera"); cd.lens = 42; cd.clip_start = 50; cd.clip_end = 200000
cam = bpy.data.objects.new("T2_Camera", cd); env.objects.link(cam); sc.camera = cam


def look(loc, target): cam.location = loc; cam.rotation_euler = (Vector(target) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()


RENDERS = os.path.join(HERE, "..", "renders", *(["gen2.8"] if F.G28 else [])); os.makedirs(RENDERS, exist_ok=True)
print("objects", len(TOP.all_objects), "| defence points", k, "| outside the hull:", F.check() or "none")
json.dump(dict(note="Weapon cameras: fov_deg is the vertical field of view. Local +Y is where each looks and +Z its up in Blender, glTF -Z forward and +Y up once exported. Positions in the parent node's frame, metres.", cameras=CAMERAS), open(os.path.join(RENDERS, "cameras.json"), "w"), indent=1)
if "--render" in sys.argv:
    out = RENDERS
    json.dump(dict(F.report(), networks=NET.report()), open(os.path.join(out, "stats.json"), "w"), indent=1); root["networks"] = 0.0; root.update_tag()
    json.dump(dict(generation=F.GEN, note="Approved on " + ("2026-12-30" if F.G28 else "2026-12-25") + ". Every weapon position: kind, facet, state at the start of the game (closed, open, occupied, or undecided while the owner has not said), position and outward direction in metres, front -X, right +Y, up +Z.", kinds=F.SLOT_KINDS, counts=F.slot_counts(), slots=SLOTS), open(os.path.join(out, "slots.json"), "w"), indent=1)
    sc.render.film_transparent = False; sc.render.image_settings.file_format = 'PNG'; sc.render.image_settings.color_mode = 'RGBA'
    try: sc.render.engine = 'BLENDER_EEVEE'
    except TypeError as e: print(e)
    tops = {c.name: c for c in TOP.children}

    def only(*names):
        for n, c in tops.items(): c.hide_render = n not in names
    sc.render.resolution_x, sc.render.resolution_y = 1900, 1900; cd.type = 'ORTHO'
    root["crew_explode"] = 1.0; root.update_tag(); only("G2_Crew", "G2_Crew_Labels", "G2_Corridors", "G2_Preview")
    for o in COL["Corridors"].objects: o.hide_render = not o.name.startswith(("Crew_Street", "CDC_", "Crew_Stair")); cd.ortho_scale = 2200; look((XT - 2600, -6800, 6400), (XT, 0, 0))
    sc.render.filepath = os.path.join(out, "crew_open.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    for o in COL["Crew"].objects: o.hide_render = "Maintenance_L" in o.name
    for o in COL["Crew_Labels"].objects: o.hide_render = "Maintenance_L" in o.name
    cd.ortho_scale = 1150; look((XT + 300, -5200, 2300), (XT + 60, 0, 0)); tops["G2_Crew"].hide_render = False; LV = [o for o in COL["Crew"].objects if o.get("deck") != "L3"]
    for o in LV: o.hide_render = True
    for o in COL["Crew_Labels"].objects: o.hide_render = True
    for o in COL["Corridors"].objects: o.hide_render = not o.name.startswith(("Crew_Street_L3", "CDC_"))
    sc.render.resolution_y = 1000; sc.render.filepath = os.path.join(out, "captain.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    cdc = next(o for o in COL["Crew"].objects if o.name == "CDC"); keep_ = cdc.data.materials[0]; cdc.data.materials[0] = mat("CDC_Seen_Through", "ffd34d", 0.16, 0.2)      # generation 2.6: the captain's window, through a see-through CDC
    cd.type = 'PERSP'; cd.clip_start = 5; sc.render.resolution_x, sc.render.resolution_y = 1800, 1100; look((XT - 160, -215, 75), (XT + 85, 0, -3))
    sc.render.filepath = os.path.join(out, "captain_window.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    cdc.hide_render = True; look((XT - 175, -205, 150), (XT + 5, 5, -6))                         # the inside of the CDC, with its walls and ceiling taken away
    sc.render.filepath = os.path.join(out, "cdc_inside.png"); bpy.ops.render.render(write_still=True, scene=sc.name); cdc.hide_render = False
    cdc.data.materials[0] = keep_; bpy.data.materials.remove(bpy.data.materials["T2_CDC_Seen_Through"]); cd.type = 'ORTHO'; cd.clip_start = 50; sc.render.resolution_x = 1900
    for c in ("Crew", "Crew_Labels", "Corridors"):
        for o in COL[c].objects: o.hide_render = False
    root["crew_explode"] = 0.0; root.update_tag(); only("G2_Crew", "G2_Corridors", "G2_Weapons", "G2_Hull", "G2_Hardpoints", "G2_Preview", "G2_Hangars", "G2_Workshops", "G2_Cargo", "G2_Cargo_Ports", "G2_Mission_Slots", "G2_Spare_Modules", "G2_Weapon_Support")
    sc.render.resolution_x, sc.render.resolution_y = 2000, 1100; cd.type = 'PERSP'; look((3900, -3300, 2000), (900, 0, -40))
    sc.render.filepath = os.path.join(out, "ship_crew.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    only(*[q for q in tops if q != "G2_Crew_Labels"]); root["explode"] = 1.0; root.update_tag(); sc.render.resolution_x, sc.render.resolution_y = 2600, 1500; look((-8600, -12200, 8800), (250, 0, -100))
    sc.render.filepath = os.path.join(out, "ship_open.png"); bpy.ops.render.render(write_still=True, scene=sc.name); root["explode"] = 0.0; root.update_tag(); sc.render.resolution_x, sc.render.resolution_y = 2000, 1100
    look((-5600, -3900, 2600), (-1900, 0, 250)); only(*tops); sc.render.filepath = os.path.join(out, "top_gun.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    look((7400, -3900, 2600), (3300, 0, 200)); sc.render.filepath = os.path.join(out, "rear_gun.png"); bpy.ops.render.render(write_still=True, scene=sc.name)      # generation 2.7
    tops["G2_Fire_Arcs"].hide_render = True; look((-2900, -1500, 1250), (-900, 0, 300)); sc.render.filepath = os.path.join(out, "top_gun_close.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    HB = next(q for q in M["hull"].node_tree.nodes if q.type == 'BSDF_PRINCIPLED')

    def solid_hull(on):
        """Generation 2.6: an opaque skin, to see what stands out of it."""
        HB.inputs['Alpha'].default_value = 1.0 if on else 0.14; M["hull"].surface_render_method = 'DITHERED' if on else 'BLENDED'; hl = bpy.data.objects["Hull_Lines"]
        for fc in hl.animation_data.drivers: fc.mute = on if fc.data_path == "hide_render" else fc.mute
        hl.hide_render = on
    solid_hull(True); cd.clip_start = 20; sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
    for tag, v_, t_, view in (("closed", 0.0, 0.0, ((-2600, -900, 900), (-1200, 0, 380))), ("open", 1.0, 0.0, ((-2600, -900, 900), (-1200, 0, 380))), ("turned", 1.0, 1.0, ((-950, -60, 3600), (-1150, 0, 300)))):
        root["top_gun_extend"], root["top_gun_traverse"] = v_, t_; root.update_tag(); look(*view); sc.render.filepath = os.path.join(out, "top_gun_%s.png" % tag); bpy.ops.render.render(write_still=True, scene=sc.name)
    root["top_gun_extend"], root["top_gun_traverse"] = 1.0, 0.0; root.update_tag()
    for tag, v_, t_, view in (("closed", 0.0, 0.0, ((4050, -900, 850), (2650, 0, 360))), ("open", 1.0, 0.0, ((4050, -900, 850), (2650, 0, 360))), ("turned", 1.0, 1.0, ((2400, 60, 3600), (2600, 0, 290)))):      # generation 2.7: the rear gun
        root["rear_gun_extend"], root["rear_gun_traverse"] = v_, t_; root.update_tag(); look(*view); sc.render.filepath = os.path.join(out, "rear_gun_%s.png" % tag); bpy.ops.render.render(write_still=True, scene=sc.name)
    if F.G28:                                                         # generation 2.8: the side guns, from the left, and the radiators on top
        root["rear_gun_extend"], root["rear_gun_traverse"] = 1.0, 0.0; sc.render.resolution_x, sc.render.resolution_y = 2000, 1000; far, near = ((-1250, -2350, 900), (0, -950, 10)), ((-700, -1450, 480), (-420, -960, 170))
        for tag, view, ks in (("side_guns_closed", far, dict(side_extend=0.0)), ("side_guns", far, {}), ("side_guns_turned", far, dict(side_turn=.3, side_spin=.35)), ("side_set_3", near, dict(side_loadout=3)), ("side_set_2_1", near, dict(side_loadout=2)), ("side_set_1_1_1", near, dict(side_loadout=1)),
                              ("radiators_top", ((-1500, -2300, 2000), (750, 0, 380)), dict(radiators=1.0))):
            keep_ = {k_: root[k_] for k_ in ks}
            for k_, v_ in ks.items(): root[k_] = v_
            root.update_tag(); look(*view); sc.render.filepath = os.path.join(out, tag + ".png"); bpy.ops.render.render(write_still=True, scene=sc.name)
            for k_, v_ in keep_.items(): root[k_] = v_
        root.update_tag(); sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
    root["rear_gun_extend"], root["rear_gun_traverse"] = 1.0, 0.0; root["game_start"] = 1.0; root.update_tag()      # generation 2.7: the ship as the game starts, both big guns closed under plates
    for tag, view in (("top", ((-2600, -900, 900), (-1200, 0, 380))), ("rear", ((4050, -900, 850), (2650, 0, 360))), *([("side", ((-1250, -2350, 900), (0, -950, 10)))] if F.G28 else [])): look(*view); sc.render.filepath = os.path.join(out, "start_%s.png" % tag); bpy.ops.render.render(write_still=True, scene=sc.name)
    solid_hull(False); cd.clip_start = 50; sc.render.resolution_x, sc.render.resolution_y = 2000, 1100; look((-7900, -8000, 4700), (-350, 0, -60)); sc.render.filepath = os.path.join(out, "ship_start.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    root["game_start"] = 0.0; root.update_tag()
    for o in list(COL["Fire_Arcs"].objects): bpy.data.objects.remove(o, do_unlink=True)
    bpy.data.collections.remove(COL.pop("Fire_Arcs")); tops.pop("G2_Fire_Arcs")
    look((-7900, -8000, 4700), (-350, 0, -60)); only(*tops); sc.render.filepath = os.path.join(out, "ship.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    root["dock_extend"] = root["dock_inner"] = 1.0; root.update_tag(); cd.clip_start = 5; look((dx - 95, -80, dz - 75), (dx, 0, dz - 8)); sc.render.filepath = os.path.join(out, "docking_port.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    cd.clip_start = 50; root["cargo_front"] = root["cargo_back"] = 1.0; root.update_tag(); look((-3300, -1500, 1500), (-600, 0, 150)); sc.render.filepath = os.path.join(out, "cargo_ports.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    root["cargo_front"] = root["cargo_back"] = 0.0; root["lock_sensors"] = 1.0; root.update_tag(); only("G2_Hull", "G2_Sensors", "G2_Weapons", "G2_Hardpoints", "G2_Preview", "G2_Drives", "G2_Rear", "G2_Radiators"); root["radiators"] = 1.0; root.update_tag(); look((8200, -5200, -2300), (3000, 0, 0)); sc.render.filepath = os.path.join(out, "sensors_back.png"); bpy.ops.render.render(write_still=True, scene=sc.name); root["radiators"] = 0.0; root.update_tag(); only("G2_Hull", "G2_Lights", "G2_Weapons", "G2_Drives", "G2_Rear", "G2_Preview"); look((-7900, -8000, 4700), (-350, 0, -60)); sc.render.filepath = os.path.join(out, "lights.png"); bpy.ops.render.render(write_still=True, scene=sc.name); look((8600, 4600, 2300), (2600, 0, 0)); sc.render.filepath = os.path.join(out, "lights_back.png"); bpy.ops.render.render(write_still=True, scene=sc.name); only("G2_Hull", "G2_Sensors", "G2_Weapons", "G2_Hardpoints", "G2_Preview", "G2_Drives", "G2_Rear"); look((-7900, -8000, 4700), (-350, 0, -60)); sc.render.filepath = os.path.join(out, "sensors.png"); bpy.ops.render.render(write_still=True, scene=sc.name); only(*tops); root["lock_sensors"] = 0.0
    root["dock_extend"] = root["dock_inner"] = 0.0; root.update_tag(); cd.clip_start = 50; sc.render.film_transparent = False
    # generation 2.6: the lines, the pressure zones and the crew floors
    G26 = [o for c in ("Networks", "Nodes", "Rail", "Pressure") for o in COL[c].objects]

    def mute(on):
        for o in G26:
            for fc in o.animation_data.drivers: fc.mute = on
    mute(True)
    for o in G26: o.hide_render = o.name.startswith("Zone_")
    only("G2_Hull", "G2_Networks", "G2_Nodes", "G2_Rail", "G2_Preview"); sc.render.resolution_x, sc.render.resolution_y = 2600, 1300; cd.type = 'PERSP'
    look((-6900, -7600, 4200), (-300, 0, -60)); sc.render.filepath = os.path.join(out, "networks.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    look((-1400, -3300, 1500), (1000, 0, 0)); sc.render.filepath = os.path.join(out, "networks_citadel.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    for o in COL["Pressure"].objects: o.hide_render = False
    only("G2_Hull", "G2_Pressure", "G2_Preview"); look((-6900, -7600, 4200), (-300, 0, -60)); sc.render.filepath = os.path.join(out, "pressure.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    keep = ("Crew_Water", "Air_Reserve", "Local_Power", "Turret_Cooling", "Power_Distribution", "Dock_Hall")
    only("G2_Crew", "G2_Corridors", "G2_Heavy", "G2_Docking", "G2_Networks", "G2_Nodes", "G2_Preview")
    for o in COL["Heavy"].objects: o.hide_render = not o.name.startswith(keep) or o.name.endswith("_R")
    for o in COL["Crew"].objects: o.hide_render = o.name.endswith("_R")
    for o in COL["Corridors"].objects: o.hide_render = not o.name.startswith(("Crew_Street", "CDC_", "Crew_Stair", "Dock_Stairs")) or o.name.endswith("_R")
    for o in COL["Networks"].objects: o.hide_render = not o.name.startswith(("Net_Route_C", "Net_Feed_Life", "Net_Feed_Air", "Net_Feed_Local", "Net_Feed_Turret")) or o.name.endswith("_R")
    for o in COL["Nodes"].objects: o.hide_render = not o.name.startswith(("Node_District", "Airlock_District")) or o.name.endswith("_R")
    for o in COL["Docking"].objects: o.hide_render = False
    cd.type = 'ORTHO'; cd.ortho_scale = 1060; sc.render.resolution_x, sc.render.resolution_y = 2400, 900; look((XT, -6000, 0), (XT, 0, 0))
    sc.render.filepath = os.path.join(out, "crew_floors.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    # the ammunition feed: magazines, lines, gates and weapons
    only("G2_Hull", "G2_Networks", "G2_Weapons", "G2_Heavy", "G2_Mission_Slots", "G2_Weapon_Support", "G2_Preview")
    for o in COL["Networks"].objects: o.hide_render = not (o.get("kind") in NET.AMMO or o.name.startswith("Net_Gate"))
    for c, keep in (("Heavy", ("Magazine_",)), ("Mission_Slots", ("PDC_Magazine",)), ("Weapon_Support", ("Rear_Ammo", "Front_Magazine"))):
        for o in COL[c].objects: o.hide_render = not o.name.startswith(keep)
    cd.type = 'PERSP'; sc.render.resolution_x, sc.render.resolution_y = 2600, 1300
    look((-6900, -7600, 4200), (-300, 0, -60)); sc.render.filepath = os.path.join(out, "ammo.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    look((-1500, -3400, 1700), (900, 0, 0)); sc.render.filepath = os.path.join(out, "ammo_citadel.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    # a front gun, the 8-barrel PDCs and a pair of cameras, close up
    only("G2_Hull", "G2_Weapons", "G2_Cameras", "G2_Preview"); cd.clip_start = 5; sc.render.resolution_x, sc.render.resolution_y = 2000, 1100
    look((-3330, -1330, 330), (-2800, -760, 30)); sc.render.filepath = os.path.join(out, "front_gun.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    look((-2290, -1080, 250), (-1970, -800, 185)); sc.render.filepath = os.path.join(out, "pdc_camera.png"); bpy.ops.render.render(write_still=True, scene=sc.name)
    mt = next(o for o in COL["Weapons"].objects if o.name == "PDC_030").matrix_basis; p_, u_, w_, n_ = mt.translation, mt.col[0].xyz, mt.col[1].xyz, mt.col[2].xyz      # generation 2.6: one PDC, from closed to aimed
    look(p_ + n_ * 120 - u_ * 110 + w_ * 25, p_ + n_ * 10 - u_ * 10); sc.render.resolution_x, sc.render.resolution_y = 1300, 850; cd.clip_start = 2; solid_hull(True)
    for tag, v_, a_ in (("closed", 0.0, 0.0), ("rising", 0.6, 0.0), ("open", 1.0, 0.0), ("aimed", 1.0, 0.18)):
        root["pdc_extend"], root["pdc_aim"] = v_, a_; root.update_tag(); sc.render.filepath = os.path.join(out, "pdc_%s.png" % tag); bpy.ops.render.render(write_still=True, scene=sc.name)
    root["pdc_extend"], root["pdc_aim"] = 1.0, 0.0; root.update_tag(); cd.clip_start = 50; sc.render.resolution_x, sc.render.resolution_y = 2000, 1100; solid_hull(False)
    for c in COL.values():
        for o in c.objects:
            if not o.animation_data or not any(fc.data_path == "hide_render" for fc in o.animation_data.drivers): o.hide_render = False
    mute(False); root["networks"] = 1.0; root.update_tag(); sc.render.resolution_x, sc.render.resolution_y = 1920, 1080
# the timeline explodes the ship: frame 0 = as built, 100 = pulled apart, 200 = as built again
sc.frame_start, sc.frame_end = 0, 200
for f_, v_ in ((0, 0.0), (100, 1.0), (200, 0.0)): root["explode"] = v_; root.keyframe_insert('["explode"]', frame=f_)
sc.frame_set(0)
cd.type = 'PERSP'; look((-7900, -8000, 4700), (-350, 0, -60))
for w in bpy.context.window_manager.windows:                    # open on the whole ship, from the camera's side, with room for all 10 km of it
    w.scene = sc
    for a in w.screen.areas:
        if a.type == 'VIEW_3D':
            v = a.spaces[0]; v.clip_start, v.clip_end = 5, 200000; r = v.region_3d; r.view_perspective = 'PERSP'
            r.view_location = (-350, 0, -60); r.view_rotation = cam.rotation_euler.to_quaternion(); r.view_distance = (Vector((-7900, -8000, 4700)) - Vector((-350, 0, -60))).length
if bpy.app.background:
    if bpy.context.window: bpy.context.window.scene = sc
    if "--save" in sys.argv: bpy.ops.wm.save_as_mainfile(filepath=sys.argv[sys.argv.index("--save") + 1], compress=True)
