"""Study: what a taller hull, a second gun at the back, an empty start and thicker armor do to weight and balance.
Reads the current layout in ../source and changes nothing:  python study_growth.py"""
import math, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "source")); sys.dont_write_bytecode = True
import fuso_layout as F
S0, B0, G0 = F.stations(), F.blocks(), dict(F.TOP_GUN); X = F.A + F.T
at = F.at
def run(name, st=None, drop=(), light=(), add=(), gun=True, rear=0.0, cargo="middle", extra=None):
    st = st or S0; bl = [(*b[:6], .05, *b[7:]) if b[0].startswith(light) and light else b for b in B0 if not (drop and b[0].startswith(drop))] + list(add)
    F.stations = lambda a=F.A: st; F.blocks = lambda a=F.A: bl; F.TOP_GUN = dict(G0, mass=G0["mass"] if gun else 0.0)
    m = F.mass(cargo=cargo)
    if rear: m = [(x, q + rear * 1e6 * F.DX / 1130 * (2350 - 230 < x < 2350 + 900), h) for x, q, h in m]
    if extra: m = [(x, q + extra(x) * F.DX, h) for x, q, h in m]
    p = F.pitch(m, F.THRUST); print(f"{name:58s} {p['mass_Mt']:6,.0f} Mt  balance {p['com']-X:+5.0f} m  pitch {p['pitch_s']:.1f} s"); return p
print("balance: + is behind the main turrets, - in front")
base = run("now, full cargo"); run("now, no cargo", cargo="none")
def raise_(d): return [(x, w, h + d * {-600.0: 1, 2000.0: 1, -1900: .0, 3000: .0}.get(x, 0), c) for x, w, h, c in S0]
for d in (20, 40, 80): run(f"middle {d} m taller on top and underneath", raise_(d))
back = [(x, w, h + {3000: 40, 3500: 38}.get(x, 0), c) for x, w, h, c in S0]
run("back raised 40 m, no new gun", back)
well = ("Rear_Gun_Well", 2140, 2605, -245, 245, (77, 290), 1.9, "turret", "weapons")
free = ("Cargo_Bay_Back__1", "Cargo_Bay_Back__2", "Loading_Hall_Back")
guns = run("back raised 40 m, second gun like the top one", back, add=[well, ("Rear_Gun_Mag", 1700, 1860, 310, 540, (79, 229), 1.6, "ammo", "heavy")], rear=G0["mass"]); run("  the same, no cargo", back, add=[well, ("Rear_Gun_Mag", 1700, 1860, 310, 540, (79, 229), 1.6, "ammo", "heavy")], rear=G0["mass"], cargo="none")
run("start: no top gun, its well, rounds and capacitors empty", light=("Top_Gun_Well", "Magazine_Top_Gun", "Top_Gun_Capacitors"), gun=False)
run("  the same, no cargo", light=("Top_Gun_Well", "Magazine_Top_Gun", "Top_Gun_Capacitors"), gun=False, cargo="none")
run("  the same, 160 Mt of cargo or water in the empty well", light=("Magazine_Top_Gun", "Top_Gun_Capacitors"), gun=False)
F.stations = lambda a=F.A: S0
area = sum((lambda w, h, c: 4 * (w + h) - 8 * c + 4 * c * math.sqrt(2))(*at(S0, -4990 + 20 * i)) * 20 for i in range(475)) / 1e6; print(f"hull skin {area:.1f} km2")
for frac in (.01, .05, .10, .25):
    def plates(x): w, h, c = at(S0, x); return ((4 * (w - c)) * h * F.PSEUDO + (4 * (h - c) + 4 * c * math.sqrt(2)) * F.FLANK_ARMOR) * 7.8 * frac - (4 * (w + h) - 8 * c + 4 * c * math.sqrt(2)) * (15 if abs(x - F.A) < 1500 else 5) if w else 0
    run(f"armor {frac*100:.0f}% solid steel in today's thickness", extra=plates)
print("what the second gun's channel has to clear (70 m deep):")
for x, n, top in ((2960, "back cargo bay", 229), (3000, "reactor", 205), (3280, "reactor", 205)): h = at(S0, x)[1]; print(f"  x {x}: hull {h:.0f} m, floor of the channel {h-70:.0f} m, {n} up to {top} m: {'short by %.0f m' % (top + 5 - h + 70) if h - 70 < top + 5 else 'fits'}")
print("on top at the back already:", [q for q in F.CARGO_PORTS if q[1] > 0], [q[:4] for q in F.DIRECTORS if q[1] == "top" and q[2] > 1500])
