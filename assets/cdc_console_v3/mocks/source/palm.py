"""Sculpted rubber shells for the Kestrel concept illustrations."""

from math import sin, cos, pi, exp

import bpy


def _rubber(name, color, roughness, grain=False):
    mat = bpy.data.materials.new("Palm / " + name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    shader = nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = (*color, 1)
    mat.diffuse_color = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    if grain:
        mapping = nodes.new("ShaderNodeTexCoord")
        pebble = nodes.new("ShaderNodeTexNoise")
        pebble.inputs["Scale"].default_value = 980
        pebble.inputs["Detail"].default_value = 2.5
        links.new(mapping.outputs["Object"], pebble.inputs["Vector"])
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Distance"].default_value = 0.00048
        bump.inputs["Strength"].default_value = 0.45
        links.new(pebble.outputs["Fac"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    return mat


# Section data in millimetres, from heel to neck. Widths are half spans.
_RINGS = (
    (-50, 26, 28, 0, -1), (-49, 30, 33, 0, -1),
    (-46, 36, 38, 0, -1), (-43, 37, 39, 0, -1),
    (-40, 36, 38.5, 0, -1), (-34, 30, 33.5, 0, -1),
    (-28, 26, 30.5, 0.2, -1), (-17, 24, 29, 0.8, -1.5),
    (0, 24.8, 30.5, 1.6, -2), (14, 25.7, 31.5, 2, -1.6),
    (27, 24.6, 30, 1.5, -0.8), (39, 23, 29, 0, 1),
    (50, 24, 30.5, -0.7, 0), (58, 27, 32, -0.4, -1.5),
    (62, 27.8, 32, 0, -2), (64, 26, 30.5, 0, -2),
)


def _profile(z):
    """Cubic curve through each row, with tangents scaled by row spacing."""
    i = next((k for k in range(1, len(_RINGS)) if _RINGS[k][0] >= z), len(_RINGS)-1)
    a, b = _RINGS[i-1:i+1]
    lo, hi = _RINGS[max(0, i-2)], _RINGS[min(i+1, len(_RINGS)-1)]
    d = b[0]-a[0]
    t = (z-a[0])/d
    mix = t*t*(3-2*t)
    return tuple(a[j]*(1-mix)+b[j]*mix + d*t*(1-t)*(
        (1-t)*(b[j]-lo[j])/(b[0]-lo[0])-t*(hi[j]-a[j])/(hi[0]-a[0])
    ) for j in range(1, 5))


def make_grip(parent, transform, s):
    """Attach either mirrored cosmetic grip at the supplied local transform."""
    rubber = _rubber("Graphite", (0.018, 0.023, 0.028), 0.53, True)
    edge = _rubber("Binding", (0.005, 0.009, 0.011), 0.35)
    rib = _rubber("Tread", (0.040, 0.050, 0.055), 0.54, True)
    seam = _rubber("Teal", (0.039, 0.255, 0.277), 0.36)

    def place(data, material):
        obj = bpy.data.objects.new("Palm / " + data.name, data)
        bpy.context.collection.objects.link(obj)
        obj.parent = parent
        obj.matrix_basis = transform
        data.materials.append(material)
        return obj

    def point(a, z, offset=0, section=None):
        rx, ry, cx, cy = section or _profile(z)
        u, v = cos(a), sin(a)
        # Scallop only the far face. Carry the grooves around the outer
        # flank, with a shallow rake toward the wrist.
        scallop = sum(exp(-((z-h-4*u)/6.9)**2) for h in (-21, 0, 21, 42))
        bite = max(0, v+0.18*u)**1.7 * scallop
        # A small ledge grows continuously out of the inner shoulder.
        shelf = exp(3.8*(cos(a-pi-0.26)-1)-((z-38+3*v)/8.2)**2)
        x = cx+(rx+offset-3.5*bite)*u-13.2*shelf
        y = cy+(ry+offset-4.4*bite)*v-2.6*shelf
        return (s*x*0.001, y*0.001, z*0.001)

    def trace(name, coords, radius, material, loop=False):
        curve = bpy.data.curves.new(name, "CURVE")
        curve.dimensions = "3D"
        curve.bevel_depth = radius*0.001
        curve.bevel_resolution = 2
        curve.use_fill_caps = True
        spline = curve.splines.new("POLY")
        spline.points.add(len(coords)-1)
        for k, (p, co) in enumerate(zip(spline.points, coords)):
            p.co = (*co, 1)
            if not loop:
                p.radius = min(1, (k+0.3)/3, (len(coords)-k-0.7)/3)
        spline.use_cyclic_u = loop
        place(curve, material)

    n = 80
    angles = [i*2*pi/n for i in range(n)]
    vertices, faces = [], []
    for j in range(115):
        z = j-50
        section = _profile(z)
        vertices.extend(point(a, z, section=section) for a in angles)
        if j:
            for i in range(n):
                a, b = (j-1)*n+i, (j-1)*n+(i+1) % n
                faces.append((a, b, b+n, a+n))
    faces += [tuple(reversed(range(n))), tuple(range(len(vertices)-n, len(vertices)))]
    if s < 0:
        faces = [f[::-1] for f in faces]
    shell = bpy.data.meshes.new("Overmould")
    shell.from_pydata(vertices, [], faces)
    for poly in shell.polygons:
        poly.use_smooth = len(poly.vertices) == 4
    obj = place(shell, rubber)
    shell.materials.append(edge)
    for f in shell.polygons:
        if f.center.z < -0.043 or f.center.z > 0.059:
            f.material_index = 1

    for z, radius, material in ((-43, 0.9, seam), (-39, 0.62, edge),
                                (57, 0.8, edge), (59.8, 0.68, seam)):
        trace("Welt", [point(a, z) for a in angles], radius, material, True)
    # Wrapped ribs follow the curved back of the grip rather than flat bands.
    for i in range(11):
        values = [(t/40, -2.39+2.06*t/40) for t in range(41)]
        coords = [point(a, -26+i*6.3+5*sin(t*pi)+4*t, 0.1) for t, a in values]
        trace("Grip rib", coords, 0.89, rib)
    for side in (-1, 1):
        coords = []
        for j in range(92):
            z = j-36
            a = (-2.61 if side < 0 else -0.12)+0.125*sin(z/18)
            coords.append(point(a, z, 0.05))
        trace("Mould line", coords, 0.63, seam if side < 0 else edge)
    for z in (-10.5, 10.5, 31.5):
        angles = [0.01+2.84*i/40 for i in range(41)]
        trace("Finger ridge", [point(a, z+4*cos(a)) for a in angles], 1.05, rib)
    return obj
