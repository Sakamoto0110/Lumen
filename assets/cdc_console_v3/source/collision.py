"""Rebuild kestrel-collision.glb with standard Python, in the visual model's frame."""

from collections import Counter
from dataclasses import dataclass
import json
import math
from pathlib import Path
import struct


OUTPUT = Path(__file__).resolve().parents[1] / "kestrel-collision.glb"
STAND_POINT = (.842, 0., 2.079)


@dataclass(frozen=True)
class Box:
    """Floor-plan centre, local width and depth, height interval and yaw in degrees."""
    x: float
    z: float
    width: float
    depth: float
    bottom: float
    top: float
    yaw: float = 0

    def rotate(self, x, z, inverse=False):
        angle = math.radians(-self.yaw if inverse else self.yaw)
        s, c = math.sin(angle), math.cos(angle)
        return c*x + s*z, -s*x + c*z

    def distance(self, x, z):
        u, v = self.rotate(x - self.x, z - self.z, inverse=True)
        return math.hypot(max(abs(u) - self.width / 2, 0), max(abs(v) - self.depth / 2, 0))


def boxes():
    # Bench-local glTF coordinates (x, height, -Blender y). Keep the backs of
    # the outer cabinets angled so the ring remains accessible at their ends.
    yield Box(0, -.120, 1.618, .648, 0, 1.762)
    yield Box(0, .437, 1.896, .486, .419, .854)
    for side in (-1, 1):
        yield Box(side*1.171, .081, .922, .466, 0, 1.774, -side*20)
        yield Box(side*1.284, .369, .645, .357, .345, .797, -side*32)
        for x, z, yaw, width in ((1.986, .464, 37, .983), (2.513, 1.225, 73, .997)):
            # The console lip reaches 0.493 m in front of the local panel plane.
            # The plinth extends 0.384 m behind it.
            a = math.radians(-side*yaw)
            yield Box(side*x + .055*math.sin(a), z + .055*math.cos(a),
                      width, .88, 0, 1.746, -side*yaw)
    # Model the chair separately from its sloping back and two arm supports.
    yield Box(0, 1.466, .692, .696, 0, .716)
    yield Box(0, 1.712, .58, .338, .385, 1.301)
    yield Box(-.473, .974, .369, .554, .547, .893)
    yield Box(.397, .974, .231, .554, .547, .893)


def mesh(parts):
    positions, normals, indices = [], [], []
    # The same eight corner vertices belong to all six faces. This is a closed
    # indexed solid even for a loader that does no vertex welding.
    faces = ((1, 0, 2, 3), (5, 7, 6, 4), (1, 5, 4, 0),
             (2, 6, 7, 3), (4, 6, 2, 0), (1, 3, 7, 5))
    for box in parts:
        start = len(positions)
        for i in range(8):
            sx, sy, sz = (1 if i & mask else -1 for mask in (1, 2, 4))
            dx, dz = box.rotate(sx*box.width/2, sz*box.depth/2)
            positions.append((box.x + dx, box.top if sy > 0 else box.bottom, box.z + dz))
            nx, nz = box.rotate(sx, sz)
            normals.append(tuple(c / math.sqrt(3) for c in (nx, sy, nz)))
        for a, b, c, d in faces:
            indices.extend(start + i for i in (a, b, c, a, c, d))
    return positions, normals, indices


def bounds(points):
    return ([min(axis) for axis in zip(*points)], [max(axis) for axis in zip(*points)])


def verify(parts, positions, indices):
    if len(positions) != 8*len(parts) or len(indices) != 36*len(parts):
        raise ValueError("Incomplete collision boxes")
    edges = Counter()
    for i in range(0, len(indices), 3):
        a, b, c = indices[i:i+3]
        edges.update(((a, b), (b, c), (c, a)))
        box = parts[i // 36]
        p, q, r = positions[a], positions[b], positions[c]
        u = [q[k]-p[k] for k in range(3)]
        v = [r[k]-p[k] for k in range(3)]
        normal = (u[1]*v[2]-u[2]*v[1], u[2]*v[0]-u[0]*v[2], u[0]*v[1]-u[1]*v[0])
        centre = (box.x, (box.bottom + box.top)/2, box.z)
        if sum((p[k]-centre[k])*normal[k] for k in range(3)) <= 0:
            raise ValueError("Inward or degenerate collision face")
    if any(n != 1 or edges[b, a] != 1 for (a, b), n in edges.items()):
        raise ValueError("Open or non-manifold collision box")
    lo, hi = bounds(positions)
    if lo[1] < 0 or lo[2] < -1.15 or max(-lo[0], hi[0]) > 4.2:
        raise ValueError("Collision outside the balcony envelope")
    # A straight approach from the ring only moves farther from these boxes.
    if STAND_POINT[2] <= hi[2]:
        raise ValueError("Standing marker is not behind the station")
    clearance = min(box.distance(STAND_POINT[0], STAND_POINT[2]) for box in parts)
    if clearance < .30:
        raise ValueError("Not enough space to stand or approach the seat")
    return clearance


def glb(parts):
    points, normals, indices = mesh(parts)
    floats = struct.Struct("<3f")
    positions = b"".join(floats.pack(*p) for p in points)
    normal_data = b"".join(floats.pack(*n) for n in normals)
    index_data = struct.pack(f"<{len(indices)}H", *indices)
    binary = positions + normal_data + index_data
    # Use the actual float32 bounds stored in the buffer.
    exported = list(floats.iter_unpack(positions))
    lo, hi = bounds(exported)
    clearance = verify(parts, exported, indices)
    document = {
        "asset": {"version": "2.0", "generator": "Lumen / Kestrel collision"},
        "scene": 0, "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "Kestrel", "children": [1]}, {"name": "Collision", "mesh": 0}],
        "materials": [{"name": "Collision", "doubleSided": True,
                       "pbrMetallicRoughness": {"baseColorFactor": [.9, .2, .6, 1], "metallicFactor": 0}}],
        "meshes": [{"name": "Kestrel collision", "primitives": [
            {"attributes": {"POSITION": 0, "NORMAL": 1}, "indices": 2, "material": 0}]}],
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": [
            {"buffer": 0, "byteLength": len(positions), "target": 34962},
            {"buffer": 0, "byteOffset": len(positions), "byteLength": len(normal_data), "target": 34962},
            {"buffer": 0, "byteOffset": len(positions)+len(normal_data), "byteLength": len(index_data), "target": 34963},
        ],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": len(points), "type": "VEC3", "min": lo, "max": hi},
            {"bufferView": 1, "componentType": 5126, "count": len(normals), "type": "VEC3"},
            {"bufferView": 2, "componentType": 5123, "count": len(indices), "type": "SCALAR"},
        ],
    }
    header = json.dumps(document, separators=(",", ":")).encode("utf-8")
    header += b" " * (-len(header) % 4)
    print(f"{len(parts)} closed boxes, {len(indices)//3} triangles, bounds (metres) {lo} to {hi}")
    print(f"Standing position {STAND_POINT}, horizontal clearance {clearance:.3f} m")
    return (struct.pack("<4sIII4s", b"glTF", 2, 28+len(header)+len(binary), len(header), b"JSON")
            + header + struct.pack("<I4s", len(binary), b"BIN\0") + binary)


if __name__ == "__main__":
    OUTPUT.write_bytes(glb(list(boxes())))
