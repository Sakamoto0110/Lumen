"""Ring camera and scale reference for the design review, in Blender metres.

The room and the old console come from the checkout. A missing balcony is
mirrored in memory only. Nothing in this module writes back to the game.
"""

import math
from pathlib import Path

import bmesh
import bpy
from mathutils import Matrix, Vector


def _place(name, data, location=(0, 0, 0), parent=None):
    obj = bpy.data.objects.new(name, data)
    bpy.context.scene.collection.objects.link(obj)
    obj.parent = parent
    obj.location = location
    return obj


def _import(path, translation=(0, 0, 0)):
    old = set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(path))
    parts = set(bpy.data.objects) - old
    for obj in parts:
        if obj.parent is None:
            obj.location += Vector(translation)
    return parts


def _complete_balcony(room):
    """Use the real deck's plate pitch, UVs, toe boards and framing."""
    deck = room["Ring_Deck_Plates"]
    if any(5.9 < v.co.y < 6.1 and abs(v.co.x) < 5 and v.co.z > 3.9
           for v in deck.data.vertices):
        return
    for kind in ("Ring_Deck_Plates", "Ring_Joists", "Ring_Toe_Boards",
                 "Ring_Edge_Beams", "Scaffold_Rails", "Scaffold_Posts"):
        mesh = room[kind].data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        remove, copy = [], []
        for face in bm.faces:
            xs, ys, zs = zip(*(v.co for v in face.verts))
            ax = max(abs(x) for x in xs)
            if kind in ("Ring_Deck_Plates", "Ring_Joists"):
                if ax < 4.81 and min(ys) >= -8.01 and max(ys) < -5.98 and max(zs) <= 4.01:
                    copy.append(face)
            elif kind == "Scaffold_Posts":
                if ax < 4.1 and min(ys) > 7.9:
                    remove.append(face)
                if ax < 4.9 and min(ys) > -6.1 and max(ys) < -5.9:
                    copy.append(face)
            elif min(zs) >= 3.63 and max(zs) < 5.11:
                if min(ys) > 7.91 and max(ys) < 8.09:
                    remove.append(face)
                if min(ys) > -8.09 and (max(ys) < -7.91 or (ax < 4.9 and max(ys) < -5.9)):
                    copy.append(face)
        if remove:
            bmesh.ops.delete(bm, geom=remove, context="FACES")
        mirrored = bmesh.ops.duplicate(bm, geom=copy)["geom"]
        for vert in mirrored:
            if isinstance(vert, bmesh.types.BMVert):
                vert.co.y *= -1
        bmesh.ops.reverse_faces(bm, faces=[f for f in mirrored if isinstance(f, bmesh.types.BMFace)])
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()


def _finish(name, rgb, roughness=.55, metal=0., luminance=0.):
    material = bpy.data.materials.new("Deck crew / " + name)
    material.use_nodes = True
    bsdf = next(n for n in material.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
    bsdf.inputs["Base Color"].default_value = (*rgb, 1)
    bsdf.inputs["Roughness"].default_value = roughness
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Emission Color"].default_value = (*rgb, 1)
    bsdf.inputs["Emission Strength"].default_value = luminance
    return material


def _crew_member(location, yaw):
    """A 1.80 m watchkeeper in a pressure suit, facing local -Y."""
    parent = _place("Watchkeeper / 1.80 m", None, location)
    parent.rotation_euler.z = math.radians(yaw)
    navy = _finish("Canvas", (.032, .070, .098), .79)
    cloth = _finish("Aramid", (.108, .165, .18), .77)
    black = _finish("Rubber", (.011, .018, .024), .69)
    steel = _finish("Aluminium", (.25, .31, .35), .38, .72)
    white = _finish("Porcelain", (.76, .72, .61), .34, .18)
    signal = _finish("Persimmon", (.88, .146, .027), .5)
    visor = _finish("Visor", (.02, .067, .091), .18, .7)
    strip = _finish("Marker", (.54, .97, .95), .25, .12, 1.6)

    def piece(name, verts, faces, mat, smooth=False):
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(verts, [], faces)
        mesh.materials.append(mat)
        if smooth:
            for face in mesh.polygons:
                face.use_smooth = True
        mesh.update()
        return _place(name, mesh, parent=parent)

    def loft(name, profile, mat, sides=20):
        # Each transverse slice is z, x, y, half-width, half-depth.
        verts, faces = [], []
        for z, x, y, w, d in profile:
            for i in range(sides):
                a = math.tau * i / sides
                verts.append((x + w * math.cos(a), y + d * math.sin(a), z))
        for row in range(len(profile) - 1):
            for i in range(sides):
                a, b = row * sides + i, row * sides + (i + 1) % sides
                faces.append((a, b, b + sides, a + sides))
        faces.extend((tuple(reversed(range(sides))), tuple(range(len(verts) - sides, len(verts)))))
        return piece(name, verts, faces, mat, True)

    def panel(name, at, size, mat, bevel=.008, tilt=(0, 0, 0)):
        verts = [(x * size[0] / 2, y * size[1] / 2, z * size[2] / 2)
                 for z in (-1, 1) for y in (-1, 1) for x in (-1, 1)]
        faces = [(3, 2, 0, 1), (4, 6, 7, 5), (0, 4, 5, 1), (3, 7, 6, 2), (0, 2, 6, 4), (5, 7, 3, 1)]
        obj = piece(name, verts, [tuple(reversed(f)) for f in faces], mat)
        obj.location, obj.rotation_euler = at, tilt
        mod = obj.modifiers.new("Radiused edges", "BEVEL")
        mod.width, mod.segments = bevel, 3
        mod.harden_normals = True
        return obj

    for side in (-1, 1):
        x, y = side * .155, side * .09
        panel("Tread", (x, y - .038, .028), (.137, .296, .056), black, .021)
        panel("Toe cap", (x, y - .066, .077), (.128, .216, .077), navy, .032)
        loft("High boot", [
            (.043, x, y, .067, .106), (.111, x, y, .065, .093),
            (.149, x, y, .057, .067), (.188, x, y, .064, .069),
            (.217, x, y, .063, .071)], black)
        loft("Calf", [
            (.19, x, y, .061, .068), (.218, x, y, .067, .076),
            (.242, x, y, .071, .079), (.265, x, y, .063, .073),
            (.358, x * .925, y * .91, .079, .085),
            (.443, x * .9, y * .74 - .025, .063, .078),
            (.52, x * .864, y * .65 - .041, .064, .078)], cloth)
        loft("Reflective cuff", [(.212, x, y, .068, .078), (.231, x, y, .071, .081)], white)
        loft("Knee", [
            (.452, x * .91, y * .72 - .026, .069, .078),
            (.508, x * .86, y * .65 - .041, .071, .083),
            (.565, x * .80, y * .57 - .033, .077, .086)], black)
        panel("Knee shell", (x * .86, y * .65 - .11, .504), (.109, .046, .123), navy, .019)
        loft("Trouser", [
            (.533, x * .83, y * .64 - .034, .072, .084),
            (.58, x * .794, y * .56 - .024, .084, .093),
            (.61, x * .774, y * .49 - .022, .078, .092),
            (.688, x * .718, y * .39 - .014, .092, .106),
            (.84, x * .635, y * .2, .106, .117),
            (.971, x * .58, 0, .079, .102)], navy)
        panel("Utility pocket", (.193 * side, y * .36, .709), (.052, .131, .163), cloth, .014, (0, side * -.11, 0))
        panel("Flap", (.215 * side, y * .36, .762), (.021, .133, .051), navy)

    loft("Jacket", [
        (.814, 0, .0, .147, .095), (.888, 0, .015, .194, .118),
        (.98, 0, .014, .181, .116), (1.032, 0, .009, .166, .103),
        (1.105, 0, .008, .176, .117), (1.262, 0, -.006, .208, .124),
        (1.378, 0, -.011, .224, .132), (1.428, 0, -.014, .198, .111),
        (1.476, 0, -.021, .115, .096)], navy)
    loft("Equipment belt", [(.94, 0, .012, .195, .129), (1.022, 0, .012, .186, .122)], black)
    for i in range(-2, 3):
        a = i * .56
        panel("Case", (.185 * math.sin(a), .012 + .122 * math.cos(a), .982),
              (.078, .052, .089), cloth if i else steel, .009, (0, 0, -a))
    for s in (-1, 1):
        # Relaxed elbows. The left hand is brought forward to the belt.
        forward = s < 0
        x, dx, dy = .264 * s, (-.162 if forward else .244), (-.163 if forward else -.104)
        loft("Upper arm", [
            (1.073, x, .018, .061, .065), (1.119, x, .016, .066, .071),
            (1.173, .26 * s, .014, .065, .069), (1.218, .255 * s, .009, .073, .078),
            (1.327, .24 * s, -.014, .078, .094), (1.403, .222 * s, -.016, .07, .09),
            (1.428, .202 * s, -.016, .051, .064)], cloth)
        loft("High visibility yoke", [
            (1.304, .246 * s, -.014, .078, .096), (1.335, .24 * s, -.014, .081, .098),
            (1.407, .22 * s, -.016, .074, .091), (1.44, .198 * s, -.016, .047, .065)], signal)
        loft("Grade stripe", [(1.252, .251 * s, 0, .076, .088), (1.278, .248 * s, -.009, .077, .094)], white)
        loft("Elbow", [(1.018, x, -.016, .059, .065), (1.095, x, .018, .067, .073),
                      (1.136, x, .017, .065, .073)], black)
        z = .86 if forward else .818
        loft("Forearm", [
            (z, dx, dy, .048, .049), (z + .033, dx, dy, .054, .064),
            (z + .095, dx * .56 + x * .44, dy * .6, .063, .074),
            (1.034, x, -.024, .065, .083), (1.08, x, .017, .062, .072)], navy)
        loft("Cuff", [(z - .012, dx, dy, .051, .055), (z + .047, dx, dy, .056, .071)], black)
        loft("Orange tab", [(z + .015, dx, dy, .055, .066), (z + .029, dx, dy, .057, .069)], signal)
        loft("Glove", [
            (z - .138, dx - s * .012, dy - .028, .028, .037),
            (z - .113, dx, dy - .023, .039, .054),
            (z - .062, dx, dy - .016, .04, .059), (z, dx, dy, .039, .05)], black)
        panel("Shoulder harness", (.139 * s, .093, 1.256), (.05, .03, .352), black, .009,
              (0, .137 * s, 0))
        panel("Buckle", (.141 * s, .12, 1.351), (.061, .015, .044), steel)
    panel("Air pack", (0, .142, 1.235), (.263, .116, .355), black, .045)
    panel("Air pack cover", (0, .188, 1.25), (.235, .069, .276), signal, .027)
    panel("Identification stripe", (0, .225, 1.322), (.2, .009, .046), white, .003)
    for i in range(5):
        panel("Cooling slot", (0, .223, 1.158 + .013 * i), (.156, .008, .006), black, .002)
    panel("Transponder", (-.065, .224, 1.267), (.034, .009, .011), strip, .003)
    for h, w, d, mat in [(1.448, .145, .131, black), (1.479, .148, .134, white),
                         (1.499, .138, .128, steel), (1.514, .125, .123, black)]:
        loft("Neck seal", [(h, 0, -.023, w, d), (h + .029, 0, -.023, w, d)], mat)
    loft("Helmet", [
        (1.514, 0, -.03, .104, .118), (1.553, 0, -.032, .13, .146),
        (1.646, 0, -.03, .143, .159), (1.713, 0, -.029, .132, .15),
        (1.757, 0, -.024, .107, .128), (1.787, 0, -.023, .074, .084),
        (1.8, 0, -.023, .034, .046)], white, 32)
    loft("Face shield", [(1.562, 0, -.126, .105, .069), (1.594, 0, -.115, .131, .102),
                         (1.681, 0, -.107, .138, .112), (1.716, 0, -.1, .118, .091)], visor, 32)
    for s in (-1, 1):
        panel("Headset", (.142 * s, -.026, 1.635), (.046, .102, .126), black, .019)
        panel("Receiver", (.164 * s, -.026, 1.636), (.02, .072, .092), signal)
        panel("Locator", (.174 * s, -.026, 1.653), (.004, .041, .012), strip, .002)
    panel("Helmet stripe", (0, .125, 1.659), (.115, .011, .026), signal, .005)
    return parent


def _look(position, target):
    return Matrix.Translation(position) @ (Vector(target) - Vector(position)).to_track_quat("-Z", "Y").to_matrix().to_4x4()


def _area(name, position, target, watts, width, height, rgb):
    lamp = bpy.data.lights.new(name, "AREA")
    lamp.shape = "RECTANGLE"
    lamp.energy, lamp.size, lamp.size_y, lamp.color = watts, width, height, rgb
    _place(name, lamp).matrix_world = _look(position, target)


def bridge_view(root_dir):
    """Add the contextual view and return its camera, leaving render setup alone."""
    models = Path(root_dir) / "models"
    room = {obj.name.split('.')[0]: obj for obj in _import(models / "cdc-room.glb")}
    _complete_balcony(room)
    bench = _import(models / "cdc-console-v2.glb", (0, -7.26, 4))
    _import(models / "cdc-console-v2-chair.glb", (0, -8.23, 4))
    for obj in bench:
        if obj.type != "MESH":
            continue
        for mat in obj.data.materials:
            if mat and mat.name.startswith("Screen_") and "_Face" in mat.name:
                bsdf = next(n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED")
                bsdf.inputs["Emission Color"].default_value = (.11, .35, .41, 1)
                bsdf.inputs["Emission Strength"].default_value = .6

    for obj in room.values():
        if obj.get("pixie_role") != "light":
            continue
        p = obj.location
        if obj.name.startswith("Light_Ceiling"):
            _area("Atrium", p, (p.x, p.y, 1), 580, .34, 2.4, (.56, .77, 1.0))
        elif obj.name.startswith(("Light_Floor1", "Light_Floor2")):
            _area("Gallery", p, (p.x, p.y, p.z - 3), 78, 1.2, .26, (.78, .89, 1.))
    _area("V2 work lights", (0, -7.55, 6.24), (0, -7.48, 4), 140, 1.8, .18, (1., .69, .46))
    _area("V2 rim", (0, -5.35, 7.35), (0, -6.9, 4.85), 300, 7.4, .36, (.65, .83, 1.))
    _area("Gallery key", (.4, 9.28, 7.5), (0, 7.72, 4.6), 150, 3.6, .75, (1., .86, .67))
    _area("Deck rim", (-2.8, 5.6, 7.22), (0, 8., 5.3), 255, 2.6, .54, (.54, .81, 1.))
    _crew_member((1.18, 9.45, 4), -31)
    data = bpy.data.cameras.new("Second-floor ring")
    data.sensor_fit, data.sensor_width, data.lens = "HORIZONTAL", 36, 22
    data.clip_start, data.clip_end = .04, 80
    camera = _place("Bridge comparison", data)
    camera.matrix_world = _look((-2.65, 11.61, 7.04), (.27, 6.74, 4.72))
    return camera
