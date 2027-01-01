"""Read the binary console back after export. No Blender or third-party imports.

    python audit.py kestrel.glb -o inventory.json

Omit -o to print JSON. All inputs form one inventory. Each transform and mesh
index stays in its own GLB's frame. A failed check results in exit status 1.
"""

import argparse
from collections import Counter, defaultdict
import json
import math
from pathlib import Path
import runpy
import struct
import sys
from types import SimpleNamespace


# Read the team's canonical tables without invoking the checker's CLI or
# reusing its validation pass. run_path leaves the tools directory untouched.
CHECKER = Path(__file__).resolve().parents[2] / "tools" / "check_console_model.py"
contract = SimpleNamespace(**runpy.run_path(str(CHECKER)))
COMPONENTS = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
WIDTHS = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
EPSILON = 1e-5


def require(condition, message):
    if not condition:
        raise ValueError(message)


def numeric(value):
    return type(value) in (float, int) and math.isfinite(value)


def required_roles():
    return {
        **dict.fromkeys(contract.LAMPS, "lamp"),
        **dict.fromkeys(contract.CONTROLS, "control"),  # master_caution also has a lit child
        **dict.fromkeys(contract.NEEDLES, "needle"),
        **dict.fromkeys(contract.SCREENS, "screen"),
        **contract.MARKERS,
        "indicator_gear": "drum",
    }


def read_glb(path):
    raw = memoryview(path.read_bytes())
    magic, version, length = struct.unpack_from("<4sII", raw)
    require((magic, version, length) == (b"glTF", 2, len(raw)), "Invalid GLB 2 header or file size")
    chunks = {}
    offset = 12
    while offset < length:
        size, kind = struct.unpack_from("<I4s", raw, offset)
        offset += 8
        require(size % 4 == 0 and offset + size <= length, "Misaligned or truncated GLB chunk")
        require(kind not in chunks, "Duplicate GLB chunk")
        chunks[kind] = raw[offset:offset + size]
        offset += size
    require(next(iter(chunks), None) == b"JSON", "Missing initial JSON chunk")
    data = json.loads(chunks[b"JSON"].tobytes())
    require(data["asset"]["version"] == "2.0", "Expected glTF 2.0")
    binary = chunks.get(b"BIN\x00", memoryview(b""))
    if "buffers" in data:
        buffers = data["buffers"]
        require(len(buffers) == 1 and "uri" not in buffers[0], "Expected one embedded buffer")
        byte_count = buffers[0]["byteLength"]
        require(0 <= len(binary) - byte_count < 4, "Invalid BIN chunk length")
        binary = binary[:byte_count]
    return data, binary


def accessor(data, binary, index):
    a = data["accessors"][index]
    require("sparse" not in a and "bufferView" in a, f"Accessor {index} must be a dense buffer")
    view = data["bufferViews"][a["bufferView"]]
    component = a["componentType"]
    unpacker = struct.Struct("<" + COMPONENTS[component] * WIDTHS[a["type"]])
    stride = view.get("byteStride", unpacker.size)
    start = view.get("byteOffset", 0)
    offset = a.get("byteOffset", 0)
    count = a["count"]
    end = offset + (count - 1) * stride + unpacker.size
    require(view["buffer"] == 0 and count > 0 and offset >= 0 and start >= 0
            and stride >= unpacker.size and end <= view["byteLength"]
            and start + view["byteLength"] <= len(binary), f"Invalid bounds for accessor {index}")
    rows = (unpacker.unpack_from(binary, start + offset + i * stride) for i in range(count))
    if a.get("normalized"):
        scale = {5120: 127, 5121: 255, 5122: 32767, 5123: 65535}[component]
        return (tuple(max(-1., v / scale) for v in row) for row in rows)
    return rows


def geometry(data, binary):
    """Read actual attribute bytes once per accessor, including untagged parts."""
    checked, vertices, triangles = set(), 0, 0
    for i, mesh in enumerate(data.get("meshes", [])):
        for prim in mesh["primitives"]:
            require(prim.get("mode", 4) == 4, f"Mesh {i} is not a triangle mesh")
            attrs = prim["attributes"]
            pos = data["accessors"][attrs["POSITION"]]
            count = pos["count"]
            require(pos["type"] == "VEC3" and count > 0, f"Mesh {i} has no valid positions")
            vertices += count
            for name, index in attrs.items():
                a = data["accessors"][index]
                require(a["count"] == count, f"Mesh {i} has mismatched {name} count")
                if index not in checked:
                    checked.add(index)
                    rows = accessor(data, binary, index)
                    if a["componentType"] == 5126:
                        require(all(all(map(math.isfinite, row)) for row in rows),
                                f"Mesh {i} has non-finite {name} data in accessor {index}")
            positions = list(accessor(data, binary, attrs["POSITION"]))
            indices = range(count)
            if "NORMAL" in attrs:
                require(all(x*x + y*y + z*z > 0 for x, y, z in accessor(data, binary, attrs["NORMAL"])),
                        f"Mesh {i} has a null normal")
            if "indices" in prim:
                index = prim["indices"]
                a = data["accessors"][index]
                require(a["type"] == "SCALAR" and a["componentType"] in (5121, 5123, 5125)
                        and not a.get("normalized"), f"Invalid triangle index format in mesh {i}")
                indices = [v for v, in accessor(data, binary, index)]
                require(all(v < count for v in indices),
                        f"Vertex index outside positions in mesh {i}")
                count = a["count"]
            require(count % 3 == 0, f"Mesh {i} has incomplete triangles")
            for j in range(0, count, 3):
                a, b, c = (positions[k] for k in indices[j:j+3])
                u, v, w = b[0]-a[0], b[1]-a[1], b[2]-a[2]
                x, y, z = c[0]-a[0], c[1]-a[1], c[2]-a[2]
                require(v*z != w*y or w*x != u*z or u*y != v*x,
                        f"Mesh {i} has a zero-area triangle {j // 3}")
            triangles += count // 3
    return {"vertices": vertices, "triangles": triangles, "attribute_accessors": len(checked)}


def node_matrix(node):
    """Use glTF column-major storage for both matrix and TRS nodes."""
    if "matrix" in node:
        m = node["matrix"]
        require(not any(k in node for k in ("rotation", "translation", "scale")), "Mixed TRS and matrix")
        require(len(m) == 16 and m[3::4] == [0, 0, 0, 1], "Invalid node matrix")
        return m
    x, y, z, w = node.get("rotation", (0, 0, 0, 1))
    sx, sy, sz = node.get("scale", (1, 1, 1))
    tx, ty, tz = node.get("translation", (0, 0, 0))
    require(abs(x*x + y*y + z*z + w*w - 1) < EPSILON, "Rotation quaternion is not normalized")
    return [
        sx*(1-2*y*y-2*z*z), sx*(2*x*y+2*z*w), sx*(2*x*z-2*y*w), 0,
        sy*(2*x*y-2*z*w), sy*(1-2*x*x-2*z*z), sy*(2*y*z+2*x*w), 0,
        sz*(2*x*z+2*y*w), sz*(2*y*z-2*x*w), sz*(1-2*x*x-2*y*y), 0,
        tx, ty, tz, 1,
    ]


def multiply(a, b):
    return [sum(a[k*4+r] * b[c*4+k] for k in range(4)) for c in range(4) for r in range(4)]


def unit_scale(node, matrix):
    x, y, z = (matrix[k:k+3] for k in (0, 4, 8))
    det = (x[0]*(y[1]*z[2] - y[2]*z[1]) + x[1]*(y[2]*z[0] - y[0]*z[2])
           + x[2]*(y[0]*z[1] - y[1]*z[0]))
    return (all(abs(v - 1) < EPSILON for v in node.get("scale", []))
            and all(abs(math.hypot(*axis) - 1) < EPSILON for axis in (x, y, z))
            and abs(det - 1) < EPSILON)


def screen(data, binary, mesh_index):
    """Measure correct winding, facing and UV orientation in the GLB mesh itself."""
    primitives = data["meshes"][mesh_index]["primitives"]
    require(len(primitives) == 1, "Expected one display primitive")
    prim = primitives[0]
    attrs = prim["attributes"]
    material = prim["material"]
    require(0 <= material < len(data["materials"]), "Invalid display material")
    pos = list(accessor(data, binary, attrs["POSITION"]))
    uv = list(accessor(data, binary, attrs["TEXCOORD_0"]))
    indices = ([i for i, in accessor(data, binary, prim["indices"])]
               if "indices" in prim else list(range(len(pos))))
    if "NORMAL" in attrs:
        require(all(math.dist(n, (0, 1, 0)) < .001 for n in accessor(data, binary, attrs["NORMAL"])),
                "Display normals do not face local +Y")
    for i in range(0, len(indices), 3):
        a, b, c = (pos[index] for index in indices[i:i+3])
        area = (b[2]-a[2])*(c[0]-a[0]) - (b[0]-a[0])*(c[2]-a[2])
        require(area > 0, "Display winding is reversed or degenerate")
    x, y, z = zip(*(pos[j] for j in indices))
    left, top = min(x), min(z)
    w, h = max(x)-left, max(z)-top
    require(w > 0 and h > 0 and max(y)-min(y) < EPSILON, "Expected a flat XZ display")
    corners = {}
    for j in indices:
        u, v = (pos[j][0]-left)/w, (pos[j][2]-top)/h
        require(math.dist(uv[j], (u, v)) < .0001, "UVs must run along +X and +Z from top left")
        if u in (0, 1) and v in (0, 1):
            key = ("top_" if v == 0 else "bottom_") + ("left" if u == 0 else "right")
            corners[key] = {"position": pos[j], "uv": uv[j]}
    require(len(corners) == 4, "Missing one or more display corners")
    return {"material": material, "material_name": data["materials"][material].get("name"),
            "normal_source": "normals and winding" if "NORMAL" in attrs else "triangle winding",
            "width_m": w, "height_m": h, "corners": corners}


def validate_gauge(extras):
    axis = extras.get("axis")
    require(isinstance(axis, list) and len(axis) == 3 and all(map(numeric, axis))
            and abs(math.hypot(*axis) - 1) < .001, "Expected a unit axis vector")
    for key in ("angles", "values"):
        pair = extras.get(key)
        require(isinstance(pair, list) and len(pair) == 2 and all(map(numeric, pair))
                and pair[0] != pair[1], f"Expected two distinct {key}")
    scale = contract.NEEDLES.get(extras["pixie_id"])
    require(not scale or tuple(extras["values"]) == scale, f"Expected value scale {scale}")
    require(isinstance(extras.get("unit"), str) and extras["unit"].strip(), "Missing gauge unit")


def hierarchy(data):
    """Compute asset-space transforms from the default scene, including untagged ancestors."""
    nodes = data["nodes"]
    roots = data["scenes"][data.get("scene", 0)]["nodes"]
    require(roots, "Empty default scene")
    visited = set()
    pending = [(index, [], None) for index in roots]
    while pending:
        index, ancestors, parent = pending.pop()
        require(0 <= index < len(nodes), f"Invalid node index {index}")
        require(index not in visited, f"Cycle or multiple parents at node {index}")
        visited.add(index)
        node = nodes[index]
        local = node_matrix(node)
        world = multiply(parent, local) if parent is not None else local
        require(all(map(numeric, world)), f"Non-finite matrix at node {index}")
        yield index, ancestors, local, world
        for child in node.get("children", []):
            pending.append((child, ancestors + [index], world))
    require(len(visited) == len(nodes), f"{len(nodes) - len(visited)} nodes outside the default scene")


def collect(path, items, errors):
    data, binary = read_glb(path)
    nodes = data["nodes"]
    info = {"file": path.name, "nodes": len(nodes), "meshes": len(data.get("meshes", [])),
            "materials": len(data.get("materials", [])), "roots": []}
    try:
        info.update(geometry(data, binary))
    except (KeyError, IndexError, TypeError, ValueError, struct.error) as exc:
        errors.append(f"{path.name}: geometry: {exc}")
    materials = defaultdict(set)
    for i, node in enumerate(nodes):
        if "mesh" in node:
            for prim in data["meshes"][node["mesh"]]["primitives"]:
                materials[prim.get("material")].add(i)
    minimum, maximum = [math.inf]*3, [-math.inf]*3
    triangles = 0
    for i, ancestors, local, world in hierarchy(data):
        node = nodes[i]
        if not ancestors:
            info["roots"].append({"name": node.get("name"), "index": i, "matrix": local})
            if not unit_scale(node, local):
                errors.append(f"{path.name}: root {i} must have positive unit scale")
            if "mesh" in node or math.hypot(*local[12:15]) > EPSILON:
                errors.append(f"{path.name}: root {i} must be empty and at the origin")
        if "mesh" in node and "triangles" in info:
            for prim in data["meshes"][node["mesh"]]["primitives"]:
                pos = prim["attributes"]["POSITION"]
                triangles += data["accessors"][prim.get("indices", pos)]["count"] // 3
                for x, y, z in accessor(data, binary, pos):
                    for k in range(3):
                        value = world[k]*x + world[k+4]*y + world[k+8]*z + world[k+12]
                        if value < minimum[k]:
                            minimum[k] = value
                        if value > maximum[k]:
                            maximum[k] = value
        extras = node.get("extras") or {}
        if not isinstance(extras, dict) or not ("pixie_id" in extras or "pixie_role" in extras):
            continue
        pid, role = extras.get("pixie_id"), extras.get("pixie_role")
        context = f"{path.name}: node {i} ({pid})"
        if role == "lamp_lit":
            if not extras.get("state"):
                errors.append(f"{context}: missing lamp state")
        elif not all(isinstance(v, str) and v.strip() for v in (pid, role)):
            errors.append(f"{context}: expected both pixie_id and pixie_role")
        if not unit_scale(node, world):
            errors.append(f"{context}: tagged part has a scaled transform")
        names = [nodes[j].get("name", f"#{j}") for j in ancestors]
        bindings = [(nodes[j].get("extras") or {}).get("pixie_id") for j in ancestors
                    if isinstance(nodes[j].get("extras"), dict)]
        item = {"file": path.name, "index": i, "name": node.get("name"), "id": pid, "role": role,
                "parent": names[-1] if names else None, "parent_index": ancestors[-1] if ancestors else None,
                "path": names + [node.get("name", f"#{i}")],
                "ancestor_ids": [item_id for item_id in bindings if item_id],
                "local_position": local[12:15], "world_position": world[12:15],
                "local_matrix": local, "world_matrix": world, "mesh": node.get("mesh"), "extras": extras}
        items.append(item)
        try:
            if role == "screen":
                result = screen(data, binary, node["mesh"])
                item["screen"] = result
                require(materials[result["material"]] == {i}, "Display material reused elsewhere")
                for key in ("width_m", "height_m"):
                    require(abs(result[key] - extras[key]) < .0001, f"Display {key} disagrees with mesh")
                aspect = result["width_m"] / result["height_m"]
                require(abs(extras["aspect"] / aspect - 1) < .01, "Display aspect disagrees with mesh")
            elif role == "view":
                # Local -Z of a glTF view points forward, slightly below the horizon.
                forward = [-world[8], -world[9], -world[10]]
                target = (0, -.17, -1.45)
                expected = [v / math.hypot(*target) for v in target]
                require(math.dist(forward, expected) < .0005, "Operator camera faces away from the panel")
                require(math.dist(world[12:15], (0, 1.2, 1.45)) < .0005, "Seat position changed")
                require(0 < extras.get("vertical_fov_deg", 0) <= 60, "Seat FOV missing or too wide")
            elif role == "control":
                for axis in extras["axes"]:
                    require(math.isclose(math.hypot(*axis["axis"]), 1., abs_tol=.0001), "Control axis is invalid")
                for step in extras.get("positions", ()):
                    a, b = extras["axes"][0]["range"]
                    require(a <= step["at"] <= b, "Switch position outside its travel")
                require("mesh" in node, "Control has no pickable shape")
            elif role == "needle":
                validate_gauge(extras)
        except (KeyError, IndexError, TypeError, ValueError, struct.error) as exc:
            errors.append(f"{context}: {exc}")
    if triangles:
        info["scene_triangles"] = triangles
        info["bounds_m"] = {"min": minimum, "max": maximum}
        if minimum[2] < -1.15 - EPSILON:
            errors.append(f"{path.name}: geometry extends beyond the 1.15 m railing clearance")
        if maximum[0] - minimum[0] > 8.4 + EPSILON:
            errors.append(f"{path.name}: geometry exceeds 8.4 m width")
    if len(info["roots"]) != 1:
        errors.append(f"{path.name}: expected a single scene root")
    return info


def audit(paths):
    expected = required_roles()
    files, items, errors = [], [], []
    for path in paths:
        try:
            files.append(collect(path, items, errors))
        except (OSError, KeyError, IndexError, TypeError, ValueError, struct.error) as exc:
            errors.append(f"{path.name}: {exc}")
    named = [item for item in items if item["role"] != "lamp_lit" and isinstance(item["id"], str)]
    ids = Counter(item["id"] for item in named)
    for pid, count in ids.items():
        if count > 1:
            errors.append(f"Duplicate pixie_id {pid} on {count} nodes")
    lit = defaultdict(list)
    for item in items:
        if item["role"] == "lamp_lit":
            key = (item["file"], item["parent_index"])
            lit[key].append(item["extras"].get("state"))
    for item in named:
        pid, role = item["id"], item["role"]
        base, sep, suffix = pid.partition("__")
        if base not in expected or (sep and not (base in contract.CONTROLS and suffix.isdigit())):
            errors.append(f"{pid}: unknown pixie_id")
            continue
        if role != expected[base]:
            errors.append(f"{pid}: expected {expected[base]} role, found {role}")
        if base in contract.CONTROLS and item["extras"].get("kind") != contract.CONTROLS[base]:
            errors.append(f"{pid}: expected kind {contract.CONTROLS[base]}")
        if base in contract.ON_STICK and contract.ON_STICK[base] not in item["ancestor_ids"]:
            errors.append(f"{pid}: expected a descendant of {contract.ON_STICK[base]}")
        if pid in contract.LAMPS:
            states = lit.get((item["file"], item["index"]), [])
            if sorted(map(str, states)) != sorted(contract.LAMPS[pid]):
                errors.append(f"{pid}: expected lit states {contract.LAMPS[pid]}, found {states}")
    missing = sorted(set(expected) - set(ids))
    if missing:
        errors.append("Missing required IDs: " + ", ".join(missing))
    return {
        "frame": "glTF metres, +Y up. World is each source file's default scene. Matrices are column-major.",
        "screen_convention": "Local +Y out, +X right, -Z up. UV (0,0) at the top left.",
        "files": files, "counts": dict(Counter(item["role"] for item in items if isinstance(item["role"], str))),
        "contract": {"source": "tools/check_console_model.py", "roles": expected},
        "exceptions": {"contact_select": "Screen hit without a node.", "ship_roll": "Blank without a node."},
        "items": sorted(items, key=lambda item: (item["file"], item["index"])),
        "validation": {"passed": not errors, "missing": missing, "additional": sorted(set(ids) - set(expected)),
                       "errors": errors},
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("files", type=Path, nargs="+", metavar="ASSET.glb")
    parser.add_argument("-o", "--output", type=Path, help="Write the inventory here instead of stdout.")
    args = parser.parse_args()
    if args.output and args.output.suffix.lower() != ".json":
        parser.error("The inventory output must be a .json file")
    try:
        doc = audit(args.files)
        result = json.dumps(doc, ensure_ascii=True, allow_nan=False, indent=2) + "\n"
        if args.output:
            args.output.write_text(result, encoding="utf-8")
        else:
            sys.stdout.write(result)
    except (OSError, KeyError, ValueError) as exc:
        print(f"Audit failed: {exc}", file=sys.stderr)
        return 1
    print(f"{len(doc['items'])} tagged nodes: {doc['counts']}", file=sys.stderr)
    for error in doc["validation"]["errors"]:
        print(error, file=sys.stderr)
    return 0 if doc["validation"]["passed"] else 1


if __name__ == "__main__":
    sys.exit(main())
