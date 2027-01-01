"""Generation 2.6, with the rear gun of 2.7: the Titan's lines, its nodes, the ammunition feed, the cameras, the rail and the pressure zones, on top of fuso_layout.py.
Plain Python:  python networks.py

Three routes run the length of the ship, far apart in height, so that one shot from the side cuts at most one of them:
    A  high: on L2 outside the citadel, on L1 inside it
    B  low: on L4 outside the citadel, on L5 inside it
    C  middle: in the spine on L3, and in the service floor of the crew district
A and B carry power, hydraulics, coolant, reaction mass for the thrusters and air. C carries power and air, beside the rail.
They meet at the nodes of fuso_layout.nodes(): a shaft with a lift, zigzag stairs for when the power fails and the risers, a local power
distributor and a hydraulic station. People ride the rail along the spine.

The ammunition feed follows an aircraft's redundancy: every weapon draws from two sources along two paths far apart in height, the two flanks
can feed each other through crossovers, isolation gates cut a damaged stretch off, and every weapon keeps a ready buffer of its own.

Every line is a list of points (x, y, z), in metres, like the blocks. y >= 0 lines are not mirrored unless their name ends in _R:
those get a twin with -y and _L. check() tests that no line runs through a block or out of the hull, and that every node
is reached by at least two routes.
"""
import importlib.util, math, os

_sp = importlib.util.spec_from_file_location("fuso_layout_net", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fuso_layout.py"))
F = importlib.util.module_from_spec(_sp); _sp.loader.exec_module(F)

# what each network looks like, in the drawings and in the model: colour and size of one line, m
KINDS = dict(power=("#f2c230", 3.0, "power"), hydraulic=("#e8772e", 3.0, "hydraulics"), coolant=("#2fb6d6", 3.0, "coolant"), mass=("#2f6fd6", 4.0, "reaction mass (water)"),
             fuel=("#b03fd0", 2.0, "fusion fuel"), air=("#5cc46b", 3.0, "air"),
             ammo=("#c0392b", 5.0, "PDC and interceptor rounds"), main_ammo=("#7a1f12", 22.0, "main gun rounds"), top_ammo=("#4a0d05", 42.0, "top gun rounds"),
             special=("#e0218a", 6.0, "front special rounds, isolated"))
AMMO = ("ammo", "main_ammo", "top_ammo", "special")
if F.G28: KINDS["side_ammo"] = ("#d0487a", 10.0, "side gun rounds"); AMMO += ("side_ammo",)
BUNDLE = dict(A=("power", "hydraulic", "coolant", "mass", "air"), B=("power", "hydraulic", "coolant", "mass", "air"), C=("power", "air"), E=("power", "hydraulic"))
SIDE_FEED = dict(y=555.0, x=(-520.0, -210.0, 65.0, 340.0), z=150.0)      # generation 2.8: the side guns' rounds run along the corridor between the magazine cells, and reach each well through the gap between two cells, or in front of the first one
SPACING = 4.0                       # between the lines of a bundle
Z = dict(A_out=100.0, A_in=347.0, C=10.0, rail=-8.0)       # heights of the routes. B is A upside down. The rail runs on the floor of the CDC's level, in the spine
Y = 21.5                            # A and B run beside the centre line, through the nodes; C and the rail on it
REACTOR_FACE = 3000.0
EDGE_INSET = 45.0                   # the edge feeders run this far inside the middle of each slanted edge, behind the PDCs and their slots
RING_INSET = 54.0                   # the PDC ammunition ring runs farther in, behind the edge feeders, and clear of the front weapons decks
MOUNT_INSET = F.PDC["depth"] + 4.0  # where a PDC's feed reaches its lift, under the floor of its well (generation 2.6)
BEHIND_PDC_MAG = 697.0              # the ring's links to the PDC magazines run just outside them, at this distance from the centre line
CROSS_Z = -250.0                    # the crossovers between the flanks pass under the hangars, at the cross corridors
BUFFER_S = dict(pdc=20, interceptor=30, main=6, top_gun=2, front=1, rear=40)      # ready rounds or seconds of fire each weapon keeps, for when its feed is cut. Assumptions
OPEN = ("Loading_Hall", "Dock_Hall", "Transfer", "Cargo_Link")       # halls the routes may cross: open floors, under their ceilings
SUB = dict(half=8.0, y=(15, 31), power=(20, 40), hydraulic=(-40, -20))      # at each node, on L3: the local power distributor above the spine, the hydraulic station below it
# Power converters (2026-12-23): they feed a turret's motor, and its "fuel" injection, from the ship's power distributors. Inside the turret, against its inner wall.
# name, x, half length, y0, y1, half height. Mirrored on the left.
CONVERTERS = (("Main_Turret", F.A + F.T, 60, 302, 362, 40), ("Front_Gun", -2775.0, 35, 482, 522, 20))
RAIL_STOPS = (("Front", -4380), ("Front_Weapons", -2770), ("Hold", -1935), ("Front_Hangars", -1160), ("Citadel_Front", -530), ("District_Front", 614),
              ("District_Back", 1586), ("Citadel_Back", 1930), ("Back_Hangars", 2560), ("Reactor", 2950))
RAIL_SPEED = 20.0                   # m/s, about 70 km/h
CLIMB = 0.3                         # m/s up a long flight of zigzag stairs, landings included: a steady pace someone can keep for many floors
LIFT_SPEED = 5.0                    # m/s

# Cameras: stations of two cameras 40 m apart, in small slots behind shutters, so that one hit leaves the other.
# name, kind, side of the hull (as build.py's facet: nose, top, bottom, right, left, or the edges ur, ul, lr, ll), x, and y on top and bottom or z on the flanks
CAMERAS = [("Front_UR", "wide", "ur", -4150, 0), ("Front_UL", "wide", "ul", -4150, 0), ("Front_LR", "wide", "lr", -4150, 0), ("Front_LL", "wide", "ll", -4150, 0),
           ("Flank_Front_R", "wide", "right", -2000, 100), ("Flank_Front_L", "wide", "left", -2000, 100), ("Flank_Back_R", "wide", "right", 2300, -100), ("Flank_Back_L", "wide", "left", 2300, -100),
           ("Top_Front", "wide", "top", -3000, 0), ("Top_Back", "wide", "top", 3420, 0), ("Bottom_Front", "wide", "bottom", -3000, 0), ("Bottom_Back", "wide", "bottom", 2950, 0),
           ("Back_UR", "wide", "ur", 2960, 0), ("Back_UL", "wide", "ul", 2960, 0), ("Back_LR", "wide", "lr", 2960, 0), ("Back_LL", "wide", "ll", 2960, 0),
           ("Telescope_Top", "telescope", "top", 1000, 0), ("Telescope_Bottom", "telescope", "bottom", 1000, 0)]
CAMERA_SIZE = dict(wide=9, telescope=20)      # half width of the slot


def node_x(): return {n: x for n, x, _ in F.nodes()}


def flip(p): return [(x, y, -z) for x, y, z in p]


def routes():
    """The three routes, as one polyline each, from the front node to the reactor."""
    N = node_x(); a, b = Z["A_out"], Z["A_in"]; nf, nh, cf, cb, nr = N["Front"], N["Front_Hangars"], N["Citadel_Front"], N["Citadel_Back"], N["Reactor"]
    nb = N["Back_Hangars"]
    A = [(nf, Y, a), (nh, Y, a), (nh, 260, a), (-600, 260, a), (-600, Y, a), (cf, Y, a), (cf, Y, b), (cb, Y, b), (cb, Y, a), (2100, Y, a), (2100, 260, a), (nb, 260, a), (nb, Y, a), (REACTOR_FACE, Y, a)]      # around the top gun's well, along the cargo aisle. Generation 2.7: around the rear gun's well too, along the back cargo aisle and back through the hall's door
    B = flip([(nf, Y, a), (cf, Y, a), (cf, Y, b), (cb, Y, b), (cb, Y, a), (REACTOR_FACE, Y, a)])      # nothing in the way on L4: straight
    C = [(nf, 0, Z["C"]), (REACTOR_FACE, 0, Z["C"])]
    return dict(A=A, B=B, C=C)


def edge(sz, sy=1):
    """Polyline along one slanted edge, inside it, from the front node to the reactor node: sz 1 upper, -1 lower."""
    N = node_x(); xs = [N["Front"]] + [s[0] for s in F.stations() if N["Front"] < s[0] < N["Reactor"]] + [N["Reactor"]]; t = F.stations()
    return [(x, sy * (F.at(t, x)[0] - F.at(t, x)[2] / 2 - EDGE_INSET), sz * (F.at(t, x)[1] - F.at(t, x)[2] / 2 - EDGE_INSET)) for x in xs]


def edge_branches(sz, sy=1):
    """From the nodes that reach the edges to the edge feeder: front node, the citadel ones and the reactor node."""
    N = node_x(); t = F.stations(); out = []
    for n in ("Front", "Citadel_Front", "Workshops", "District_Front", "Citadel_Back", "Reactor"):      # not District_Back: the cooling and hydraulic plants stand there
        x = N[n]; z = sz * (Z["A_in"] if n.startswith(("Citadel", "District", "Workshops")) else Z["A_out"]); w, h, c = F.at(t, x); ye, ze = sy * (w - c / 2 - EDGE_INSET), sz * (h - c / 2 - EDGE_INSET)
        out.append(("Edge_Branch_%s" % n, [(x, sy * Y, z), (x, ye, z), (x, ye, ze)]))
    return out


def offset(points, d):
    """The same polyline moved sideways by d: to the left of the way it runs, or along x on a vertical stretch. Corners stay joined."""
    seg = []
    for p, q in zip(points, points[1:]):
        u = [q[i] - p[i] for i in range(3)]; L = math.sqrt(sum(v * v for v in u)) or 1
        seg.append(None if abs(u[2]) / L > .5 else (-u[1] / L, u[0] / L))
    for i in range(len(seg)):                             # a riser takes the side of the run before it, or after it
        if seg[i] is None: seg[i] = next((seg[j] for j in list(range(i - 1, -1, -1)) + list(range(i + 1, len(seg))) if seg[j] is not None), (1.0, 0.0))
    out = []
    for i, p in enumerate(points):
        ns = [seg[j] for j in (i - 1, i) if 0 <= j < len(seg)]
        if len(ns) == 2 and abs(ns[0][0] * ns[1][0] + ns[0][1] * ns[1][1]) < .5: n = (ns[0][0] + ns[1][0], ns[0][1] + ns[1][1])      # a right angle: the corner moves both ways
        else: n = ns[0]
        out.append((p[0] + d * n[0], p[1] + d * n[1], p[2]))
    return out


def spread(points, kinds):
    """One line per kind, side by side."""
    k = len(kinds); return [(kind, offset(points, (i - (k - 1) / 2) * SPACING)) for i, kind in enumerate(kinds)]


def lines():
    """Every line: name, kind, points. Names ending in _R also exist on the left, mirrored."""
    out = []; R = routes(); N = node_x(); t = F.A + F.T; B = {b[0]: b for b in F.blocks()}
    for r, pts in R.items():
        for kind, p in spread(pts, BUNDLE[r]): out.append(("Route_%s_%s" % (r, kind), kind, p))
    for sz, tag in ((1, "Upper"), (-1, "Lower")):         # power and hydraulics for the PDCs and the mounts along the four slanted edges
        for kind, p in spread(edge(sz), BUNDLE["E"]): out.append(("Edge_%s_%s_R" % (tag, kind), kind, p))
        for n, p in edge_branches(sz):
            for kind, q in spread(p, BUNDLE["E"]): out.append(("%s_%s_%s_R" % (n, tag, kind), kind, q))
    a, b = Z["A_in"], -Z["A_in"]
    # power: the main distributors and the batteries beside routes A and B; the local power of the crew district from the district nodes
    for n, z in (("Power_Distribution_A", a), ("Power_Distribution_B", b), ("Battery_Bank_A", a), ("Battery_Bank_B", b)):
        x = (B[n][1] + B[n][2]) / 2; out.append(("Feed_" + n, "power", [(x, Y, z), (x, B[n][3], z)]))
    for n, kind, z in (("Local_Power", "power", 150.0), ("Turret_Cooling", "coolant", -150.0)):
        for e, x0 in (("Front", t - F.CREW_X), ("Back", t + F.CREW_X)):
            xn = N["District_" + e]; y = sum(F.PLANT) / 2; out.append(("Feed_%s_%s_R" % (n, e), kind, [(xn, Y, z), (xn, y, z), (x0, y, z)]))
    # coolant: the cooling plant on route A, the radiators underneath from the back hangars node
    x = B["Cooling_Plant"][1] + 60; out.append(("Feed_Cooling_Plant", "coolant", [(x, Y, a), (x, B["Cooling_Plant"][3], a)]))
    rd = F.RADIATORS; zr = -(F.at(F.stations(), N["Back_Hangars"])[1] - rd["height"]) + 8; yr = sum(rd["y"]) / 2
    out.append(("Feed_Radiators_R", "coolant", [(N["Back_Hangars"], Y, -Z["A_out"]), (N["Back_Hangars"], Y, zr), (N["Back_Hangars"], yr, zr)]))
    out.append(("Radiator_Header_R", "coolant", [(rd["xs"][0], yr, zr), (rd["xs"][-1], yr, zr)]))
    # hydraulics: the plant on route B
    x = B["Hydraulic_Plant"][1] + 60; out.append(("Feed_Hydraulic_Plant", "hydraulic", [(x, Y, b), (x, B["Hydraulic_Plant"][3], b)]))
    # the thrusters: monoprop was dropped on 2026-12-20. Each one is a small drive since 2026-12-23; drawn here, only their reaction mass along A and B
    tp = B["Thruster_Plant"]; x = N["Front"]; yt = (tp[3] + tp[4]) / 2
    for sz in (1, -1): out.append(("Feed_Thruster_Plant_%s_R" % "TB"[sz < 0], "mass", [(x, Y, sz * Z["A_out"]), (x, yt, sz * Z["A_out"]), (tp[2] - 10, yt, sz * Z["A_out"]), (tp[2] - 10, yt, sz * (tp[5] - 6))]))
    for sz in (1, -1):
        ys, x0, x1, zt = 185.0, F.THR[1][0] - 10, (F.THR[1][0] + F.THR[1][1]) / 2, sz * 185.0
        out.append(("Feed_Back_Thrusters_%s_R" % "TB"[sz < 0], "mass", [(N["Reactor"], Y, sz * Z["A_out"]), (N["Reactor"], ys, sz * Z["A_out"]), (x0, ys, sz * Z["A_out"]), (x0, ys, zt), (x1, ys, zt)]))
    # fusion fuel, from its two tanks into the back of the reactor
    for n in ("Fusion_Fuel_Top", "Fusion_Fuel_Bottom"):
        q = B[n]; zm = sum(F.zr(q[5])) / 2; out.append(("Feed_" + n, "fuel", [(q[1], 0, zm), (B["Reactor"][2], 0, zm)]))
    # reaction mass: a manifold over each water belt on L1 and L5, and two lines on each side from the back of the belt to the buffer tanks
    belt = sorted([q for q in B.values() if q[0].startswith("Water_Belt")], key=lambda q: q[1]); yb = (belt[0][3] + belt[0][4]) / 2; zt = F.zr(belt[0][5])[1]
    if F.G28: out += side_lines(belt, yb)
    for sz in (1, -1) if not F.G28 else ():
        zm = sz * 300.0; out.append(("Belt_Manifold_%s_R" % "TB"[sz < 0], "mass", [(belt[0][1] + 10, yb, zm), (belt[-1][2] - 10, yb, zm)]))
        for q in belt: x = (q[1] + q[2]) / 2; out.append(("Belt_Riser_%s_%s_R" % (q[0], "TB"[sz < 0]), "mass", [(x, yb, sz * zt), (x, yb, zm)]))
    for sz in (1, -1):
        x = belt[-1][2] - 50; zl = sz * 150.0; ys = 500.0; buf = max((q for q in B.values() if q[0].startswith("Buffer_Tank")), key=lambda q: q[4])
        out.append(("Mass_Line_%s_R" % "TB"[sz < 0], "mass", [(x, belt[-1][3], zl), (x, ys, zl), (buf[1] + 5, ys, zl)]))
    # air: the life support to the nearest node, to route C below it, and to the liquid air over the crew
    ls = B["Life_Support"]; xl = (ls[1] + ls[2]) / 2; yl = (ls[3] + ls[4]) / 2; zl = sum(F.zr(ls[5])) / 2; xn = N["District_Front"]; ar = B["Air_Reserve"]; za = sum(F.zr(ar[5])) / 2
    out.append(("Feed_Life_Support_R", "air", [(ls[1], yl, zl), (xn, yl, zl), (xn, Y, zl)]))
    out.append(("Feed_Life_Support_C_R", "air", [(xl, yl, Z["C"]), (xl, 4.0, Z["C"])]))      # in the service floor right under it
    out.append(("Feed_Air_Reserve", "air", [(xn, Y, za), (ar[1], Y, za)]))
    # the converters of the turrets: a main turret from both main distributors and from the local power beside it, a front gun from routes A and B
    n, x, hl, y0, y1, hz = CONVERTERS[0]; yg = (F.PLANT[1] + B["Turret_Well"][3]) / 2; yw = B["Turret_Well"][3]      # the gap between the crew district's plants and the turret's well
    for tag, src, sz, xs in (("A", "Power_Distribution_A", 1, x + 30), ("B", "Power_Distribution_B", -1, x + 30)):
        zs = sz * abs(a); out.append(("Feed_Converter_Main_%s_R" % tag, "power", [(xs, B[src][4], zs), (xs, yg, zs), (xs, yg, sz * 25.0), (xs, yw, sz * 25.0)]))
    out.append(("Feed_Converter_Main_Local_R", "power", [(x - 30, F.PLANT[1], 150.0), (x - 30, yg, 150.0), (x - 30, yg, 0.0), (x - 30, yw, 0.0)]))
    n, x, hl, y0, y1, hz = CONVERTERS[1]; yd = B["Front_Weapons_Deck"][3]
    for sz in (1, -1): out.append(("Feed_Converter_Front_%s_R" % "AB"[sz < 0], "power", [(x, Y, sz * Z["A_out"]), (x, yd - 20, sz * Z["A_out"]), (x, yd - 20, sz * 10.0), (x, yd, sz * 10.0)]))
    # the top gun's own capacitors (2026-12-23): charged from route A, along the cargo aisle under them, and from battery bank A behind them; a short, thick link into the well
    q, w, bb = B["Top_Gun_Capacitors"], B["Top_Gun_Well"], B["Battery_Bank_A"]; xc = (q[1] + q[2]) / 2; zc = sum(q[5]) / 2; ya = q[3] + 3; nh = N["Front_Hangars"]
    out.append(("Feed_Top_Gun_Capacitors_A", "power", [(xc, ya, Z["A_out"]), (xc, ya, q[5][0])]))
    out.append(("Feed_Top_Gun_Capacitors_A_Left", "power", [(nh, Y, Z["A_out"]), (nh, -ya, Z["A_out"]), (xc, -ya, Z["A_out"]), (xc, -ya, q[5][0])]))
    out.append(("Feed_Top_Gun_Capacitors_Battery_R", "power", [(bb[1], q[3] + 60, zc), (q[2], q[3] + 60, zc)]))
    for i, x in enumerate((xc - 60, xc + 60)): out.append(("Top_Gun_Pulse_%d_R" % (i + 1), "power", [(x, q[3], zc), (x, w[4], zc)]))
    # generation 2.7: the rear gun's capacitors, from route A on both sides, where it bends around the rear gun's well along the back cargo aisle. No battery bank stands near enough
    q, w = B["Rear_Gun_Capacitors"], B["Rear_Gun_Well"]; xc = (q[1] + q[2]) / 2; zc = sum(q[5]) / 2; ya = q[3] + 3
    out.append(("Feed_Rear_Gun_Capacitors_A", "power", [(xc, ya, Z["A_out"]), (xc, ya, q[5][0])]))
    out.append(("Feed_Rear_Gun_Capacitors_A_Left", "power", [(2100, Y, Z["A_out"]), (2100, -ya, Z["A_out"]), (xc, -ya, Z["A_out"]), (xc, -ya, q[5][0])]))
    for i, x in enumerate((xc - 60, xc + 60)): out.append(("Rear_Gun_Pulse_%d_R" % (i + 1), "power", [(x, q[3], zc), (x, w[4], zc)]))
    return out + ammo_lines()


def side_lines(belt, yb):
    """Generation 2.8. The water belt's manifolds, which step in behind the wells of the side sets, and what those sets and the radiators on top need."""
    out = []; W = F.wells(); B = {b[0]: b for b in F.blocks()}; N = node_x(); g = 12.0; back = W[0][2] - 20
    raw = sorted((b for b in F.blocks27() if b[0].startswith("Water_Belt")), key=lambda b: b[1]); zt = F.zr(raw[0][5])[1]
    for sz, t in ((1, "T"), (-1, "B")):
        mine = [w for w in W if (w[4] > 0) == (sz > 0)]; zm = sz * 300.0; risers = []
        for q in raw:                                                         # one riser from the widest full-height part of each tank
            free = [(q[1], q[2])]
            for w in mine: free = [v for a, b in free for v in ((a, min(b, w[0] - g)), (max(a, w[1] + g), b)) if v[1] - v[0] > 16]
            if free: a, b = max(free, key=lambda v: v[1] - v[0]); risers.append((a + b) / 2); out.append(("Belt_Riser_%s_%s_R" % (q[0], t), "mass", [((a + b) / 2, yb, sz * zt), ((a + b) / 2, yb, zm)]))
        pts = [(risers[0], yb, zm)]
        for w in mine:
            if w[0] - g > risers[0]: pts += [(w[0] - g, yb, zm), (w[0] - g, back, zm), (w[1] + g, back, zm), (w[1] + g, yb, zm)]
        out.append(("Belt_Manifold_%s_R" % t, "mass", pts + [(risers[-1], yb, zm)]))
        q = B["Water_Reserve_" + ("Top" if sz > 0 else "Bottom")]; x = (q[1] + q[2]) / 2 + 30; out.append(("Belt_Reserve_%s_R" % t, "mass", [(x, q[4], zm), (x, yb, zm)]))
        # the side guns: power and hydraulics from the edge feeder over each well, coolant from route A or B, rounds from the front magazines
        _, ye, ze = next(p for p in edge(sz) if abs(p[0] - (F.A - 1300)) < 1); xc = N["Workshops"] + 14; zc = sz * Z["A_in"]; zh = zc - sz * 11.0; yc = 620.0; zb = sz * 285.0; f = SIDE_FEED; xs = [(w[0] + w[1]) / 2 for w in mine]
        for w, x in zip(mine, xs):
            i = W.index(w) + 1
            for kind, d in (("power", -2.0), ("hydraulic", 2.0)): out.append(("Feed_Side_%d_%s_R" % (i, kind), kind, [(x + 40, ye + d, ze), (x + 40, ye + d, sz * 310.0)]))
            out.append(("Feed_Side_%d_coolant_R" % i, "coolant", [(x, yc, zh), (x, yc, zb), (x, w[2], zb)]))
            xf = f["x"][i - 1]; out.append(("Side_Feed_%d_R" % i, "side_ammo", [(xf, f["y"], sz * f["z"]), (xf, w[2], sz * f["z"])]))
        out.append(("Feed_Side_Coolant_%s_R" % t, "coolant", [(xc, Y, zc), (xc, Y, zh), (xc, yc, zh)])); out.append(("Side_Coolant_Header_%s_R" % t, "coolant", [(min(xs), yc, zh), (max(xs + [xc]), yc, zh)]))      # just under the other lines
        xm = 540.0; out.append(("Side_Feed_Main_%s_R" % t, "side_ammo", [(xm, 570.0, sz * f["z"]), (xm, f["y"], sz * f["z"]), (f["x"][0], f["y"], sz * f["z"])]))
    out.append(("Side_Feed_Tie_R", "side_ammo", [(f["x"][0], f["y"], f["z"]), (f["x"][0], f["y"], -f["z"])]))      # upper and lower lines meet in front of the first cell, so every well has two ways to its rounds
    for sz, t in ((1, "A"), (-1, "B")):                                       # the main turrets' capacitors: charged from the main distributor beside them, and two short, thick links into the well
        q, d, w = B["Main_Gun_Capacitors_" + t], B["Power_Distribution_" + t], B["Turret_Well"]; zc = sum(F.zr(q[5])) / 2; xm = (q[1] + q[2]) / 2 - 90; ym = (q[3] + q[4]) / 2
        out.append(("Feed_Main_Capacitors_%s_R" % t, "power", [(xm, d[4], zc), (xm, q[3], zc)]))
        for i, x in enumerate((xm, xm + 180)): out.append(("Main_Gun_Pulse_%s%d_R" % (t, i + 1), "power", [(x, ym, sz * F.MAIN_CAPS[4][0]), (x, ym, sz * F.zr(w[5])[1])]))
    # coolant to the radiators on top: from the cooling plant beside them, and from route A for the top gun's
    P = {n: (xs, y0, y1) for n, xs, y0, y1 in F.RADIATORS_TOP}; cp = B["Cooling_Plant"]; z = 355.0
    (xs, a0, a1), (_, b0, b1) = P["Turret_Inner"], P["Turret_Outer"]; ya, yo = (a0 + a1) / 2, (b0 + b1) / 2; xl = cp[1] - 40
    out += [("Radiator_Top_Header_Inner_R", "coolant", [(cp[1], ya, z), (xs[0], ya, z)]), ("Radiator_Top_Header_Outer_R", "coolant", [(xl, ya, z), (xl, yo, z), (xs[0], yo, z)])]
    xs, y0, y1 = P["Rear_Gun"]; out.append(("Radiator_Top_Header_Rear_Gun_R", "coolant", [(xs[0] - 5, (y0 + y1) / 2, F.zr(cp[5])[1] + 2.5), (cp[2] + 12, (y0 + y1) / 2, F.zr(cp[5])[1] + 2.5)]))
    xs, y0, y1 = P["Top_Gun"]; ym = (y0 + y1) / 2; x = N["Citadel_Front"] + 10; out.append(("Radiator_Top_Header_Top_Gun_R", "coolant", [(x, Y, Z["A_in"]), (x, Y, 364.0), (x, ym, 364.0)]))
    out.append(("Radiator_Top_Header_Top_Gun_2_R", "coolant", [(xs[0] + 5, ym, 364.0), (xs[-1] - 6, ym, 364.0)]))
    return out


def ring_point(x, sz, inset=RING_INSET):
    t = F.stations(); w, h, c = F.at(t, x); return (x, w - c / 2 - inset, sz * (h - c / 2 - inset))


def ring(sz):
    """The PDC ammunition line along one slanted edge, inside the edge feeders, from the first PDC to the last one before the rear deck."""
    x0, x1 = F.PDC_X[0], F.PDC_X[-1]; xs = [x0] + [s_[0] for s_ in F.stations() if x0 < s_[0] < x1] + [x1]
    return [ring_point(x, sz) for x in xs]


def magazine_links():
    """x of the links between the ring and the PDC magazines, in the gaps between their cells: two for each magazine, like two pumps in a tank."""
    out = []
    for fam in ("PDC_Magazine_Front", "PDC_Magazine_Back"):
        c = sorted((b[1], b[2]) for b in F.blocks() if b[0].startswith(fam)); gaps = [(p[1] + q[0]) / 2 for p, q in zip(c, c[1:])]; out += [gaps[0], gaps[-1]]
    return out


def ammo_lines():
    """The ammunition feed: name, kind, points. _R lines are mirrored on the left."""
    out = []; B = {b[0]: b for b in F.blocks()}; t = F.A + F.T; N = node_x()
    # PDCs: a ring on each flank, the upper and the lower edge joined at the front, closed at the back through the rear magazine
    up, low = ring(1), ring(-1)
    out.append(("Ammo_Ring_R", "ammo", list(reversed(low)) + up[:]))      # from the back of the lower edge round the front to the back of the upper edge
    ra = B["Rear_Ammo"]
    for sz, p in ((1, up[-1]), (-1, low[-1])): out.append(("Ammo_Ring_Rear_%s_R" % "TB"[sz < 0], "ammo", [p, (p[0], p[1], sz * (F.zr(ra[5])[1] + 2))]))
    for x in F.PDC_X:                                                      # one feed to each PDC mount
        for sz in (1, -1): out.append(("Ammo_PDC_%d_%s_R" % (x, "TB"[sz < 0]), "ammo", [ring_point(x, sz), ring_point(x, sz, MOUNT_INSET)]))
    for x in magazine_links():                                             # the magazines feed the ring at two points each, and tie the upper and lower edge together
        a_, b_ = ring_point(x, 1), ring_point(x, -1); out.append(("Ammo_Link_%d_R" % x, "ammo", [a_, (x, BEHIND_PDC_MAG, a_[2]), (x, BEHIND_PDC_MAG, b_[2]), b_]))
    belt = max(b[4] for b in F.blocks() if b[0].startswith(("Magazine_", "Citadel_Hold"))) + 5
    for x in (F.A - 1040 if F.G28 else F.A - 1000, F.A + 1150):                                     # cross-ties in the citadel, between the magazines and the water belt, clear of the interceptor feeds
        a_, b_ = ring_point(x, 1), ring_point(x, -1); out.append(("Ammo_Tie_%d_R" % x, "ammo", [a_, (x, belt, a_[2]), (x, belt, b_[2]), b_]))
    for n, (x0, x1) in (("Front", (magazine_links()[1], N["Front_Hangars"])), ("Back", (magazine_links()[3], N["Back_Hangars"]))):      # flank to flank, under the hangars
        out.append(("Ammo_Crossover_" + n, "ammo", [(x0, BEHIND_PDC_MAG, CROSS_Z), (x1, BEHIND_PDC_MAG, CROSS_Z), (x1, -BEHIND_PDC_MAG, CROSS_Z), (x0, -BEHIND_PDC_MAG, CROSS_Z)]))
    xr = (ra[2] + B["Drive_Inner"][1]) / 2; out.append(("Ammo_Crossover_Rear", "ammo", [(xr, ra[3], 0), (xr, -ra[3], 0)]))
    # main turrets: each well fed from the magazine in front of it and the one behind it, along two pipelines far apart in height
    mf, mb, tw = B["Magazine_Front__4a_L2"], B["Magazine_Back__1a_L2"], B["Turret_Well"]; ym = (mf[3] + mf[4]) / 2
    for sz in (1, -1):
        out.append(("Main_Feed_Front_%s_R" % "TB"[sz < 0], "main_ammo", [(mf[2], ym, sz * 150.0), (tw[1], ym, sz * 150.0)]))
        out.append(("Main_Feed_Back_%s_R" % "TB"[sz < 0], "main_ammo", [(tw[2], ym, sz * 150.0), (mb[1], ym, sz * 150.0)]))
    zc = -F.DECK / 2 + KINDS["main_ammo"][1] / 2 + .5; out.append(("Main_Crossover", "main_ammo", [(t, -tw[3], zc), (t, tw[3], zc)]))      # under the crew district, in the floor of L3
    # interceptors: from the turret well's feeders and from the magazine on the same side, upper and lower lines, down through the gaps in the water belt
    yl = belt + 2; wb = sorted((b[1], b[2]) for b in F.blocks27() if b[0].startswith("Water_Belt")); gaps = [(p[1] + q[0]) / 2 for p, q in zip(wb, wb[1:])]
    yb = max(b[4] for b in F.blocks() if b[0].startswith("Water_Belt")) + 7
    for side, x0, xs in (("Front", tw[1], [t + d for d in F.INTERCEPTORS if d < 0]), ("Back", tw[2], [t + d for d in F.INTERCEPTORS if d > 0])):
        gx = [min(gaps, key=lambda g: abs(g - x)) for x in xs]; far = min(gx) if side == "Front" else max(gx); low = -85.0 if F.G28 and side == "Front" else -150.0      # generation 2.8: over the last side set's well
        for sz in (1, -1): out.append(("Interceptor_Feed_%s_%s_R" % (side, "TB"[sz < 0]), "ammo", [(x0, yl, 150.0 if sz > 0 else low), (far, yl, 150.0 if sz > 0 else low)]))
        for x, g in zip(xs, gx):
            out.append(("Interceptor_Drop_%d_R" % x, "ammo", [(g, yl, 150.0), (g, yb, 150.0), (g, yb, low), (g, yl, low)]))
            out.append(("Interceptor_Mount_%d_R" % x, "ammo", [(g, yb, 0), (x, yb, 0)]))
    # top gun: one feed from each of its two magazines, one on each side behind it
    mt, tg = B["Magazine_Top_Gun__1a_L2"], B["Top_Gun_Well"]; zt = sum(F.zr(mt[5])) / 2; yt = (mt[3] + mt[4]) / 2; xb = tg[2] + KINDS["top_ammo"][1] / 2 + 8
    out.append(("Top_Gun_Feed_R", "top_ammo", [(mt[1], yt, zt), (xb, yt, zt), (xb, tg[4] - 45, zt), (tg[2], tg[4] - 45, zt)]))
    # generation 2.7: the rear gun the same way, from its magazine at the back of the citadel, turning in before the back cargo bays, across the transfer bay
    mt, tg = B["Magazine_Rear_Gun__2a_L2"], B["Rear_Gun_Well"]; xb = min(b[1] for b in F.blocks() if b[0].startswith("Cargo_Bay_Back__1")) - KINDS["top_ammo"][1] / 2 - 8
    out.append(("Rear_Gun_Feed_R", "top_ammo", [(mt[2], yt, zt), (xb, yt, zt), (xb, tg[4] - 45, zt), (tg[1], tg[4] - 45, zt)]))
    # front weapons: the special rounds on their own isolated line, from the front magazine on each side, with two crossovers between the sides
    fm, fd = B["Front_Magazine"], B["Front_Weapons_Deck"]
    for i, x in enumerate((fm[1] + 50, fm[2] - 50)):
        for sz in (1, -1): out.append(("Special_Feed_%d_%s_R" % (i + 1, "TB"[sz < 0]), "special", [(x, fm[4], sz * 50.0), (x, fd[3], sz * 50.0)]))
        out.append(("Special_Crossover_%d" % (i + 1), "special", [(x, fm[3], (40.0, -40.0)[i]), (x, -fm[3], (40.0, -40.0)[i])]))
    return out


def gates():
    """Isolation gates on the PDC rings: at every node and at every link to a magazine, on both edges and both flanks. x, y, z."""
    xs = sorted(set([x for _, x, _ in F.nodes() if F.PDC_X[0] < x < F.PDC_X[-1]] + magazine_links()))
    return [(x, sy * p[1], p[2]) for x in xs for sz in (1, -1) for p in (ring_point(x, sz),) for sy in (1, -1)]


def cameras():
    """Every camera: name, kind, side, x, a. Two per station, 40 m apart along the ship; one per telescope."""
    return [("Camera_%s_%d" % (n, i + 1), k, sd, x + d, a) for n, k, sd, x, a in CAMERAS for i, d in enumerate((-20, 20) if k == "wide" else (0,))]


def mirrored():
    """lines() with the twins on the left."""
    out = []
    for n, k, p in lines():
        out.append((n, k, p))
        if n.endswith("_R"): out.append((n[:-2] + "_L", k, [(x, -y, z) for x, y, z in p]))
    return out


def substations():
    """At each node, on L3: name, kind, x0, x1, y0, y1, z0, z1. Mirrored on the left."""
    return [("%s_%s" % (k.title(), n), k, x - SUB["half"], x + SUB["half"], *SUB["y"], *SUB[k]) for n, x, _ in F.nodes() for k in ("power", "hydraulic")]


def converters():
    """The turrets' power converters: name, x0, x1, y0, y1, z0, z1. Mirrored on the left."""
    side = [("Converter_Side_%d" % (i + 1), x - 25, x + 25, w[2] + 2, w[2] + 22, z - 20, z + 20) for i, ((x, z), w) in enumerate(zip(F.TRI["at"], F.wells()))] if F.G28 else []      # generation 2.8: under each turntable
    return [("Converter_" + n, x - h, x + h, y0, y1, -hz, hz) for n, x, h, y0, y1, hz in CONVERTERS] + side


def airlocks():
    """Between a node's shaft and the decks around it, at the floor of each deck it serves, and at the spine. Also at the two ends of the crew
    district, on each of its levels, where it opens onto the workshop avenues. x0, x1, y0, y1, z0, z1; the node ones exist on both sides."""
    out = []
    for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
        ks = dict((q[0], q[2]) for q in F.nodes())[n]; x = (x0 + x1) / 2
        levels = [F.deck_z(k)[0] for k in ks if z0 <= F.deck_z(k)[0] <= z1 - 6] + [Z["rail"]]
        out += [("Airlock_%s_%d" % (n, round(z)), x - 4, x + 4, y1, y1 + 8, z, z + 6) for z in levels]
    t = F.A + F.T; e = F.CREW_X + 22
    out += [("Airlock_District_%s_L%d" % (f, k), t + s * e - 4, t + s * e + 4, -10, 10, F.group_z(k)[0], F.group_z(k)[0] + 6) for f, s in (("Front", -1), ("Back", 1)) for k in (2, 3, 4)]
    return out


def rail():
    """The rail cart: two lines on the floor of the spine, from the front to the crew district and from the crew district to the reactor."""
    N = node_x(); z = Z["rail"]
    return dict(Front=[(RAIL_STOPS[0][1], 0, z), (N["District_Front"], 0, z)], Back=[(N["District_Back"], 0, z), (RAIL_STOPS[-1][1], 0, z)])


# Pressure. The owner decided on 2026-12-20 that every area can be filled or emptied as it is used. Some start with air, others empty.
ZONE_OF = [  # name prefix -> zone, first match wins
    (("Crew_Water", "Air_Reserve", "Water_Belt", "Water_Reserve", "Buffer_Tank", "Fusion_Fuel", "Reactor", "Drive_"), "never"),
    (("Life_Support", "Medical", "CDC", "Quarters", "Engineers_Room", "Engineering_Control", "Captain", "Armory", "Mechanical_Maintenance", "Electrical_Maintenance", "Crew_Commons",
      "Dock_Hall", "Workshop_Stores"), "air"),
]
ZONES = dict(air=("#5cc46b", "with air by default: people live or work there"), empty=("#f0b43c", "empty by default, filled when someone needs to work inside"),
             never=("#9aa3ad", "never filled: tanks, the reactor and the drives"))


def zone(name):
    for pre, z in ZONE_OF:
        if name.startswith(pre): return z
    return "empty"


def volume_by_zone():
    out = {}
    for b in F.blocks(): out[zone(b[0])] = out.get(zone(b[0]), 0) + F.volume(b)
    return out


# ---------------------------------------------------------------- checks
def boxes():
    """Every block as boxes, both sides."""
    return [(b[0], (b[1], b[2], *y, *F.zr(b[5]))) for b in F.blocks() for y in (((b[3], b[4]), (-b[4], -b[3])) if b[3] >= 0 else ((b[3], b[4]),))]


def inside(p, q, m=0.0): return q[0] + m < p[0] < q[1] - m and q[2] + m < p[1] < q[3] - m and q[4] + m < p[2] < q[5] - m


def check():
    """Lines that run through a block or out of the hull, parts of a node that sit in a block, and nodes that fewer than two routes reach."""
    bad = []; BX = boxes(); t = F.stations()
    for n, k, p in mirrored():
        r = KINDS[k][1] / 2
        for a, b in zip(p, p[1:]):
            L = math.dist(a, b); m = max(2, int(L / 8))
            for i in range(1, m):
                q = [a[j] + (b[j] - a[j]) * i / m for j in range(3)]; w, h, c = F.at(t, q[0])
                if min(math.dist(q, p[0]), math.dist(q, p[-1])) < r + 3: continue      # an end touches what it feeds
                if not w or abs(q[1]) + r > w - 10 or abs(q[2]) + r > min(h * (1 - F.PSEUDO), h - c + w - abs(q[1]) - 10): bad.append((n, "out of the hull", [round(v) for v in q])); break
                hit = [nm for nm, bx in BX if inside(q, bx, -r) and not nm.startswith(OPEN)]
                if hit: bad.append((n, "runs into " + hit[0], [round(v) for v in q])); break
    parts = [(n, (x0, x1, y0, y1, z0, z1)) for n, x0, x1, y0, y1, z0, z1 in F.node_shafts()] + [(n, q[2:]) for n, *q in substations()] + [(n, q) for n, *q in airlocks()]
    for n, q in parts:
        for nm, bx in BX:
            if not nm.startswith(OPEN) and all(min(q[2 * i + 1], bx[2 * i + 1]) - max(q[2 * i], bx[2 * i]) > .5 for i in range(3)): bad.append((n, "sits in " + nm))
    for n, *q in converters():                                              # each one inside its turret's block
        home = next(bx for nm, bx in BX if nm == dict(Converter_Main_Turret="Turret_Well", Converter_Front_Gun="Front_Weapons_Deck").get(n, "Side_Gun_Well__" + n[-1]))
        if not all(home[2 * i] <= q[2 * i] and q[2 * i + 1] <= home[2 * i + 1] for i in range(3)): bad.append((n, "sticks out of its turret"))
    skin = [(n, sd, x, h) for n, sd, x0, x1 in F.PASSIVE for x, h in (((x0 + x1) / 2, (x1 - x0) / 2),)] + [(n, sd, x, h) for n, sd, x, a, h in F.DIRECTORS]
    for n, k, sd, x, a in cameras():                                       # a camera slot must not fall on a sensor, a lock director, a PDC, a light or the top gun's opening
        if sd == "top" and any(min(p[0] for p in q[1]) - h_ < x < max(p[0] for p in q[1]) + h_ and abs(a) < max(abs(p[1]) for p in q[1]) + h_ for g in F.GUNS for q in F.top_gun_cut(g) for h_ in (CAMERA_SIZE[k] + 15,)): bad.append((n, "on a big gun's opening"))
        h = CAMERA_SIZE[k]; same = lambda f: f == sd or f == "edge" and len(sd) == 2 or f == "flank" and sd in ("right", "left")
        if any(same(f) and abs(x - xc) < hc + h + 15 for _, f, xc, hc in skin): bad.append((n, "on a sensor"))
        if len(sd) == 2 and any(abs(x - xp) < max(map(abs, F.PDC["x"])) + h + 15 for xp in F.PDC_X): bad.append((n, "on a PDC"))      # the whole well, which is longer than wide
        if any(f == sd and abs(x - xl) < h + 25 for _, f, xl, _ in F.lights()): bad.append((n, "on a light"))
    R = routes()
    for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
        reach = [r for r, p in R.items() if any(min(a[0], b[0]) - 8 <= x0 and x1 <= max(a[0], b[0]) + 8 and z0 <= a[2] <= z1 for a, b in zip(p, p[1:]) if abs(a[2] - b[2]) < 1)]
        if len(reach) < 2: bad.append((n, "reached only by", reach))
    return bad


def report():
    """Numbers for the documents."""
    N = node_x(); out = {}; LS = mirrored()
    out["lines_km"] = {k: round(sum(math.dist(a, b) for n, kk, p in LS if kk == k for a, b in zip(p, p[1:])) / 1000, 1) for k in KINDS}
    out["rail_km"] = {n: round(math.dist(*p) / 1000, 2) for n, p in rail().items()}
    out["rail_min"] = {n: round(math.dist(*p) / RAIL_SPEED / 60, 1) for n, p in rail().items()}
    climb = lambda m: round(m / CLIMB / 60, 1)
    out["climb_min"] = dict(one_deck=climb(F.DECK), crew_floors=climb(F.floor_z(12) - F.floor_z(0)), dock_to_commons=climb(F.room_z("Crew_Commons", 4)[0] - F.deck_z(5)[0]),
                            l1_to_l5=climb(F.deck_z(1)[0] - F.deck_z(5)[0]))
    out["zones_km3"] = {z: round(v / 1e9, 3) for z, v in volume_by_zone().items()}
    out["lift_min"] = dict(l1_to_l5=round((F.deck_z(1)[0] - F.deck_z(5)[0]) / LIFT_SPEED / 60, 1), dock_to_commons=round((F.room_z("Crew_Commons", 4)[0] - F.deck_z(5)[0]) / LIFT_SPEED / 60, 1))
    B = {b[0]: b for b in F.blocks()}
    out["tanks_Mm3"] = {n: round(F.volume(B[n]) / 1e6, 2) for n in B if n.startswith(("Crew_Water", "Air_Reserve", "Fusion_Fuel"))}
    out["ammo"] = dict(pdcs_on_rings=4 * len(F.PDC_X), sources_per_ring=len(magazine_links()) // 2 + 1, gates=len(gates()), crossovers=sum(1 for n, *_ in LS if "Crossover" in n), buffers=BUFFER_S)
    out["cameras"] = dict(stations=len(CAMERAS), cameras=len(cameras()))
    return out


if __name__ == "__main__":
    import json
    print("lines:", check() or "clear: inside the hull, through no block; every node reached by two routes or more")
    print(json.dumps(report(), indent=None))
