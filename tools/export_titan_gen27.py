"""Shared Titan 2.7 and 2.8 game export. Only the staging directory is written.

    blender -b titan-gen2.8.blend --python-exit-code 1 --python export_titan_gen27.py -- STAGE fuso_layout.py turret_spec.json

What it adds to tools/export_titan.py, which it reuses:
- the top gun and the rear gun as moving parts: a mount (the gunhouse and its lift, which extends and traverses) and a cradle (the barrels,
  which elevate), with their pivots, axes, closed and open poses and authored limits in big-guns.json;
- the 16 weapon cameras inside the part that moves them: the traverse part of each main turret, the elevation part of each front gun,
  and the cradle of each big gun. Their poses, read back from the exported files, are in cameras.json;
- the four selectable weapons keep their ids, files and order;
- what the model hides stays out of the game, because the glTF exporter would take it along. TITAN_LOADOUT chooses the ship of 2.8: "start", the default,
  is the one the game starts with (one gun on each main turret, no side guns, some of the PDCs), and "full" is the one drawn, with every weapon;
- with "start", what the game can install while it runs comes as parts of its own: the two outer guns of each main turret, and for each flank
  what stands on its side sets, once per loadout, doors included.
No mass, power or torque is given for the big guns: the source has none.
"""
import json
import math
import os
import re
import runpy
import struct
import sys
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_titan as base
import titan_finish
from temporary_hull import dress
from titan_scene import INSTALLABLE, check_hull, check_weapons

GUNS = (("Top_Gun", "top_gun", "top-gun"), ("Rear_Gun", "rear_gun", "rear-gun"))
LEFT_OUT = ("G2_Networks", "G2_Nodes", "G2_Rail", "G2_Pressure", "G2_Crew_Labels")      # shown only by their own switches in Blender; not part of the game's ship


def gl(v): return [round(c, 4) + 0.0 for c in base.gltf_position(Vector(v))]


STABLE = dict(top_gun_mount="a71c3e90d5b24f68", top_gun_cradle="4be09d27c61f8a35", top_gun_start_plate="d3f58a1e07c94b26",      # entity ids of the scene's new parts, fixed so that every run gives the same scene
              rear_gun_mount="6c2e94b1f8a07d53", rear_gun_cradle="e85b17d4a3c26f90", rear_gun_start_plate="19f7c6a02eb4d835")


def adopt(child, parent):
    """Puts child under parent and keeps it where it is."""
    w = child.matrix_world.copy(); child.parent = parent; child.matrix_parent_inverse = Matrix.Identity(4); child.matrix_world = w


def installable(file, position, shown=False):
    e = base.placement(INSTALLABLE[file], file.replace("-", " ").capitalize(), file + ".glb", base.gltf_position(position)); e["components"]["StaticModel3D"]["visible"] = shown
    return e


def outer_guns(stage, scene, weapon):
    """The guns a main turret does not start with, around the same pivot as the one it has. They move with it."""
    outer = [base.find(scene, n) for n in weapon["barrels"] if n != weapon["barrels"][1]]; middle = base.find(scene, weapon["barrels"][1]); file = weapon["file"] + "-outer-guns"
    out = (base.find(scene, weapon["body"]).matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized(); d = (middle.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized(); pivot = middle.matrix_world.translation.copy()
    export_part(stage / (file + ".glb"), outer, pivot, {"pixie_role": "sim_joint", "pixie_id": weapon["id"] + "_outer_guns", "joint": "hinge", "axis": base.gltf_axis(d.cross(out))})
    return installable(file, pivot)


def side_guns(stage, scene, root):
    """What stands on the side sets, as one mesh for each flank and loadout, and then takes the sets out of the hull. Empty sets only show their doors."""
    entities = []
    for f, side in (("R", "starboard"), ("L", "port")):
        sets = [o for o in scene.objects if o.type == "EMPTY" and re.fullmatch(r"Side_Set_%s_\d+" % f, o.name)]; pivot = sum((o.matrix_world.translation for o in sets), Vector()) / len(sets)
        for name, start, load in (("empty", 1.0, 0), ("one", 0.0, 1), ("two", 0.0, 2), ("three", 0.0, 3)):
            root["game_start"], root["side_loadout"] = start, load; root.update_tag(); bpy.context.view_layer.update(); graph = bpy.context.evaluated_depsgraph_get(); bm = bmesh.new(); materials = []
            for o in [o for o in scene.objects if o.type == "MESH" and o.name.startswith("Side_Set_%s_" % f) and (name != "empty" or "_Door_" in o.name)]:
                e = o.evaluated_get(graph)
                if e.hide_render: continue
                mesh = bpy.data.meshes.new_from_object(e); mesh.transform(Matrix.Translation(-pivot) @ e.matrix_world); slots = []
                for m in mesh.materials: slots.append(materials.index(m.original) if m.original in materials else (materials.append(m.original), len(materials) - 1)[1])
                for face in mesh.polygons: face.material_index = slots[face.material_index]
                bm.from_mesh(mesh); bpy.data.meshes.remove(mesh)
            file = f"side-guns-{side}-{name}"; mesh = bpy.data.meshes.new(file); bmesh.ops.triangulate(bm, faces=bm.faces); bm.to_mesh(mesh)
            if any(base.height([v.co for v in t.verts]) < 1e-4 for t in bm.faces): raise ValueError(f"{file} has flat triangles")
            bm.free()
            for m in materials: mesh.materials.append(m)
            whole = bpy.data.objects.new(file, mesh); scene.collection.objects.link(whole); whole.matrix_world = Matrix.Translation(pivot); bpy.context.view_layer.update()
            export_part(stage / (file + ".glb"), [whole], pivot, {"pixie_role": "ship_part", "pixie_id": file.replace("-", "_"), "group": "side_guns_" + side}); entities.append(installable(file, pivot, name == "empty"))
    root["game_start"], root["side_loadout"] = 0.0, 0; root.update_tag()
    for o in [o for o in scene.objects if o.name.startswith("Side_Set_")]: bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.update(); return entities


def leave_out_hidden(scene, root, start):
    """Takes out everything the model hides, and keeps the doors where they stand. Not the big guns nor their plates: the game itself shows one or the other."""
    root["game_start"] = 1.0 if start else 0.0; root.update_tag(); bpy.context.view_layer.update(); graph = bpy.context.evaluated_depsgraph_get()
    seen = {o: o.evaluated_get(graph) for o in scene.objects if not o.name.startswith(("Top_Gun", "Rear_Gun"))}
    hidden = [o for o, e in seen.items() if o.type == "MESH" and e.hide_render]
    doors = {o: e.matrix_world.copy() for o, e in seen.items() if "_Door_" in o.name and o.animation_data}
    root["game_start"] = 0.0; root.update_tag(); count = len(hidden); carriers = {o.parent.name for o in hidden if o.parent and o.parent.type == "EMPTY"}
    for o in hidden: bpy.data.objects.remove(o, do_unlink=True)
    for o, pose in doors.items(): o.animation_data_clear(); o.matrix_world = pose
    for name in sorted(carriers):                                       # the empties that only carried them
        family = [o for o in (scene.objects.get(name),) if o]; family += [c for o in family for c in o.children_recursive]
        if not any(o.type == "MESH" or "pixie_role" in o for o in family):
            for o in family: bpy.data.objects.remove(o, do_unlink=True)
    bpy.context.view_layer.update(); print("LEFT_OUT", count, "hidden parts")


def export_part(path, tops, pivot, joint):
    """One moving part around its pivot, with everything under it. Like export_titan.export_moving_part, but children stay children."""
    bpy.ops.object.select_all(action="DESELECT"); relative = Matrix.Translation(-pivot)
    for o in tops:
        pose = o.matrix_world.copy(); o.animation_data_clear(); o.parent = None; o.delta_location = (0, 0, 0); o.matrix_world = relative @ pose
        for k, v in joint.items(): o[k] = v
    bpy.context.view_layer.update(); chosen = set()
    for o in tops: chosen.add(o); chosen.update(o.children_recursive)
    for o in chosen:
        if o.animation_data: o.animation_data_clear()
        o.hide_render = o.hide_viewport = False; o.hide_set(False); o.select_set(True)
    base.export_glb(path, selection_only=True)
    for o in chosen: bpy.data.objects.remove(o, do_unlink=True)


def read_cameras(path):
    """Camera nodes of an exported part: position and rotation in the part's frame, which is its pivot."""
    data = Path(path).read_bytes(); gltf = json.loads(data[20:20 + struct.unpack_from("<I", data, 12)[0]]); out = []

    def walk(i, p, q):
        n = gltf["nodes"][i]; p = [a + b for a, b in zip(p, base_turn(q, n.get("translation", (0, 0, 0))))]; q = base_join(q, n.get("rotation", (0, 0, 0, 1))); ex = n.get("extras") or {}
        if ex.get("pixie_role") == "camera": out.append(dict(id=ex["pixie_id"], node=n["name"], position=[round(v, 3) for v in p], rotation_xyzw=[round(v, 6) for v in q], fov_deg=ex.get("fov_deg"), visible_when=ex.get("visible_when")))
        for c in n.get("children", ()): walk(c, p, q)
    for r in gltf["scenes"][0]["nodes"]: walk(r, [0, 0, 0], [0, 0, 0, 1])
    return out


def base_turn(q, v):
    x, y, z, w = q; t = [2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])]
    return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]


def base_join(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


def main():
    stage, layout_path, turret_study = (Path(v) for v in sys.argv[-3:]); stage.mkdir(parents=True, exist_ok=True)
    source = Path(bpy.data.filepath)
    version = source.stem.removeprefix("titan-gen")
    if version not in ("2.7", "2.8"):
        raise ValueError(f"Expected the versioned Titan 2.7 or 2.8 source, got {source.name}")
    os.environ["TITAN_GEN"] = version
    loadout = os.environ.get("TITAN_LOADOUT") or ("start" if version == "2.8" else "full")
    if loadout not in ("start", "full") or (loadout == "start" and version != "2.8"):
        raise ValueError(f"Titan {version} has no loadout called {loadout}")
    scene = bpy.data.scenes["Titan_Gen2"]
    if bpy.context.window: bpy.context.window.scene = scene
    scene.frame_set(0); root = scene.objects["TITAN_GEN2"]
    for prop in ("explode", "crew_explode", "dock_extend", "dock_inner", "cargo_front", "cargo_back", "lock_sensors", "radiators", "game_start", "top_gun_traverse", "rear_gun_traverse", "pdc_aim", "networks", "pressure", "interceptors"):
        if prop in root: root[prop] = 0.0
    for prop in ("top_gun_extend", "rear_gun_extend", "pdc_extend"): root[prop] = 1.0      # the big guns in their rest pose for the export: out, not turned
    root.update_tag(); bpy.context.view_layer.update()
    layout = runpy.run_path(str(layout_path)); F = layout
    if layout["GEN"] != version:
        raise ValueError(f"Layout does not match {source.name}")
    root["titan_generation"] = version
    finish = titan_finish if version == "2.8" else None
    if finish:
        finish.exterior(scene)
    for c in LEFT_OUT:
        col = bpy.data.collections.get(c)
        if col:
            for o in list(col.objects): bpy.data.objects.remove(o, do_unlink=True)
    extra = []; outer = {}
    if loadout == "start":
        for weapon in base.WEAPONS[:2]: extra.append(outer_guns(stage, scene, weapon)); outer[weapon["id"]] = f'models/{weapon["file"]}-outer-guns.glb'
        extra += side_guns(stage, scene, root)
    leave_out_hidden(scene, root, loadout == "start")
    dress(scene, finish, layout)
    # Generation 2.6 left slivers in the nozzle recess's walls, where the PDC wells are cut: take them out
    for o in [q for q in scene.objects if q.type == "MESH"]:
        o.data.calc_loop_triangles(); vs = o.data.vertices
        if not any(base.height([vs[i].co for i in t.vertices]) < 1e-4 for t in o.data.loop_triangles): continue
        bm = bmesh.new(); bm.from_mesh(o.data); bmesh.ops.triangulate(bm, faces=bm.faces)
        flat = [f for f in bm.faces if base.height([v.co for v in f.verts]) < 1e-4]; bmesh.ops.delete(bm, geom=flat, context="FACES_ONLY"); bm.to_mesh(o.data); bm.free(); print("CLEANED", o.name, len(flat))
    base.reject_flat_triangles(scene)
    for obj in scene.objects:
        if obj.get("pixie_role") == "socket": obj["pixie_role"] = "ship_hardpoint"

    entities = [base.placement("151d83d3204b71b5", f"Titan Gen{version}", "titan-gen2-current.glb", (0, 0, 0))]; weapons = []; cameras = {}
    for weapon in base.WEAPONS:                                       # the four selectable weapons, as the current export makes them, with their cameras
        body = base.find(scene, weapon["body"]); most = len(weapon["barrels"]); weapon = dict(weapon, barrels=[n for n in weapon["barrels"] if n in scene.objects], most=most, outer=outer.get(weapon["id"], ""))
        barrels = [base.find(scene, n) for n in weapon["barrels"]]; middle = barrels[len(barrels) // 2]
        outwards = (body.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized(); direction = (middle.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized()
        tp, ep = body.matrix_world.translation.copy(), middle.matrix_world.translation.copy()
        weapon = dict(weapon, traverse_axis=base.gltf_axis(outwards), elevation_axis=base.gltf_axis(direction.cross(outwards)), nominal=math.degrees(math.asin(direction.dot(outwards)))); weapons.append(weapon)
        side = weapon["body"][-1]; holder = scene.objects.get(("Main_Turret_%s_Cameras" if weapon["body"].startswith("Main") else "Front_Gun_%s_Cameras") % side)
        carrier = body if weapon["body"].startswith("Main") else middle      # turrets: the traverse part; front guns: the elevation part
        if holder:
            for cam in list(holder.children): adopt(cam, carrier)
            bpy.data.objects.remove(holder, do_unlink=True)
        mount = bpy.data.objects.new("Mount_" + weapon["name"].replace(" ", "_"), None); scene.collection.objects.link(mount); mount.parent = root; mount.matrix_world = Matrix.Translation(tp)
        mount["pixie_role"], mount["pixie_id"] = "ship_hardpoint", weapon["id"] + "_mount"; mount["axis"] = weapon["traverse_axis"]
        for part, objects, pivot, entity, title in (("traverse", [body], tp, 0, 0), ("elevation", barrels, ep, 1, 1)):
            file = f'{weapon["file"]}-{part}.glb'
            export_part(stage / file, objects, pivot, {"pixie_role": "sim_joint", "pixie_id": f'{weapon["id"]}_{part}', "joint": "hinge", "axis": weapon[part + "_axis"]})
            entities.append(base.placement(weapon["entities"][entity], weapon["titles"][title], file, base.gltf_position(pivot)))
            if c := read_cameras(stage / file): cameras[file] = dict(part=f'{weapon["id"]}_{part}', pivot=gl(pivot), cameras=c)

    big = []
    for name, ident, file in GUNS:                                    # the top gun and the rear gun: a mount that extends and traverses, a cradle that elevates
        g = F["TOP_GUN"] if name == "Top_Gun" else F["REAR_GUN"]; P = F["top_gun_poses"](g); (xo, zo, eo), (xc, zc, ec) = P["open"], P["closed"]
        mount, cradle = scene.objects[name + "_Mount"], scene.objects[name + "_Cradle"]; pivot = mount.matrix_world.translation.copy()
        up = (mount.matrix_world.to_3x3() @ Vector((0, 0, 1))).normalized(); hinge = (cradle.matrix_world.to_3x3() @ Vector((0, 1, 0))).normalized()
        muzzle = (cradle.matrix_world.to_3x3() @ Vector((-1, 0, 0))).normalized(); slide = (Vector((xo, 0, zo)) - Vector((xc, 0, zc))).normalized()
        info = dict(id=ident, slot="Rear_Gun" if name == "Rear_Gun" else "Top_Gun", files=dict(mount=f"{file}-mount.glb", cradle=f"{file}-cradle.glb"),
                    mount=dict(pivot_open=gl((xo, 0, zo)), pivot_closed=gl((xc, 0, zc)), extend_axis=list(base.gltf_axis(slide)), extend_m=round((Vector((xo, 0, zo)) - Vector((xc, 0, zc))).length, 3),
                               traverse_axis=list(base.gltf_axis(up)), traverse_deg=[-float(g["traverse"]), float(g["traverse"])], traverse_only_when="fully extended"),
                    cradle=dict(pivot=gl(pivot), elevation_axis=list(base.gltf_axis(hinge)), muzzle_at_rest=list(base.gltf_axis(muzzle)), elevation_rest_deg=round(eo, 3), elevation_closed_deg=round(ec, 3),
                                elevation_limits_deg=[float(g["low"]), float(g["high"])], positive="raises the barrels away from the hull"),
                    rest="exported extended, not turned, at the rest elevation", not_in_source=["mass", "power", "torque"])
        export_part(stage / f"{file}-mount.glb", [scene.objects[name], scene.objects[name + "_Base"]], pivot, {"pixie_role": "sim_joint", "pixie_id": ident + "_mount", "joint": "slide_and_hinge", "axis": info["mount"]["traverse_axis"]})
        cradle.animation_data_clear(); cp = cradle.matrix_world.translation.copy()
        export_part(stage / f"{file}-cradle.glb", [cradle], cp, {"pixie_role": "sim_joint", "pixie_id": ident + "_cradle", "joint": "hinge", "axis": info["cradle"]["elevation_axis"]})
        bpy.data.objects.remove(mount, do_unlink=True)
        cameras[f"{file}-cradle.glb"] = dict(part=ident + "_cradle", pivot=gl(cp), cameras=read_cameras(stage / f"{file}-cradle.glb"))
        for part in ("mount", "cradle"):                               # the proposal's scene starts as the game does: the plate on, the gun off
            e = base.placement(STABLE[f"{ident}_{part}"], "%s %s" % (name.replace("_", " "), part), f"{file}-{part}.glb", base.gltf_position(pivot)); e["components"]["StaticModel3D"]["visible"] = False; entities.append(e)
        plate = scene.objects[name + "_Start_Plate"]; plate.animation_data_clear(); vs = [plate.matrix_world @ v.co for v in plate.data.vertices]
        centre = Vector(((min(v.x for v in vs) + max(v.x for v in vs)) / 2, 0, max(v.z for v in vs)))      # the plate's own pivot: the middle of its length, on its highest point
        export_part(stage / f"{file}-start-plate.glb", [plate], centre, {"pixie_role": "ship_part", "pixie_id": ident + "_start_plate", "group": "game_start"})
        entities.append(base.placement(STABLE[ident + "_start_plate"], "%s start plate" % name.replace("_", " "), f"{file}-start-plate.glb", base.gltf_position(centre)))
        info["start_plate"] = dict(file=f"{file}-start-plate.glb", pivot=gl(centre), shown_at_start=True)
        big.append(info)

    entities += extra
    base.mark_ship_parts(scene, root, layout); bpy.context.view_layer.update()
    base.export_glb(stage / "titan-gen2-current.glb")
    check_hull(stage / "titan-gen2-current.glb", layout)
    if version == "2.8": check_weapons(stage / "titan-gen2-current.glb", layout, loadout)
    base.stage_main_scene(stage, entities)
    (stage / "TitanWeaponBindings.hpp").write_text(base.weapon_header(weapons), encoding="utf-8")
    (stage / "big-guns.json").write_text(json.dumps(dict(note=f"Generation {version}. glTF axes, metres, degrees. Pivots in ship space.", guns=big), indent=1), encoding="utf-8")
    (stage / "cameras.json").write_text(json.dumps(dict(note="Each camera's pose in the frame of the part that moves it, whose origin is the part's pivot. Cameras look along local -Z with +Y up. fov_deg is vertical.", parts=cameras), indent=1), encoding="utf-8")
    pitch = F["pitch"](F["mass"](), F["THRUST"]); spec = json.loads(turret_study.read_text(encoding="utf-8")); nominal = weapons[0]["nominal"]
    figures = {"kShipCenterX": pitch["com"], "kShipPitchAcceleration": pitch["alpha"], "kNominalElevationDegrees": nominal, **base.turret_figures(spec, nominal)}
    (stage / "TitanAssetData.hpp").write_text("#pragma once\n\n// Generated from the assembled Titan and the provisional mass studies.\nnamespace titan_asset {\n" + "\n".join(f"inline constexpr double {k} = {v:.12g};" for k, v in figures.items()) + "\n}\n", encoding="utf-8")
    print("TITAN_GEN" + version.replace(".", "") + "_EXPORT " + json.dumps({"loadout": loadout, "guns": {w["id"]: "%d of %d" % (len(w["barrels"]), w["most"]) for w in weapons}, "big_guns": [b["id"] for b in big], "camera_parts": len(cameras), "cameras": sum(len(v["cameras"]) for v in cameras.values()), **figures}))


main()
