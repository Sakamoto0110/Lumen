"""Merge Titan placements into the authored world before publishing an export."""

import json
from pathlib import Path
import struct


MAIN_SCENE = Path(__file__).resolve().parents[1] / "scenes" / "main.scene"
SPACE = "5350414345000001"
BRIDGE = "4252494447450001"


def read_glb(path):
    with path.open("rb") as stream:
        magic, version, size, chunk_size, kind = struct.unpack("<4sIII4s", stream.read(20))
        if (magic, version, size, kind) != (b"glTF", 2, path.stat().st_size, b"JSON"):
            raise ValueError(f"Invalid Titan GLB header in {path}")
        return json.loads(stream.read(chunk_size))


def check_weapons(path, layout, loadout):
    """The hull carries the PDCs and the side guns of its loadout, once each, and never an interceptor. The rest are parts of their own."""
    names = [n["name"] for n in read_glb(path)["nodes"] if "mesh" in n]
    pdcs = [start for _, kind, *_, start in layout["hardpoints"]() if kind == "pdc"]
    full = loadout == "full"
    # One gunhouse for a weapon of 3, two when one of 2 stands beside one of 1, and three for three of 1.
    side = 2 * sum({3: 1, 2: 2, 1: 3}[mix] for mix in layout["TRI"]["mix"]) if full else 0
    for what, found, expected in (
            ("PDCs", sum("PDC_" in n and n.endswith("_Gun") for n in names), len(pdcs) if full else pdcs.count("occupied")),
            ("side guns", sum(n.startswith("Side_Set_") and n.endswith("_Gunhouse") for n in names), side),
            ("interceptors", sum(n.endswith("_Interceptor") for n in names), 0)):
        if found != expected:
            raise ValueError(f"{path.name} has {found} {what} instead of {expected} for the {loadout} ship")


def check_hull(path, layout):
    """Check the exported bytes against the selected layout before publishing."""
    nodes = read_glb(path)["nodes"]
    roots = [n for n in nodes if n.get("name") == "TITAN_GEN2"]
    if len(roots) != 1 or roots[0].get("extras", {}).get("titan_generation") != layout["GEN"]:
        raise ValueError("Titan GLB generation differs from the selected layout")
    # The upper fins distinguish the 2.8 geometry even if a .blend was renamed.
    expected = {f"radiator_{group.lower()}_{side}_{i:02d}"
                for group, xs, _, _ in layout["RADIATORS_TOP"]
                for side in ("l", "r") for i in range(1, len(xs) + 1)}
    actual = {n["extras"]["pixie_id"] for n in nodes
              if n.get("name", "").startswith("Radiator_") and "mesh" in n
              and n.get("extras", {}).get("pixie_role") == "sim_joint"
              and not n["name"].startswith(("Radiator_L_", "Radiator_R_"))}
    if actual != expected:
        raise ValueError(f"Upper radiator mismatch in {path.name}: expected {len(expected)}, found {len(actual)}")

# Gen25 must also recognize the extra placement IDs left by a Gen27 export.
# Never infer exporter ownership from a model path, name or position in the scene.
GEN27_ONLY = frozenset({
    "a71c3e90d5b24f68", "4be09d27c61f8a35", "d3f58a1e07c94b26",
    "6c2e94b1f8a07d53", "e85b17d4a3c26f90", "19f7c6a02eb4d835",
})

# What the 2.8 ship can have installed while the game runs: the outer guns of each main turret, and what stands on the side sets of
# each flank. The other exports leave them out, so they too have to recognize these placements.
INSTALLABLE = {
    "starboard-turret-outer-guns": "5d2c81f7e90a4b36", "port-turret-outer-guns": "b8170e4c6fa3925d",
    "side-guns-starboard-empty": "0c94d7a3582be16f", "side-guns-starboard-one": "71e5b20f8dc3496a",
    "side-guns-starboard-two": "a26f0b9c14e7d583", "side-guns-starboard-three": "3b8de61750fac294",
    "side-guns-port-empty": "e47a1c83b6095fd2", "side-guns-port-one": "96f3d50a2c7be418",
    "side-guns-port-two": "2ad8076be5914cf3", "side-guns-port-three": "cf61b94e078da325",
}


def merge_titan_scene(scene, placements):
    if (scene.get("format") != "pixie-scene" or scene.get("version") != 2
            or scene.get("worldDimension") != "3d"):
        raise ValueError("The Titan export requires a scoped v2 3D main.scene")
    scopes = [scope["id"].lower() for scope in scene.get("sceneScopes", [])]
    if scopes.count(SPACE) != 1 or scopes.count(BRIDGE) != 1:
        raise ValueError("Expected distinct Space and Bridge scopes in main.scene")

    incoming = {}
    for placement in placements:
        key = placement["id"].lower()
        if key in incoming:
            raise ValueError(f"Duplicate Titan placement {key}")
        incoming[key] = {**placement, "sceneScope": SPACE}
    if not incoming:
        raise ValueError("Cannot replace Titan placements with an empty export")

    entities = []
    existing = set()
    insert_at = len(scene["entities"])
    for entity in scene["entities"]:
        key = entity["id"].lower()
        if key in existing:
            raise ValueError(f"Duplicate authored entity {key}")
        existing.add(key)
        if key not in incoming and key not in GEN27_ONLY and key not in INSTALLABLE.values():
            entities.append(entity)
            continue
        if (entity.get("sceneScope") or "").lower() != SPACE:
            raise ValueError(f"Titan placement {key} conflicts with an entity outside Space")
        if key in incoming:
            replacement = incoming.pop(key)
            components = {**entity["components"], **replacement["components"]}
            entities.append({**entity, **replacement, "components": components})
            insert_at = len(entities)
    # Keep additions beside the ship, so switching generations restores the same order.
    entities[insert_at:insert_at] = incoming.values()
    return {**scene, "entities": entities}


def stage_main_scene(stage, placements):
    # The staging directory may contain output from an earlier run or generation.
    scene = json.loads(MAIN_SCENE.read_text(encoding="utf-8"))
    merged = merge_titan_scene(scene, placements)
    (stage / "main.scene").write_text(json.dumps(merged, indent=2) + "\n", encoding="utf-8")
