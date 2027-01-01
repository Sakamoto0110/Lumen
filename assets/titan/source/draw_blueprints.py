"""Draws the blueprints of the generation that TITAN_GEN names (2.7 by default, or 2.8; see fuso_layout.py) from the fuso_layout.py and networks.py beside this file, to scale:  python draw_blueprints.py

Into gdd/Autoria/Intermediates/blueprints/atual once the owner approves the generation, and into blueprints/proposta until then:
    titan-zones.svg         top view
    titan-decks.svg         lengthwise section, cross-sections and the crew district
    titan-deck-plans.svg    one plan per deck, L1 to L5
    titan-docking-port.svg  the standard docking coupler, from coupler.py
    titan-networks.svg      the lines, the nodes and the rail, from networks.py
    titan-access.svg        the crew floors, the lifts and stairs, and the pressure zones
    titan-ammunition.svg    the ammunition feed, with its synoptic
    titan-side-guns.svg     generation 2.8: the side sets and the radiators on top, from draw_side_guns.py
Change the layout there and run this again; nothing here holds a position of its own except skin details.
"""
import math, os
from html import escape
import fuso_layout as F, coupler as CP, cargo_port as CARGO, networks as NET

GEN, APPROVED = F.GEN, "2026-12-30" if F.G28 else "2026-12-25"    # the date the owner approved this generation; None while it is a proposal

OUT = os.environ.get("TITAN_DRAWINGS") or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "gdd", "Autoria", "Intermediates", "blueprints", "atual" if APPROVED else "proposta"); os.makedirs(OUT, exist_ok=True)      # TITAN_DRAWINGS: another folder, to redraw an older generation without touching the current one
ST, B, XT, DK = F.stations(), F.blocks(), F.A + F.T, F.DECK
at = lambda x: F.at(ST, x)
CLS = dict(quarters="hab", support="hab", cdc="core", commons="commons", armory="arm", engroom="eroom", mech="shop", elec="shop", turret="wep", ammo="ammo", eng="eng", tank="buf", hangar="bay", cargo="cargo", spare="spare", sensor="sen", drive="hot", dock="dock", workshop="wshop", transfer="path")
NAME = {"Turret_Well": ["MAIN TURRET WELL"], "Magazine_Front": ["MAIN MAGAZINE"], "Magazine_Back": ["MAIN MAGAZINE"], "Local_Power": ["LOCAL POWER"],
        "Turret_Cooling": ["TURRET COOLING"], "Battery_Bank_A": ["BATTERY BANK A"], "Battery_Bank_B": ["BATTERY BANK B"], "Power_Distribution_A": ["POWER DISTRIB. A"], "Power_Distribution_B": ["POWER DISTRIB. B"],
        "Cooling_Plant": ["COOLING PLANT"], "Hydraulic_Plant": ["HYDRAULIC PLANT"], "Water_Belt_Front": ["WATER BELT"], "Water_Belt_Back": ["WATER BELT"], "Hangar_Front": ["HANGAR"], "Hangar_Back": ["HANGAR"],
        "Cargo_Bay_Front": ["CARGO BAY"], "Cargo_Bay_Back": ["CARGO BAY"], "PDC_Magazine_Front": ["PDC MAGAZINE"], "PDC_Magazine_Back": ["PDC MAGAZINE"], "Magazine_Top_Gun": ["TOP GUN", "MAGAZINE"], "Citadel_Hold_Front": ["CITADEL CARGO", "modular cells"], "Citadel_Hold_Back": ["CITADEL", "CARGO"], "Hold_Front": ["LIGHT CARGO", "movable partitions"],
        "Workshop_Front": ["WORKSHOPS"], "Workshop_Back": ["WORKSHOP"], "Workshop_Stores_Front": ["STORES, MACHINE SHOPS"], "Workshop_Stores_Back": ["STORES"], "Transfer_Front": ["GATE"], "Transfer_Back": ["GATE"], "Loading_Hall_Front": ["LOADING", "HALL"], "Loading_Hall_Back": ["LOADING", "HALL"],
        "Module_Side": ["LIGHT MODULES"], "Front_Magazine": ["FRONT", "MAGAZINE"], "Front_Capacitors": ["FRONT", "CAPACITORS"], "Front_Cooling": ["FRONT", "COOLING"], "Front_Weapons_Deck": ["FRONT WEAPONS"], "Top_Gun_Well": ["TOP GUN", "WELL"], "Top_Gun_Capacitors": ["TOP GUN", "CAPACITORS"], "Rear_Gun_Well": ["REAR GUN", "WELL"], "Rear_Gun_Capacitors": ["REAR GUN", "CAPACITORS"], "Magazine_Rear_Gun": ["REAR GUN", "MAGAZINE"], "Module_Front": ["LIGHT MODULES"], "Thruster_Plant": ["PITCH THRUSTER", "PLANT"],
        "Nose_Sensors": ["NOSE SENSORS"], "Reactor": ["FUSION", "REACTOR"], "Buffer_Tank": ["BUFFER TANK"], "Rear_Ammo": ["REAR AMMO"], "Dock_Hall": ["DOCK HALL"], "Drive_Centre": ["DRIVE 3"], "Drive_Inner": ["DRIVE"], "Drive_Outer": ["DRIVE"]}
NAME.update(Side_Gun_Well=["SIDE GUNS"], Water_Reserve_Top=["WATER", "RESERVE"], Water_Reserve_Bottom=["WATER", "RESERVE"], Main_Gun_Capacitors_A=["MAIN TURRET", "CAPACITORS"], Main_Gun_Capacitors_B=["MAIN TURRET", "CAPACITORS"])      # generation 2.8
SLOT = {"PDC_Magazine_Front", "PDC_Magazine_Back", "Module_Side", "Module_Front", "Hold_Front", "Citadel_Hold_Front", "Citadel_Hold_Back"}
FILL = dict(ammo="#f5d29c", hangar="#dcdcdc", cargo="#e6d8c6", tank="#aee2d9", workshop="#bccbe0")
RINGS = [(x, y, CARGO.sizes(h)["ring"], h) for _, x, y, h in F.CARGO_PORTS]      # cargo rings on top: x, y, half width of the ring and of its opening
base = lambda n: n.split("__")[0]                                        # the module that a cell belongs to


def families(blocks):
    """Every divided module as one block around its cells, for its label."""
    out = {}
    for b in blocks:
        if "__" not in b[0]: continue
        n = base(b[0]); z = F.zr(b[5]); p = out.get(n)
        if n == "Cargo_Bay_Back" and "__2" in b[0]: continue      # its label stays beside the loading hall
        out[n] = (n, *b[1:5], z, *b[6:]) if p is None else (n, min(p[1], b[1]), max(p[2], b[2]), min(p[3], b[3]), max(p[4], b[4]), (min(p[5][0], z[0]), max(p[5][1], z[1])), *b[6:])
    return out
DRIVE_NO = {("Drive_Outer", 1): 1, ("Drive_Inner", 1): 2, ("Drive_Inner", -1): 4, ("Drive_Outer", -1): 5}
CREW = {q[0]: q for q in F.ROOMS}
NAME.update({q[0]: [q[1]] if len(q[1]) < 12 else q[1].rsplit(" ", 1) for q in F.ROOMS})
NAME.update(Crew_Water_Upper=["WATER"], Crew_Water_Lower_Front=["WATER"], Crew_Water_Lower_Back=["WATER"], Air_Reserve=["LIQUID AIR"], Fusion_Fuel_Top=["FUSION FUEL"], Fusion_Fuel_Bottom=["FUSION FUEL"])
CLS.update(monoprop="mono", fuel="fuel", air="lair")
ROOMK = {q[0]: q[2] for q in F.ROOMS}


def edges(i): return (DK * (1.5 - i), DK * (2.5 - i))                     # deck L(i+1): bottom and top


def span(b):
    z0, z1 = F.zr(b[5]); d = [i + 1 for i in range(5) if min(z1, edges(i)[1]) - max(z0, edges(i)[0]) > .2 * DK]
    d = d or [i + 1 for i in range(5) if edges(i)[0] <= (z0 + z1) / 2 <= edges(i)[1]]      # thin blocks, like the crew floors and their tanks: the deck they sit in
    return "L%d" % d[0] if len(d) == 1 else "L%d–L%d" % (d[0], d[-1])


STYLE = """<defs><marker id="arrow" viewBox="0 0 10 10" refX="9" refY="5" markerWidth="7" markerHeight="7" orient="auto-start-reverse"><path d="M0,0 L10,5 L0,10 z" fill="#555"/></marker>
<pattern id="armor" patternUnits="userSpaceOnUse" width="7" height="7" patternTransform="rotate(45)"><rect width="7" height="7" fill="#c3c9cf"/><line x1="0" y1="0" x2="0" y2="7" stroke="#8e979f" stroke-width="1.6"/></pattern>
<style>text{fill:#222}.h{font-size:17px;font-weight:600;fill:#333}.lbl{font-size:13px;font-weight:600;fill:#444}.note{font-size:11.5px;fill:#555}.deck{font-size:12.5px;font-weight:600;fill:#666}
.wep{fill:#eab3b3;stroke:#a33}.bay{fill:#dcdcdc;stroke:#888}.cargo{fill:#e6d8c6;stroke:#9a7d55}.hab{fill:#b7d2f2;stroke:#2f5f9e}.core{fill:#e8f0fb;stroke:#2f5f9e}.arm{fill:#d9a3b4;stroke:#7a2340}.eroom{fill:#e6f59a;stroke:#6f8a12}.shop{fill:#f0c9a8;stroke:#a35a24}.ammo{fill:#f5d29c;stroke:#b0701a}.hot{fill:#d2b0e0;stroke:#6a3a80}
.buf{fill:#aee2d9;stroke:#2a8577}.sen{fill:#fff1a8;stroke:#9a8400}.wshop{fill:#bccbe0;stroke:#3f5878}.eng{fill:#d3e6b5;stroke:#5b7f2a}.spare{fill:#fff;stroke:#777;stroke-dasharray:6 3}.shield{fill:#e0a93c;stroke:#8a6414;stroke-width:1}.commons{fill:#ffd98a;stroke:#d98a00;stroke-width:2}.slot{stroke-width:2.6}
.hull{fill:#f6f6f6;stroke:#333;stroke-width:4;stroke-linejoin:round}.line{fill:none;stroke:#333;stroke-width:4;stroke-linejoin:round}.armor{fill:url(#armor);stroke:#777;stroke-width:.8}.grid{stroke:#c4c4c4;stroke-width:1;fill:none}
.cit{fill:none;stroke:#c0392b;stroke-width:2.6;stroke-dasharray:11 5}.ghost{fill:none;stroke:#888;stroke-dasharray:3 3}.path{fill:#e8f0fb;stroke:#2f5f9e;stroke-width:1}.dock{fill:#cfcaff;stroke:#4a3fb5}.ring{fill:#0d9488;fill-opacity:.28;stroke:#0b6b62;stroke-width:2.4}.lgreen{fill:#16c43a;stroke:#0a5c1c}.lred{fill:#ff2020;stroke:#7a0d0d}.lwhite{fill:#fff;stroke:#444}.lock{fill:#e11dff;stroke:#fff;stroke-width:1.3}.port{fill:#4a3fb5;stroke:#fff;stroke-width:1.5}.gun{fill:#5a1414}.icp{fill:#fff;stroke:#b3261e;stroke-width:2.6}.pdc{fill:#555}.thr{fill:#48c7ea;stroke:#14788f}
.rA{fill:none;stroke:#555;stroke-width:2;stroke-dasharray:8 4}.feed{fill:none;stroke:#8a5a1a;stroke-width:1.8;stroke-dasharray:2 3}.pw{fill:none;stroke:#5b7f2a;stroke-width:2.4}.rm{fill:none;stroke:#1f6fb0;stroke-width:2.4}.noz{fill:#6a3a80}.exit{fill:none;stroke:#222;stroke-width:1.4;stroke-dasharray:5 3}.rad{stroke:#2a8577;stroke-width:2}</style></defs>"""


class Svg:
    def __init__(s, w, h, title): s.w, s.h, s.title, s.o = w, h, title, []

    def add(s, t): s.o.append(t)

    def rect(s, x0, y0, x1, y1, c, extra=""): s.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="%s" %s/>' % (min(x0, x1), min(y0, y1), abs(x1 - x0), abs(y1 - y0), c, extra))

    def poly(s, p, c): s.add('<polygon points="%s" class="%s"/>' % (" ".join("%.1f,%.1f" % q for q in p), c))

    def pline(s, p, c, extra=""): s.add('<polyline points="%s" class="%s" %s/>' % (" ".join("%.1f,%.1f" % q for q in p), c, extra))

    def text(s, x, y, t, size=11, anchor="middle", extra="", rot=0):
        s.add('<text x="%.1f" y="%.1f" font-size="%.1f" text-anchor="%s" %s%s>%s</text>' % (x, y, size, anchor, extra, ' transform="rotate(%d %.1f %.1f)"' % (rot, x, y) if rot else "", escape(t)))

    def label(s, x0, y0, x1, y1, lines, big=11.5, small=7.5, bold=False, halo=""):
        """Centred label that turns or shrinks to stay inside its block; drops the last lines before it gets unreadable."""
        w, h = abs(x1 - x0) - 5, abs(y1 - y0) - 3
        for n in range(len(lines), 0, -1):
            L = lines[:n]; need = max(len(t) for t in L) * .61
            for rot, a, b in ((0, w, h), (-90, h, w)):
                f = min(big, a / need, b / (n * 1.2))
                if f >= small:
                    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
                    for i, t in enumerate(L):
                        d = (i - (n - 1) / 2) * f * 1.2 + f * .35
                        s.text(cx + (d if rot else 0), cy + (0 if rot else d), t, f, "middle", ('font-weight="600"' if bold or i == 0 else 'fill="#444"') + (' style="paint-order:stroke;stroke:%s;stroke-width:5px;stroke-linejoin:round"' % halo if halo else ""), rot)
                    return True
        return False

    def save(s, name):
        open(os.path.join(OUT, name), "w", encoding="utf-8", newline="\n").write('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d" font-family="Segoe UI, Arial, sans-serif">\n<title>%s</title>\n%s\n<rect width="%d" height="%d" fill="#fff"/>\n%s\n</svg>\n' % (
            s.w, s.h, s.w, s.h, escape(s.title), STYLE, s.w, s.h, "\n".join(s.o)))


def legend(s, x, y, items, width):
    x0 = x
    for c, t in items:
        w = 34 + len(t) * 6.4
        if x + w > x0 + width: x = x0; y += 23
        if c in ("rA", "feed", "pw", "rm", "cit"): s.add('<line x1="%d" y1="%d" x2="%d" y2="%d" class="%s"/>' % (x, y - 4, x + 22, y - 4, c))
        elif c in ("gun", "icp", "pdc", "thr", "port", "lock", "lgreen", "lred", "lwhite"): s.add('<circle cx="%d" cy="%d" r="5.5" class="%s"/>' % (x + 11, y - 4, c))
        else: s.rect(x + 2, y - 10, x + 20, y + 2, c)
        s.text(x + 28, y, t, 11.5, "start"); x += w + 14
    return y


def scale_bar(s, x, y, k):
    s.rect(x, y, x + 500 * k, y + 5, "", 'fill="#333"'); s.rect(x + 500 * k, y, x + 1000 * k, y + 5, "", 'fill="#fff" stroke="#333"')
    s.text(x, y + 19, "0", 11); s.text(x + 1000 * k, y + 19, "1 km", 11)
    d = 200 * k; x2 = x + 1000 * k + 70
    s.poly([(x2, y + 3), (x2 + d * .28, y - .5), (x2 + d * .85, y - .5), (x2 + d, y + 1), (x2 + d, y + 5), (x2 + d * .85, y + 6.5), (x2 + d * .28, y + 6.5)], "bay"); s.text(x2 + d + 8, y + 8, "200 m destroyer", 11, "start")


def outline(z=0.0, x0=None, x1=None):
    """Half width of the hull at height z, every station inside x0..x1."""
    xs = sorted({q[0] for q in ST} | {x for x in (x0, x1) if x is not None}); xs = [x for x in xs if (x0 is None or x >= x0) and (x1 is None or x <= x1)]
    return [(x, at(x)[0] - max(0, abs(z) - (at(x)[1] - at(x)[2]))) for x in xs]


STYLE = STYLE.replace("<style>", "<style>.mono{fill:#f2b0b0;stroke:#a33}.fuel{fill:#e2c2f0;stroke:#7a2a96}.lair{fill:#e3f4ff;stroke:#4a90b8}.node{fill:#6b7c93;stroke:#34404f}.stair{fill:#8a6d00}.lift{fill:#3f6fb5}.cam{fill:#7fd3ff;stroke:#1b2230;stroke-width:1.4}.glass{fill:#bfe9ff;stroke:#2a7fb0}", 1)
BASIC = [("wep", "Weapons"), ("ammo", "Ammunition"), ("bay", "Hangars"), ("wshop", "Workshops"), ("cargo", "Cargo"), ("hab", "Crew"), ("eng", "Engineering"), ("buf", "Reaction mass"), ("hot", "Hot zone"), ("sen", "Passive sensors"), ("dock", "Docking")]
STAMP = ("APPROVED by the owner on %s. " % APPROVED if APPROVED else "PROPOSAL, not approved yet. ") + "Generation 2.7: the back 40 m taller and a rear gun equal to the top one; every weapon position a slot. Includes 2.6 (stairs, crew floors, lines, ammunition feed, the EM top gun and PDCs retracting), 2.5 (armor with slots), 2.4 (lights) and 2.3 (top gun, sensors). To scale, from assets/titan/source/fuso_layout.py and networks.py."
if F.G28: STAMP = "APPROVED by the owner on %s. Generation 2.8: four sets of three hardpoints on each flank, and radiators on top. Includes 2.3 to 2.7. To scale, from assets/titan/source, with TITAN_GEN=2.8." % APPROVED
DOCK, DX0 = F.DOCK, XT + F.DOCK["u"]
C, RW = F.COLLAR, F.rear_weapons()

# ================================================================ 1: top view
K, X0, CY = .24, 170, 470; X = lambda x: X0 + (x + 5000) * K; Y = lambda y: CY - y * K
s = Svg(2740, 1010, "Titan class, generation " + GEN + ": top view")
s.text(20, 32, "Titan class, generation " + GEN + ": top view", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"'); s.text(20, 70, "All decks in one picture. Front on the left, right flank at the top. The two flanks are mirrored.", 12, "start", 'class="note"')
o = outline(); s.poly([(X(x), Y(w)) for x, w in o] + [(X(x), Y(-w)) for x, w in reversed(o)], "hull")
s.rect(X(C["x0"]), Y(C["w"]), X(C["x1"]), Y(-C["w"]), "hull")
for sg in (1, -1): s.rect(X(C["x0"]), Y(sg * C["w"]), X(C["x1"]), Y(sg * (C["w"] - C["wall"])), "armor")
for y in F.DIVIDERS: s.rect(X(C["x0"]), Y(y + 6), X(C["x1"] - 30), Y(y - 6), "armor")
for sg in (1, -1): s.poly([(X(x), Y(sg * w)) for x, w in o] + [(X(x), Y(sg * (w - F.FLANK_ARMOR))) for x, w in reversed(o)], "armor")
HIDE = {"Dock_Hall", "Battery_Bank_A", "Battery_Bank_B", "Power_Distribution_A", "Power_Distribution_B", "Cooling_Plant", "Hydraulic_Plant", "Hangar_Front", "Hangar_Back", "Local_Power", "Turret_Cooling", "Workshop_Stores_Front", "Workshop_Stores_Back", "Top_Gun_Capacitors", "Rear_Gun_Capacitors", "Water_Reserve_Top", "Water_Reserve_Bottom", "Main_Gun_Capacitors_A", "Main_Gun_Capacitors_B"}; FAMS = families(B)
EXTRA = {"Cargo_Bay_Front": ["CARGO BAY (L2)", "HANGAR BELOW (L3–L4)"], "Cargo_Bay_Back": ["CARGO BAY (L2)", "HANGAR BELOW (L3–L4)"]}
for n, _, x0, x1, y0, y1 in F.aisles():
    for sg in ((1, -1) if y0 >= 0 else (1,)): s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), "", 'fill="#fff3c4"')
for b in B:
    n, x0, x1, y0, y1 = b[:5]; cell = "__" in n; n = base(n)
    if n in HIDE or n in CREW: continue
    for sg in ((1, -1) if y0 >= 0 else (1,)):
        a, c = Y(sg * y0), Y(sg * y1); s.rect(X(x0), a, X(x1), c, CLS[b[7]] + (" slot" if n in SLOT else ""))
        if cell or b[7] == "transfer": continue
        t = EXTRA.get(n) or NAME[n] + ([span(b)] if "Hall" not in n else [])
        if (n, sg) in DRIVE_NO: t = ["DRIVE %d" % DRIVE_NO[(n, sg)], span(b)]
        if n == "Turret_Well": s.label(X(x0), Y(sg * 310), X(x1), Y(sg * 590), t + ["machinery, feeders"], 11)
        elif n != "Thruster_Plant": s.label(X(x0), a, X(x1), c, t)
# engineering on the outer decks, above and below the magazines
for b in [q for q in B if q[0] in ("Top_Gun_Capacitors", "Rear_Gun_Capacitors")]:      # generation 2.6 and 2.7: on L1, over the cargo bays: only their outline here
    for sg in (1, -1): s.rect(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), "", 'fill="none" stroke="#5a1414" stroke-width="1.4" stroke-dasharray="5 3"')
for n, t in (("Battery_Bank_A", ["BATTERY BANKS", "A on L1, B on L5"]), ("Cooling_Plant", ["COOLING PLANT on L1", "HYDRAULIC PLANT on L5"])):
    b = next(q for q in B if q[0] == n)
    for sg in (1, -1):
        s.rect(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), "eng", 'fill-opacity="0.75" stroke-dasharray="5 3"'); s.label(X(b[1] if b[2] < XT else XT + 460), Y(sg * (b[3] if b[2] < XT else 300)), X(b[2]), Y(sg * b[4]), t, 11, 6)
for n, b in FAMS.items():
    if n in HIDE or n.startswith(("Cargo_Bay", "Water_Belt", "Magazine_Top_Gun", "Magazine_Rear_Gun", "Side_Gun_Well")): continue
    low = 510 if n in ("Magazine_Back", "Citadel_Hold_Back") else b[3]      # clear of the cooling plant's label
    for sg in (1, -1): s.label(X(b[1]), Y(sg * low), X(b[2]), Y(sg * b[4]), NAME[n] + ([span(b)] if n != "Workshop_Front" else ["bays L3–L4, stores L2"]), 11, 6.5, False, FILL[b[7]])
b = next(q for q in B if q[0] == "Local_Power")
for sg in (1, -1): s.rect(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), "eng"); s.label(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), ["POWER L2, MAINTENANCE L3,", "TURRET COOLING L4"], 10)
if F.G28:                                                                # generation 2.8: the side sets, whose wells hide the cells under them here, and the radiators on top
    for i, (w_, (x, z)) in enumerate(zip(F.wells(), F.TRI["at"])):
        for sg in (1, -1): s.label(X(w_[0]), Y(sg * w_[2]), X(w_[1]), Y(sg * w_[3]), ["SIDE SET %d" % (i + 1), "upper" if z > 0 else "lower"], 10, 6); s.rect(X(x - F.TRI["three"]["radius"]), Y(sg * at(x)[0]), X(x + F.TRI["three"]["radius"]), Y(sg * (at(x)[0] + F.TRI["three"]["top"])), "gun")
    for n, xs_, y0, y1 in F.RADIATORS_TOP:
        for sg in (1, -1): s.rect(X(xs_[0] - 15), Y(sg * y0), X(xs_[-1] + 15), Y(sg * y1), "", 'fill="none" stroke="#c2480f" stroke-width="1.8"')
    r_ = F.RESERVE
    for sg in (1, -1): s.rect(X(r_[0]), Y(sg * r_[2]), X(r_[1]), Y(sg * r_[3]), "", 'fill="none" stroke="#2a8577" stroke-width="1.4" stroke-dasharray="5 3"')
DX_, W1 = F.CREW_X, F.SIDE[1]
s.rect(X(XT - DX_), Y(W1), X(XT + DX_), Y(-W1), "hab"); s.rect(X(XT - 80), Y(F.ISLAND), X(XT + 80), Y(-F.ISLAND), "core")
s.label(X(XT - 80), Y(F.ISLAND), X(XT + 80), Y(-F.ISLAND), ["BRIDGE", "(L3)"], 11); s.label(X(XT - DX_), Y(W1), X(XT - 85), Y(-W1), ["★ CREW", "DISTRICT"], 11); s.label(X(XT + 220), Y(W1), X(XT + DX_), Y(-W1), ["L2–L4"], 11)
s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="port"/>' % (X(DX0), Y(0), max(5, CP.OUTER[1] * K)))
s.rect(X(F.A - 1270), Y(912), X(F.A + 1270), Y(-912), "cit"); s.text(X(620 if F.G28 else F.A - 1235), Y(985 if F.G28 else 735), "CITADEL", 12, "start", 'font-weight="700" style="fill:#c0392b"')
for x0, x1 in ((-4450, XT - DX_ - 24), (XT + DX_ + 24, 2960)): s.rect(X(x0), Y(13), X(x1), Y(-13), "path")
for n in ("Hangar_Front", "Hangar_Back"):
    b = FAMS[n]
    for sg in (1, -1):
        for x0, x1 in [(q[1] + 25, q[2] - 25) for q in B if base(q[0]) == n]: s.rect(X(x0), Y(sg * 62), X(x1), Y(sg * 458), "exit")
        s.label(X(b[1]), Y(sg * 40), X(b[2] if n == "Hangar_Front" else F.plan()["cargo_back"][0][1][1]), Y(sg * 480), EXTRA["Cargo_Bay_Front"] if n == "Hangar_Front" else ["CARGO BAY (L2)", "HANGAR BELOW"], 11.5, 7.5, False, "#e6d8c6")
for x, y, w, h in RINGS:
    for q in (w, h): s.poly([(X(x + u), Y(y + v)) for u, v in CP.octagon(q)], "ring")
# lines
for sg in (1, -1):
    xs = [x for x in range(-4700, 4400, 100)]; s.pline([(X(x), Y(sg * (at(x)[0] - 48))) for x in xs], "feed")
    for n in ("PDC_Magazine_Front", "PDC_Magazine_Back"):
        b = FAMS[n]; m = (b[1] + b[2]) / 2; s.pline([(X(m), Y(sg * 690)), (X(m), Y(sg * (at(m)[0] - 48)))], "feed")
    s.pline([(X(F.A + 1250), Y(sg * 857)), (X(2100), Y(sg * 857)), (X(2100), Y(sg * 742)), (X(2930), Y(sg * 742)), (X(2930), Y(sg * 530)), (X(2980), Y(sg * 515))], "rm")
    for y in (250, 480): s.pline([(X(3500), Y(sg * y)), (X(3560), Y(sg * y))], "rm")
    s.pline([(X(x), Y(sg * y)) for x, y in ((3000, 28), (XT + 485, 28), (XT + 485, 171), (XT + 430, 171), (XT + 430, 183))], "pw")
s.pline([(X(3480), Y(0)), (X(3560), Y(0))], "pw")
x0, x1 = F.PASSIVE[4][2:]; y = .5 * min(at(q)[0] - at(q)[2] for q in (x0, x1)); s.rect(X(x0), Y(y), X(x1), Y(-y), "sen", 'fill-opacity=".45" stroke-dasharray="5 3"')      # on top, and the same one underneath
# nozzles, guns, hardpoints, skin
for y in F.DRIVES:
    pr = [(4490, 58), (4560, 62), (4670, 88), (4820, 124), (5000, 160)]; s.poly([(X(x), Y(y + r)) for x, r in pr] + [(X(x), Y(y - r)) for x, r in reversed(pr)], "noz")
for y in F.DRIVES: s.rect(X(C["x1"] - 26), Y(y + 165), X(C["x1"] - 8), Y(y - 165), "shield")
for k, p, n in RW:
    if n[2] < 0: continue
    s.add('<%s class="%s"/>' % (('rect x="%.1f" y="%.1f" width="9" height="9"' % (X(p[0]) - 4.5, Y(p[1] + 12 * n[1]) - 4.5)) if k == "pdc" else 'circle cx="%.1f" cy="%.1f" r="6"' % (X(p[0]), Y(p[1] + 12 * n[1])), k))
for sg in (1, -1):
    w = at(XT)[0]; s.rect(X(XT - 230), Y(sg * 620), X(XT + 230), Y(sg * w), "wep", 'style="fill:#d98f8f"'); s.label(X(XT - 230), Y(sg * 620), X(XT + 230), Y(sg * w), ["TURRET BASE", "with the motor"], 10.5)
    s.rect(X(XT - 270), Y(sg * (w - 20)), X(XT + 270), Y(sg * (w + 8)), "gun"); s.poly([(X(XT - 150), Y(sg * (w + 8))), (X(XT - 120), Y(sg * (w + 96))), (X(XT + 120), Y(sg * (w + 96))), (X(XT + 150), Y(sg * (w + 8)))], "gun")
    for d in (-75, 0, 75): s.rect(X(XT + d - 18), Y(sg * (w + 60)), X(XT + d + 18), Y(sg * (w + 590)), "gun")
    for d in F.INTERCEPTORS: s.add('<circle cx="%.1f" cy="%.1f" r="7" class="icp"/>' % (X(XT + d), Y(sg * (at(XT + d)[0] + 10))))
    if sg == 1:
        for tg in F.GUNS:                                                       # generation 2.7: the top gun, and the rear gun looking back
            tx, g_ = tg["x"], tg["s"]; s.poly([(X(tx + g_ * x), Y(w)) for x, w, z in tg["hood"][1:5]] + [(X(tx + g_ * x), Y(-w)) for x, w, z in reversed(tg["hood"][1:5])], "gun"); [s.rect(X(tx - g_ * z0), Y(off + hw), X(tx - g_ * z1), Y(off - hw), "gun") for z0, z1, hw, hh, off in tg["em"]]      # EM cannon: breech and two wide barrels
            for _, pts, *_ in F.top_gun_cut(tg): s.pline([(X(x), Y(y)) for x, y in pts + pts[:1]], "", 'fill="none" stroke="#5a1414" stroke-width="1.2" stroke-dasharray="6 4"')      # generation 2.6: where it closes into
            for q in (1, -1): d = math.radians(tg["traverse"]); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#b3261e" stroke-width="1.6" stroke-dasharray="9 5"/>' % (X(tx), Y(0), X(tx - g_ * 2700 * math.cos(d)), Y(q * 2700 * math.sin(d))))
    gx = -2775; gw = at(gx)[0]; a = math.radians(35); s.add('<circle cx="%.1f" cy="%.1f" r="20" class="gun"/>' % (X(gx), Y(sg * (gw - 25))))
    s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#5a1414" stroke-width="8"/>' % (X(gx), Y(sg * (gw - 25)), X(gx - 330 * math.sin(a)), Y(sg * (gw - 25 + 330 * math.cos(a)))))
    for x in F.PDC_X: w_, h_, c_ = at(x); s.rect(X(x) - 4, Y(sg * (w_ - c_ / 2)) - 4, X(x) + 4, Y(sg * (w_ - c_ / 2)) + 4, "pdc")
    for x0, x1 in [q[2:] for q in F.PASSIVE if q[1] == "flank"]:
        p = [(X(q), Y(sg * (at(q)[0] + e))) for q, e in ((x0, 8), (x1, 8), (x1, 36), (x0, 36))]; s.poly(p, "sen")
    for _, f, x0, x1 in F.PASSIVE:
        if f == "edge": s.poly([(X(q), Y(sg * (at(q)[0] - at(q)[2] * e))) for q, e in ((x0, .12), (x1, .12), (x1, .88), (x0, .88))], "sen")
    for x in F.RADIATORS["xs"]: s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="rad" stroke-dasharray="4 2"/>' % (X(x), Y(sg * F.RADIATORS["y"][0]), X(x), Y(sg * F.RADIATORS["y"][1])))
for n, side, x, a, h in F.DIRECTORS:
    if side == "bottom": continue
    for sg in ((1, -1) if side == "flank" else (1,)): s.add('<circle cx="%.1f" cy="%.1f" r="6.5" class="lock"/>' % (X(-5000) - 8 if side == "nose" else X(x), Y(sg * (at(x)[0] + 10)) if side == "flank" else Y(a)))
for k, sd, x, a in F.lights():                                    # lamps seen from above
    if sd == "bottom" or (sd == "rim" and a[1]): continue
    y = {"top": a, "rim": a[0] if sd == "rim" else 0}.get(sd, (at(min(x, 4500))[0] + 10) * (1 if sd in ("right", "collar_r") else -1)); s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="%s"/>' % (X(x), Y(y), 3 if k == "white" else 5.5, {"green": "lgreen", "red": "lred", "beacon": "lred"}.get(k, "lwhite")))
for x0, x1 in F.THR:
    for i in range(4):
        x = x0 + (x1 - x0) * (i + .5) / 4; w_, h_, c_ = at(x)
        for fr in (.3, .75):
            for sg in (1, -1): s.add('<circle cx="%.1f" cy="%.1f" r="9" class="thr" fill-opacity=".8"/>' % (X(x), Y(sg * fr * (w_ - c_))))
for n, k, sd, x, a in NET.cameras():                              # cameras seen from above; the ones underneath are hidden
    if sd in ("bottom", "lr", "ll"): continue
    w_, h_, c_ = at(x); y = {"top": a, "right": w_ + 10, "left": -(w_ + 10), "ur": w_ - c_ / 2, "ul": -(w_ - c_ / 2)}[sd]; r = 4.5 if k == "wide" else 8
    s.rect(X(x) - r, Y(y) - r * .75, X(x) + r, Y(y) + r * .75, "cam")
for x in (-4440, -4300, 4200, 4340):
    for sg in (1, -1): s.add('<circle cx="%.1f" cy="%.1f" r="4" class="thr"/>' % (X(x), Y(sg * (at(x)[0] + 8))))
for x, y in ((-5000, 0), (-3600, 1), (-200, 1), (2050, 1), (3520, 1)):
    for sg in ((1, -1) if y else (1,)): s.add('<circle cx="%.1f" cy="%.1f" r="4.5" fill="#222" stroke="#fff"/>' % (X(x), Y(sg * at(x)[0] if y else 0)))
for x, y, t, tx, ty in ((-3800, 640, "passive sensor array", -4150, 960), (-3525, -230, "passive arrays on top and underneath", -3950, -1330), (-690, -420, "lock directors (purple): active, one set per weapon, many at the back", -1000, -1330), (-1180, 885, "passive sensor array", -1700, 1170), (2410, 640, "radiators, underneath", 2250, 1180), (3280, 900, "passive array", 3150, 1180), (3975, 860, "passive arrays on the four slanted edges", 4150, 1180), (4700, 915, "rear weapons: 16 PDCs, 8 interceptor hardpoints", 4900, 1330), (5045, -700, "nozzle recess, one sliding shutter per drive", 4650, -1200),
                        (-3000, 1010, "front gun", -3350, 1180), (-1000, 120, "top gun: the strongest weapon, an EM cannon; closes into a pit and a channel (dashed), and turns %d° to each side once out" % F.TOP_GUN["traverse"], -1250, 1480), (XT, 1400, "main turret: up to 3 guns", XT + 750, 1480), (-560 + XT, 935, "interceptor hardpoints (L3), empty at the start", XT - 1000, 1330), (-4200, -330, "pitch thruster plant (L3), thrusters on top and bottom", -4150, -960), (200, -870, "water belt (L2–L4)", 0, -1180), (-915, -557, "top gun capacitors (dashed), on L1 over the cargo bays", -1250, -1180), (-4300, -455, "yaw thrusters", -4750, -760), (DX0, -40, "docking port underneath, behind an armored hatch: standard coupler, the same on every ship and station", 2420, -1180), (-2030, 118, "cargo ring on top, for both sides of the front hold", -2450, 1330), (2575, 430, "cargo rings on top, one per back cargo bay", 2950, 1330), (2900, -60, "rear gun (2.7): the top gun's twin, looking back over the drives, in its own pit and channel (dashed)", 2700, -1460), (-2350 + 40, -845 + 60, "defence points on the four edges", -2500, -1180)):
    s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#888" stroke-width="1"/>' % (X(x), Y(y), X(tx), Y(ty) + (4 if ty > 0 else -11))); s.text(X(tx), Y(ty), t, 11.5, "middle", 'class="note"')
for x, y, t, tx, ty in ((-200, -1010, "side sets (2.8): three hardpoints on a turntable, four on each flank", 100, -1610), (1350, -670, "radiators on top (2.8), orange outlines: two packs over each main turret, one beside each big gun", 2600, -1610)) if F.G28 else ():
    s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#888" stroke-width="1"/>' % (X(x), Y(y), X(tx), Y(ty) - 11)); s.text(X(tx), Y(ty), t, 11.5, "middle", 'class="note"')
s.text(20, CY + 5, "◀ FRONT", 13, "start", 'class="lbl"'); s.text(2720, CY + 5, "BACK ▶", 13, "end", 'class="lbl"')
scale_bar(s, X(-5000), 868, K)
legend(s, 170, 925, BASIC + [("spare", "Light module, free to use"), ("ammo slot", "Mission-module slot (thick outline)"), ("cit", "Citadel armor"), ("path", "Corridor"), ("exit", "Hangar exit, underneath"), ("port", "Docking port, underneath"), ("ring", "Cargo ring, on top"), ("gun", "Guns; the top gun is an EM cannon: two wide barrels"), ("lock", "Active lock director, behind a shutter"), ("lgreen", "Green light, right side"), ("lred", "Red light, left side and beacons"), ("lwhite", "White light"), ("icp", "Interceptor hardpoint, empty at the start"), ("pdc", "PDC: 8-barrel rotary cannon on a gimbal, in its own well"), ("cam", "Camera station: two cameras, or a telescope"), ("thr", "Thruster"),
                             ("feed", "PDC feed, on L2 and L4"), ("pw", "Power main"), ("rm", "Reaction mass line"), ("armor", "Recess armor"), ("shield", "Sliding shutter")], 2400)
s.save("titan-zones.svg")

# ================================================================ 2: sections
s = Svg(2740, 2486, "Titan class, generation " + GEN + ": deck sections"); ZC = 262; Z = lambda z: ZC - z * K
s.text(20, 32, "Titan class, generation " + GEN + ": deck sections", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"')
s.text(20, 78, "Lengthwise section, 100 m to the right of the centerline", 13, "start", 'class="lbl"'); s.text(20, 95, "Solid blocks are cut by the section. Dotted outlines are farther out. Deck height: %d m. Hatched: armor decks L0 and L6." % DK, 12, "start", 'class="note"')
IN = 1 - F.PSEUDO; hp = [(x, h) for x, w, h, c in ST]
s.poly([(X(x), Z(h)) for x, h in hp] + [(X(x), Z(-h)) for x, h in reversed(hp)], "hull")
for sg in (1, -1): s.poly([(X(x), Z(sg * h)) for x, h in hp] + [(X(x), Z(sg * h * IN)) for x, h in reversed(hp)], "armor")


def reach(z): xs = [x for x in range(-5000, 4501, 10) if at(x)[1] * IN > abs(z)]; return xs[0], xs[-1]


for k in (.5, 1.5, 2.5):
    for sg in (1, -1):
        if k < 2.5: a, b_ = reach(k * DK); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="grid"/>' % (X(a), Z(sg * k * DK), X(b_), Z(sg * k * DK)))
for b in B:
    n, x0, x1, y0, y1 = b[:5]; z0, z1 = F.zr(b[5])
    if y0 > 100 and base(n) in ("Turret_Well", "Magazine_Front", "Magazine_Back", "PDC_Magazine_Front", "PDC_Magazine_Back", "Front_Weapons_Deck", "Rear_Ammo", "Module_Side"): s.rect(X(x0) - 2, Z(z0) + 2, X(x1) + 2, Z(z1) - 2, "ghost")
for x0, x1 in ((-4450, F.A - 1250), (F.A + 1250, 2960)): s.rect(X(x0), Z(7), X(x1), Z(-7), "path")
for b in B:
    n, x0, x1, y0, y1 = b[:5]; z0, z1 = F.zr(b[5])
    if y0 <= 100 <= y1:
        s.rect(X(x0), Z(z0), X(x1), Z(z1), CLS[b[7]] + (" slot" if base(n) in SLOT else ""))
        if "__" not in n and (b[7] != "transfer" or n == "Loading_Hall_Front"): s.label(X(x0), Z(z0), X(XT + DOCK["hall"][0] if n == "Power_Distribution_B" else x1), Z(z1), NAME[n] + ([span(b)] if n not in CREW and n not in ("Battery_Bank_A", "Battery_Bank_B", "Cooling_Plant", "Hydraulic_Plant", "Power_Distribution_A", "Power_Distribution_B") else []), 11)
for n, b in families([q for q in B if q[3] <= 100 <= q[4]]).items(): s.label(X(b[1]), Z(b[5][1]), X(b[2]), Z(b[5][0]), NAME[n] + ([span(b)] if "Stores" not in n else []), 11, 6, False, FILL[b[7]])
for x, y, w, h in RINGS:
    if y < 0: continue
    k = math.atan((at(x + 5)[1] - at(x - 5)[1]) / 10); top = max(F.zr(b[5])[1] for b in B if b[0] == ("Loading_Hall_Front" if x < 0 else "Loading_Hall_Back")); c_, s_ = math.cos(k), math.sin(k); P_ = lambda u, v: (X(x + u * c_ - v * s_), Z(at(x)[1] + u * s_ + v * c_))
    s.poly([P_(-w, 0), P_(w, 0), P_(w, -(at(x)[1] - top)), P_(-w, -(at(x)[1] - top))], "ring"); s.poly([P_(-w, 0), P_(w, 0), P_(w, -8), P_(-w, -8)], "shield")
    tx, ty = (X(x), Z(at(x)[1]) - 48) if y == 0 else (X(x) + 100, Z(at(x)[1]) - 100); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#888"/>' % (X(x), Z(at(x)[1]), tx, ty + 4)); s.text(tx, ty, "cargo ring" if y == 0 else "cargo rings, %d m to each side" % y, 11.5, "middle", 'class="note"')
s.rect(X(F.A - 1270), Z(388), X(F.A + 1270), Z(-388), "cit")
for sg in (1, -1): s.rect(X(F.A - 1250), Z(sg * 381), X(F.A + 1250), Z(sg * 367), "path")
for x in (F.A - 1250, F.A + 1250 - 16): s.rect(X(x), Z(381), X(x + 16), Z(-381), "path")
d0, d1 = (XT + q for q in DOCK["hall"]); e0, e1 = F.deck_z(5); zh = -at(DX0)[1]      # the dock is on the centre line, behind the cut
s.rect(X(d0), Z(e0), X(d1), Z(e1), "dock"); s.label(X(d0), Z(e0), X(d1), Z(e1), ["DOCK", "HALL"], 10, 6); s.rect(X(DX0) - 3, Z(e0), X(DX0) + 3, Z(zh), "dock"); s.rect(X(DX0) - 6, Z(zh) - 1, X(DX0) + 6, Z(zh) + 4, "port")
s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#4a3fb5" stroke-width="2" marker-start="url(#arrow)"/>' % (X(DX0), Z(zh) + 7, X(DX0), Z(zh) + 34)); s.text(X(DX0) + 10, Z(zh) + 26, "docking port, hidden behind its hatch until it is needed", 11.5, "start", 'class="note"')
pr = [(4490, 58), (4560, 62), (4670, 88), (4820, 124), (5000, 160)]; s.poly([(X(x), Z(r)) for x, r in pr] + [(X(x), Z(-r)) for x, r in reversed(pr)], "noz")
for sg in (1, -1): s.rect(X(C["x0"]), Z(sg * C["h"]), X(C["x1"]), Z(sg * (C["h"] - C["wall"])), "armor"); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#333" stroke-width="3"/>' % (X(C["x0"]), Z(sg * C["h"]), X(C["x1"]), Z(sg * C["h"])))
s.rect(X(4595), Z(190), X(5000), Z(174), "shield"); s.rect(X(C["x1"] - 26), Z(200), X(C["x1"] - 8), Z(-206), "ghost")
for k, p, n in RW:
    z_ = p[2] + 22 * n[2]
    if k == "pdc": s.rect(X(p[0]) - 4, Z(z_) - 4, X(p[0]) + 4, Z(z_) + 4, "pdc")
    else: s.add('<circle cx="%.1f" cy="%.1f" r="5.5" class="icp"/>' % (X(p[0]), Z(z_)))
s.text(X(4790), Z(-340), "shutter stored in the roof; dotted: closed", 11, "middle", 'class="note"')
for tg in F.GUNS:                                                         # generation 2.7: the top gun, and the rear gun mirrored behind the citadel
    tx, g_ = tg["x"], tg["s"]; tz = at(tx)[1] + tg["rise"]; bot = min(q[2] for q in tg["hood"]); cr = tg["column"]["r"]; s.rect(X(tx - cr), Z(tz + bot - tg["column"]["length"]), X(tx + cr), Z(tz + bot), "wep"); s.poly([(X(tx + g_ * x), Z(tz + z)) for x, _, z in tg["hood"]], "gun"); [s.poly([(X(tx - g_ * z0), Z(tz + .03 * z0 + hh)), (X(tx - g_ * z1), Z(tz + .03 * z1 + hh)), (X(tx - g_ * z1), Z(tz + .03 * z1 - hh)), (X(tx - g_ * z0), Z(tz + .03 * z0 - hh))], "gun") for z0, z1, hw, hh, off in tg["em"][:2]]
    (xc_, zc_, ec_) = F.top_gun_poses(tg)["closed"]; dx_, dz_ = g_ * math.cos(math.radians(ec_)), math.sin(math.radians(ec_)); dash_ = 'fill="none" stroke="#5a1414" stroke-width="1.3" stroke-dasharray="6 4"'      # generation 2.6: closed, back and low along the slope
    s.pline([(X(xc_ + g_ * x), Z(zc_ + z)) for x, _, z in tg["hood"] + tg["hood"][:1]], "", dash_); r_ = tg["em"][1][3]; s.pline([(X(xc_ - d * dx_ - q * dz_ * g_), Z(zc_ + d * dz_ + q * abs(dx_))) for d, q in ((300, r_), (900, r_), (900, -r_), (300, -r_), (300, r_))], "", dash_)
    for _, pts, deep, *_ in F.top_gun_cut(tg): xs_ = (min(p[0] for p in pts), max(p[0] for p in pts)); s.pline([(X(xs_[0]), Z(at(xs_[0])[1])), (X(xs_[0]), Z(at(xs_[0])[1] - deep)), (X(xs_[1]), Z(at(xs_[1])[1] - deep)), (X(xs_[1]), Z(at(xs_[1])[1]))], "", 'fill="none" stroke="#777" stroke-width="1.2"')
    nm_ = "top gun" if g_ > 0 else "rear gun"; s.text(X(xc_ - g_ * 700), Z(at(xc_ - g_ * 700)[1]) - 72, nm_ + " out; dashed: closed, in its pit and channel", 11, "middle", 'class="note"')
    end_ = -5200 if g_ > 0 else 5200; s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#b3261e" stroke-width="1.6" stroke-dasharray="9 5"/>' % (X(tx - g_ * 900), Z(tz - 900 * math.tan(math.radians(-tg["low"]))), X(end_), Z(tz - abs(end_ - tx) * math.tan(math.radians(-tg["low"]))))); s.text(X(-3500 if g_ > 0 else 3900), Z(tz) - 2, nm_.split(" (")[0] + ", lowest line of fire", 11.5, "middle", 'class="note"')
s.pline([(X(-470), Z(190)), (X(-680), Z(190))], "feed"); s.pline([(X(-400), Z(305)), (X(-680), Z(305))], "pw"); s.pline([(X(1840), Z(190)), (X(2130), Z(190))], "feed")
for n, side, x, a, h in F.DIRECTORS:
    if side != "flank": s.add('<circle cx="%.1f" cy="%.1f" r="5" class="lock"/>' % ((X(-5000) - 7, Z(0)) if side == "nose" else (X(x), Z((at(x)[1] + 8) * (1 if side == "top" else -1)))))
for x in F.RADIATORS["xs"]: s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="rad"/>' % (X(x), Z(-at(x)[1]), X(x), Z(-at(x)[1] - F.RADIATORS["height"])))
for n, xs_, y0, y1 in F.RADIATORS_TOP:                                  # generation 2.8: on top; the turrets' are farther out
    for x in xs_: s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="rad"%s/>' % (X(x), Z(at(x)[1]), X(x), Z(at(x)[1] + F.RADIATORS["height"]), "" if y0 <= 100 <= y1 else ' stroke-dasharray="3 3"'))
s.text(X(2700), Z(-at(2700)[1] - 66) + 4, "radiators, extended", 11.5, "start", 'class="note"')
for n, side, x0, x1 in F.PASSIVE:
    if side in ("top", "bottom"): sg = 1 if side == "top" else -1; s.poly([(X(q), Z(sg * (at(q)[1] + e))) for q, e in ((x0, 3), (x1, 3), (x1, 22), (x0, 22))], "sen")
for x0, x1 in F.THR:
    for i in range(4):
        x = x0 + (x1 - x0) * (i + .5) / 4; h_ = at(x)[1]
        for sg in (1, -1): s.poly([(X(x - 42), Z(sg * (h_ - 6))), (X(x - 58), Z(sg * (h_ + 34))), (X(x + 58), Z(sg * (h_ + 34))), (X(x + 42), Z(sg * (h_ - 6)))], "thr")
for n in ("Hangar_Front", "Hangar_Back"):
  for b in [q for q in B if base(q[0]) == n]:
    m = (b[1] + b[2]) / 2; s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#555" stroke-width="2" marker-end="url(#arrow)"/>' % (X(m), Z(F.zr(b[5])[0]), X(m), Z(-at(m)[1] - 70))); s.text(X(m) + 10, Z(-at(m)[1] - 50), "exit", 11.5, "start", 'class="note"')
for i in range(5): s.text(130, Z(DK * (2 - i)) + 4, "L%d" % (i + 1), 12.5, "end", 'class="deck"'); s.add('<line x1="136" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#ddd"/>' % (Z(DK * (2 - i)), X(reach(DK * (2 - i))[0]) - 4, Z(DK * (2 - i))))
for q, n in ((1, "L0"), (-1, "L6")): s.text(X(F.A + 150), Z(q * 413) + 4, n, 12, "middle", 'font-weight="700" style="paint-order:stroke;stroke:#fff;stroke-width:4px"')
s.text(X(F.A), Z(440) - 10, "route A, on L1", 11.5, "middle", 'class="note"'); s.text(X(F.A), Z(-440) + 18, "route B, on L5", 11.5, "middle", 'class="note"'); s.text(X(-3700), Z(260), "corridor on L3", 11.5, "middle", 'class="note"')
s.text(20, 420, "◀ FRONT", 13, "start", 'class="lbl"'); s.text(2720, 420, "BACK ▶", 13, "end", 'class="lbl"'); scale_bar(s, X(-5000), 400, K)

KS, top = .245, 520
s.text(20, 470, "Cross-sections, seen from behind", 13, "start", 'class="lbl"'); s.text(20, 487, "Left flank on the left, right flank on the right. All five at the same scale.", 12, "start", 'class="note"')
SEC = ((-2775, 270, "Front weapons"), (-960, 775, "Top gun, hangars and cargo, in front of the citadel"), (XT, 1405, "Main turrets and crew district"), (4000, 2025, "Five drives"))
for xs, cx, title in SEC:
    w, h, c = at(xs); U = lambda y: cx + y * KS; V = lambda z: top + 175 - z * KS
    oct_ = lambda f: [(U(y), V(z)) for y, z in ((w, h - c), (w - c, h), (c - w, h), (-w, h - c), (-w, c - h), (c - w, -h), (w - c, -h), (w, c - h))]
    s.text(cx, top + 6, title, 12.5, "middle", 'class="lbl"'); s.text(cx, top + 21, "x = %+.1f km from the middle of the ship" % (xs / 1000), 11, "middle", 'class="note"'); s.poly(oct_(1), "hull")
    s.poly(oct_(1), "armor"); wi, hi, ci = F.inner(xs); s.add('<polygon points="%s" fill="#f6f6f6" stroke="#777" stroke-width=".8"/>' % " ".join("%.1f,%.1f" % (U(y), V(z)) for y, z in ((wi, hi - ci), (wi - ci, hi), (ci - wi, hi), (-wi, hi - ci), (-wi, ci - hi), (ci - wi, -hi), (wi - ci, -hi), (wi, ci - hi))))
    for k in (.5, 1.5, 2.5):
        for sg in (1, -1):
            z = sg * k * DK
            if abs(z) < h * IN - 1: wi = w - max(0, abs(z) - (h - c)); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="grid"/>' % (U(-wi), V(z), U(wi), V(z)))
    for b in B:
        n, x0, x1, y0, y1 = b[:5]; z0, z1 = F.zr(b[5])
        if not x0 <= xs <= x1: continue
        for sg in ((1, -1) if y0 >= 0 else (1,)):
            ya, yb = sg * y0, sg * y1
            s.rect(U(ya), V(z0), U(yb), V(z1), CLS[b[7]] + (" slot" if base(n) in SLOT else ""))
            if "__" in n: continue
            if n == "Turret_Well":
                s.rect(U(sg * 620), V(-229), U(sg * w), V(229), "wep", 'style="fill:#d98f8f"'); s.label(U(sg * 620), V(-229), U(sg * w), V(229), ["TURRET BASE", "with the motor"], 10.5); s.label(U(sg * 302), V(-229), U(sg * 618), V(229), ["MACHINERY,", "FEEDERS"], 10.5); continue
            t = ["DRIVE %d" % DRIVE_NO[(n, sg)]] if (n, sg) in DRIVE_NO else {"Turret_Cooling": ["COOLING"], "Local_Power": ["POWER"], "Power_Distribution_A": ["POWER A"], "Power_Distribution_B": ["POWER B"], "Mechanical_Maintenance": ["MECH."], "Crew_Commons": ["★"], "CDC_Equipment": ["CDC EQ."]}.get(n, NAME[n])
            s.label(U(ya), V(z0), U(yb), V(z1), t, 10.5, 6)
    for n, b in families([q for q in B if q[1] <= xs <= q[2]]).items():
        for sg in (1, -1): s.label(U(sg * b[3]), V(b[5][0]), U(sg * b[4]), V(b[5][1]), NAME[n], 10.5, 6, False, FILL[b[7]])
    if xs == XT:
        for sg in (1, -1):
            s.rect(U(sg * (w - 20)), V(-270), U(sg * (w + 8)), V(270), "gun"); s.poly([(U(sg * (w + 8)), V(150)), (U(sg * (w + 96)), V(120)), (U(sg * (w + 96)), V(-120)), (U(sg * (w + 8)), V(-150))], "gun")
            for d in (-75, 0, 75): s.rect(U(sg * (w + 60)), V(d - 18), U(sg * (w + 590)), V(d + 18), "gun")
        for n, _, y0, y1 in F.RADIATORS_TOP[:2]:
            for sg in (1, -1): s.rect(U(sg * y0), V(h), U(sg * y1), V(h + F.RADIATORS["height"]), "", 'fill="#ff7a3c" fill-opacity=".7" stroke="#c2480f"')
        s.rect(U(-912), V(388), U(912), V(-388), "cit"); s.rect(U(-DOCK["half"]), V(-233), U(DOCK["half"]), V(-383), "ghost"); s.rect(U(-12), V(-383), U(12), V(-h), "ghost"); s.text(U(0), V(-h) + 20, "dotted: dock hall and docking port, %d m behind this cut" % DOCK["u"], 11.5, "middle", 'class="note"')
        for sg in (1, -1): s.rect(U(-15), V(sg * 381), U(15), V(sg * 367), "path")
    if xs == -960:
        gz = at(tg["x"])[1] + tg["rise"]; bot = min(q[2] for q in tg["hood"]); cr = tg["column"]["r"]; s.rect(U(-cr), V(gz + bot - tg["column"]["length"]), U(cr), V(gz + bot), "wep"); s.poly([(U(y), V(gz + z)) for y, z in ((-100, bot), (-130, 10), (-130, 62), (130, 62), (130, 10), (100, bot))], "gun")
        [s.rect(U(off - hw), V(gz + hh), U(off + hw), V(gz - hh), "", 'fill="#5a1414"') for z0, z1, hw, hh, off in tg["em"][1:]]; s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="#fff" stroke="#5a1414"/>' % (U(0), V(gz), 20 * KS))
        w_ = F.top_gun_cut()[0][1][1][1]; s.pline([(U(-w_), V(h)), (U(-w_), V(h - F.TOP_GUN["retract"]["pit"])), (U(w_), V(h - F.TOP_GUN["retract"]["pit"])), (U(w_), V(h))], "", 'fill="none" stroke="#777" stroke-width="1.2" stroke-dasharray="6 4"'); s.text(U(w_) + 6, V(h - 30), "pit it closes into", 10.5, "start", 'class="note"')
    if xs == -2775:
        for sg in (1, -1): s.rect(U(sg * (w - 10)), V(-70), U(sg * (w + 30)), V(70), "gun"); s.rect(U(sg * (w + 20)), V(-14), U(sg * (w + 270)), V(14), "gun")
    if xs == 4000:
        for y in F.DRIVES: s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" fill="none" stroke="#6a3a80" stroke-width="2"/>' % (U(y), V(0), 160 * KS))
    if xs == -960:
        for sg in (1, -1): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#555" stroke-width="2" marker-end="url(#arrow)"/>' % (U(sg * 260), V(-231), U(sg * 260), V(-h - 90)))
        s.text(U(0), V(-h) + 26, "exits", 11.5, "middle", 'class="note"')
    for sg in (1, -1):
        for sz in (1, -1): s.add('<rect x="-5" y="-5" width="10" height="10" class="pdc" transform="translate(%.1f,%.1f) rotate(45)"/>' % (U(sg * (w - c / 2)), V(sz * (h - c / 2))))

cx = 2500; U = lambda y: cx + y * KS; V = lambda z: top + 175 - z * KS
s.text(cx, top + 6, "Nozzle recess, from the back", 12.5, "middle", 'class="lbl"'); s.text(cx, top + 21, "Shutters 2 and 4 drawn closed", 11, "middle", 'class="note"')
s.rect(U(-C["w"]), V(C["h"]), U(C["w"]), V(-C["h"]), "armor", 'style="stroke:#333;stroke-width:3"'); s.rect(U(-C["w"] + C["wall"]), V(C["h"] - C["wall"]), U(C["w"] - C["wall"]), V(-C["h"] + C["wall"]), "", 'fill="#4b5058"')
for y in F.DRIVES:
    s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="noz" stroke="#dcc2ea" stroke-width="2"/>' % (U(y), V(0), 160 * KS))
    if abs(y) == 350:
        s.rect(U(y - 165), V(200), U(y + 165), V(-204), "shield")
        for q in range(1, 8): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#8a6414" stroke-width=".8"/>' % (U(y - 165), V(-204 + q * 50.5), U(y + 165), V(-204 + q * 50.5)))
for y in F.DIVIDERS: s.rect(U(y - 6), V(206), U(y + 6), V(-206), "armor")
for k, p, n in RW:
    y_, z_ = p[1] + 24 * n[1], p[2] + 24 * n[2]
    if k == "pdc" and p[0] > 4000: s.rect(U(y_) - 5, V(z_) - 5, U(y_) + 5, V(z_) + 5, "pdc")
    if k == "icp" and p[0] > 4600: s.add('<circle cx="%.1f" cy="%.1f" r="7" class="icp"/>' % (U(y_), V(z_)))

# crew district detail: one plan per deck, then the deck spans
y0 = 900; KD = .92; s.text(20, y0, "Crew district, plan of each level. All three are inside L3, as human floors around the bridge", 13, "start", 'class="lbl"'); s.text(20, y0 + 17, "%d m long and %d m wide, between the two main turret wells. Front on the left, right flank at the top. All rooms are to scale." % (2 * F.CREW_X, 2 * F.WING[1]), 12, "start", 'class="note"')
for j, k in enumerate((2, 3, 4)):
    cx, cy = 480 + j * 890, y0 + 320; U = lambda u: cx + u * KD; V = lambda y: cy - y * KD
    f0, fc = F.GROUPS[k]; s.text(cx, y0 + 42, "%s LEVEL · floors %d to %d" % (("UPPER", "MIDDLE", "LOWER")[j], f0, f0 + fc - 1), 15, "middle", 'class="deck"')
    for _, d, u0, u1, a, b in F.streets():
        if d == k: s.rect(U(u0), V(a), U(u1), V(b), "", 'fill="#fff3c4"')
    if k != 3:
        for sg in (1, -1): s.rect(U(-F.CREW_X), V(sg * F.PLANT[0]), U(F.CREW_X), V(sg * F.PLANT[1]), "ghost"); s.label(U(-F.CREW_X), V(sg * F.PLANT[0]), U(F.CREW_X), V(sg * F.PLANT[1]), ["LOCAL POWER, on L2 above" if k == 2 else "TURRET COOLING, on L4 below", "not on this level"], 13)
    for n, t, d, u0, u1, a, b, _, c in F.ROOMS:
        if d != k: continue
        for sg in ((1, -1) if a >= 0 else (1,)):
            s.rect(U(u0), V(sg * a), U(u1), V(sg * b), CLS[c]); s.label(U(u0), V(sg * a), U(u1), V(sg * b), NAME[n] + ["%d × %d m" % (u1 - u0, b - a)] + (["one floor up, window over the bridge"] if n == "Captain" else []), 15, 8, True)
    if k == 3:
        _, (a0_, a1_, b_) = F.cdc_middle(); s.rect(U(a0_), V(b_), U(a1_), V(-b_), "", 'fill="none" stroke="#2f5f9e" stroke-dasharray="6 4"')      # generation 2.6: the open middle, inside the rings
        for kind, u0, u1, a, b, z0, z1 in F.cdc_inside():
            if kind != "ring" and not (kind == "step" and z1 > F.room_z("CDC", 3)[0] + F.FLOOR + .01 and z0 < F.room_z("CDC", 3)[0] + .01): s.rect(U(u0), V(a), U(u1), V(b), "", {"console": 'fill="#2f5f9e"', "balcony": 'fill="#fff" stroke="#2f5f9e"'}.get(kind, 'fill="none" stroke="#8a6d00"'))
        s.text(U(0), V(b_ + 3) - 3, "CDC: the console, on the 2nd floor", 9.5, "middle", 'style="fill:#2f5f9e"'); s.text(U((a0_ + a1_) / 2), V(-b_) - 6, "dashed: edge of the rings", 9.5, "middle", 'style="fill:#2f5f9e"')
        for kind, u0, u1, a, b, z0, z1 in F.captain_wall():                 # generation 2.6: the wall between the CDC and the captain, with the window and the door
            if z0 <= F.room_z("Captain", 3)[0] + 1.5 < z1 or kind == "glass": s.rect(U(u0) - 1, V(a), U(u1) + 1, V(b), "glass" if kind == "glass" else "", "" if kind == "glass" else 'fill="#5c4a00"')
    for u0, u1, a, b in F.CREW_CORES: s.rect(U(u0), V(a), U(u0 + F.LIFT), V(b), "lift"); s.rect(U(u0 + F.LIFT), V(a), U(u1), V(b), "stair")
    if k == 4: u0, u1 = DOCK["core"]; s.rect(U(u0), V(12), U(u1), V(-12), "port"); s.text(U(u0 + 12), V(-12) + 14, "lift and stairs from the dock", 10.5, "middle", 'font-weight="600" style="fill:#4a3fb5"')
    for u, v, t, rot in (((-375, 0, "AVENUE", 0), (375, 0, "AVENUE", 0)) if k != 3 else ((-180, 115, "AVENUE", 0), (-180, -115, "AVENUE", 0), (30, 212, "STREET", -90), (30, -212, "STREET", -90))): s.text(U(u), V(v) + (4 if not rot else 0), t, 11, "middle", 'fill="#8a6d00" font-weight="600" letter-spacing="2"', rot)
s.text(20, y0 + 625, "Yellow: corridors. No room leads into another: each one opens onto an avenue (30 to 36 m wide) or a 30 m cross street. Blue and brown: a lift and zigzag stairs through all the floors. Purple: lift and stairs from the dock hall on L5. Each level has 3 or 4 floors of %g m: see the side view." % F.FLOOR, 12, "start", 'class="note"')
y0 = 1570
bx = 20; s.add('<rect x="%d" y="%d" width="1920" height="840" fill="#fafafa" stroke="#ccc"/>' % (bx, y0 - 18)); s.text(bx + 20, y0 + 8, "Deck spans", 13, "start", 'class="lbl"')
rows = [("Carried over from decided choices", None), ("Five main decks, L1 to L5, between two armor decks: L0 on top and L6 underneath.", 1), ("Main turrets in the middle of each flank, with a straight base and four interceptor hardpoints in line with each one, on L3.", 1),
        ("Crew between the turret wells, with the bridge in the middle and the crew commons below it.", 1), ("Route A on L1 and route B on L5, so that one shot from the side cannot cut both.", 1), ("The ship is modular. The interceptor hardpoints are there from the start, but empty. Interceptors are installed later.", 1), ("PDC magazines and front modules are mission slots. Heavy parts in the middle, light ends, five drives side by side.", 1),
        ("New in generation 2", None), ("The crew core becomes a crew district: %d m long, with avenues and cross streets. No room leads into another." % (2 * F.CREW_X), 1), ("The captain's room is one level above the bridge's floor, with stairs up from it, to show rank.", 1), ("Top gun buried in the slope in front of the citadel, to cover straight ahead. Fed by battery bank A.", 1), ("Larger quarters, on two decks, so one hit cannot take everyone who is off watch.", 1), ("Larger crew commons, still under the bridge. The central avenue and the four middle lifts open into it.", 1),
        ("New: armory, engineers' room, and mechanical and electrical maintenance, one of each beside each main turret.", 1), ("Electrical maintenance is below local power. Mechanical maintenance is beside the turret machinery.", 1),
        ("Main magazines shorter and wider, farther from the crew (divided in generation 2.2).", 1),
        ("New in generation 2.1", None), ("Docking port underneath, hidden behind an armored hatch. Outer ring for stations, inner ring for ships. Its lift opens into the commons.", 1), ("Battery banks cut to a quarter.", 1),
        ("New in generation 2.2", None), ("Large modules divided into cells with %d m corridors, so each one can be reached and one hit cannot take it all." % F.AISLE, 1), ("Workshops in the middle of the citadel, from the hangars to the crew district, through armored gates.", 1), ("Main gun ammunition only beside the turret wells: about %s rounds of %d m." % (format(round(sum(v for k, v in F.rounds().items() if k != "Magazine_Top_Gun"), -2), ","), F.ROUND["length"]), 1), ("The other cells are modular: cargo by default. The workshops' old place is one light cargo hold with movable partitions.", 1), ("Cargo rings on top, behind armored hatches: a large one for the whole front hold, a smaller one over each back cargo bay.", 1),
        ("New in generation 2.3", None), ("Top gun: now the strongest weapon by far, a single barrel reaching %d m in front of its pivot, with its own rounds, about %d of them." % (F.TOP_GUN["barrel"][-1][0], F.rounds()["Magazine_Top_Gun"]), 1), ("Its weight, about %d Mt with the well, brings the center of mass back to the main turrets." % 160, 1), ("Passive arrays on the flanks, the four slanted edges, the top and the bottom. Active lock directors for every weapon, many at the back.", 1),
        ("New in generation 2.5", None), ("The hull is armor with slots: sensor panels, PDCs, interceptor mounts and hangar doors sit inside it, not on the skin.", 1), ("L0 on top and L6 underneath are up to %d m thick. The flanks and slanted edges have %d m, and the citadel is 60 m wider for it." % (round(440 * F.PSEUDO), F.FLANK_ARMOR), 1), ("Mounts that stood on hangar doors or on the bend of the hull have new places.", 1),
        ("New in generation 2.6, approved with 2.7", None), ("Every lift has zigzag stairs beside it, for when the power fails. A rail cart runs along the spine on L3.", 1),
        ("PDCs: 8-barrel rotary cannons on gimbals, with no sensors of their own, each folded into its own well under two doors.", 1),
        ("The top gun is an EM cannon: two wide, flat barrels with the coils inside. Closed, it lies in a pit and a channel, locked.", 1),
        ("The top gun has its own capacitors, one bank on each side of its well, on L1: one shot is left with the ship shut down.", 1),
        ("The main turrets and the front guns get power converters, fed by the ship's distributors.", 1),
        ("The captain's room stands against the bridge, one floor up, behind a plain window. The bridge has rings on its 2nd and 3rd floors; the CDC is the 2nd.", 1),
        ("Ammunition fed like an aircraft's systems: two sources and two paths for every weapon, crossovers, gates.", 1),
        ("The crew district is %d human floors of %g m around the bridge, %d m in all, inside L3. Water and liquid air above and below it." % (12, F.FLOOR, 12 * F.FLOOR), 1),
        ("Three routes far apart in height carry the lines: A high, B low, C in the middle. They meet at %d nodes." % len(F.nodes()), 1),
        ("Every area can be filled with air or emptied, as it is used.", 1),
        ("New in generation 2.7", None), ("The back of the hull is about 40 m taller, behind the citadel.", 1),
        ("A rear gun, the top gun's twin, looks back over the drives from a well behind the citadel, with its own pit, channel, rounds and capacitors.", 1),
        ("Its well takes the inner back cargo cells and the middle of the back loading hall. The back cargo rings move out to %d m from the centre line." % F.CARGO_PORTS[1][2], 1),
        ("Every weapon position is a slot: closed, open or occupied. At the start the top gun and the rear gun are closed plates.", 1),
        *([("New in generation 2.8", None), ("Four sets of three hardpoints on each flank, each on a turntable. A weapon stands on 1, 2 or 3 of them; the one of 2 is taller than the one of 1.", 1), ("Radiators on top: two packs over each main turret, one for each big gun. See titan-side-guns.svg.", 1), ("The main turrets are EM cannons, with their own capacitors: one bank over each well, on L1, and one under it, on L5.", 1)] if F.G28 else []),
        ("Still open", None), ("Number and placing of the defence points outside the rear deck. Space reserved for the main turrets to grow.", 1), ("Crew count. Thickness of L0 and L6 (drawn as %.1f%% of the hull's half height)." % (100 * F.PSEUDO), 1)]
heads = [q for q, (t, k) in enumerate(rows) if not k] + [len(rows)]; parts = [rows[p:q] for p, q in zip(heads, heads[1:])]
for x_, group in ((bx + 20, parts[0] + parts[2] + parts[4] + parts[6]), (bx + 960, parts[1] + parts[3] + parts[5] + [q for p in parts[7:] for q in p])):
    y = y0 + 38
    for t, k in group:
        if not k and y > y0 + 40: y += 12
        s.text(x_ + (16 if k else 0), y, ("• " if k else "") + t, 12, "start", "" if k else 'font-weight="600"'); y += 26
# side view of L3: the captain above the CDC
KV = 1.5; U = lambda u: 2000 + (u + 140) * KV; V = lambda z: y0 + 175 - z * KV
s.text(1980, y0 + 8, "From the left flank, cut 30 m right of the centre line", 13, "start", 'class="lbl"'); s.text(1980, y0 + 25, "The captain stands one floor above the bridge's floor, behind a plain window, and his door opens onto the ring.", 12, "start", 'class="note"')
s.text(1980, y0 + 41, "Rings run along the bridge's walls on its 2nd and 3rd floors. The CDC is the 2nd floor. Dashed: the console's balcony, beyond the cut.", 12, "start", 'class="note"')
for i in range(13): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#e3e3e3"/>' % (U(-140), V(F.floor_z(i)), U(330), V(F.floor_z(i))))
for n, t, d, u0, u1, a, b, _, c in F.ROOMS:
    if a <= 30 <= b and u1 > -140 and u0 < 330: z0, z1 = F.room_z(n, d); s.rect(U(max(u0, -140)), V(z1), U(min(u1, 330)), V(z0), CLS[c]); s.label(U(max(u0, -140)), V(z1), U(min(u1, 330)), V(z0), NAME[n], 12, 6, True)
for kind, u0, u1, a, b, z0, z1 in F.cdc_inside():                  # generation 2.6: the rings where the cut crosses them, and the console's balcony beyond it
    if a <= 30 <= b: s.rect(U(u0), V(z1), U(u1), V(z0), "path")
    elif kind in ("balcony", "console") and a > 30: s.rect(U(u0), V(z1), U(u1), V(z0), "ghost")
for kind, u0, u1, a, b, z0, z1 in F.captain_wall():
    if a <= 30 <= b: s.rect(U(u0), V(z1), U(u1), V(z0), "glass" if kind == "glass" else "", "" if kind == "glass" else 'fill="#5c4a00"')
for k, t in ((2, "upper level"), (3, "middle level"), (4, "lower level")): z0, z1 = F.group_z(k); s.text(U(-140) - 6, V((z0 + z1) / 2) + 4, t, 11, "end", 'class="note"')
s.text(U(80), V(F.room_z("Captain", 3)[1]) - 6, "window", 10.5, "middle", 'style="fill:#2a7fb0;font-weight:600"'); s.text(U(-140), V(F.floor_z(0)) + 18, "◀ FRONT", 12, "start", 'class="lbl"'); s.text(U(330), V(F.floor_z(0)) + 18, "floors of %g m" % F.FLOOR, 11, "end", 'class="note"')
legend(s, 20, 2422, BASIC + [("spare", "Light module, free to use"), ("ammo slot", "Mission-module slot"), ("commons", "★ Crew commons: the heart of the crew"), ("core", "Command"), ("arm", "Armory"), ("eroom", "Engineering rooms"), ("shop", "Maintenance"), ("armor", "Armor"), ("shield", "Sliding shutter"), ("cit", "Citadel armor"), ("path", "Corridor"), ("ghost", "Beside the cut"), ("gun", "Guns"), ("icp", "Interceptor hardpoint"), ("pdc", "PDC: 8-barrel rotary cannon"), ("thr", "Thruster")], 2680)
s.save("titan-decks.svg")

# ================================================================ 3: deck plans
K3, R = .215, 450; X = lambda x: 150 + (x + 5000) * K3
s = Svg(2400, 150 + 5 * R + 70, "Titan class, generation " + GEN + ": deck plans")
s.text(20, 32, "Titan class, generation " + GEN + ": plan of each deck", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"'); s.text(20, 70, "Front on the left, right flank at the top. White space inside the hull is still free. Yellow: corridors. Dark squares: nodes, each with a lift, zigzag stairs and the risers of every line.", 12, "start", 'class="note"')
WHAT = ("Batteries, power and cooling, route A", "Cargo, workshop stores, local power, PDC feed, route A", "Crew district (middle level), workshops, hangars, spine and rail", "Workshops, hangars, turret cooling, PDC feed, ammunition, route B", "Batteries, power, hydraulics and the dock hall, route B")
for i in range(5):
    cy = 150 + i * R + R / 2 - 20; Y = lambda y: cy - y * K3; e0, e1 = edges(i); zin = min(abs(e0), abs(e1)) if i != 2 else 0
    xs = [x for x in range(-5000, 4501, 10) if at(x)[1] * IN > zin + (.4 * DK if i != 2 else 0)]; a, b_ = xs[0], xs[-1]
    full = outline(); s.poly([(X(x), Y(w)) for x, w in full] + [(X(x), Y(-w)) for x, w in reversed(full)], "ghost")
    zm = (e0 + e1) / 2 if i in (1, 2, 3) else math.copysign(DK * 1.8, e0 + e1); o = outline(zm, a, b_); s.poly([(X(x), Y(w)) for x, w in o] + [(X(x), Y(-w)) for x, w in reversed(o)], "hull")
    if i in (1, 2, 3):
        s.rect(X(C["x0"]), Y(C["w"]), X(C["x1"]), Y(-C["w"]), "hull")
        for sg in (1, -1): s.rect(X(C["x0"]), Y(sg * C["w"]), X(C["x1"]), Y(sg * (C["w"] - C["wall"])), "armor")
        for y in F.DIVIDERS: s.rect(X(C["x0"]), Y(y + 6), X(C["x1"] - 30), Y(y - 6), "armor")
        for y in F.DRIVES: s.poly([(X(x), Y(y + r)) for x, r in pr] + [(X(x), Y(y - r)) for x, r in reversed(pr)], "noz"); s.rect(X(C["x1"] - 26), Y(y + 165), X(C["x1"] - 8), Y(y - 165), "shield")
        for k, p, n in RW:
            if abs(n[1]) == 1 and e0 <= p[2] <= e1: s.add('<circle cx="%.1f" cy="%.1f" r="%d" class="%s"/>' % (X(p[0]), Y(p[1] + 14 * n[1]), 5 if k == "pdc" else 7, k))
    s.text(20, cy - 148, "L%d" % (i + 1), 24, "start", 'font-weight="700" style="fill:#444"'); s.text(62, cy - 150, WHAT[i], 13, "start", 'class="lbl"')
    area_ = sum(2 * outline(zm, x, x)[0][1] * 10 for x in xs) / 1e6; used = 0
    for n, ks, x0, x1, y0, y1 in F.aisles():
        if i + 1 in ks:
            for sg in ((1, -1) if y0 >= 0 else (1,)): s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), "", 'fill="#fff3c4"')
    here = []
    for b in B:
        n, x0, x1, y0, y1 = b[:5]; z0, z1 = F.zr(b[5]); q = min(z1, e1) - max(z0, e0)
        if q < .2 * DK and not (i == 2 and (b[0] in CREW and ROOMK[b[0]] == 3)): continue
        used += (x1 - x0) * (y1 - y0) * (2 if y0 >= 0 else 1) / 1e6; here.append(b)
        for sg in ((1, -1) if y0 >= 0 else (1,)):
            s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), CLS[b[7]] + (" slot" if base(n) in SLOT else ""))
            if "__" in n or (b[7] == "transfer" and "Hall" not in n): continue
            t = ["DRIVE %d" % DRIVE_NO[(n, sg)]] if (n, sg) in DRIVE_NO else NAME[n]
            if n == "Loading_Hall_Back": continue
            s.label(X(F.CARGO_PORTS[0][1] + 125 if n == "Loading_Hall_Front" and i == 1 else x0), Y(sg * y0), X(x1), Y(sg * y1), t, 11, 4.5 if n in CREW else 6.5)
    for q in here:
        if q[0].startswith("Side_Gun_Well"):
            for sg in (1, -1): s.label(X(q[1]), Y(sg * q[3]), X(q[2]), Y(sg * q[4]), ["SIDE", "GUNS"], 10, 5.5)
    for n, b in families([q for q in here if not q[0].startswith("Side_Gun_Well")]).items():
        for sg in (1, -1): s.label(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), NAME[n], 11, 5.5, False, FILL[b[7]])
    for n, x0, x1, y0, y1, *_ in F.node_shafts():
        if i + 1 in dict((q[0], q[2]) for q in F.nodes())[n]:
            for sg in (1, -1): s.rect(X(x0) - 1, Y(sg * y0) - 1, X(x1) + 1, Y(sg * y1) + 1, "node")
    for n, d, u0, u1, a, b in F.streets():
        if i == 2 and d == 3 and n != "Plaza": s.rect(X(XT + u0), Y(a), X(XT + u1), Y(b), "", 'fill="#fff3c4"')
    if i in (0, 4): s.rect(X(F.A - 1250), Y(13), X(F.A + 1250), Y(-13), "path"); s.text(X(F.A), Y(-640), "corridor and line route %s" % ("A" if i == 0 else "B"), 11.5, "middle", 'class="note"')
    if i == 1:
        for x, y, w, h in RINGS: s.poly([(X(x + u), Y(y + v)) for u, v in CP.octagon(h)], "ring")
        s.text(62, cy - 117, "Green octagons: cargo rings above, on the hull.", 12, "start", 'class="note"')
    if i == 4:
        s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="port"/>' % (X(DX0), Y(0), max(4, CP.OUTER[1] * K3))); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#4a3fb5"/>' % (X(DX0), Y(-36), X(1480), Y(-745)))
        s.text(X(1480), Y(-800), "dock hall, with the docking port under it", 11.5, "middle", 'class="note"')
    if i == 2:
        for x0, x1 in ((-4450, F.A - 1230), (F.A + 1230, F.SPINE_END)): s.rect(X(x0), Y(13), X(x1), Y(-13), "path")
        s.text(62, cy - 117, "Splits into routes A and B at the citadel.", 12, "start", 'class="note"'); s.text(62, cy - 101, "The workshop avenue is a third way in.", 12, "start", 'class="note"')
    if i in (1, 3):
        for sg in (1, -1):
            s.pline([(X(x), Y(sg * (outline(zm, x, x)[0][1] - 46))) for x in range(int(a) + 60, 4400, 80)], "feed")
    if i == 2:
        for d in F.INTERCEPTORS:
            for sg in (1, -1): s.add('<circle cx="%.1f" cy="%.1f" r="7" class="icp"/>' % (X(XT + d), Y(sg * (at(XT + d)[0] + 8))))
    s.text(62, cy - 133, "%.0f%% of the deck in use" % (100 * used / area_), 12, "start", 'class="note"')
    if i < 4: s.add('<line x1="20" y1="%.1f" x2="2380" y2="%.1f" stroke="#ddd"/>' % (150 + (i + 1) * R - 20, 150 + (i + 1) * R - 20))
scale_bar(s, 1560, 40, K3)
legend(s, 20, 150 + 5 * R + 8, BASIC + [("spare", "Light module, free to use"), ("ammo slot", "Mission-module slot"), ("commons", "★ Crew commons"), ("core", "Command"), ("arm", "Armory"), ("eroom", "Engineering rooms"), ("shop", "Maintenance"), ("path", "Corridor"), ("feed", "PDC feed"), ("icp", "Interceptor hardpoint"), ("pdc", "PDC"), ("shield", "Sliding shutter"), ("ghost", "Widest part of the hull")], 2360)
s.save("titan-deck-plans.svg")

# ================================================================ 4: the docking coupler
s = Svg(1500, 1920, "Standard docking coupler"); COLOR = dict(structure="#64748b", airlock="#a9b6c6", door="#334155", moving="#0d9488", seal="#111")
part = lambda p, c, dz, sx, sy: s.add('<polygon points="%s" fill="%s" stroke="#222" stroke-width=".7"/>' % (" ".join("%.1f,%.1f" % (sx(z + dz), sy(a)) for z, a in p), COLOR[c]))
s.text(20, 32, "Standard docking coupler: the same on every ship and station", 17, "start", 'class="h"')
s.text(20, 52, "APPROVED by the owner on 2026-12-18, with generation 2.2. To scale, from assets/titan/source/coupler.py. The sizes are placeholders.", 12, "start", 'class="note"')
G = 13.5; cx, cy = 330, 290; s.text(cx, 90, "From outside", 13, "middle", 'class="lbl"')
ngon = lambda a, f, e="": s.add('<polygon points="%s" fill="%s" stroke="#222" stroke-width="1" %s/>' % (" ".join("%.1f,%.1f" % (cx + x * G, cy + y * G) for x, y in CP.octagon(a)), f, e))
ngon(CP.OUTER[1], COLOR["structure"]); ngon(10.65, COLOR["seal"]); ngon(10.05, COLOR["structure"]); ngon(CP.OUTER[0], "#2b3340"); ngon(CP.INNER[1], COLOR["moving"]); ngon(6.3, COLOR["seal"]); ngon(5.6, COLOR["moving"]); ngon(CP.PASSAGE, "#eef2f6")
for k in range(8): s.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#cbd5e1" stroke="#222" stroke-width=".7" transform="rotate(%d %d %d)"/>' % (cx + CP.PADS[0] * G, cy - CP.PADS[2] / 2 * G, (CP.PADS[1] - CP.PADS[0]) * G, CP.PADS[2] * G, 45 * k, cx, cy))
s.text(cx, cy - 3, "pressurized", 13, "middle"); s.text(cx, cy + 14, "passage", 13, "middle")
for x, y, tx, ty, a, b in ((11.5, -4, 560, 190, "Outer ring: for stations and ports", "%g m across, with a %g m opening" % (2 * CP.OUTER[1], 2 * CP.OUTER[0])), (7, 1, 560, 290, "Inner ring: slides out, for other ships", "%g m across, with a %g m passage" % (2 * CP.INNER[1], 2 * CP.PASSAGE)), (10.3, 4.1, 560, 390, "Black: seals", "each ring has its own")):
    s.add('<line x1="%.1f" y1="%.1f" x2="%d" y2="%d" stroke="#555"/>' % (cx + x * G, cy + y * G, tx - 8, ty - 4)); s.text(tx, ty, a, 13, "start", 'font-weight="600"'); s.text(tx, ty + 18, b, 12, "start", 'class="note"')
gaps = CP.clearances()
for i, t in enumerate(("Nothing is outside the ship until it docks: an armored hatch covers the port.", "Both rings are octagons on one axis and share one airlock, which does not move.", "First the hatch slides open, then the whole coupler slides out %g m." % CP.TRAVEL, "For a station that is all: it touches only the outer ring.", "For another ship, the inner ring then slides out %g m more." % CP.STROKE, "Three tunnel stages keep the passage whole, %.1f m or more inside each other." % (-4.6 - (CP.RETRACTED + CP.STROKE + CP.MOVING[2][2][0][0])), "Smallest gap between parts that move: %.1f m." % min(q[1] for q in gaps))): s.text(930, 160 + i * 26, "• " + t, 12.5, "start")
G, V = 11.6, 18.0
for cy, hatch, out, inn, t, who in ((715, 0, 0, 0, "1. Hidden: in flight and in combat", None), (1185, 1, 1, 0, "2. Station or port: the coupler comes out", "STATION OR PORT"), (1655, 1, 1, 1, "3. Another ship: the inner ring comes out too", "OTHER SHIP")):
    sx = lambda z: 790 + z * G; sy = lambda a: cy - a * G; s.text(20, cy - V * G - 14, t, 14, "start", 'class="lbl"'); car = CP.STOWED + CP.TRAVEL * out; face = car + CP.RETRACTED + CP.STROKE * inn
    for q in (1, -1):
        s.rect(sx(CP.DEEP), sy(q * (CP.HOLE + 1)), sx(CP.HATCH[0] - .4), sy(q * V), "armor"); s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#333" stroke-width="4"/>' % (sx(0), sy(q * CP.HOLE), sx(0), sy(q * V)))
        o = CP.HATCH_OPEN * hatch; s.rect(sx(CP.HATCH[0]), sy(q * (o + .02)), sx(CP.HATCH[1]), sy(q * min(V, o + CP.HATCH_W)), "shield")
        for n, c, p in CP.FIXED: part([(z, q * a) for z, a in p], c, 0, sx, sy)
        for n, c, p in CP.CARRIAGE: part([(z, q * a) for z, a in p], c, car, sx, sy)
        for n, c, p in CP.MOVING: part([(z, q * a) for z, a in p], c, face, sx, sy)
    for n, a, b in CP.DOORS: part([(a, -CP.DOOR_A), (a, CP.DOOR_A), (b, CP.DOOR_A), (b, -CP.DOOR_A)], "door", 0, sx, sy)
    s.rect(sx(CP.DEEP) - 60, sy(V), sx(CP.DEEP), sy(-V), "dock"); s.text(sx(CP.DEEP) - 30, cy + 4, "DOCK HALL", 12, "middle", 'font-weight="600"', -90)
    s.text((sx(CP.DEEP) + sx(CP.BACK)) / 2, cy + 5, "AIRLOCK", 14, "middle", 'font-weight="600"'); s.text(sx(-28), cy + 5, "passage", 12.5, "middle", 'class="note"')
    if who:
        e = (face if inn else car) + .3; w = 9.6 if inn else 15; s.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" fill="#fafafa" stroke="#555" stroke-width="1.5" stroke-dasharray="7 4"/>' % (sx(e), sy(w), 1480 - sx(e), 2 * w * G)); s.text((sx(e) + 1480) / 2, cy + 5, who, 14, "middle", 'font-weight="600"')
        for z0, z1, a in ((0, car, -16.6),) + (((car, face, -11.5),) if inn else ()): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#555" marker-start="url(#arrow)" marker-end="url(#arrow)"/>' % (sx(z0), sy(a), sx(z1), sy(a))); s.text((sx(z0) + sx(z1)) / 2, sy(a) + 16, "%g m" % (z1 - z0), 12)
        s.text(sx(1.5), sy(16.4), "each half of the hatch slides %g m into the hull" % CP.HATCH_OPEN, 12, "start", 'class="note"')
    else: s.text(sx(2), cy - 4, "armored hatch, %g m thick," % (CP.HATCH[1] - CP.HATCH[0]), 13, "start", 'font-weight="600"'); s.text(sx(2), cy + 14, "level with the hull: nothing sticks out", 12, "start", 'class="note"')
x = 20
for c, t in (("structure", "Structure and outer ring"), ("moving", "Inner ring and its tunnel"), ("airlock", "Airlock"), ("door", "Airlock doors"), ("seal", "Seals")): s.rect(x, 1886, x + 18, 1898, "", 'fill="%s"' % COLOR[c]); s.text(x + 26, 1897, t, 12, "start"); x += 56 + 7 * len(t)
for c, t in (("shield", "Armored hatch"), ("armor", "Armor deck")): s.rect(x, 1886, x + 18, 1898, c); s.text(x + 26, 1897, t, 12, "start"); x += 56 + 7 * len(t)
s.save("titan-docking-port.svg")
exec(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "draw_networks.py"), encoding="utf-8").read())      # sheets 5 and 6, which share these helpers
if F.G28:
    import draw_side_guns as SIDE_SHEET; SIDE_SHEET.sheet(os.path.join(OUT, "titan-side-guns.svg"), "APROVADA pelo autor em 30/12/2026. Geração 2.8, em escala.")
print("%d drawings written into" % (8 if F.G28 else 7), os.path.normpath(OUT))
