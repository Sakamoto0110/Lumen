"""Sheets 5 to 7 of the Titan blueprints, generation 2.7: the lines, nodes and rail; and the crew floors, stairs and pressure zones.
draw_blueprints.py runs this file at its end, so it uses that file's helpers (Svg, outline, legend, the blocks B and so on). Not meant to run alone.
"""
KIND = NET.KINDS; SHOW = 3.5          # in the plans, the lines of a bundle are drawn this many times farther apart than they are
CONTEXT = ("Power_Distribution", "Battery_Bank", "Cooling_Plant", "Hydraulic_Plant", "Local_Power", "Turret_Cooling", "Fusion_Fuel", "Reactor", "Thruster_Plant", "Buffer_Tank",
           "Water_Belt", "Life_Support", "Air_Reserve", "Crew_Water", "Drive_", "Dock_Hall", "Front_Capacitors", "Front_Cooling", "Top_Gun_Capacitors", "Rear_Gun_Capacitors", "Turret_Well", "Top_Gun_Well", "Rear_Gun_Well", "Front_Weapons_Deck")
NODE_DECKS = {n: ks for n, _, ks in F.nodes()}


def drawn_lines():
    """Every line, with the bundles spread out for the drawing: name, kind, points."""
    out = []
    for r, pts in NET.routes().items():
        k = NET.BUNDLE[r]; out += [("Route_%s_%s" % (r, kind), kind, NET.offset(pts, (i - (len(k) - 1) / 2) * NET.SPACING * SHOW)) for i, kind in enumerate(k)]
    for sz in (1, -1):
        for sy in (1, -1):
            k = NET.BUNDLE["E"]; out += [("Edge", kind, NET.offset(NET.edge(sz, sy), (i - (len(k) - 1) / 2) * NET.SPACING * SHOW)) for i, kind in enumerate(k)]
            for n, p in NET.edge_branches(sz, sy): out += [(n, kind, NET.offset(p, (i - (len(k) - 1) / 2) * NET.SPACING * SHOW)) for i, kind in enumerate(k)]
    return out + [(n, k, p) for n, k, p in NET.mirrored() if not n.startswith(("Route_", "Edge_"))]


def runs(p, keep):
    """The parts of a polyline that lie flat in one layer, as lists of points."""
    out, cur = [], []
    for a, b in zip(p, p[1:]):
        L = math.dist(a, b) or 1
        if abs(a[2] - b[2]) / L < .5 and keep((a[2] + b[2]) / 2):
            if not cur: cur = [a]
            cur.append(b)
        elif cur: out.append(cur); cur = []
    return out + ([cur] if cur else [])


def stroke(kind, w=2.2): return 'fill="none" stroke="%s" stroke-width="%.1f" stroke-linejoin="round"' % (KIND[kind][0], w)


def line_legend(s, x, y):
    for kind, (c, size, t) in KIND.items():
        s.add('<line x1="%d" y1="%d" x2="%d" y2="%d" %s/>' % (x, y - 4, x + 24, y - 4, stroke(kind, 3.2))); s.text(x + 31, y, t, 12, "start"); x += 58 + 6.6 * len(t)
    return x


# ================================================================ 5: lines, nodes and the rail
K5 = .215; X = lambda x: 165 + (x + 5000) * K5
s = Svg(2400, 2100, "Titan class, generation " + GEN + ": lines and nodes")
s.text(20, 32, "Titan class, generation " + GEN + ": lines, nodes and the rail", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"')
s.text(20, 70, "Front on the left, right flank at the top. Three routes, far apart in height, so that one shot from the side cuts one at most. In these plans the lines of a bundle are drawn %g times farther apart than they are." % SHOW, 12, "start", 'class="note"')
LAYERS = (("HIGH", "Route A: on L2 outside the citadel, on L1 inside it. The edge feeders run along the two upper slanted edges.", lambda z: z > 40, 150.0),
          ("MIDDLE", "Route C: in the spine on L3 and in the service floor of the crew district. The rail runs on the floor of the spine.", lambda z: -40 <= z <= 40, 0.0),
          ("LOW", "Route B: on L4 outside the citadel, on L5 inside it. The edge feeders run along the two lower slanted edges.", lambda z: z < -40, -150.0))
DL = drawn_lines()
for j, (title, sub, keep, zm) in enumerate(LAYERS):
    cy = 330 + j * 470; Y = lambda y: cy - y * K5
    full = outline(); s.poly([(X(x), Y(w)) for x, w in full] + [(X(x), Y(-w)) for x, w in reversed(full)], "hull")
    for b in B:
        z0, z1 = F.zr(b[5])
        if not b[0].startswith(CONTEXT) or not (keep(z0) or keep(z1) or z0 < -40 < 40 < z1 and keep(0)): continue
        for sg in ((1, -1) if b[3] >= 0 else (1,)): s.rect(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), CLS[b[7]], 'opacity=".45"')
    for n, k, p in DL:
        for r in runs(p, keep): s.pline([(X(x), Y(y)) for x, y, _ in r], "", stroke(k))
    for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
        for sg in (1, -1): s.rect(X(x0) - 1.5, Y(sg * y0) - 1.5, X(x1) + 1.5, Y(sg * y1) + 1.5, "node")
    if title == "MIDDLE":
        for n, kind, x0, x1, y0, y1, z0, z1 in NET.substations():
            for sg in (1, -1): s.rect(X(x0), Y(sg * (y1 + 4)), X(x1), Y(sg * (y1 + 4 + 14 * (1 if kind == "power" else 2))), "", 'fill="%s" stroke="#333" stroke-width=".6"' % KIND[kind][0])
        for n, x0, x1, y0, y1, z0, z1 in NET.converters():                 # the turrets' power converters
            for sg in (1, -1): s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), "", 'fill="%s" stroke="#5a1414" stroke-width="1.6"' % KIND["power"][0]); s.text(X((x0 + x1) / 2), Y(sg * (y1 + 45)) + 4, "converter", 10.5, "middle", 'fill="#5a1414" font-weight="600"')
        for n, p in NET.rail().items(): s.pline([(X(x), Y(-9)) for x, _, _ in p], "", 'fill="none" stroke="#3a3f47" stroke-width="3.2" stroke-dasharray="10 4"')
        for i, (n, x) in enumerate(NET.RAIL_STOPS):
            s.add('<circle cx="%.1f" cy="%.1f" r="5" fill="#fff" stroke="#3a3f47" stroke-width="2"/>' % (X(x), Y(-9))); s.text(X(x), Y(-9) + (24 if i % 2 else -14), n.replace("_", " ").lower(), 10.5, "middle", 'fill="#3a3f47"')
    if title == "HIGH":
        for n_, t_ in (("Top_Gun_Capacitors", "top gun capacitors"), ("Rear_Gun_Capacitors", "rear gun capacitors")):
            q = next(b for b in B if b[0] == n_)
            for sg in (1, -1): s.text(X((q[1] + q[2]) / 2), Y(sg * (q[3] + q[4]) / 2) + 4, t_, 10.5, "middle", 'fill="#5a1414" font-weight="600"')
    s.text(20, cy - 196, title, 22, "start", 'font-weight="700" style="fill:#444"'); s.text(110, cy - 198, sub, 12.5, "start", 'class="lbl"')
    if j < 2: s.add('<line x1="20" y1="%.1f" x2="2380" y2="%.1f" stroke="#ddd"/>' % (cy + 225, cy + 225))
# side view: the routes in height, the nodes, the rail
zc = 1700; Z = lambda z: zc - z * K5 * 1.6
s.text(20, zc - 150, "From the left flank, heights drawn 1.6 times larger", 13, "start", 'class="lbl"'); s.text(20, zc - 133, "The routes cross from deck to deck only inside the nodes. Grey bands: the bundles of routes A, B and C.", 12, "start", 'class="note"')
hp = [(x, h) for x, w, h, c in ST]; s.poly([(X(x), Z(h)) for x, h in hp] + [(X(x), Z(-h)) for x, h in reversed(hp)], "hull")
for k in (.5, 1.5):
    for sg in (1, -1): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" class="grid"/>' % (X(-4600), Z(sg * k * DK), X(4500), Z(sg * k * DK)))
for b in B:
    if b[0].startswith(CONTEXT) and b[3] < 120: z0, z1 = F.zr(b[5]); s.rect(X(b[1]), Z(z0), X(b[2]), Z(z1), CLS[b[7]], 'opacity=".4"')
for n, x0, x1, y0, y1, z0, z1 in F.node_shafts(): s.rect(X(x0) - 1.5, Z(z0), X(x1) + 1.5, Z(z1), "node")
for r, p in NET.routes().items():
    s.pline([(X(x), Z(z)) for x, _, z in p], "", 'fill="none" stroke="#8a8f96" stroke-width="7" stroke-linejoin="round" opacity=".55"'); s.text(X(p[0][0]) - 10, Z(p[0][2]) + 4, r, 13, "end", 'font-weight="700"')
for n, k, p in NET.mirrored():
    if not n.startswith("Route_") and not n.endswith("_L"): s.pline([(X(x), Z(z)) for x, _, z in p], "", stroke(k, 1.8))
for n, p in NET.rail().items(): s.pline([(X(x), Z(NET.Z["rail"])) for x, _, _ in p], "", 'fill="none" stroke="#3a3f47" stroke-width="2.4" stroke-dasharray="10 4"')
s.text(X(-4560), Z(0) + 4, "◀ FRONT", 12, "end", 'class="lbl"')
# legend and numbers
y = zc + 235; x = line_legend(s, 20, y)
s.rect(x, y - 10, x + 18, y + 2, "node"); s.text(x + 25, y, "node: lift, stairs and risers", 12, "start"); x += 215
s.add('<line x1="%d" y1="%d" x2="%d" y2="%d" stroke="#3a3f47" stroke-width="3" stroke-dasharray="10 4"/>' % (x, y - 4, x + 24, y - 4)); s.text(x + 31, y, "rail", 12, "start")
R5 = NET.report()
rows = ["Lines: " + ", ".join(("%s %.0f km" if v >= 1 else "%s %.1f km") % (KIND[k][2], v) for k, v in R5["lines_km"].items()) + ", both sides together.",
        "Every node has a local power distributor (yellow, above the spine) and a hydraulic station (orange, below it), fed by at least two routes. If the mains are cut, they keep their area running for a while.",
        "Top gun capacitors, one bank on each side of its well on L1: charged from route A and from battery bank A, they hold one shot with the whole ship shut down. The rear gun's are charged from route A on both sides. Converters: a main turret draws from both main distributors and the local power, a front gun from routes A and B.",
        "Rail: %.1f km from the front to the crew district, about %.0f minutes at %.0f km/h; %.1f km from the crew district to the reactor, about %.0f minute. It carries people and parts. Across the crew district people walk." % (R5["rail_km"]["Front"], R5["rail_min"]["Front"], NET.RAIL_SPEED * 3.6, R5["rail_km"]["Back"], R5["rail_min"]["Back"]),
        "Thrusters: each one is a small drive since 2026-12-23. Drawn here, only their reaction mass, along routes A and B. Their fusion fuel lines are still to draw."]
for i, t in enumerate(rows): s.text(20, y + 37 + 24 * i, t, 12, "start", 'class="note"' if i < 4 else 'font-weight="600" style="fill:#a33"')
scale_bar(s, 1700, 40, K5)
s.save("titan-networks.svg")

# ================================================================ 6: access and pressure
s = Svg(2400, 3020, "Titan class, generation " + GEN + ": access and pressure")
s.text(20, 32, "Titan class, generation " + GEN + ": crew floors, stairs and pressure", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"')
s.text(20, 70, "Every lift has zigzag stairs beside it, for when the power fails. People ride the rail along the spine. The interior will probably be shrunk for gameplay.", 12, "start", 'class="note"')
KA = 2.0; U = lambda u: 300 + (u + 500) * KA; V = lambda z: 330 - z * KA; CUT = 30
s.text(20, 104, "The crew district from the left flank, cut %d m to the right of the centre line" % CUT, 13, "start", 'class="lbl"')
s.text(20, 121, "%d floors of %g m, %g m in all, in the middle of L3. Dashed: beyond the cut. Grey: service floors, where route C and the lines run." % (12, F.FLOOR, 12 * F.FLOOR), 12, "start", 'class="note"')
for z, t in ((75, "L3 ceiling"), (-75, "L3 floor")): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#999" stroke-dasharray="8 4"/>' % (U(-500), V(z), U(500), V(z))); s.text(U(500) + 8, V(z) + 4, t, 11, "start", 'class="note"')
for f in (3, 8): s.rect(U(-472), V(F.floor_z(f)), U(472), V(F.floor_z(f + 1)), "", 'fill="#ececec"')
for i in range(13): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#ddd"/>' % (U(-472), V(F.floor_z(i)), U(472), V(F.floor_z(i))))
for b in B:
    if b[0].startswith(("Crew_Water", "Air_Reserve")): z0, z1 = F.zr(b[5]); s.rect(U(b[1] - XT), V(z1), U(b[2] - XT), V(z0), "lair" if "Air" in b[0] else "buf"); s.label(U(b[1] - XT), V(z1), U(b[2] - XT), V(z0), NAME[b[0]] + (["shield and reserve"] if "Upper" in b[0] else []), 12, 7)
for n, t, d, u0, u1, a, b, _, c in F.ROOMS:
    if a <= CUT <= b:
        z0, z1 = F.room_z(n, d); s.rect(U(u0), V(z1), U(u1), V(z0), CLS[c])
        if not s.label(U(u0), V(z1), U(u1), V(z0), [t.replace("★ ", "")], 12, 6.5, True): s.text((U(u0) + U(u1)) / 2, V(z1) - 4, t, 11, "middle", 'font-weight="600"')
for kind, u0, u1, a, b, z0, z1 in F.cdc_inside():                          # generation 2.6: the CDC's rings where the cut crosses them
    if a <= CUT <= b: s.rect(U(u0), V(z1), U(u1), V(z0), "stair" if kind == "step" else "path")
for kind, u0, u1, a, b, z0, z1 in F.captain_wall():                         # generation 2.6: the wall between the CDC and the captain, with its window
    if a <= CUT <= b: s.rect(U(u0), V(z1), U(u1), V(z0), "glass" if kind == "glass" else "", "" if kind == "glass" else 'fill="#5c4a00"')


def zigzag(a, b, z0, z1, colour):
    """Zigzag stairs inside a core, one flight per floor."""
    n = max(1, int(round((z1 - z0) / F.FLOOR))); s.pline([(U(a if i % 2 == 0 else b), V(z0 + (z1 - z0) * i / n)) for i in range(n + 1)], "", 'fill="none" stroke="%s" stroke-width="1.4"' % colour)


for u0, u1, a, b in F.CREW_CORES:
    if a > 0: s.rect(U(u0), V(F.floor_z(12)), U(u0 + F.LIFT), V(F.floor_z(0)), "ghost", 'style="stroke:#3f6fb5;stroke-width:1.6"'); s.rect(U(u0 + F.LIFT), V(F.floor_z(12)), U(u1), V(F.floor_z(0)), "ghost", 'style="stroke:#8a6d00;stroke-width:1.6"'); zigzag(u0 + F.LIFT + 1, u1 - 1, F.floor_z(0), F.floor_z(12), "#8a6d00")
u0, u1 = DOCK["core"]; zc_ = F.room_z("Crew_Commons", 4)[0]; s.rect(U(u0), V(zc_), U(u0 + 10), V(-95), "ghost", 'style="stroke:#3f6fb5;stroke-width:1.6"'); s.rect(U(u0 + 10), V(zc_), U(u1), V(-95), "ghost", 'style="stroke:#4a3fb5;stroke-width:1.6"'); zigzag(u0 + 11, u1 - 1, -95, zc_, "#4a3fb5")
s.text(U(u1) + 8, V(-88), "lift and zigzag stairs from the dock hall, %.0f m below the commons: about %.0f minute by lift, %.0f by the stairs" % (zc_ - F.deck_z(5)[0], max(1, R5["lift_min"]["dock_to_commons"]), R5["climb_min"]["dock_to_commons"]), 11.5, "start", 'style="fill:#4a3fb5"')
for kind, dz in (("power", 1.5), ("air", -1.5)): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" %s/>' % (U(-486), V(NET.Z["C"] + dz), U(486), V(NET.Z["C"] + dz), stroke(kind, 2)))
for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
    if n.startswith("District"): s.rect(U(x0 - XT), V(95), U(x0 + F.LIFT - XT), V(-95), "lift"); s.rect(U(x0 + F.LIFT - XT), V(95), U(x1 - XT), V(-95), "node"); s.text(U((x0 + x1) / 2 - XT), V(-95) + 16, "node: lift and stairs", 11, "middle", 'fill="#34404f" font-weight="600"')
for n, x0, x1, y0, y1, z0, z1 in NET.airlocks():
    if n.startswith("Airlock_District") and -95 < z0 < 95: s.rect(U(x0 - XT) - 3, V(z0 + 6) - 3, U(x1 - XT) + 3, V(z0) + 3, "", 'fill="#fff" stroke="#0a5c1c" stroke-width="1.6"')
for sg in (1, -1): s.add('<line x1="%.1f" y1="%.1f" x2="%.1f" y2="%.1f" stroke="#3a3f47" stroke-width="3" stroke-dasharray="10 4"/>' % (U(sg * 486), V(NET.Z["rail"]), U(sg * 560), V(NET.Z["rail"])))
s.text(U(-560), V(NET.Z["rail"]) + 18, "◀ rail to the front", 11.5, "start", 'fill="#3a3f47"'); s.text(2390, V(NET.Z["rail"]) + 18, "rail to the reactor ▶", 11.5, "end", 'fill="#3a3f47"')
for k, t in ((2, "upper level"), (3, "middle level"), (4, "lower level")): z0, z1 = F.group_z(k); s.text(20, V((z0 + z1) / 2) + 4, t, 11.5, "start", 'class="lbl"')
s.text(U(0), V(-95) + 22, "White squares: airlocks into the nodes and out to the workshop avenues. Brown: stairs. Blue: the captain's window over the bridge, one floor up; its door opens onto the bridge's second-floor ring, the CDC.", 11.5, "middle", 'class="note"')

# the pressure zones, deck by deck
K6, R6 = .2, 430; X = lambda x: 165 + (x + 5000) * K6; top6 = 640
s.text(20, top6, "Pressure zones, deck by deck", 13, "start", 'class="lbl"')
s.text(20, top6 + 17, "Every area can be filled with air or emptied as it is used (decided by the owner on 2026-12-20). Colour: how each one starts. White squares: airlocks.", 12, "start", 'class="note"')
ZC6 = {k: v[0] for k, v in NET.ZONES.items()}
for i in range(5):
    cy = top6 + 70 + i * R6 + R6 / 2 - 20; Y = lambda y: cy - y * K6; e0, e1 = edges(i); zin = min(abs(e0), abs(e1)) if i != 2 else 0
    xs = [x for x in range(-5000, 4501, 10) if at(x)[1] * IN > zin + (.4 * DK if i != 2 else 0)]; a, b_ = xs[0], xs[-1]
    full = outline(); s.poly([(X(x), Y(w)) for x, w in full] + [(X(x), Y(-w)) for x, w in reversed(full)], "ghost")
    zm = (e0 + e1) / 2 if i in (1, 2, 3) else math.copysign(DK * 1.8, e0 + e1); o = outline(zm, a, b_); s.poly([(X(x), Y(w)) for x, w in o] + [(X(x), Y(-w)) for x, w in reversed(o)], "hull")
    for n, ks, x0, x1, y0, y1 in F.aisles():
        if i + 1 in ks:
            for sg in ((1, -1) if y0 >= 0 else (1,)): s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), "", 'fill="%s" fill-opacity=".3"' % ZC6["empty"])
    for b in B:
        n, x0, x1, y0, y1 = b[:5]; z0, z1 = F.zr(b[5]); q = min(z1, e1) - max(z0, e0)
        if q < .2 * DK and not (i == 2 and n in CREW and ROOMK[n] == 3): continue
        for sg in ((1, -1) if y0 >= 0 else (1,)): s.rect(X(x0), Y(sg * y0), X(x1), Y(sg * y1), "", 'fill="%s" fill-opacity=".7" stroke="#555" stroke-width=".6"' % ZC6[NET.zone(n)])
    if i == 2:
        for n, d, u0, u1, a_, b2 in F.streets():
            if d == 3: s.rect(X(XT + u0), Y(a_), X(XT + u1), Y(b2), "", 'fill="%s" fill-opacity=".7"' % ZC6["air"])
        for x0, x1 in ((-4450, F.A - 1230), (F.A + 1230, F.SPINE_END)): s.rect(X(x0), Y(15), X(x1), Y(-15), "", 'fill="%s" stroke="#0a5c1c" stroke-width=".8"' % ZC6["air"])
        for n, x in NET.RAIL_STOPS: s.add('<circle cx="%.1f" cy="%.1f" r="4" fill="#3a3f47"/>' % (X(x), Y(0)))
    if i in (0, 4): s.rect(X(F.A - 1245), Y(15), X(F.A + 1245), Y(-15), "", 'fill="%s" fill-opacity=".7" stroke="#555" stroke-width=".6"' % ZC6["empty"])
    for n, x0, x1, y0, y1, z0, z1 in F.node_shafts():
        if i + 1 in NODE_DECKS[n]:
            for sg in (1, -1): s.rect(X(x0) - 1.5, Y(sg * y0) - 1.5, X(x1) + 1.5, Y(sg * y1) + 1.5, "", 'fill="%s" stroke="#0a5c1c" stroke-width="1.2"' % ZC6["air"]); s.rect(X(x0) - 1, Y(sg * (y1 + 9)), X(x1) + 1, Y(sg * (y1 + 2)), "", 'fill="#fff" stroke="#0a5c1c" stroke-width="1"')
    s.text(20, cy - 158, "L%d" % (i + 1), 24, "start", 'font-weight="700" style="fill:#444"')
    if i < 4: s.add('<line x1="20" y1="%.1f" x2="2380" y2="%.1f" stroke="#ddd"/>' % (cy + R6 / 2, cy + R6 / 2))
y = top6 + 70 + 5 * R6 + 10; x = 20
for k, (c, t) in NET.ZONES.items(): s.rect(x, y - 10, x + 18, y + 2, "", 'fill="%s" fill-opacity=".7" stroke="#555"' % c); s.text(x + 26, y, t, 12, "start"); x += 60 + 6.4 * len(t)
s.rect(x, y - 10, x + 18, y + 2, "", 'fill="#fff" stroke="#0a5c1c"'); s.text(x + 26, y, "airlock", 12, "start")
zk = R5["zones_km3"]; cm = R5["climb_min"]
for i, t in enumerate(("Volume of the blocks: %.2f km3 with air by default, %.2f km3 empty until needed, %.2f km3 never filled. The galleries between cells are empty by default too." % (zk.get("air", 0), zk.get("empty", 0), zk.get("never", 0)),
                       "The liquid air over the crew fills about %.1f km3 once. Emptying an area pumps its air back into the tanks." % (F.volume(next(b for b in B if b[0] == "Air_Reserve")) * 0.87 / 0.0012 / 1e9),      # liquid air 0.87 t/m3, air at one atmosphere 1.2 kg/m3
                       "By lift at %g m/s, L1 to L5 takes about %.0f minutes. If the power fails, climbing the zigzag stairs at a steady %.1f m/s: the crew floors %.0f minutes, one deck %.0f, L1 to L5 %.0f, the dock hall to the commons %.0f." % (NET.LIFT_SPEED, R5["lift_min"]["l1_to_l5"], NET.CLIMB, cm["crew_floors"], cm["one_deck"], cm["l1_to_l5"], cm["dock_to_commons"]))):
    s.text(20, y + 30 + 22 * i, t, 12, "start", 'class="note"')
scale_bar(s, 1700, 40, K6)
s.save("titan-access.svg")

# ================================================================ 7: ammunition, the priority of generation 2.6
AM = {k: KIND[k] for k in NET.AMMO}; WIDTH = dict(ammo=2.2, main_ammo=6.0, top_ammo=9.0, special=2.6, side_ammo=3.6)
MAGS = ("Magazine_", "PDC_Magazine", "Rear_Ammo", "Front_Magazine")
WEAP = ("Turret_Well", "Top_Gun_Well", "Rear_Gun_Well", "Front_Weapons_Deck", "Side_Gun_Well")
K7 = .215; X = lambda x: 165 + (x + 5000) * K7
s = Svg(2400, 2340, "Titan class, generation " + GEN + ": ammunition feed")
s.text(20, 32, "Titan class, generation " + GEN + ": ammunition feed", 17, "start", 'class="h"'); s.text(20, 52, STAMP, 12, "start", 'class="note"')
s.text(20, 70, "Built like an aircraft's systems: every weapon draws from two sources along two paths far apart in height, the flanks feed each other through crossovers, isolation gates cut a damaged stretch off, and every weapon keeps a ready buffer.", 12, "start", 'class="note"')
LS7 = [(n, k, p) for n, k, p in NET.mirrored() if k in NET.AMMO]
for j, (title, sub, keep) in enumerate((("UPPER HALF", "Above the middle of the ship: the upper edges, the upper feeds, the top gun and the front special rounds.", lambda z: z >= 0),
                                        ("LOWER HALF", "Below it: the lower edges, the lower feeds, the crossovers under the hangars and the main crossover under the crew district.", lambda z: z < 0))):
    cy = 330 + j * 470; Y = lambda y: cy - y * K7
    full = outline(); s.poly([(X(x), Y(w)) for x, w in full] + [(X(x), Y(-w)) for x, w in reversed(full)], "hull")
    for b in B:
        z0, z1 = F.zr(b[5])
        if b[0].startswith(MAGS + WEAP) and (keep(z0) or keep(z1)):
            for sg in ((1, -1) if b[3] >= 0 else (1,)): s.rect(X(b[1]), Y(sg * b[3]), X(b[2]), Y(sg * b[4]), CLS[b[7]], 'opacity="%s"' % (".85" if b[0].startswith(MAGS) else ".35"))
    for n, k, p in LS7:
        for r in runs(p, keep): s.pline([(X(x), Y(y)) for x, y, _ in r], "", stroke(k, WIDTH[k]))
    for x, y, z in NET.gates():
        if keep(z): s.rect(X(x) - 3.5, Y(y) - 3.5, X(x) + 3.5, Y(y) + 3.5, "", 'fill="#fff" stroke="#222" stroke-width="1.2"')
    for sg in (1, -1):
        for x in F.PDC_X: w_, h_, c_ = at(x); s.add('<rect x="-4" y="-4" width="8" height="8" class="pdc" transform="translate(%.1f,%.1f) rotate(45)"/>' % (X(x), Y(sg * (w_ - c_ / 2))))
        for d in F.INTERCEPTORS: s.add('<circle cx="%.1f" cy="%.1f" r="6" class="icp"/>' % (X(XT + d), Y(sg * (at(XT + d)[0] + 8))))
    s.text(20, cy - 196, title, 20, "start", 'font-weight="700" style="fill:#444"'); s.text(170, cy - 198, sub, 12.5, "start", 'class="lbl"')
s.add('<line x1="20" y1="%.1f" x2="2380" y2="%.1f" stroke="#ddd"/>' % (555, 555))
for x, y, t in ((-1120, 690, "PDC magazine"), (2520, 690, "PDC magazine"), (3240, 640, "rear magazine"), (480, 560, "main magazine"), (1650, 560, "main magazine"), (-350, 430, "top gun magazine"), (1790, 430, "rear gun magazine"), (-3030, 240, "front magazine")):
    s.text(X(x), 330 - (y + 40) * K7, t, 10.5, "middle", 'style="fill:#7a3d0c;font-weight:600"')

# the synoptic, as on an aircraft's systems page: the same ship, flattened, one flank above the other
top7 = 1060; yc = top7 + 470; S = lambda f, d: yc - f * d       # f = 1 right flank, -1 left flank
s.text(20, top7, "Synoptic: who feeds whom", 13, "start", 'class="lbl"')
s.text(20, top7 + 17, "Front on the left. Right flank above the middle line, left flank below it. Each flank has its PDC ring: the upper and the lower edge, joined at the front and closed at the back through the rear magazine.", 12, "start", 'class="note"')
box = lambda x0, x1, y0, y1, t, c="ammo": (s.rect(X(x0), y0, X(x1), y1, c), s.label(X(x0), y0, X(x1), y1, t, 11, 6, True))
line = lambda p, k, w=None, extra="": s.pline(p, "", stroke(k, w or max(2.2, WIDTH[k] * .7)) + extra)
links = NET.magazine_links(); RA = next(b for b in B if b[0] == "Rear_Ammo")
for f in (1, -1):
    up, lo = S(f, 400), S(f, 330)                                          # the upper edge outside, the lower edge inside
    line([(X(F.PDC_X[-1]), up), (X(F.PDC_X[0]), up), (X(F.PDC_X[0]), lo), (X(F.PDC_X[-1]), lo)], "ammo", 3)
    box(RA[1], RA[2], min(up, lo) - 8, max(up, lo) + 8, ["REAR MAGAZINE"])
    for x in F.PDC_X:
        for yy, d in ((up, 1), (lo, -1)): s.add('<rect x="-4" y="-4" width="8" height="8" class="pdc" transform="translate(%.1f,%.1f) rotate(45)"/>' % (X(x), yy - f * d * 12))
    for fam, xs in (("FRONT", links[:2]), ("BACK", links[2:])):
        x0 = min(b[1] for b in B if b[0].startswith("PDC_Magazine_" + fam.title())); x1 = max(b[2] for b in B if b[0].startswith("PDC_Magazine_" + fam.title()))
        box(x0, x1, (up + lo) / 2 - 14, (up + lo) / 2 + 14, ["PDC MAGAZINE, " + fam])
        for x in xs: line([(X(x), up), (X(x), lo)], "ammo", 3)
    for x in sorted(set(q[0] for q in NET.gates())):
        for yy in (up, lo): s.rect(X(x) - 3, yy - 6, X(x) + 3, yy + 6, "", 'fill="#fff" stroke="#222" stroke-width="1.2"')
    # main turret, its two magazines, the upper and lower feeds, and the interceptors
    tw = next(b for b in B if b[0] == "Turret_Well"); mf = next(b for b in B if b[0] == "Magazine_Front__4a_L2"); mb = next(b for b in B if b[0] == "Magazine_Back__1a_L2")
    yt = S(f, 200); box(tw[1], tw[2], yt - 26, yt + 26, ["MAIN TURRET", "turntable buffer"], "wep")
    box(mf[1], mf[2], yt - 20, yt + 20, ["MAIN MAGAZINE"]); box(mb[1], mb[2], yt - 20, yt + 20, ["MAIN MAGAZINE"])
    s.text(X(mf[1]) - 6, yt + 4, "main magazine", 10.5, "end", 'style="fill:#7a3d0c;font-weight:600"'); s.text(X(mb[2]) + 6, yt + 4, "main magazine", 10.5, "start", 'style="fill:#7a3d0c;font-weight:600"')
    for dz in (-9, 9): line([(X(mf[2]), yt + dz), (X(tw[1]), yt + dz)], "main_ammo", 5); line([(X(tw[2]), yt + dz), (X(mb[1]), yt + dz)], "main_ammo", 5)
    yi = S(f, 262)
    for d in F.INTERCEPTORS: x = XT + d; s.add('<circle cx="%.1f" cy="%.1f" r="7" class="icp"/>' % (X(x), yi)); line([(X(x), yi + f * 7), (X(x), yt - f * 26 if abs(d) < 600 else yt - f * 20)], "ammo", 2.2)
    # top gun magazine, front magazine and front gun
    mt = next(b for b in B if b[0] == "Magazine_Top_Gun__1a_L2"); ytg = S(f, 75); box(mt[1], mt[2], ytg - 16, ytg + 16, ["TOP GUN MAGAZINE"]); s.text(X(mt[2]) + 6, ytg + 4, "top gun magazine", 10.5, "start", 'style="fill:#7a3d0c;font-weight:600"'); line([(X(mt[1]), ytg), (X(-650), ytg), (X(-650), S(f, 22)), (X(F.TOP_GUN["x"] + 120), S(f, 22))], "top_ammo", 6)
    mr = next(b for b in B if b[0] == "Magazine_Rear_Gun__2a_L2"); box(mr[1], mr[2], ytg - 16, ytg + 16, ["REAR GUN MAGAZINE"]); s.text(X(mr[1]) - 6, ytg + 4, "rear gun magazine", 10.5, "end", 'style="fill:#7a3d0c;font-weight:600"'); line([(X(mr[2]), ytg), (X(2100), ytg), (X(2100), S(f, 22)), (X(F.REAR_GUN["x"] - 120), S(f, 22))], "top_ammo", 6)      # generation 2.7
    fm = next(b for b in B if b[0] == "Front_Magazine"); yf = S(f, 120); box(fm[1], fm[2], yf - 16, yf + 16, ["FRONT MAGAZINE"]); s.text(X(fm[1]) - 6, yf + 4, "front magazine", 10.5, "end", 'style="fill:#7a3d0c;font-weight:600"')
    yg = S(f, 250); box(-2900, -2650, yg - 18, yg + 18, ["FRONT GUN"], "wep")
    for x in (fm[1] + 50, fm[2] - 50): line([(X(x), yf - f * 16), (X(x), yg + f * 18)], "special", 2.6)
    s.text(X(-4560) - 10, (up + lo) / 2 + 4, ("RIGHT" if f > 0 else "LEFT") + " FLANK", 12, "end", 'font-weight="700" style="fill:#444"')
box(F.TOP_GUN["x"] - 150, F.TOP_GUN["x"] + 150, yc - 22, yc + 22, ["TOP GUN, EM", "buffer"], "wep"); box(F.REAR_GUN["x"] - 150, F.REAR_GUN["x"] + 150, yc - 22, yc + 22, ["REAR GUN, EM", "buffer"], "wep")
for n, k, p in NET.mirrored():
    if "Crossover" in n and k == "ammo": x = p[0][0] if n.endswith("Rear") else p[1][0]; line([(X(x), S(1, 330)), (X(x), S(-1, 330))], "ammo", 3, ' stroke-dasharray="9 4"')
line([(X(XT), S(1, 200) + 26), (X(XT), S(-1, 200) - 26)], "main_ammo", 5, ' stroke-dasharray="12 5"'); s.text(X(XT) + 10, yc + 4, "main crossover, under the crew district", 11, "start", 'style="fill:#7a1f12"')
for x in (fm[1] + 50, fm[2] - 50): line([(X(x), S(1, 120) + 16), (X(x), S(-1, 120) - 16)], "special", 2.6, ' stroke-dasharray="7 4"')
s.text(X(-3030), yc + 4, "isolated crossovers", 10.5, "middle", 'style="fill:#e0218a;font-weight:600"')
s.text(X(-1160) + 8, yc - 40, "crossover under the hangars", 10.5, "start", 'style="fill:#c0392b"'); s.text(X(2560) + 8, yc - 40, "crossover under the hangars", 10.5, "start", 'style="fill:#c0392b"'); s.text(X(3530) + 8, yc + 30, "rear crossover", 10.5, "start", 'style="fill:#c0392b"')

# the rules and the numbers
y7 = top7 + 960; x = 20
for k, (c, size, t) in AM.items(): s.add('<line x1="%d" y1="%d" x2="%d" y2="%d" %s/>' % (x, y7 - 4, x + 26, y7 - 4, stroke(k, WIDTH[k] * .7 + 1))); s.text(x + 34, y7, t, 12, "start"); x += 70 + 6.6 * len(t)
s.rect(x, y7 - 9, x + 9, y7, "", 'fill="#fff" stroke="#222"'); s.text(x + 16, y7, "isolation gate", 12, "start"); x += 130
s.add('<rect x="-4" y="-4" width="8" height="8" class="pdc" transform="translate(%d,%d) rotate(45)"/>' % (x + 4, y7 - 4)); s.text(x + 16, y7, "PDC", 12, "start"); x += 60
s.add('<circle cx="%d" cy="%d" r="6" class="icp"/>' % (x + 5, y7 - 4)); s.text(x + 16, y7, "interceptor", 12, "start")
RA7 = NET.report()["ammo"]; bf = RA7["buffers"]
rows = [("Two sources for every weapon.", "Each PDC ring is fed by the front PDC magazine, the back one and the rear magazine: %d sources, at two points each. The main turret by the magazine in front of it and the one behind it. The interceptors by the main turret's feeders and by the magazine on their side. The top gun, and the rear gun of generation 2.7, by one magazine on each side. Each front gun by the front magazine on its side and, through the crossovers, by the other one." % RA7["sources_per_ring"]),
        ("Two paths, far apart in height.", "The upper and the lower edge of each ring, the upper and the lower feeds of the main turret and of the interceptors. One shot from the side cuts one of them."),
        ("Crossovers between the flanks.", "%d in all: under the front and the back hangars, between the rear magazines, under the crew district for the main rounds, and two for the front special rounds. Either flank can feed the other." % RA7["crossovers"]),
        ("Isolation gates.", "%d on the rings, at every node and at every magazine link. A hit closes the gates on both sides of the cut; the PDCs beyond it are fed from the other end of the ring." % RA7["gates"]),
        ("A ready buffer in every weapon.", "Assumed: PDC %d s of fire, interceptor %d s, main turret %d rounds in the turntable, top gun %d rounds, front gun %d round ready, rear deck %d s. The weapon keeps firing while the automated repair looks for another path." % (bf["pdc"], bf["interceptor"], bf["main"], bf["top_gun"], bf["front"], bf["rear"])),
        ("What it does not change.", "No block moved: the lines run in the galleries, in the gaps between cells and under the hangars. Only the lower water tank over the crew floors is 6 m thinner, to make room for the main crossover.")]
if F.G28: rows[-1] = ("The side guns, in generation 2.8.", "Not in the synoptic. Two lines on each flank, one on L2 and one on L4, run from the front main magazine along the corridor between the cells, and join in front of the first cell. So each well has two ways to its rounds.")
for i, (h, t) in enumerate(rows): s.text(20, y7 + 40 + 44 * i, h, 12.5, "start", 'font-weight="600"'); s.text(20, y7 + 58 + 44 * i, t, 12, "start", 'class="note"')
scale_bar(s, 1700, 40, K7)
s.save("titan-ammunition.svg")
