"""Reads the exported console back and lists what the runtime binds, with values from the GLB itself, not from Blender.

    python glb_inventory.py ../cdc-console-v2.glb [OUT.json]

For every node whose extras have a pixie_role: name, role, id, its pose in the console's frame (glTF: metres, +Y up, the operator
looking along -Z; rotation xyzw) and its extras. For every screen also the UV of its visual top-left and bottom-right corners,
and its local right, up and out directions, as exported.
"""
import json
import math
import struct
import sys


def load(path):
    b = open(path, "rb").read(); n = struct.unpack_from("<I", b, 12)[0]; js = json.loads(b[20:20 + n]); bin_ = b[20 + n + 8:]; return js, bin_


def accessor(js, bin_, i):
    a = js["accessors"][i]; v = js["bufferViews"][a["bufferView"]]; k = {"VEC2": 2, "VEC3": 3, "SCALAR": 1}[a["type"]]; o = v.get("byteOffset", 0) + a.get("byteOffset", 0); st = v.get("byteStride", 4 * k)
    return [struct.unpack_from("<%df" % k, bin_, o + st * j) for j in range(a["count"])]


def mat(n):
    if "matrix" in n: m = n["matrix"]; return [[m[c * 4 + r] for c in range(4)] for r in range(4)]
    x, y, z, w = n.get("rotation", [0, 0, 0, 1]); t = n.get("translation", [0, 0, 0]); s = n.get("scale", [1, 1, 1])
    R = [[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]]
    return [[R[r][0] * s[0], R[r][1] * s[1], R[r][2] * s[2], t[r]] for r in range(3)] + [[0, 0, 0, 1]]


def mul(a, b): return [[sum(a[r][k] * b[k][c] for k in range(4)) for c in range(4)] for r in range(4)]


def quat(m):
    c = [[m[r][k] / math.sqrt(sum(m[q][k] ** 2 for q in range(3))) for k in range(3)] for r in range(3)]; tr = c[0][0] + c[1][1] + c[2][2]
    if tr > 0: s = math.sqrt(tr + 1) * 2; return [(c[2][1] - c[1][2]) / s, (c[0][2] - c[2][0]) / s, (c[1][0] - c[0][1]) / s, s / 4]
    i = max(range(3), key=lambda k: c[k][k]); j, k = (i + 1) % 3, (i + 2) % 3; s = math.sqrt(1 + c[i][i] - c[j][j] - c[k][k]) * 2; q = [0, 0, 0, 0]
    q[i] = s / 4; q[j] = (c[j][i] + c[i][j]) / s; q[k] = (c[k][i] + c[i][k]) / s; q[3] = (c[k][j] - c[j][k]) / s; return q


def main(path, out=None):
    js, bin_ = load(path); nodes = js["nodes"]; world = {}; parent = {}
    for i, n in enumerate(nodes):
        for c in n.get("children", []): parent[c] = i
    def W(i):
        if i not in world: world[i] = mul(W(parent[i]), mat(nodes[i])) if i in parent else mat(nodes[i])
        return world[i]
    items = []
    for i, n in enumerate(nodes):
        ex = n.get("extras") or {}
        if "pixie_role" not in ex: continue
        m = W(i); it = dict(name=n["name"], role=ex["pixie_role"], id=ex.get("pixie_id"), parent=nodes[parent[i]]["name"] if i in parent else None,
                            position=[round(m[r][3], 4) for r in range(3)], rotation_xyzw=[round(v, 5) for v in quat(m)], extras={k: v for k, v in ex.items() if k not in ("pixie_role", "pixie_id")})
        if ex["pixie_role"] == "screen":
            prim = js["meshes"][n["mesh"]]["primitives"][0]; P = accessor(js, bin_, prim["attributes"]["POSITION"]); T = accessor(js, bin_, prim["attributes"]["TEXCOORD_0"])
            front = [(p, t) for p, t in zip(P, T) if abs(p[1] - max(q[1] for q in P)) < 1e-5]      # the face: local +Y is out of the panel
            tl = min(front, key=lambda q: (round(q[0][0], 4), round(q[0][2], 4))); br = max(front, key=lambda q: (round(q[0][0], 4), round(q[0][2], 4)))
            tl = min((q for q in front if abs(q[0][0] - tl[0][0]) < 1e-5), key=lambda q: q[0][2]); br = max((q for q in front if abs(q[0][0] - br[0][0]) < 1e-5), key=lambda q: q[0][2])
            it["screen"] = dict(uv_top_left=[round(v, 4) for v in tl[1]], uv_bottom_right=[round(v, 4) for v in br[1]], right=[1, 0, 0], up=[0, 0, -1], out=[0, 1, 0],
                                corner_top_left_local=[round(v, 4) for v in tl[0]], corner_bottom_right_local=[round(v, 4) for v in br[0]])
        items.append(it)
    counts = {}
    for it in items: counts[it["role"]] = counts.get(it["role"], 0) + 1
    doc = dict(file=path.replace("\\", "/").split("/")[-1], frame="glTF: metres, +Y up; the seated operator looks along -Z; rotations xyzw; positions in the console's frame",
               convention="screens, sockets, controls and lamps: local +Y out of the panel, +X to the operator's right; on a screen the visual up is local -Z", counts=counts, items=items)
    if out: json.dump(doc, open(out, "w", encoding="utf-8"), indent=1)
    print(json.dumps(counts))
    for it in items:
        if it["role"] == "screen": print(it["id"], "UV top-left", it["screen"]["uv_top_left"], "bottom-right", it["screen"]["uv_bottom_right"], "size", it["extras"]["width_m"], "x", it["extras"]["height_m"])
    return doc


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else None)
