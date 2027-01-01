"""Checks a console model against assets/cdc_console_v3/REQUIREMENTS.md, section "The model's file".

    python tools/check_console_model.py assets/cdc_console_v3/kestrel.glb

It needs nothing but Python. It lists every name that is missing, unknown or repeated and every extra that the game
could not use, and ends with exit code 1 if there is any. It does not judge how the console looks."""
import json
import math
import struct
import sys

PAGES = ["main_camera", "auxiliary_camera", "target_camera", "target_data", "firing_data", "gear_setup",
         "log_weapons", "log_power", "log_cooling", "log_hull"]
SWITCHES = {
    "camera_mag": ["mag_1"] + ["mag_%d" % n for n in range(10, 301, 10)],
    "station_select": ["main_right", "main_left", "front_right", "front_left", "rear", "top"],
    "weapon_extend": ["stow", "extend"], "lock_mode": ["off", "target", "solution"], "master_arm": ["safe", "armed"],
    "salvo_mode": ["all", "alternate"], "barrel_heat_lock": ["locked", "unlocked"], "auto_fire": ["off", "visible", "visible_radar"],
    "regulation": ["off", "balance"], "overload": ["locked", "unlocked"], "shift_policy": ["economy", "responsive", "preserve"],
    "coupling": ["disconnected", "connected"], "coolant_cross": ["apart", "joined"], "bus_tie": ["open", "auto", "closed"],
    "coolant_first": ["auto", "absorber", "turntable", "anchor", "barrel_1", "barrel_2", "barrel_3"],
    "radar_mode": ["standby", "search", "track", "stare"], "radar_arc": ["full", "left", "right"],
    "radar_scale": ["scale_%d" % n for n in range(1, 10)], "keep_expired": ["hide", "keep"], "camera_target": ["off", "follow"],
    **{"gear_enable_%d" % n: ["off", "on"] for n in range(1, 5)},
    **{"distributor_" + n: ["off", "on", "reset"] for n in "ab"},
    **{"shed_" + n: ["keep", "cut"] for n in ("injection", "hull_services", "reserve_charging", "idle_stations", "radar", "cooling", "active_station")},
    **{"display_page_" + n: PAGES for n in ("main", "1", "2", "3", "4", "5")},
}
COVERS = {"guard_" + n: n for n in ("master_arm", "barrel_heat_lock", "overload", "coupling", "distributor_a", "distributor_b")}
COVERS["secondary_guard"] = "fire_secondary"
DIALS = ["cadence", "projectile_speed", "reload_speed", "return_speed", "motor_power", "requested_rpm", "injection", "coolant_force", "radar_sweep"]
WITH_AUTO = ["reload_speed", "return_speed"]
PUSHES = ["repair", "contact_next", "contact_clear", "interrogate", "ask_intent", "warn_zone", "confirm_sighting", "accept_claim",
          "camera_next", "camera_previous", "camera_main", "master_caution", "display_main_layout", "display_main_quarter",
          "fire_secondary", "stick_lock", "stick_ack", "stick_page"]
AXES = {"aim": ["traverse", "elevation"], "aim_counter": ["traverse", "elevation"], "hat_contact": ["across", "up"], "hat_camera": ["across", "up"]}
CONTROLS = {**{n: "switch" for n in SWITCHES}, **{n: "cover" for n in COVERS}, **{n: "dial" for n in DIALS}, **{n: "push" for n in PUSHES},
            "aim": "stick", "aim_counter": "stick", "hat_contact": "hat", "hat_camera": "hat", "fire": "trigger",
            "roller_cadence": "roller", "roller_injection": "roller"}
ON_STICK = {**{n: "aim" for n in ("fire", "fire_secondary", "secondary_guard", "hat_contact", "stick_lock", "roller_cadence")},
            **{n: "aim_counter" for n in ("hat_camera", "roller_injection", "stick_ack", "stick_page")}}
NEEDLES = {
    "gauge_traverse": None, "gauge_elevation": None, "gauge_turret_rpm": (0, 100), "gauge_motor_load": (0, 200), "gauge_cadence": (0, 100),
    "gauge_local_reserve": (0, 100), "gauge_hydraulic_pressure": (0, 100), "gauge_coolant_temp": (0, 100), "gauge_coolant_flow": (0, 100),
    **{"gauge_motor_temp_" + n: None for n in ("traverse", "elevation")}, **{"gauge_gearbox_temp_" + n: None for n in ("traverse", "elevation")},
    **{"gauge_gear_condition_%d" % n: (0, 100) for n in range(1, 5)},
    **{"gauge_barrel_temp_%d" % n: (0, 300) for n in range(1, 4)}, **{"gauge_barrel_condition_%d" % n: (0, 100) for n in range(1, 4)},
    **{"gauge_distributor_" + n: (0, 150) for n in "ab"}, **{"gauge_distributor_%s_temp" % n: None for n in "ab"},
}
LAMPS = {**{"lamp_" + n: ["on"] for n in ("chamber_unstable", "tie_closed", "gear_jammed", "brake_dropped", "load_cut", "solution_valid",
                                         "solution_expired", "tripped_a", "tripped_b")},
         **{"lamp_barrel_%s_%d" % (k, n): ["on"] for k in ("locked", "stalled") for n in range(1, 4)},
         **{"lamp_barrel_state_%d" % n: ["ready", "reload"] for n in range(1, 4)}, "master_caution": ["on"]}
SCREENS = ["radar", "thermal", "limit_line", "display_main"] + ["display_%d" % n for n in range(1, 6)] + \
          ["plate_radar_mode"] + ["plate_display_%d" % n for n in range(1, 6)]
MARKERS = {"seat_eye": "view", "stand_point": "stand", "chair": "chair"}

problems = []


def wrong(text): problems.append(text)


def numbers(value, count): return isinstance(value, list) and len(value) == count and all(isinstance(n, (int, float)) and math.isfinite(n) for n in value)


def unit(value): return numbers(value, 3) and abs(math.hypot(*value) - 1) < 1e-3


def axis(name, entry):
    """One way a part moves."""
    if not isinstance(entry, dict): return wrong("%s: an axis has to be an object" % name)
    if not unit(entry.get("axis")): wrong("%s: `axis` has to be a unit vector in the node's own axes" % name)
    if not numbers(entry.get("range"), 2) or entry["range"][0] >= entry["range"][1]: wrong("%s: `range` has to go from the lowest to the highest" % name)
    if entry.get("unit") not in ("deg", "m"): wrong("%s: `unit` has to be deg or m" % name)


def main(path):
    data = open(path, "rb").read()
    if data[:4] != b"glTF": sys.exit("Not a GLB file")
    size = struct.unpack_from("<I", data, 12)[0]; gltf = json.loads(data[20:20 + size]); nodes = gltf.get("nodes", [])
    parent = {c: i for i, n in enumerate(nodes) for c in n.get("children", [])}; found = {}

    def above(i):
        while i in parent:
            i = parent[i]; yield i

    def meshes(i): return ("mesh" in nodes[i]) + sum(meshes(c) for c in nodes[i].get("children", []))

    for i, node in enumerate(nodes):
        extras = node.get("extras") or {}; role, name = extras.get("pixie_role"), extras.get("pixie_id")
        if not role: continue
        if role == "lamp_lit":
            if not extras.get("state"): wrong("%s: a lit lamp needs its `state`" % node.get("name"))
            continue
        if not name: wrong("%s: it has a role and no `pixie_id`" % node.get("name")); continue
        if name in found: wrong("%s: the name is used twice" % name)
        found[name] = (i, role, extras)
        if any(abs(s - 1) > 1e-4 for s in node.get("scale", [1, 1, 1])) or "matrix" in node: wrong("%s: apply its scale, and export it without a matrix" % name)
        if any(any(abs(s - 1) > 1e-4 for s in nodes[p].get("scale", [1, 1, 1])) for p in above(i)): wrong("%s: a node above it is scaled" % name)

    def expect(name, role):
        if name not in found: wrong("%s: missing (%s)" % (name, role)); return None
        i, got, extras = found[name]
        if got != role: wrong("%s: its role is %s, and it should be %s" % (name, got, role))
        return i, extras

    for name, kind in CONTROLS.items():
        entry = expect(name, "control")
        if not entry: continue
        i, extras = entry
        if extras.get("kind") != kind: wrong("%s: its `kind` is %s, and it should be %s" % (name, extras.get("kind"), kind))
        if not meshes(i): wrong("%s: there is nothing to see or click" % name)
        axes = extras.get("axes")
        if not isinstance(axes, list) or not axes: wrong("%s: `axes` is missing" % name); continue
        for a in axes: axis(name, a)
        wanted = AXES.get(name)
        if wanted and [a.get("name") for a in axes if isinstance(a, dict)] != wanted: wrong("%s: its axes should be named %s" % (name, ", ".join(wanted)))
        if not wanted and len(axes) != 1: wrong("%s: it should move one way only" % name)
        positions = SWITCHES.get(name) or (["closed", "open"] if name in COVERS else None)
        if positions:
            got = extras.get("positions") or []
            if not all(isinstance(p, dict) and isinstance(p.get("at"), (int, float)) for p in got): wrong("%s: each position needs a `name` and an `at`" % name)
            elif sorted(p.get("name", "") for p in got) != sorted(positions): wrong("%s: its positions should be %s" % (name, ", ".join(positions)))
            elif len({p["at"] for p in got}) != len(got): wrong("%s: two positions are in the same place" % name)
        if name in WITH_AUTO and not isinstance(extras.get("auto_at"), (int, float)): wrong("%s: `auto_at` says where its AUTO position is" % name)
        if name in ON_STICK and ON_STICK[name] in found and found[ON_STICK[name]][0] not in above(i): wrong("%s: it has to be a child of %s" % (name, ON_STICK[name]))
    for cover, control in COVERS.items():
        if control in found and found[control][2].get("guard") != cover: wrong("%s: its `guard` should be %s" % (control, cover))

    for name, scale in NEEDLES.items():
        entry = expect(name, "needle")
        if not entry: continue
        extras = entry[1]
        if not unit(extras.get("axis")): wrong("%s: `axis` has to be a unit vector in the node's own axes" % name)
        if not numbers(extras.get("angles"), 2) or extras["angles"][0] == extras["angles"][1]: wrong("%s: `angles` gives the two ends of the scale" % name)
        if not numbers(extras.get("values"), 2): wrong("%s: `values` gives what the two ends read" % name)
        elif scale and tuple(extras["values"]) != scale: wrong("%s: its scale is %s, and it should be %s" % (name, extras["values"], list(scale)))
    drum = expect("indicator_gear", "drum")
    if drum:
        axis("indicator_gear", {**drum[1], "range": [0, 1]})
        if sorted(p.get("name", "") for p in drum[1].get("positions") or []) != ["1", "2", "3", "4", "none"]: wrong("indicator_gear: its positions should be none, 1, 2, 3, 4")

    for name, states in LAMPS.items():
        i = found[name][0] if name == "master_caution" and name in found else (expect(name, "lamp") or [None])[0] if name != "master_caution" else None
        if i is None: continue
        lit = [nodes[c].get("extras") or {} for c in nodes[i].get("children", [])]; lit = [e.get("state") for e in lit if e.get("pixie_role") == "lamp_lit"]
        if sorted(map(str, lit)) != sorted(states): wrong("%s: it needs a child with role lamp_lit for %s" % (name, ", ".join(states)))

    for name in SCREENS:
        entry = expect(name, "screen")
        if not entry: continue
        i, extras = entry
        if "mesh" not in nodes[i]: wrong("%s: its glass has to be on the node itself" % name)
        for key in ("width_m", "height_m", "aspect"):
            if not isinstance(extras.get(key), (int, float)) or extras[key] <= 0: wrong("%s: `%s` is missing" % (name, key))
        if all(isinstance(extras.get(k), (int, float)) and extras[k] > 0 for k in ("width_m", "height_m", "aspect")) and \
                abs(extras["width_m"] / extras["height_m"] / extras["aspect"] - 1) > .01: wrong("%s: its aspect is not its width over its height" % name)
    for name, role in MARKERS.items(): expect(name, role)

    known = set(CONTROLS) | set(NEEDLES) | set(LAMPS) | set(SCREENS) | set(MARKERS) | {"indicator_gear"}
    for name in found:
        base = name.split("__")[0]
        if name not in known and base not in known: wrong("%s: the contract does not know it" % name)
    for material in gltf.get("materials", []):
        if "emissiveTexture" in material: wrong("material %s: the game has no emissive texture, only an emissive color" % material.get("name"))
    for extension in gltf.get("extensionsRequired", []): wrong("the game cannot read %s" % extension)

    triangles = 0
    for node in nodes:
        for part in gltf["meshes"][node["mesh"]]["primitives"] if "mesh" in node else []:
            triangles += gltf["accessors"][part["indices"]]["count"] // 3 if "indices" in part else 0
            if "indices" not in part: wrong("%s: its mesh has no indices" % node.get("name"))
    print("%s: %.1f MB, %d nodes, %d with a name in the contract, %d triangles, %d materials, %d images" % (
        path, len(data) / 1e6, len(nodes), len(found), triangles, len(gltf.get("materials", [])), len(gltf.get("images", []))))
    for text in problems: print("  " + text)
    print("%d problem(s)" % len(problems))
    return 1 if problems else 0


if __name__ == "__main__":
    if len(sys.argv) != 2: sys.exit(__doc__)
    sys.exit(main(sys.argv[1]))
