"""Sensors on the skin of the hull, placed by PASSIVE and DIRECTORS in fuso_layout.py.

Passive arrays are flush panels of infrared telescopes. They only listen, so they never need to open.
A lock director is a flat laser emitter that steers its beam without moving, at the bottom of a shallow well. It is closed by two armored
shutters that slide apart under the skin. All of them follow one slider, lock_sensors.

Local axes: the origin is on the hull surface, +Z points out of the hull and the shutters slide along X.
"""
SHUTTER = (-5.6, -0.4)      # bottom and top of the shutters, under the hull's skin
DEPTH = 14.0                # the whole director is this shallow, so it fits between the skin and the water belt


def hole(half): return half + 1.0


def passive(CP, add_block, n, cells, height):
    """One panel: a row of tiles, each a box on the hull. cells: matrix and half length of each tile."""
    for i, (mt, half) in enumerate(cells): o = add_block("%s_%d" % (n, i + 1), -half, half, -height, height, .5, 4); o.matrix_basis = mt


def director(CP, M, collection, parent, matrix, name, half):
    import bpy, bmesh
    O = {}; H = hole(half); W = H + 1.2; slide = W + .4

    def add(n, bm, m):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(name + "_" + n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
        o = bpy.data.objects.new(name + "_" + n, me); collection.objects.link(o); o.parent = e; O[n] = o; return o

    def disc(n, m, a, z0, z1):
        bm = bmesh.new(); p, q = ([bm.verts.new((x, y, z)) for x, y in CP.octagon(a)] for z in (z0, z1)); bm.faces.new(p); bm.faces.new(q)
        for k in range(8): bm.faces.new((p[k], p[(k + 1) % 8], q[(k + 1) % 8], q[k]))
        return add(n, bm, m)

    def box(n, m, x0, x1, y0, y1, z0, z1):
        bm = bmesh.new(); v = [bm.verts.new((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
        for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[i] for i in f])
        return add(n, bm, m)
    e = bpy.data.objects.new(name, None); e.empty_display_type = 'ARROWS'; e.empty_display_size = half; collection.objects.link(e); e.parent = parent; e.matrix_basis = matrix
    bm = bmesh.new(); R = [[bm.verts.new((x, y, z)) for x, y in CP.octagon(a)] for z, a in CP.box(-DEPTH + 1.5, SHUTTER[0] - .5, H, H + 1.5)]
    for a, b in zip(R, R[1:] + R[:1]):
        for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
    add("Well", bm, "structure"); disc("Back", "structure", H + 1.5, -DEPTH, -DEPTH + 1.5); disc("Emitter", "lock", half, -DEPTH + 1.6, -DEPTH + 4)
    box("Shutter_A", "armor", .03, W, -W, W, *SHUTTER); box("Shutter_B", "armor", -W, -.03, -W, W, *SHUTTER); O["slide"] = slide; return O


def drive(O, root, key):
    for n, e in (("Shutter_A", "%g*v" % O["slide"]), ("Shutter_B", "-%g*v" % O["slide"])):
        d = O[n].driver_add("location", 0).driver; d.type = 'SCRIPTED'; v = d.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % key; d.expression = e
