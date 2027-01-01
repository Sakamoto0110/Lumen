"""Exterior lights, placed by LIGHTS in fuso_layout.py.

The colours follow aviation: green on the right, red on the left, white at the back, and a red anti-collision beacon above and below.
The white lamps around the hull only light the ship. Each family is one mesh, shown or hidden by its slider: lights_nav or lights_white.
The blackout slider is the CDC's blackout button: it turns every light off, whatever the other two say.
Blinking is left to the game: in Blender the timeline belongs to the exploded view.
"""
import math

KINDS = dict(green=("22ff5a", 16, "lights_nav"), red=("ff2020", 16, "lights_nav"), tail=("ffffff", 10, "lights_nav"), beacon=("ff2020", 14, "lights_nav"), white=("fff6dd", 9, "lights_white"))      # colour, radius in metres (far larger than real, to be seen at this scale) and slider


def build(CP, mat, collection, root, places):
    """places: (kind, matrix) for every lamp, with +Z out of the hull."""
    import bpy, bmesh
    from mathutils import Matrix
    out = {}

    def disc(bm, m, a, z0, z1):
        p, q = ([bm.verts.new(m @ Matrix.Translation((x, y, z)).translation) for x, y in CP.octagon(a)] for z in (z0, z1)); bm.faces.new(p); bm.faces.new(q)
        for k in range(8): bm.faces.new((p[k], p[(k + 1) % 8], q[(k + 1) % 8], q[k]))

    def add(n, bm, material, hide):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(material)
        o = bpy.data.objects.new(n, me); collection.objects.link(o); o.parent = root; out[n] = o
        for path in ("hide_viewport", "hide_render"):
            d = o.driver_add(path).driver; d.type = 'SCRIPTED'
            for q, k in (("w", "explode"),) + ((("v", hide), ("b", "blackout")) if hide else ()): v = d.variables.new(); v.name = q; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % k
            d.expression = "w>0.01 or v<0.5 or b>0.5" if hide else "w>0.01"
    base = bmesh.new()
    for kind, (hexcol, r, key) in KINDS.items():
        lens, glow = bmesh.new(), bmesh.new()
        for k, m in places:
            if k != kind: continue
            disc(base, m, r * 1.25, .4, 2.4); disc(lens, m, r, 2.6, 6.5); bmesh.ops.create_icosphere(glow, subdivisions=2, radius=r * 2.2, matrix=m @ Matrix.Translation((0, 0, 4)))
        add("Lights_%s" % kind.capitalize(), lens, mat("Light_" + kind, hexcol, 1, 6.0), key); add("Lights_%s_Glow" % kind.capitalize(), glow, mat("Glow_" + kind, hexcol, .16, 2.0), key)
    add("Lights_Housings", base, mat("Light_Housing", "2b3138", 1, 0), None); return out
