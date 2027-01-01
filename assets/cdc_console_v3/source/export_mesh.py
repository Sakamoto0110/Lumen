"""Read Blender geometry into material batches in the enclosing part's space."""

import numpy as np


def _read(items, field, width, dtype=np.float32):
    # Blender's RNA bulk reader expects a flat, native-width buffer.
    values = np.empty(len(items) * width, dtype=dtype)
    items.foreach_get(field, values)
    return values.reshape(-1, width)


def _batches(mesh):
    """Retain only independent arrays, so temporary evaluated meshes can be freed."""
    mesh.calc_loop_triangles()
    tris = mesh.loop_triangles
    if not len(tris):
        return ()

    xyz = _read(mesh.vertices, "co", 3)
    corners = _read(tris, "loops", 3, np.int32)
    vertex = _read(mesh.loops, "vertex_index", 1, np.int32).ravel()
    normals = _read(mesh.corner_normals, "vector", 3)
    active = mesh.uv_layers.active
    uv = None if active is None else _read(active.uv, "vector", 2)

    def batch(slot, indices):
        loops = indices.ravel()
        return (int(slot), xyz[vertex[loops]], normals[loops],
                None if uv is None else uv[loops])

    if len(mesh.materials) < 2:
        return (batch(0, corners),)
    slots = _read(tris, "material_index", 1, np.int32).ravel()
    return tuple(batch(slot, corners[slots == slot]) for slot in np.unique(slots))


def _geometry(ob, depsgraph, cache):
    # Base meshes and identical lettering share local-space data. A bevel or
    # weighted-normal modifier belongs to its object, even on linked meshes.
    modified = any(mod.show_viewport for mod in ob.modifiers)
    key = ob if modified else ob.data
    if key not in cache:
        if ob.type == "MESH" and not modified:
            cache[key] = _batches(ob.data)
        else:
            evaluated = ob.evaluated_get(depsgraph)
            try:
                mesh = evaluated.to_mesh()
                cache[key] = _batches(mesh) if mesh is not None else ()
            finally:
                evaluated.to_mesh_clear()
    return cache[key]


def _reverse_winding(data):
    return data.reshape(-1, 3, data.shape[1])[:, (0, 2, 1)].copy(order="C").reshape(data.shape)


def triangles(ob, transform, depsgraph, cache):
    """Yield (material, positions, normals, uv) for each used material slot.

    Each float32 row describes one triangle corner. UVs keep Blender's orientation
    and are None for unwrapped geometry without an active map. Start each export
    with an empty cache. The caller may modify the returned arrays in place.
    """
    if ob.type not in {"MESH", "FONT", "TEXT", "CURVE", "SURFACE"}:
        return
    batches = _geometry(ob, depsgraph, cache)
    if not batches:
        return

    matrix = np.asarray(transform, dtype=np.float32)
    linear = matrix[:3, :3]
    mirrored = np.linalg.det(linear) < 0
    # Row vectors multiply the inverse directly, equivalent to inverse-transpose
    # on column vectors. This also accounts for unequal text scaling.
    try:
        normal_matrix = np.linalg.inv(linear)
    except np.linalg.LinAlgError:
        normal_matrix = np.linalg.pinv(linear)

    slots = ob.material_slots
    for index, points, split, texcoords in batches:
        material = slots[index].material if index < len(slots) else None
        xyz = points @ linear.T
        xyz += matrix[:3, 3]
        normals = split @ normal_matrix
        lengths = np.sqrt(np.einsum("ij,ij->i", normals, normals))
        empty = lengths < 1e-15
        if empty.any():
            normals[empty] = (0, 0, 1)
            lengths[empty] = 1
        normals /= lengths[:, None]
        if mirrored:
            xyz = _reverse_winding(xyz)
            normals = _reverse_winding(normals)
            uv = None if texcoords is None else _reverse_winding(texcoords)
        else:
            # The exporter flips UVs in place. Keep cached data untouched.
            uv = None if texcoords is None else texcoords.copy()
        yield material, xyz, normals, uv
