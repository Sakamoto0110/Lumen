"""Compare the static bridge derivative with its unmodified authoring inputs."""
from collections import Counter
from math import isfinite
from struct import Struct

from bridge_finish import RECEIVERS, DECKS, stream
from geometry import ROOT, read_glb


def check(test, reason):
    if not test:
        raise ValueError(reason)


def geometry(doc, data):
    """Triangle winding, normals, UVs and per-instance sorting are significant."""
    records = Counter()
    draws = 0
    packed = Struct("<8f")
    for node in doc["nodes"]:
        if "mesh" not in node:
            continue
        for p in doc["meshes"][node["mesh"]]["primitives"]:
            draws += 1
            check(p.get("mode", 4) == 4, "Unexpected primitive")
            mat = doc["materials"][p["material"]]
            name = mat["name"]
            if name == "Room_Floor_Tread" and node["name"] in DECKS:
                name = "Ring coating"
            owner = (node["name"] if mat.get("alphaMode", "OPAQUE") != "OPAQUE" or
                     node.get("extras", {}).get("pixie_role") == "sim_joint" else "")
            pos, normal, uv = [stream(doc, data, p["attributes"][k])
                               for k in ("POSITION", "NORMAL", "TEXCOORD_0")]
            indices = stream(doc, data, p["indices"])
            check(len(pos) == len(normal) and len(uv)*3 == len(pos)*2 and len(indices)%3 == 0,
                  "Bridge stream lengths disagree")
            check(all(map(isfinite, pos)) and all(map(isfinite, normal)) and all(map(isfinite, uv)),
                  "Non-finite room data")
            # Only the panel textures receive a new set of lightmap coordinates.
            if name in RECEIVERS:
                uv = (0.,) * len(uv)
            vertices = [packed.pack(*pos[i*3:i*3+3], *normal[i*3:i*3+3], *uv[i*2:i*2+2])
                        for i in range(len(pos)//3)]
            for i in range(0, len(indices), 3):
                a, b, c = indices[i:i+3]
                records[name, owner, vertices[a] + vertices[b] + vertices[c]] += 1
    return records, draws


def remove(doc, names):
    for node in doc["nodes"]:
        if node["name"] in names:
            del node["mesh"]
            names.remove(node["name"])
    check(not names, "Unfamiliar door")


def markings(doc):
    return [{key: value for key, value in node.items() if key != "mesh"} for node in doc["nodes"]]


def main():
    src = ROOT / "models"
    dst = src / "crew"
    # Collision remains byte-identical, with one obsolete door link detached.
    collision, blob = read_glb(src / "cdc-room-collision.glb")
    remove(collision, {"CDC_Door_Collision"})
    check(read_glb(dst / "bridge-collision.glb") == (collision, blob),
          "Unexpected change to bridge walkable surfaces")
    original, blob = read_glb(src / "cdc-room.glb")
    remove(original, {f"CDC_Door_{part}_{hand}" for part in ("Handle", "Leaf")
                      for hand in ("Left", "Right")})
    room, out = read_glb(dst / "bridge.glb")
    check(markings(original) == markings(room) and original["scenes"] == room["scenes"],
          "Bridge node metadata changed")
    before, initial = geometry(original, blob)
    after, final = geometry(room, out)
    check(before == after, f"Missing {(before-after).total()} and unexpected {(after-before).total()} triangles")
    check(final < initial, "Stationary batching disabled")
    for m in room["materials"]:
        if m["name"] in RECEIVERS:
            check("baseColorTexture" in m["pbrMetallicRoughness"], "Unbaked receiver")
    for p in room["meshes"][0]["primitives"]:
        if room["materials"][p["material"]]["name"] in RECEIVERS:
            samples = stream(room, out, p["attributes"]["TEXCOORD_0"])
            check(min(samples) > 0 and max(samples) < 1 and max(samples) > .05,
                  "Invalid bridge lightmap coordinates")
    print(f"Bridge checked: {initial} -> {final} primitive batches. {after.total()} triangles, "
          f"{len(room['nodes'])} nodes and collision preserved. Moving leaves detached.")


if __name__ == "__main__":
    main()
