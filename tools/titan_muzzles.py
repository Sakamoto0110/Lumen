"""Writes muzzles.json for the Titan's six weapon sets, read from the exported moving parts themselves (2026-12-26, task T005).

    python titan_muzzles.py STAGE

For each set: the runtime's station id, the part that elevates its barrels, and the muzzle of the reference barrel (the middle one of a
main turret) as a position and a unit direction in that part's own frame: glTF axes, metres. A barrel is a mesh whose Blender +Z runs
along it, which the exporter turns into the node's local +Y, so the muzzle is the point (0, LENGTH, 0) of that node.
"""
import json
import math
import struct
import sys
from pathlib import Path

# station, part file, reference barrel node, barrel length (m): the lengths are those build.py gives the barrels
SETS = (("main_starboard", "starboard-turret-elevation.glb", "Main_Turret_Barrel_R_2", 560.0), ("main_port", "port-turret-elevation.glb", "Main_Turret_Barrel_L_2", 560.0),
        ("front_starboard", "front-starboard-gun-elevation.glb", "Front_Gun_Barrel_R", 330.0), ("front_port", "front-port-gun-elevation.glb", "Front_Gun_Barrel_L", 330.0),
        ("rear_gun", "rear-gun-cradle.glb", "Rear_Gun_Barrel", 900.0), ("top_gun", "top-gun-cradle.glb", "Top_Gun_Barrel", 900.0))


def turn(q, v):
    x, y, z, w = q; t = [2 * (y * v[2] - z * v[1]), 2 * (z * v[0] - x * v[2]), 2 * (x * v[1] - y * v[0])]
    return [v[0] + w * t[0] + y * t[2] - z * t[1], v[1] + w * t[1] + z * t[0] - x * t[2], v[2] + w * t[2] + x * t[1] - y * t[0]]


def join(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return [aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx, aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz]


def pose(path, name):
    """Position and rotation of a node in the file's scene, from the root down."""
    data = Path(path).read_bytes(); gltf = json.loads(data[20:20 + struct.unpack_from("<I", data, 12)[0]]); found = {}

    def walk(i, p, q):
        n = gltf["nodes"][i]
        if any(abs(s - 1) > 1e-6 for s in n.get("scale", (1, 1, 1))) or "matrix" in n: raise SystemExit(f"{path}: {n.get('name')} has a scale or a matrix")
        p = [a + b for a, b in zip(p, turn(q, n.get("translation", (0, 0, 0))))]; q = join(q, n.get("rotation", (0, 0, 0, 1))); found[n.get("name")] = (p, q)
        for c in n.get("children", ()): walk(c, p, q)
    for r in gltf["scenes"][gltf.get("scene", 0)]["nodes"]: walk(r, [0, 0, 0], [0, 0, 0, 1])
    return found[name]


def main(stage):
    stage = Path(stage); out = []
    for station, file, node, length in SETS:
        p, q = pose(stage / file, node); axis = turn(q, (0, 1, 0)); n = math.sqrt(sum(v * v for v in axis)); axis = [v / n for v in axis]
        muzzle = [a + b * length for a, b in zip(p, axis)]
        out.append(dict(station=station, partModel="models/" + file, position_m=[round(v, 3) for v in muzzle], direction=[round(v, 6) for v in axis], referenceBarrel=node, barrelLength_m=length))
    doc = dict(note="Muzzle of each weapon set, in the frame of the part that elevates its barrels (the part's origin is its pivot). glTF axes, metres, unit direction. Read from the exported files. Main turrets: the middle barrel.", muzzles=out)
    (stage / "muzzles.json").write_text(json.dumps(doc, indent=1), encoding="utf-8")
    for m in out: print("MUZZLE %-16s %-38s %s %s" % (m["station"], m["partModel"], m["position_m"], m["direction"]))


if __name__ == "__main__":
    main(sys.argv[1])
