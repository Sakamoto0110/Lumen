"""Exploded view of the whole ship: the "explode" slider on TITAN_GEN2, 0 = as built, 1 = every block pulled apart.

It only drives delta_location, so the real positions, the shutters and "crew_explode" keep working. setup() can run again safely.
"""
import re
from mathutils import Vector

KX, KY, KZ = 0.45, 0.9, 2.92          # how far a block moves, as a share of its distance to the center of the citadel's turrets
REAR = 2230.0                         # the nozzle recess moves back as one piece, clear of the nozzles
HIDE = ("Hull", "Hull_Lines", "Citadel_Armor", "Crew_Stair", "Crew_Lift", "Dock_Stairs", "Dock_Lift", "Corridor_", "Armor_", "Camera_", "Slot_")      # these would only cross the open space
SKIP = ("Net_", "Node_", "Airlock_", "Rail_", "Zone_")      # generation 2.6: lines, nodes, rail and zones have their own switches, which already hide them here


def base(n): return re.sub(r"\.\d{3}$", "", n)


def centre(o):
    if o.type == 'MESH' and o.location.length < 1e-6: return sum((Vector(c) for c in o.bound_box), Vector()) / 8
    return o.location.copy()


def add(o, root, path, idx, expr, var=("w",)):
    f = o.driver_add(path, idx) if idx is not None else o.driver_add(path)
    d = f.driver; d.type = 'SCRIPTED'
    for q in var:
        v = d.variables.new(); v.name = q; v.type = 'SINGLE_PROP'; v.targets[0].id = root; v.targets[0].data_path = '["%s"]' % dict(w="explode", v="crew_explode")[q]
    d.expression = expr


def setup(root, objects, xt):
    root["explode"] = float(root.get("explode", 0.0))
    root.id_properties_ui("explode").update(min=0.0, max=1.0, soft_min=0.0, soft_max=1.0, description="0 = as built; 1 = the whole ship pulled apart, only to look inside")
    objs = [o for o in objects if o.parent is root]; by = {base(o.name): o for o in objs}; moved = 0
    for o in objs:
        n = base(o.name)
        if n.startswith(SKIP): continue
        for i in range(3): o.driver_remove("delta_location", i)
        o.delta_location = (0, 0, 0)
        if n.startswith(HIDE) or re.match(r"PDC_\d", n):
            for q in (o, *o.children_recursive):                  # a PDC is an empty with its lift, gun and doors under it
                for p in ("hide_viewport", "hide_render"): q.driver_remove(p); add(q, root, p, None, "w>0.01")
            continue
        deck = o.get("deck") or (re.search(r"Street_(L\d)", n) or [None, None])[1]
        if n.startswith("Label_"): deck = by[n[6:]].get("deck")
        if n.startswith(("CDC_Ring", "CDC_Balcony", "CDC_Console", "CDC_Landing", "CDC_Stairs", "Captain_Window")): deck = "L3"
        if deck:                                              # each crew deck stays whole, and never moves less than crew_explode asks
            s = 3 - int(deck[1])
            if s: add(o, root, "delta_location", 2, "%d*max(0,%.1f*w-560*v)" % (s, 154 * KZ), ("w", "v")); moved += 1
            continue
        a = n                                                 # parts that belong together move with one anchor
        m = re.match(r"(Nozzle_\d)_Coil", n) or re.match(r"(Main_Turret|Front_Gun)_Barrel_([RL])", n)
        if m: a = m[1] if n.startswith("Nozzle") else "%s_%s" % (m[1], m[2])
        if n in ("Top_Gun_Arc", "Rear_Gun_Arc"): a = n[:-4] + "_Mount"      # generation 2.6: the whole top gun hangs from its mount, which retracts; 2.7: the rear gun too
        if n.startswith("Docking"): a = "Dock_Hall"
        c = centre(by[a]); x = c.x
        if n.startswith(("Collar", "Divider", "Shutter", "Rear_PDC", "HP_ICP_REAR")) and (x > 4500 or n.startswith(("Collar", "Divider", "Shutter"))): off = (REAR, 0, 0)
        else: off = (KX * (x - xt), KY * c.y, KZ * c.z)
        for i, v in enumerate(off):
            if abs(v) > 1: add(o, root, "delta_location", i, "%.1f*w" % v)
        moved += 1
    return moved
