"""Prepare the export copy of the Titan shell. Generations before 2.8 use temporary plating.

The hull becomes opaque, with a generated plating texture, and what only explains the layout is left out: the two wireframes and the
inside of the armor. The slots that keep surfaces apart are part of the model (assets/titan/source/armor.py).
"""

import bmesh
import bpy
import numpy
from mathutils import Vector

TILE = 1000.0  # metres covered by one repeat of the texture
LEFT_OUT = ("Hull_Lines", "Citadel_Armor", "Armor_L0", "Armor_L6", "Armor_Flanks")


def height(points):
    a, b, c = points
    side = max((b - a).length, (c - b).length, (a - c).length)
    return (b - a).cross(c - a).length / side if side else 0.0


def plating(size=1024):
    """Large plates in slightly different greys. Seams are wide and faint, because thin dark lines would shimmer from afar."""
    random = numpy.random.default_rng(24)
    shade = numpy.full((size, size), 0.40)
    for cells, strength in ((4, 0.035), (8, 0.03), (16, 0.015)):
        plate = size // cells
        shade += numpy.kron(random.uniform(-strength, strength, (cells, cells)), numpy.ones((plate, plate)))
        if cells < 16:
            seam = numpy.arange(size) % plate < 8
            shade[seam, :] -= 0.025
            shade[:, seam] -= 0.025
    pixels = numpy.ones((size, size, 4), dtype=numpy.float32)
    for channel, tint in enumerate((0.93, 1.0, 1.10)):
        pixels[..., channel] = numpy.clip(shade * tint, 0, 1)
    image = bpy.data.images.new("Temporary_Hull_Plating", size, size)
    image.pixels.foreach_set(pixels.ravel())
    image.pack()
    return image


def material():
    result = bpy.data.materials.new("Temporary_Hull")
    if result.node_tree is None:
        result.use_nodes = True
    tree = result.node_tree
    shader = next(node for node in tree.nodes if node.type == "BSDF_PRINCIPLED")
    shader.inputs["Roughness"].default_value = 0.75
    texture = tree.nodes.new("ShaderNodeTexImage")
    texture.image = plating()
    tree.links.new(texture.outputs["Color"], shader.inputs["Base Color"])
    return result


def dress(scene, finish=None, layout=None):
    for name in LEFT_OUT:
        bpy.data.objects.remove(scene.objects[name], do_unlink=True)
    # Still too close for the depth buffer: the water belt behind the slots of the interceptor mounts, and the emitters behind their shutters.
    for obj in scene.objects:
        if obj.type != "MESH":
            continue
        if obj.name.startswith("Water_Belt"):
            for vertex in obj.data.vertices:
                if abs(vertex.co.y) > 870:
                    vertex.co.y = 870 if vertex.co.y > 0 else -870
        elif obj.name.startswith("Lock_") and obj.name.endswith(("_Emitter", "_Back")):
            for vertex in obj.data.vertices:
                vertex.co.z -= 35
    skin = finish.material("Refit", pixels=finish.atlas(layout)) if finish else material()
    recess = finish.material("Recess", (67, 73, 83)) if finish else skin
    for name in ("Hull", "Hull_Slots"):
        mesh = scene.objects[name].data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.triangulate(bm, faces=bm.faces)
        bm.normal_update()
        uv = bm.loops.layers.uv.new("Plating")
        for face in bm.faces:
            n = face.normal
            for loop in face.loops:
                p = loop.vert.co
                if finish:
                    loop[uv].uv = finish.uv(p, n)
                    continue
                if abs(n.x) > 0.9:
                    u, v = p.y, p.z
                else:
                    across = Vector((0, -n.z, n.y))  # runs around the hull, so plates keep their size on the slanted edges
                    u, v = p.x, p.dot(across) / (across.length or 1)
                loop[uv].uv = (u / TILE, v / TILE)
        bm.to_mesh(mesh)
        bm.free()
        mesh.materials.clear()
        mesh.materials.append(skin if name == "Hull" else recess)
