"""Spindle hull for the Titan at 10 km: where the space is, where the weight is, and what that does to the pitch.

Plain Python, no Blender needed:  python fuso_layout.py
Metres and tonnes. Front is -X, the right flank is +Y, up is +Z. Densities are assumptions for comparing layouts.
"""
import json, math

G = 9.81
A = 700.0            # centre of the citadel
T = 285.0            # the turret sits this far behind it, on the centre of mass
THRUST = 0.5 * G * 5.0929e9      # all pitch thrusters together (t m/s2): half the weight, at 1 g, of the ship approved on 2026-12-16
THR = ((-4500, -3900), (3800, 4400))
DRIVES = (-700, -350, 0, 350, 700)     # five drives side by side, at these distances from the centre line
DECK = 154.0         # main deck height. Decks are flat: L3 runs the whole ship, the outer ones end where the hull gets thin
PSEUDO = 0.125       # pseudo deck (armor) at the top and the bottom, as a share of the hull's half height: 55 m at the citadel
COLLAR = dict(x0=4500, x1=5060, w=900, h=232, wall=26, plate=5.0, shield=8.0)     # armored recess around the nozzles; plate and shield: solid steel, m
INTERCEPTORS = (-880, -560, 560, 880)      # four hardpoints beside each main turret, on the middle line of the flank (L3); empty at the start
DIVIDERS = (-525, -175, 175, 525)
CARGO = 0.5          # t/m3 in a full cargo bay
HANGAR = 0.10        # t/m3 in the hangars, with 72 destroyers of 150 kt and the hangar structure itself


def stations(a=A):
    """(x, half width, half height, chine). The spare room goes into the width: the flank view stays thin."""
    return [(-5000, 180, 60, 25), (-4400, 420, 130, 48), (-3000, 740, 215, 72), (-1900, 840, 280, 90), (a - 1300, 920, 440, 130), (a + 1300, 920, 440, 130),
            (3000, 800, 260, 82), (3500, 890, 240, 80), (4500, 890, 225, 80)]


def blocks(a=A):
    """name, x0, x1, y0, y1, z half height or (z0, z1), density, colour, role. y0 >= 0 blocks are mirrored on the left."""
    t = a + T; two = DECK / 2 + DECK - 2; one = DECK / 2 - 2          # half heights of L2-L4 and of L3 alone, with a small gap
    l1, l5 = (DECK * 1.5 + 14, DECK * 2.5 - 20), (20 - DECK * 2.5, -DECK * 1.5 - 14)
    up, low = (DECK / 2 + 2, two), (-two, -DECK / 2 - 2)              # L2 and L4
    return [
        # citadel
        ("Turret_Well", t - 330, t + 330, 300, 900, two, 1.66, "turret", "heavy"),
        ("Magazine_Front", a - 1130, t - 380, -680, 680, two, 1.6, "ammo", "heavy"),
        ("Magazine_Back", t + 380, a + 1130, -680, 680, two, 1.6, "ammo", "heavy"),
        ("Crew_Core", t - 110, t + 110, -110, 110, two, 0.15, "cdc", "crew"),
        ("Local_Power", t - 300, t + 300, 130, 290, up, 0.8, "eng", "heavy"),
        ("Turret_Cooling", t - 300, t + 300, 130, 290, low, 0.8, "eng", "heavy"),
        ("Battery_Bank_A", a - 1100, t - 340, 40, 500, l1, 1.2, "eng", "heavy"),
        ("Battery_Bank_B", a - 1100, t - 340, 40, 500, l5, 1.2, "eng", "heavy"),
        ("Power_Distribution_A", t - 300, t + 300, 40, 280, l1, 0.5, "eng", "heavy"),
        ("Power_Distribution_B", t - 300, t + 300, 40, 280, l5, 0.5, "eng", "heavy"),
        ("Cooling_Plant", t + 340, a + 1100, 40, 500, l1, 0.6, "eng", "heavy"),
        ("Hydraulic_Plant", t + 340, a + 1100, 40, 500, l5, 0.6, "eng", "heavy"),
        ("Water_Belt_Front", a - 1250, t - 360, 815, 900, two, 1.0, "tank", "heavy"),
        ("Water_Belt_Back", t + 360, a + 1250, 815, 900, two, 1.0, "tank", "heavy"),
        # beside the citadel
        ("Hangar_Front", a - 2260, a - 1380, 40, 480, (-two, one), None, "hangar", "hangar"),
        ("Hangar_Back", a + 1380, a + 2260, 40, 480, (-two, one), None, "hangar", "hangar"),
        ("Cargo_Bay_Front", a - 2260, a - 1380, 40, 480, up, None, "cargo", "cargo"),
        ("Cargo_Bay_Back", a + 1380, a + 2260, 40, 480, up, None, "cargo", "cargo"),
        ("PDC_Magazine_Front", a - 2260, a - 1380, 520, 690, two, 0.8, "ammo", "slot"),
        ("PDC_Magazine_Back", a + 1380, a + 2260, 520, 690, two, 0.8, "ammo", "slot"),
        # front: light
        ("Workshop", a - 2950, a - 2320, 40, 480, 215, 0.20, "hangar", "workshop"),
        ("Module_Side", a - 2950, a - 2320, 520, 680, 130, 0.05, "spare", "spare"),
        ("Front_Weapons_Support", -3150, -2350, 40, 440, one, 0.25, "eng", "weapons"),
        ("Front_Weapons_Deck", -3150, -2400, 480, 655, 110, 0.5, "turret", "weapons"),
        ("Module_Front", -3860, -3200, 40, 440, one, 0.05, "spare", "spare"),
        ("Thruster_Plant", -4500, -3900, 60, 290, 60, 0.6, "eng", "heavy"),
        ("Nose_Sensors", -4930, -4560, -120, 120, 35, 0.2, "sensor", "weapons"),
        # back
        ("Reactor", 3000, 3480, -170, 170, 205, 0.95, "drive", "heavy"),
        ("Buffer_Tank", 2980, 3500, 200, 520, 205, 1.0, "tank", "heavy"),
        ("Rear_Ammo", 2980, 3500, 545, 740, 100, 0.8, "ammo", "weapons"),
        ("Drive_Centre", 3560, 4470, -150, 150, 170, 0.6, "drive", "heavy"),
        ("Drive_Inner", 3560, 4470, 200, 500, 170, 0.6, "drive", "heavy"),
        ("Drive_Outer", 3560, 4470, 550, 850, 125, 0.6, "drive", "heavy"),
    ]


def rear_weapons():
    """Rear deck, option D: (kind, position, outward normal). Half of the PDCs look out of the flanks, level with the ship."""
    t = stations(); W = []; C = COLLAR

    def slope(x, sg): d = (at(t, x + 5)[1] - at(t, x - 5)[1]) / 10; k = math.hypot(d, 1); return (-d / k, 0, sg / k)
    for sg in (1, -1):
        W += [("pdc", (2900, y, sg * at(t, 2900)[1]), slope(2900, sg)) for y in (-300, 300)] + [("pdc", (4985, y, sg * C["h"]), (0, 0, sg)) for y in (-450, 450)]
        W += [("pdc", (4985, sg * C["w"], z), (0, sg, 0)) for z in (-110, 110)] + [("pdc", (4250, sg * at(t, 4250)[0], z), (0, sg, 0)) for z in (-90, 90)]
        W += [("icp", (2350, y, sg * at(t, 2350)[1]), slope(2350, sg)) for y in (-400, 400)] + [("icp", (x, sg * (C["w"] if x > C["x0"] else at(t, x)[0]), 0), (0, sg, 0)) for x in (3700, 4680)]
    return W


def at(t, x):
    for a, b in zip(t, t[1:]):
        if a[0] <= x <= b[0]:
            f = (x - a[0]) / (b[0] - a[0]); return [p + (q - p) * f for p, q in zip(a[1:], b[1:])]
    return [0, 0, 0]


def zr(z): return z if isinstance(z, tuple) else (-z, z)


def check(a=A):
    t = stations(a); bad = []
    for n, x0, x1, y0, y1, z, *_ in blocks(a):
        for x in (x0, x1):
            w, h, c = at(t, x); y = max(abs(y0), abs(y1)); lim = min(h * (1 - PSEUDO), h - c + w - y - 10)
            if y > w - 10 or max(abs(q) for q in zr(z)) > lim: bad.append((n, round(x), round(lim)))
    return bad


DX = 20


def mass(a=A, cargo="middle", hangar=HANGAR, far=False):
    """Tonnes per slice. hangar: t/m3 in the hangars. far: the same hangars at the front end instead of beside the citadel. cargo: middle, none or ends (the same cargo moved about 3.7 km from the middle)."""
    t = stations(a); B = blocks(a); m = []
    vol = lambda b: (b[2] - b[1]) * (b[4] - b[3]) * (zr(b[5])[1] - zr(b[5])[0]) * (2 if b[3] >= 0 else 1)
    load = sum(vol(b) for b in B if b[8] == "cargo") * CARGO
    ends = ((-3860, -3500), (3500, 3860))
    C = COLLAR; ring = (2 * (2 * C["w"] + 2 * C["h"]) * C["plate"] + len(DIVIDERS) * 2 * C["h"] * 4) * 7.8      # t per metre of collar
    for i in range(int((5000 + C["x1"]) / DX)):
        x = -5000 + DX * (i + .5); w, h, c = at(t, x); s = 0.0
        if w:
            area = 4 * w * h - 2 * c * c; used = 0
            for b in B:
                if b[1] <= x < b[2]:
                    ar = vol(b) / (b[2] - b[1]); used += ar
                    d = b[6] if b[6] is not None else (CARGO if cargo == "middle" else 0.05) if b[8] == "cargo" else (0.05 if far else hangar)
                    s += ar * d
            if cargo == "ends": s += sum(load * .5 / (q - p) for p, q in ends if p <= x < q)
            if far and -3450 <= x < -1950: s += sum(vol(b) for b in B if b[8] == "hangar") * (hangar - 0.05) / 1500
            s += max(0, area - used) * 0.04                                              # structure of the open space
            s += (4 * (w + h) - 8 * c + 4 * c * math.sqrt(2)) * (15 if abs(x - a) < 1500 else 5)   # outer plating, t/m2
            if abs(x - a) < 1210: s += 7.8 * (2 * 750 * 12 + 2 * 1600 * 6)                # citadel plates
            if 1200 < abs(x - a) < 1220: s += 7.8 * 1600 * 750 * 8 / 20
        elif x > 4500:
            s = (len(DRIVES) * 8e6 / 500 if x < 5000 else 0) + ring
            if x > C["x1"] - 60: s += 4 * C["w"] * C["h"] * C["shield"] * 7.8 / 60
        m.append((x, s * DX, h if w else 100))
    return m


def solve_com(m): return sum(x * q for x, q, _ in m) / sum(q for _, q, _ in m)


def pitch(m, force, deg=30):
    M = sum(q for _, q, _ in m); c = solve_com(m)
    inertia = sum(q * ((x - c) ** 2 + h * h / 3) for x, q, h in m)
    arm = sum(abs(sum(b) / 2 - c) for b in THR) / 2
    al = force * arm / inertia
    return dict(mass_Mt=M / 1e6, com=c, gyration_km=math.sqrt(inertia / M) / 1000, pitch_s=2 * math.sqrt(math.radians(deg) / al), alpha=al)


def volume(b): return (b[2] - b[1]) * (b[4] - b[3]) * (zr(b[5])[1] - zr(b[5])[0]) * (2 if b[3] >= 0 else 1)


def area(x): return (lambda w, h, c: 4 * w * h - 2 * c * c)(*at(stations(), x))


def report():
    B = blocks(); base = mass(); total = lambda m: sum(q for _, q, _ in m); M = total(base); F = THRUST
    V = sum(area(x) * DX for x, _, _ in base); hv = sum(volume(b) for b in B if b[8] == "hangar"); out = {}
    out["base"] = pitch(base, F); out["no_cargo"] = pitch(mass(cargo="none"), F); out["cargo_at_ends"] = pitch(mass(cargo="ends"), F)
    uni = [(x, area(x) * DX * M / V, h) for x, _, h in base]; out["uniform"] = pitch(uni, F)
    out["hangar"] = [dict(t_m3=d, mass_Mt=d * hv / 1e6, beside=pitch(mass(hangar=d), F)["pitch_s"], at_front=pitch(mass(hangar=d, far=True), F)["pitch_s"],
                          com_beside=pitch(mass(hangar=d), F)["com"] - (A + T), com_at_front=pitch(mass(hangar=d, far=True), F)["com"] - (A + T))
                     for d in (0.05, HANGAR, 0.25, 0.5, 1.0)]
    out["citadel_Mt"] = sum(q for x, q, _ in base if abs(x - A) < 1220) / 1e6
    out["hangar_km3"] = hv / 1e9; out["volume_km3"] = V / 1e9; out["flank_km2"] = sum(2 * at(stations(), x)[1] * DX for x, _, _ in base) / 1e6
    out["roles_km3"] = {r: sum(volume(b) for b in B if b[8] == r) / 1e9 for r in ("heavy", "crew", "cargo", "hangar", "workshop", "slot", "weapons", "spare")}
    out["open_km3"] = V / 1e9 - sum(out["roles_km3"].values())
    out["mass_in_citadel"] = out["citadel_Mt"] * 1e6 / M; out["volume_in_citadel"] = sum(area(x) * DX for x, _, _ in base if abs(x - A) < 1220) / V
    out["mass_front_3km"] = sum(q for x, q, _ in base if x < -2000) / M; out["volume_front_3km"] = sum(area(x) * DX for x, _, _ in base if x < -2000) / V
    for key, f in (("mass_bins", lambda x, q: q / M), ("vol_bins", lambda x, q: area(x) * DX / V)):
        b = [0.0] * 41
        for x, q, _ in base: b[int((x + 5000) // 250)] += f(x, q)
        out[key] = b
    h = [b for b in B if b[8] == "hangar"]; out["destroyers"] = sum(2 * int((b[2] - b[1]) // 230) * int((b[4] - b[3]) // 65) for b in h)
    al, c = out["base"]["alpha"], out["base"]["com"]
    out["nose_g"] = al * (5000 + c) / G; out["hangar_g"] = al * max(abs(b[1] - c) for b in h) / G; out["crew_g"] = al * 170 / G
    return out


def overlaps(a=A):
    """Pairs of blocks that share space."""
    B = blocks(a); out = []
    for i, p in enumerate(B):
        for q in B[i + 1:]:
            if min(p[2], q[2]) - max(p[1], q[1]) > .01 and min(zr(p[5])[1], zr(q[5])[1]) - max(zr(p[5])[0], zr(q[5])[0]) > .01:
                y = [(p[3], p[4])], [(q[3], q[4])] + ([(-q[4], -q[3])] if q[3] >= 0 else [])
                if any(min(u[1], v[1]) - max(u[0], v[0]) > .01 for u in y[0] for v in y[1]): out.append((p[0], q[0]))
    return out


if __name__ == "__main__":
    print("outside the hull:", check() or "none", "| overlaps:", overlaps() or "none", "| turret minus centre of mass: %.0f m" % (A + T - solve_com(mass())))
    print(json.dumps(json.loads(json.dumps(report()), parse_float=lambda v: round(float(v), 3)), indent=None))
