"""Copies a console model to where the game reads it, without the triangles the engine refuses.

    python tools/publish_console.py assets/cdc_console_v3/kestrel.glb models/kestrel.glb

An exporter always leaves a few triangles with no area, where a bevel or a letter closes on itself. The engine refuses
the whole file for one of them. They cannot be seen, so they are left out here, and nothing else changes."""
import json
import math
import struct
import sys

WIDTHS = {5121: ("B", 1), 5123: ("H", 2), 5125: ("I", 4)}


def main(source, target):
    data = bytearray(open(source, "rb").read())
    size = struct.unpack_from("<I", data, 12)[0]; gltf = json.loads(data[20:20 + size]); start = 20 + size + 8
    views, accessors = gltf["bufferViews"], gltf["accessors"]

    def place(index):
        accessor = accessors[index]; view = views[accessor["bufferView"]]
        return start + view.get("byteOffset", 0) + accessor.get("byteOffset", 0), view.get("byteStride"), accessor

    dropped = mended = 0; seen = set(); where = {}
    for mesh in gltf["meshes"]:
        for part in mesh["primitives"]:
            if part["indices"] in seen: continue
            seen.add(part["indices"])
            at, stride, accessor = place(part["attributes"]["POSITION"]); stride = stride or 12
            points = [struct.unpack_from("<3f", data, at + i * stride) for i in range(accessor["count"])]
            first, _, indices = place(part["indices"]); code, width = WIDTHS[indices["componentType"]]
            numbers = struct.unpack_from("<%d%s" % (indices["count"], code), data, first); kept = []
            for i in range(0, len(numbers), 3):
                a, b, c = (points[n] for n in numbers[i:i + 3])
                u, v = [b[k] - a[k] for k in range(3)], [c[k] - a[k] for k in range(3)]
                cross = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                if sum(k * k for k in cross) > 0: kept += numbers[i:i + 3]
                else: dropped += 1; where[mesh.get("name")] = where.get(mesh.get("name"), 0) + 1
            if len(kept) < len(numbers):
                struct.pack_into("<%d%s" % (len(kept), code), data, first, *kept); indices["count"] = len(kept)
                for key in ("min", "max"): indices.pop(key, None)
            at, stride, accessor = place(part["attributes"]["NORMAL"]); stride = stride or 12
            for i in range(accessor["count"]):
                normal = struct.unpack_from("<3f", data, at + i * stride)
                if not all(map(math.isfinite, normal)) or sum(k * k for k in normal) <= 0: struct.pack_into("<3f", data, at + i * stride, 0, 1, 0); mended += 1
    if dropped or mended:
        text = json.dumps(gltf, separators=(",", ":")).encode(); text += b" " * (-len(text) % 4); rest = data[20 + size:]
        data = struct.pack("<4sII", b"glTF", 2, 20 + len(text) + len(rest)) + struct.pack("<I4s", len(text), b"JSON") + text + rest
    open(target, "wb").write(data)      # with nothing to leave out it is the same file, and Git keeps it once
    print("%s: %d triangles without area left out of %d meshes, %d normals mended" % (target, dropped, len(where), mended))
    for name, count in sorted(where.items(), key=lambda entry: -entry[1])[:8]: print("  %5d  %s" % (count, name))


if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    main(*sys.argv[1:])
