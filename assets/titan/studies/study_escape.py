"""Can the Titan get out of the way of a shot fired from the limit of the range, and how fast should that shot move on the radar?

Plain Python, no Blender needed:  python study_escape.py
The enemy sees the flank and aims at the point where the center of mass would be. Pitch turns the ship in the plane that the
enemy sees, and the main drives push it along its own axis. The shot misses when that point ends up outside the outline of the hull.
Mass, outline and thrusters come from fuso_layout.py. The acceleration of the main drives is not decided, so it is the result here.
"""
import itertools, math, pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "source"))
import fuso_layout as F

G = F.G
M = F.mass(); P = F.pitch(M, F.THRUST); COM, ALPHA = P["com"], P["alpha"]
ST = F.stations(); hull = lambda x: F.at(ST, x)
MARGIN = 50.0        # m between the shot and the hull
DT = 0.05


def roll():
    """The pitch thrusters of one side at the top with those of the other side underneath: the same number that fire for a pitch."""
    arms = [fr * (hull(x)[0] - hull(x)[2]) for x0, x1 in F.THR for i in range(4) for x in [x0 + (x1 - x0) * (i + .5) / 4] for fr in (.3, .75)]
    arm = sum(arms) / len(arms)
    inertia = sum(q * (hull(x)[0] ** 2 + hull(x)[1] ** 2) / 3 for x, q, _ in M)      # each slice as a full rectangle: on the heavy side
    return arm, F.THRUST * arm / inertia


def outside(x, z):
    """Is this point, in metres from the center of mass, outside the outline of the hull seen from the flank?"""
    X = x + COM
    return X < -5000 - MARGIN or X > F.COLLAR["x1"] + MARGIN or abs(z) > hull(max(-5000, min(5000, X)))[1] + MARGIN


def needed(time, alpha, parts=6):
    """The smallest acceleration of the main drives that clears the shot, over every way of pitching in equal parts of the time."""
    best = (math.inf, None, 0)
    for u in itertools.product((1, 0, -1), repeat=parts):
        if next((k for k in u if k), 1) < 0: continue      # up and down are the same
        th = om = vx = vz = x = z = 0.0; n = round(time / DT)
        for i in range(n):
            om += u[i * parts // n] * alpha * DT; th += om * DT
            vx -= math.cos(th) * DT; vz += math.sin(th) * DT; x += vx * DT; z += vz * DT      # the front is -x
        bx, bz = -(x * math.cos(th) - z * math.sin(th)), -(x * math.sin(th) + z * math.cos(th))      # the aimed point seen from the ship, for 1 m/s2
        a = 1.0
        while not outside(a * bx, a * bz) and a < best[0]: a += 0.25
        if a < best[0]: best = (a, u, math.degrees(th))
    return best


def straight(time):
    return 2 * (F.COLLAR["x1"] + MARGIN - COM) / time ** 2


def radar(limit_km, speed, time):
    """The shot flies for real up to r0, then its speed grows with its distance. No jump in speed at r0, and a steady pace on a logarithmic scale."""
    lo, hi = 1e-3, limit_km / 2.72
    for _ in range(200):
        r = math.sqrt(lo * hi); lo, hi = (r, hi) if r / speed * (1 + math.log(limit_km / r)) < time else (lo, r)
    return r, r / speed, r / speed * math.log(10)


if __name__ == "__main__":
    arm, ar = roll(); t = lambda deg, al: 2 * math.sqrt(math.radians(deg) / al)
    print("mass %.0f Mt, pitch %.5f rad/s2, 30 deg and stop in %.1f s, 90 deg in %.1f s" % (P["mass_Mt"], ALPHA, t(30, ALPHA), t(90, ALPHA)))
    print("roll: arm %.0f m, %.5f rad/s2, 30 deg in %.1f s, 90 deg in %.1f s, edge of the hull %.2f g" % (arm, ar, t(30, ar), t(90, ar), ar * 920 / G))
    uni = F.pitch([(x, F.area(x) * F.DX, h) for x, _, h in M], 1)      # the same hull with its mass spread evenly
    alpha_u = ALPHA * (uni["alpha"] * sum(F.area(x) * F.DX for x, _, _ in M)) / (P["alpha"] / F.THRUST * sum(q for _, q, _ in M))
    print("same hull with its mass spread evenly: 30 deg in %.1f s" % t(30, alpha_u))
    print("\ntime to move   straight ahead   with pitch   pitch at the end   the same, mass spread evenly")
    for s in (4, 5, 7, 10, 15, 20, 25, 30):
        a, u, deg = needed(s, ALPHA); b = needed(s, alpha_u)[0]
        print("%8d s %13.1f g %12.1f g %12.0f deg %20.1f g    %s" % (s, straight(s) / G, a / G, deg, b / G, u))
    print("\nshot at 100 km/s, limit of 1 million km")
    for s in (15, 20, 30):
        r0, t0, dec = radar(1e6, 100, s); print("%d s: real up to %.0f km (%.1f s), then %.1f s for each tenfold of distance" % (s, r0, t0, dec))
    print("\naim: half the hull's height is %.0f m; at 1 million km that is %.2f microradians, or %.2f mm at a muzzle 450 m away" % (hull(COM)[1], hull(COM)[1] / 1e9 * 1e6, hull(COM)[1] / 1e9 * 450e3))
    print("sideways drift that misses after the real flight: %.1f cm/s" % (hull(COM)[1] / (1e6 / 100) * 100))
