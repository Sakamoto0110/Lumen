"""Compare Kestrel exports across a finish change, using standard Python.

    python source/compare_finish.py previous.glb kestrel.glb

Vertex welding may change when corners acquire different colors. Count colors
per indexed triangle corner, not per welded vertex. No files are written.
"""

import argparse
from collections import Counter
from math import ceil, isfinite
from pathlib import Path
import runpy
import struct
import sys
from types import SimpleNamespace


# Share the dense GLB reader and screen convention, not the audit CLI.
glb = SimpleNamespace(**runpy.run_path(str(Path(__file__).resolve().parents[1] / "audit.py")))
TOLERANCE = 1e-4


def check(ok, reason):
    if not ok:
        raise ValueError(reason)


def close(left, right, label, tolerance=TOLERANCE):
    check(len(left) == len(right), f"{label}: different sizes")
    difference = max((abs(a-b) for a, b in zip(left, right)), default=0)
    check(difference <= tolerance, f"{label}: maximum difference {difference:.8g} > {tolerance:g}")


def lamp_states(doc):
    """Require the complete set of lit children, attached to their owning lamp."""
    nodes = doc["nodes"]
    states, attached = {}, set()
    for node in nodes:
        pid = node.get("extras", {}).get("pixie_id")
        if pid not in glb.contract.LAMPS:
            continue
        found = []
        for child in node.get("children", []):
            extras = nodes[child].get("extras", {})
            if extras.get("pixie_role") == "lamp_lit":
                check("mesh" in nodes[child], f"{pid}: lit state has no mesh")
                found.append(extras["state"])
                attached.add(child)
        check(sorted(found) == sorted(glb.contract.LAMPS[pid]), f"{pid}: invalid states {found}")
        states[pid] = found
    all_lit = {i for i, n in enumerate(nodes) if n.get("extras", {}).get("pixie_role") == "lamp_lit"}
    check(attached == all_lit and set(states) == set(glb.contract.LAMPS), "Missing or orphaned lamp states")
    return states


def corners(doc, binary, primitive, count):
    if "indices" not in primitive:
        return range(count)
    return (i for i, in glb.accessor(doc, binary, primitive["indices"]))


def glass(doc, binary, mesh_index):
    """Return the oriented triangles with UVs in mesh space, independent of vertex IDs."""
    glb.screen(doc, binary, mesh_index)
    prim = doc["meshes"][mesh_index]["primitives"][0]
    attrs = prim["attributes"]
    positions = list(glb.accessor(doc, binary, attrs["POSITION"]))
    uvs = list(glb.accessor(doc, binary, attrs["TEXCOORD_0"]))
    values = [positions[i] + uvs[i] for i in corners(doc, binary, prim, len(positions))]
    triangles = []
    for start in range(0, len(values), 3):
        tri = values[start:start+3]
        triangles.append(min(tri[k:] + tri[:k] for k in range(3)))
    return [n for tri in sorted(triangles) for vertex in tri for n in vertex]


def compare_nodes(old, new):
    a, a_bin = old
    b, b_bin = new
    check(a.get("scene", 0) == b.get("scene", 0) and a["scenes"] == b["scenes"], "Scene roots changed")
    check(len(a["nodes"]) == len(b["nodes"]), "Node count changed")
    check(len(a["meshes"]) == len(b["meshes"]), "Mesh count changed")
    screens = []
    for i, (u, v) in enumerate(zip(a["nodes"], b["nodes"])):
        label = f"Node {i} ({u.get('name')})"
        for key in ("name", "children", "extras"):
            if key == "extras" and u.get("extras", {}).get("pixie_id", "").startswith("guard_"):
                # The six front frames received an approved shorter display arc.
                import copy
                expected=copy.deepcopy(u[key])
                expected["axes"][0]["range"][1]=51
                expected["positions"][1]["at"]=51
                check(v[key] == expected or v[key] == u[key], f"{label}: unexpected cover edit")
            else:
                check(u.get(key) == v.get(key), f"{label}: {key} changed")
        check(("mesh" in u) == ("mesh" in v), f"{label}: mesh ownership changed")
        close(glb.node_matrix(u), glb.node_matrix(v), label + " local transform")
        extras = u.get("extras", {})
        if extras.get("pixie_role") == "screen":
            screens.append(extras["pixie_id"])
            close(glass(a, a_bin, u["mesh"]), glass(b, b_bin, v["mesh"]),
                  label + " display geometry / UV", tolerance=1e-6)
    check(len(screens) == 15 and sorted(screens) == sorted(glb.contract.SCREENS), "Expected all 15 screens")
    before = lamp_states(a)
    check(before == lamp_states(b), "Lamp states changed")
    return len(screens), sum(len(states) for states in before.values())


class Stats:
    """Histograms use linear glTF RGB, excluding alpha. Missing colors multiply by white."""

    def __init__(self):
        self.vertices = self.total = self.colored = 0
        self.hist = Counter()

    def add(self, other):
        self.vertices += other.vertices
        self.total += other.total
        self.colored += other.colored
        self.hist.update(other.hist)

    def row(self):
        mean = [sum(rgb[k]*n for rgb, n in self.hist.items()) / self.colored
                for k in range(3)] if self.colored else None
        rgb = " ".join(f"{x:.4f}" for x in mean) if mean else "      -       -       -"
        y = [luma(c) for c in self.hist]
        span = f"{min(y):.4f} {max(y):.4f}" if y else "      -       -"
        return (f"{self.vertices:7d}  {self.colored:7d}/{self.total:7d} "
                f"{self.colored/self.total:7.2%}  {rgb}  {span}")

    def percentiles(self, include_uncolored):
        hist = self.hist.copy()
        if include_uncolored and self.total > self.colored:
            hist[(1., 1., 1.)] += self.total - self.colored
        if not hist:
            return "no COLOR_0"
        samples = sorted((luma(c), count) for c, count in hist.items())
        total = sum(hist.values())
        result = []
        cumulative, j = 0, 0
        for p in (0, 1, 5, 10, 25, 50, 75, 90, 95, 99, 100):
            rank = max(1, ceil(p*total/100))
            while cumulative < rank:
                cumulative += samples[j][1]
                j += 1
            result.append(f"p{p:02d}={samples[j-1][0]:.4f}")
        return " ".join(result)


def luma(rgb):
    return .2126*rgb[0] + .7152*rgb[1] + .0722*rgb[2]


def mesh_stats(doc, binary, mesh, world):
    stats = Stats()
    low, high = [float("inf")]*6, [-float("inf")]*6
    for prim in mesh["primitives"]:
        attrs = prim["attributes"]
        count = doc["accessors"][attrs["POSITION"]]["count"]
        stats.vertices += count
        check(prim.get("mode", 4) == 4 and count > 0, "Expected triangle geometry")
        for x, y, z in glb.accessor(doc, binary, attrs["POSITION"]):
            point = (x, y, z,
                     world[0]*x+world[4]*y+world[8]*z+world[12],
                     world[1]*x+world[5]*y+world[9]*z+world[13],
                     world[2]*x+world[6]*y+world[10]*z+world[14])
            for k, value in enumerate(point):
                if not isfinite(value):
                    raise ValueError("Non-finite position")
                if value < low[k]:
                    low[k] = value
                if value > high[k]:
                    high[k] = value
        ids = corners(doc, binary, prim, count)
        num = doc["accessors"][prim["indices"]]["count"] if "indices" in prim else count
        check(num > 0 and num % 3 == 0, "Incomplete triangle")
        stats.total += num
        if "COLOR_0" in attrs:
            colors = list(glb.accessor(doc, binary, attrs["COLOR_0"]))
            check(len(colors) == count and all(len(c) in (3, 4) and all(0 <= v <= 1 for v in c)
                                               for c in colors), "Invalid linear COLOR_0")
            stats.hist.update(colors[i][:3] for i in ids)
            stats.colored += num
        else:
            check(all(0 <= i < count for i in ids), "Invalid vertex index")
    return stats, low + high


def measure(asset):
    doc, binary = asset
    rows, total = {}, Stats()
    for i, _, _, world in glb.hierarchy(doc):
        node = doc["nodes"][i]
        if "mesh" not in node:
            continue
        stats, bounds = mesh_stats(doc, binary, doc["meshes"][node["mesh"]], world)
        rows[i] = (node["name"], world, bounds, stats)
        total.add(stats)
    return rows, total


def compare(previous, candidate):
    old, new = glb.read_glb(previous), glb.read_glb(candidate)
    screens, lamps = compare_nodes(old, new)
    a, old_total = measure(old)
    b, new_total = measure(new)
    check(a.keys() == b.keys(), "Active mesh nodes changed")
    cabinet = next((i for i in a if a[i][0] == "Cabinet"), None)
    check(cabinet is not None, "Static Cabinet is missing")
    for i, (label, world, bounds, stats) in a.items():
        close(world, b[i][1], label + " world transform")
        close(bounds, b[i][2], label + " local / world bounds")
        if i==cabinet:
            check(stats.total <= b[i][3].total <= stats.total+3*110000, "Cabinet refinement outside budget")
        else:
            check(stats.total == b[i][3].total, label + ": triangle count changed")
    check(new_total.total//3 <= 500000, "Triangle budget exceeded")
    print(f"Reference: {previous}\nCandidate: {candidate}")
    print("Color means and luminance ranges are linear, per indexed corner carrying COLOR_0.")
    print("Node / owner                             vertices   colored /  corners coverage  "
          "mean R  mean G  mean B   min Y  max Y")
    for i in sorted(a):
        print(f"{i:3d} {a[i][0]:30s} old  {a[i][3].row()}")
        print(f"{i:3d} {b[i][0]:30s} new  {b[i][3].row()}")
    for label, rows, summary in (("old", a, old_total), ("new", b, new_total)):
        print(f"Total {label}   {summary.row()}")
        static = rows[cabinet][3]
        print(f"Cabinet {label} linear Y, COLOR_0 corners: {static.percentiles(False)}")
        print(f"Cabinet {label} linear Y, including uncolored white: {static.percentiles(True)}")
    print(f"PASS: {len(old[0]['nodes'])} nodes, {len(a)} mesh instances, {screens} screens, "
          f"{lamps} lamp states, {new_total.total//3} triangles. Transform and bounds tolerance {TOLERANCE:g}.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("previous", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    try:
        compare(args.previous, args.candidate)
    except (OSError, KeyError, IndexError, ValueError, TypeError, struct.error) as exc:
        sys.exit(f"FAIL: {exc}")
