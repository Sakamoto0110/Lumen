"""Cargo port: one octagonal ring for loading cargo, hidden in the hull behind an armored hatch, like the docking coupler.

It has no inner ring and no airlock: the loading hall under it is the airlock. The order is: the two halves of the hatch slide apart under
the hull's skin, then the ring slides out. build.py puts one over the front hold and one over each back cargo bay (CARGO_PORTS in
fuso_layout.py). Everything scales with the half width of the opening.

Local axes: the origin is on the hull surface, +Z points out of the hull and the hatch slides along X.
"""
import math

HATCH = (-8.4, -0.4)                 # bottom and top of the armored hatch, under the hull's skin
STOWED, DEPLOYED = -10.0, 8.0        # face of the ring
LENGTH = 22.0                        # length of the ring along its axis
GAP = 1.0                            # between the ring and its well


def sizes(half):
    """Half widths: opening, ring, opening in the hull, hatch, and how far each half of the hatch slides."""
    ring = half * 1.18; hole = ring + GAP; return dict(half=half, ring=ring, hole=hole, hatch=hole + 1.5, slide=hole + 1.5)


def build(CP, collection, parent, matrix, name, half, depth):
    """Adds one port, closed, and returns its objects. depth: from the hull to the ceiling of the loading hall. CP: coupler.py, for its octagon and materials."""
    import bpy, bmesh
    M = CP.materials(); Z = sizes(half); O = {}

    def add(n, bm, m, par):
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces); me = bpy.data.meshes.new(n); bm.to_mesh(me); bm.free(); me.materials.append(M[m])
        o = bpy.data.objects.new(n, me); collection.objects.link(o); o.parent = par; O[n[len(name) + 1:]] = o; return o

    def around(n, m, p, par):
        bm = bmesh.new(); R = [[bm.verts.new((x, y, z)) for x, y in CP.octagon(a)] for z, a in p]
        for a, b in zip(R, R[1:] + R[:1]):
            for k in range(8): bm.faces.new((a[k], a[(k + 1) % 8], b[(k + 1) % 8], b[k]))
        return add(name + "_" + n, bm, m, par)

    def boxes(n, m, L, par):
        bm = bmesh.new()
        for x0, x1, y0, y1, z0, z1 in L:
            v = [bm.verts.new((x, y, z)) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)]
            for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)): bm.faces.new([v[i] for i in f])
        return add(name + "_" + n, bm, m, par)
    e = bpy.data.objects.new(name, None); e.empty_display_type = 'ARROWS'; e.empty_display_size = half; collection.objects.link(e); e.parent = parent; e.matrix_basis = matrix; O["root"] = e
    a, r, h, w, X = Z["half"], Z["ring"], Z["hole"], Z["hatch"], Z["hatch"] + Z["slide"] + 1
    around("Well", "structure", CP.box(-depth, HATCH[0] - .6, h, h + 2.5), e)
    boxes("Hatch_Rails", "structure", [(-X, X, *sorted((s * (w + .6), s * (w + 3))), HATCH[0] - .6, -.2) for s in (1, -1)], e)
    boxes("Hatch_A", "armor", [(.05, w, -w, w, *HATCH)], e); boxes("Hatch_B", "armor", [(-w, -.05, -w, w, *HATCH)], e)
    ring = around("Ring", "moving", [(-LENGTH, a), (-LENGTH, r), (-1.5, r), (0, r - 1.5), (0, a + 1), (-1, a)], e); m = (a + r) / 2
    around("Seal", "seal", CP.box(0, .6, m - 1.5, m + 1.5), ring); pose(O, Z, 0, 0); return O


def pose(O, Z, hatch, out):
    O["Hatch_A"].location.x = Z["slide"] * hatch; O["Hatch_B"].location.x = -Z["slide"] * hatch; O["Ring"].location.z = STOWED + (DEPLOYED - STOWED) * out


def drive(O, Z, root, key):
    """The slider key on root: the hatch opens in the first 35%, then the ring comes out."""
    for n, i, e in (("Hatch_A", 0, "%g*min(1,v/.35)" % Z["slide"]), ("Hatch_B", 0, "-%g*min(1,v/.35)" % Z["slide"]), ("Ring", 2, "%g+%g*max(0,(v-.35)/.65)" % (STOWED, DEPLOYED - STOWED))):
        d = O[n].driver_add("location", i).driver; d.type = 'SCRIPTED'; v = d.variables.new(); v.name = "v"; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % key; d.expression = e
