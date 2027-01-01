"""Shared, seamless Kestrel finish for painted metal and moulded rubber.

Embed texture_png() as the sRGB base-color map with REPEAT on both axes.
The mean is about 0.91 linear. Allow roughly 1.1x in the linear material
factor to retain the original hue and leave room for polished highlights.
All geometry helpers take metre-space Blender coordinates before Y-up export.
"""

from functools import lru_cache
from struct import pack
import zlib

import numpy as np


def _inputs(positions, normals):
    p = np.asarray(positions, dtype=np.float32).reshape(-1, 3)
    n = np.asarray(normals, dtype=np.float32).reshape(-1, 3)
    if p.shape != n.shape:
        raise ValueError("Provide one face normal per corner")
    return p, n


def uv(positions, normals):
    """Return float32 UVs per face corner. Adjacent projections need split vertices."""
    p, n = _inputs(positions, normals)
    if not len(p):
        return np.empty((0, 2), np.float32)
    # Opposing faces share their projection. Keep the grain upright on both
    # front and side panels. On small objects increase the density gently.
    lo, hi = p.min(axis=0), p.max(axis=0)
    span = hi - lo
    centred = p - (lo + hi)*0.5
    scale = 1.0 / np.clip(0.155 + 0.8*span.max(), 0.18, 0.50)
    plane = np.abs(n).argmax(axis=1)
    result = np.empty((len(p), 2), np.float32)
    result[:, 0] = np.where(plane == 0, centred[:, 1], centred[:, 0])
    result[:, 1] = np.where(plane == 2, centred[:, 1], centred[:, 2])
    result *= scale
    # Large, flat panels repeat off-axis, avoiding a square lattice of scuffs.
    if span.max() > 0.50:
        result = result @ np.array(((0.9914, 0.1305), (-0.1305, 0.9914)), np.float32)
    return result + np.float32(0.5)


def edge_uv(positions, normals):
    """Map bevel triangle corners along the lip (U) and across its width (V).

    Apply before subdivision. The two triangles of a bevel quad share a long
    diagonal. Their second-longest edges follow the rail on either side of it.
    """
    p, n = _inputs(positions, normals)
    if not len(p):
        return np.empty((0, 2), np.float32)
    if len(p) % 3:
        raise ValueError("Edge mapping expects complete triangles")
    tri = p.reshape(-1, 3, 3).astype(np.float64)
    edges = tri[:, [1, 2, 0]] - tri
    lengths = np.einsum("ijk,ijk->ij", edges, edges)
    row = np.arange(len(tri))
    along = edges[row, np.argsort(lengths, axis=1)[:, 1]]
    # Always increase U in the same direction on a rail, even on mirrored art.
    direction = along[row, np.abs(along).argmax(axis=1)]
    along[direction < 0] *= -1
    along /= np.maximum(np.linalg.norm(along, axis=1, keepdims=True), 1e-12)
    normal = np.cross(edges[:, 0], edges[:, 1])
    supplied = n.reshape(-1, 3, 3).sum(axis=1)
    normal[np.einsum("ij,ij->i", normal, supplied) < 0] *= -1
    across = np.cross(normal, along)
    across /= np.maximum(np.linalg.norm(across, axis=1, keepdims=True), 1e-16)

    u = np.einsum("ijk,ik->ij", tri, along) / 0.193
    v = np.einsum("ijk,ik->ij", tri-tri[:, :1], across)
    v -= v.min(axis=1, keepdims=True)
    width = v.max(axis=1, keepdims=True)
    # Allow a little unworn paint at the shoulders. Small chamfers sample only
    # the centre of the band to avoid streaks on submillimetre features.
    v = 0.5 + 0.94*(v-0.5*width)/np.maximum(width, 0.001)
    return np.column_stack((u.ravel(), v.ravel())).astype(np.float32)


def vertex_tone(positions, normals, ao=None):
    """Optional linear COLOR_0 multiplier, shape (N,). AO 0 is occluded, 1 exposed."""
    p, n = _inputs(positions, normals)
    if not len(p):
        return np.empty(0, np.float32)
    # Local shading keeps the lower lip legible in a flat-lit renderer.
    lo, hi = p.min(axis=0), p.max(axis=0)
    radius = np.maximum((hi-lo)*0.5, 0.0001)
    extent = (p-(hi+lo)*0.5)/radius
    floor = np.clip(-extent[:, 2], 0, 1)
    corners = np.sort(np.abs(extent), axis=1)[:, 1]
    # Broad planes stay clean. Bevelled edges pick up light from repeated use.
    bevel = np.clip((1-np.abs(n).max(axis=1))*4, 0, 1)
    shade = 0.976 + 0.026*n[:, 2] - 0.013*n[:, 1] - 0.034*floor
    shade += (0.053*bevel - 0.019)*corners**4
    if ao is not None:
        exposure = np.clip(np.asarray(ao, dtype=np.float32).reshape(-1), 0, 1)
        if exposure.size not in (1, len(p)):
            raise ValueError("AO must be scalar or one value per corner")
        shade *= 0.46 + 0.54*exposure
    return np.clip(shade, 0, 1).astype(np.float32, copy=False)


def _cloud(rng, size, columns, rows, height=None):
    """Smooth, periodic value noise, including the final row and column."""
    grid = rng.standard_normal((rows, columns), dtype=np.float32)

    def axis(count, pixels=size):
        u = np.arange(pixels, dtype=np.float32)*(count / pixels)
        i = u.astype(np.int32)
        f = u-i.astype(np.float32)
        return i, (i+1) % count, f*f*(3-2*f)

    a, b, t = axis(columns)
    horizontal = grid[:, a]*(1-t) + grid[:, b]*t
    a, b, t = axis(rows, height or size)
    return horizontal[a]*(1-t[:, None]) + horizontal[b]*t[:, None]


def _scuffs(layer, rng):
    """Paint clusters of tapered hairlines and tiny glints on one lip."""
    size = len(layer)
    for _ in range(76):
        origin = rng.uniform(0, size, 2)
        bearing = rng.uniform(0, np.pi)
        for _ in range(rng.integers(1, 5)):
            angle = bearing + rng.uniform(-0.12, 0.12)
            c, s = np.cos(angle), np.sin(angle)
            x, y = origin + rng.normal(0, size*0.0038, 2)
            length = rng.uniform(0.005, 0.041)*size
            width = max(0.38, size*rng.uniform(0.0004, 0.00092))
            reach = np.ceil(length*0.5+width*3).astype(int)
            ix = np.arange(round(x)-reach, round(x)+reach+1)
            iy = np.arange(round(y)-reach, round(y)+reach+1)
            dx, dy = ix-x, (iy-y)[:, None]
            across = (dy*c-dx*s)/width
            along = (dx*c+dy*s)*2/length
            tip = np.maximum(0, 1-along**2)
            stroke = -np.exp(-across**2) + 0.57*np.exp(-(across-1.4)**2)
            layer[np.ix_(iy % size, ix % size)] += stroke*tip*rng.uniform(6, 30)


def _surface(size):
    rng = np.random.default_rng(17624)
    # Low-frequency burnishing, powder-coat mottling, and shallow fibres.
    shade = 245.0 + 2.0*_cloud(rng, size, 5, 4)
    shade += 1.65*_cloud(rng, size, 11, 13)
    shade += 1.35*_cloud(rng, size, 39, 43)
    shade += 1.25*_cloud(rng, size, 106, 98)
    shade += 0.8*_cloud(rng, size, 12, 276)
    grain = rng.standard_normal(shade.shape, dtype=np.float32)
    shade += grain*1.6
    # Flecks have a dark pit and a light lip; their frequency varies locally.
    pits = _cloud(rng, size, 380, 370) + 0.28*grain
    pits = np.clip((pits-1.85)*1.7, 0, 1)
    shade += 10*np.roll(pits, -1, axis=0) - 22*pits
    _scuffs(shade, rng)
    return np.clip(np.rint(shade), 0, 255).astype(np.uint8)


def _chunk(kind, data):
    return pack(">I", len(data)) + kind + data + pack(">I", zlib.crc32(kind + data))


@lru_cache(maxsize=2)
def texture_png(size=1024):
    """Return one cached RGB PNG. Uses only NumPy and Python's PNG primitives."""
    if size < 64:
        raise ValueError("Use a texture size of at least 64 pixels")
    return _grey_png(_surface(size))


@lru_cache(maxsize=1)
def edge_png():
    """Neutral, broken burnishing on bevels. A narrow strip limits mip blur."""
    w, h = 1024, 32
    rng = np.random.default_rng(81352)

    def noise(columns, rows):
        return _cloud(rng, w, columns, rows, h)

    # Vary both the path and the coverage of the rubbed strip. The coating
    # at either shoulder keeps the tone of the adjacent painted face.
    cross = ((np.arange(h, dtype=np.float32)+0.5)*(2/h)-1)[:, None]
    drift = 0.10*noise(15, 1) + 0.04*noise(43, 1)
    burnish = np.maximum(0, 1-((cross-drift)/0.88)**2)**2
    contact = np.clip(0.74 + 0.34*noise(22, 1) + 0.19*noise(112, 3), 0.06, 1)
    shade = 244.5 + 1.6*noise(16, 3) + 1.1*noise(64, 7) + 0.9*noise(32, 26)
    shade += 11.4*burnish*contact
    grain = rng.standard_normal((h, w), dtype=np.float32)
    pits = np.clip((noise(264, 15) + grain*0.26 - 1.77)*1.35, 0, 1)
    shade += 1.5*grain - 22*pits + 6*np.roll(pits, 1, axis=0)
    return _grey_png(np.clip(np.rint(shade), 0, 254).astype(np.uint8))


def _grey_png(grey):
    height, width = grey.shape
    # PNG Sub filter on repeated channels keeps the embedded texture small.
    grey[:, 1:] = grey[:, 1:] - grey[:, :-1]
    rows = np.empty((height, 1+width*3), dtype=np.uint8)
    rows[:, 0] = 1
    rows[:, 1:].reshape(height, width, 3)[:] = grey[:, :, None]
    header = pack(">2I5B", width, height, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", header) +
            _chunk(b"IDAT", zlib.compress(rows.tobytes(), 5)) + _chunk(b"IEND", b""))
