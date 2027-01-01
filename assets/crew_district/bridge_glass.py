"""Register public information displays on the existing Bridge glass.

Run from any directory with Python 3.10+. This reads both GLBs, checks that the
district retained the source glass and writes only the C++ layout. No modelling
package or renderer is needed. A row is one planar display, not a new mesh.
"""
import argparse
import collections
import json
import math
from pathlib import Path
import struct

ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "src" / "BridgeGlass.generated.hpp"


def check(condition, note):
    if not condition:
        raise ValueError(note)


def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def mul(a, k):
    return tuple(x * k for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def unit(v):
    return mul(v, 1 / math.sqrt(dot(v, v)))


def cross(a, b):
    return tuple(a[i-2] * b[i-1] - a[i-1] * b[i-2] for i in range(3))


def mean(values):
    return tuple(sum(axis)/len(values) for axis in zip(*values))


class Asset:
    def __init__(self, relative):
        data = (ROOT / relative).read_bytes()
        magic, version, length, size, kind = struct.unpack_from("<4sIII4s", data)
        check((magic, version, length, kind) == (b"glTF", 2, len(data), b"JSON"), relative)
        self.doc = json.loads(data[20:20+size])
        self.buffer = data[size+28:]
        self.nodes = {n["name"]: n for n in self.doc["nodes"] if "name" in n}

    def triples(self, index):
        desc = self.doc["accessors"][index]
        check(desc["type"] == "VEC3" and desc["componentType"] == 5126, "Expected float3")
        view = self.doc["bufferViews"][desc["bufferView"]]
        start = view.get("byteOffset", 0) + desc.get("byteOffset", 0)
        return [struct.unpack_from("<fff", self.buffer, start + i * view.get("byteStride", 12))
                for i in range(desc["count"])]

    def glass(self):
        for name, node in self.nodes.items():
            if "mesh" not in node:
                continue
            for pr in self.doc["meshes"][node["mesh"]]["primitives"]:
                if self.doc["materials"][pr["material"]]["name"] != "Prop_Screen_Off":
                    continue
                check(not any(k in node for k in ("matrix", "translation", "rotation", "scale")),
                      "The room has moved. Revalidate face placement.")
                yield name, self.triples(pr["attributes"]["POSITION"]), self.triples(pr["attributes"]["NORMAL"])


def face(points, normals, origin):
    # Repeated face vertices preserve hard edges. Select the broad side
    # pointing towards the operator, including the nearly horizontal desks.
    groups = collections.defaultdict(list)
    for p, n in zip(points, normals):
        groups[tuple(round(x, 5) for x in n)].append(p)
    check(len(groups) == 6 and all(len(v) == 4 for v in groups.values()), "Not a rectangular plate")
    eye = add(origin, (0, 1.42, 0))

    def priority(item):
        normal, corners = item
        a, b, _ = sorted(math.dist(corners[0], x) for x in corners[1:])
        return a * b if dot(normal, add(eye, mul(mean(corners), -1))) > 0 else -1

    n, corners = max(groups.items(), key=priority)
    n = unit(n)
    center = mean(corners)
    right = unit(cross((0, 1, 0), n))
    up = cross(n, right)
    # The 7.5 mm border follows the actual slant, with room for depth precision.
    extent = lambda axis: max(dot(add(x, mul(center, -1)), axis) for x in corners) - .0075
    w, h = extent(right), extent(up)
    check(w > .28 and h > .12 and dot(n, add(eye, mul(center, -1))) > .04, "Bad glass winding")
    return add(center, mul(n, .0045)), mul(right, w), mul(up, h), w / h


# Default service pages. They drive public readouts only, never the underlying
# device represented by a placeholder prop.
ROLES = {
    "Pilot": ("Pilot", "Drive", "Helm"),
    "Copilot_Left": ("Copilot L", "Supply", "Port"),
    "Copilot_Right": ("Copilot R", "Drive", "Stbd"),
    "Navigator": ("Navigation", "Transit", "Route"),
    "Engineer": ("Engineering", "Supply", "Power"),
    "Hull": ("Hull services", "Habitat", "Hull"),
    "Logistics": ("Logistics", "Transit", "Stores"),
    "Communications": ("Communications", "Log", "Comms"),
}
BANKS = ["Front_Left", "Front_Right", "Rear_Left", "Rear_Right"]


def layout():
    original = Asset("models/cdc-room.glb")
    active = Asset("models/crew/bridge.glb")
    plates = list(original.glass())
    vertices = lambda groups: collections.Counter(p for _, positions, _ in groups for p in positions)
    check(vertices(plates) == vertices(active.glass()), "Source glass differs from the shipped district")
    stations = {name[8:]: n for name, n in original.nodes.items() if name.startswith("Station_")}
    check(len(stations) == 31, "Review station register after a layout change")
    for name, node in stations.items():
        check(active.nodes["Station_" + name]["translation"] == node["translation"], "Moved station")
    # A marker belongs to exactly one listening post. The other tall wall
    # displays have glass but no seats. They get separate walk-up repeaters.
    posts = [("Bridge desk", "Desk", "Supply", (0, 4, -9.85), (0, 0, -1), "Desk")]
    owners = {}

    def register(name, label, short, channel, kind):
        node = stations[name]
        _, y, _, w = node.get("rotation", (0, 0, 0, 1))
        facing = (-2*w*y, 0, 2*y*y-1)
        owners[name] = len(posts)
        posts.append((label, short, channel, tuple(node["translation"]), facing, kind))

    for name, (label, channel, short) in ROLES.items():
        register(name, label, short, channel, "Engineer" if name == "Engineer" else "Crew")
    for b, bank in enumerate(BANKS):
        for i, channel in enumerate(("Supply", "Drive", "Habitat", "Log")):
            tag = f"{chr(65+b)}{i+1}"
            register(f"Hangar_{bank}_{i+1}", f"Hangar {tag}", tag, channel, "Pod")
    extras = sorted((name for name in stations if name not in owners), key=lambda k: stations[k]["translation"][::-1])
    for i, name in enumerate(extras):
        register(name, f"Repeater {i+1:02}", f"R{i+1:02}", "Log", "Repeater")

    faces = []
    walls = []
    count = 0
    for name, points, normals in plates:
        check(name.startswith("Prop_") and name.endswith("_screen"), "Unregistered glass")
        key = name[5:-7]
        if key == "Map_Table":
            check(len(points) == 288 and abs(max(p[1] for p in points)-.957) < .001, "Map table height")
            continue
        check(len(points) % 24 == 0, "Unsupported panel topology")
        count += len(points) // 24
        if key == "Engineer":
            check(len(points) == 48, "General engineering uses its two high-resolution sheets")
            continue
        if key not in owners and not key.startswith("Hangar_"):
            walls.append((mean(points), points, normals))
            continue
        for k in range(0, len(points), 24):
            seat = owners[key + "_" + str(1+k//48)] if key.startswith("Hangar_") else owners[key]
            faces.append((seat, face(points[k:k+24], normals[k:k+24], posts[seat][3])))
    for i, (center, points, normals) in enumerate(sorted(walls)):
        sign = math.copysign(1, center[2])
        seat = len(posts)
        posts.append((f"Gallery {i+1:02}", f"G{i+1:02}", "Habitat", (center[0], 4, sign*10.0),
                      (0, 0, sign), "Repeater"))
        for k in range(0, len(points), 24):
            faces.append((seat, face(points[k:k+24], normals[k:k+24], posts[seat][3])))
    check(len(walls) == 4 and count == 96 and len(faces) == 94, "Unexpected screen count")
    # Four narrow readouts inside the raised rim of the circular chart table,
    # clear of the central hub and readable from all four approaches.
    table = len(posts)
    posts.append(("Chart table", "Map", "Transit", (0, 0, 0), (0, 0, -1), "Table"))
    for right in ((1, 0, 0), (0, 0, 1), (-1, 0, 0), (0, 0, -1)):
        up = cross((0, 1, 0), right)
        faces.append((table, (add((0, .962, 0), mul(up, -.642)), mul(right, .435), mul(up, .168), .435/.168)))
    return posts, sorted(faces, key=lambda f: f[0])


def triple(values):
    return "{" + ",".join(str(round(x, 5) or 0) for x in values) + "}"


def render():
    posts, faces = layout()
    # Pack the repeaters under the high-resolution instruments. Put plates
    # of like aspect in the same row to retain the pixel density on the desk.
    positions = {}
    x, y, height = 0, 780, 0
    for i in sorted(range(len(faces)), key=lambda k: faces[k][1][-1]):
        aspect = faces[i][1][-1]
        w = 176
        h = round(w / aspect)
        if x + w > 2020:
            x, y, height = 0, y + height + 5, 0
        positions[i] = (x, y, w, h)
        height = max(height, h)
        x += w + 6
    check(y + height <= 1508, f"Atlas overflow at {y + height}")

    result = [
        "// Generated by assets/crew_district/bridge_glass.py. Do not edit by hand.",
        "#pragma once", "", "#include <pixie/math/pxMat.hpp>", "",
        "#include <array>", "#include <cstddef>", "#include <string_view>", "",
        "namespace titan::crew::bridge {", "",
        "enum class Channel { Supply, Drive, Habitat, Transit, Log, Count };",
        "enum class Kind { Desk, Crew, Engineer, Pod, Repeater, Table };", "",
        "struct Station {",
        "    std::string_view title, code;",
        "    Channel channel;",
        "    pxVec3 seat, facing;",
        "    Kind kind;",
        "};",
        "struct Glass {",
        "    std::size_t owner, index;",
        "    pxVec3 center, right, up;",
        "    int x, y, w, h;",
        "};", "",
        "inline constexpr std::array<Station, " + str(len(posts)) + "> stations{{",
    ]
    for title, short, channel, seat, facing, kind in posts:
        result.append(f'    {{"{title}","{short}",Channel::{channel},{triple(seat)},{triple(facing)},Kind::{kind}}},')
    result += ["}};", "", "inline constexpr std::array<Glass, " + str(len(faces)) + "> glass{{"]
    page = collections.Counter()
    for i, (seat, (c, u, v, _)) in enumerate(faces):
        rect = ",".join(map(str, positions[i]))
        result.append(f"    {{{seat},{page[seat]},{triple(c)},{triple(u)},{triple(v)},{rect}}},")
        page[seat] += 1
    result += ["}};", "", "} // namespace titan::crew::bridge", ""]
    return "\n".join(result)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    content = render()
    if args.check:
        check(OUTPUT.read_text(encoding="utf-8") == content, "Regenerate the Bridge display bindings")
    else:
        OUTPUT.write_text(content, encoding="utf-8", newline="\n")
    print("Verified 31 markers, 4 gallery pairs, 96 glass faces and one chart table against the playable room.")


if __name__ == "__main__":
    main()
