"""The bridge's furniture, as raw stand-ins (2026-12-30): every post of the approved plans, in its place and at its size, with nothing connected.

build_room.py calls furnish(). Places and sizes come from draw_plans.py. A post is one set of meshes, `Prop_<Post>_*`, and one marker,
`Station_<Post>`, on the floor under its seat and facing the way the seat faces. To put the real console in, drop the post's line here and
place the new model at its marker. The two consoles that work, V2 and Kestrel, are not here: they are models of their own.
"""
import math

import bpy

import draw_plans as P

L = P.L
FACE = {"F": (1, 0), "B": (-1, 0), "R": (0, -1), "L": (0, 1), "C": (-math.sqrt(.5), -math.sqrt(.5))}      # the way a seat faces, in Blender's x and y. C is the back right corner

# post: name on the floor and on the console, colour, and the seat's name in draw_plans.SEATS
POSTS = {
    "Pilot": ("PILOT", "fly", "Piloto"), "Copilot_Right": ("CO-PILOT", "fly", "Piloto auxiliar 1"), "Copilot_Left": ("CO-PILOT", "fly", "Piloto auxiliar 2"),
    "Logistics": ("LOGISTICS", "know", "Logística"), "Motor_Right": ("RIGHT TURRET MOTOR", "motor", "Motor direito"), "Motor_Left": ("LEFT TURRET MOTOR", "motor", "Motor esquerdo"),
    "Navigator": ("NAVIGATION", "know", "Navegadora"), "Radar": ("RADAR", "know", "Comandante dos radares"), "Engineer": ("ENGINEERING", "eng", "Engenheiro"),
    "Hull": ("HULL AND DAMAGE", "eng", "Casco e avarias"), "Communications": ("COMMUNICATIONS", "know", "Comunicações"),
    "Top_Gun_1": ("TOP GUN", "gun", "Canhão de cima 1"), "Top_Gun_2": ("TOP GUN", "gun", "Canhão de cima 2"), "Rear_Gun_1": ("REAR GUN", "gun", "Arma de trás 1"), "Rear_Gun_2": ("REAR GUN", "gun", "Arma de trás 2"),
}
COLOURS = dict(fly=(.16, .38, .70), know=(.78, .56, .08), gun=(.52, .13, .24), motor=(.80, .36, .10), eng=(.32, .50, .13), kit=(.78, .16, .08))


class Place:
    """A post's own axes: a forward from the seat, b to the seat's right, z from its floor."""
    def __init__(s, u, v, floor, face):
        s.x, s.y, s.z, s.f = -u, -v, (floor - 1) * L, FACE[face]; s.r = (s.f[1], -s.f[0])

    def at(s, a, b, z): return (s.x + a * s.f[0] + b * s.r[0], s.y + a * s.f[1] + b * s.r[1], s.z + z)

    def local(s, u, v): dx, dy = -u - s.x, -v - s.y; return dx * s.f[0] + dy * s.f[1], dx * s.r[0] + dy * s.r[1]

    def span(s, u0, u1, v0, v1):
        """A rectangle of the plan as (near, far, left, right) of this seat."""
        (a0, b0), (a1, b1) = s.local(u0, v0), s.local(u1, v1); return (*sorted((a0, a1)), *sorted((b0, b1)))

    def outline(s, a0, a1, b0, b1): return [s.at(a, b, 0)[:2] for a, b in ((a0, b0), (a1, b0), (a1, b1), (a0, b1))]
    def box(s, mesh, a0, a1, b0, b1, z0, z1): s.sweep(mesh, [(a0, z0), (a1, z0), (a1, z1), (a0, z1)], b0, b1)
    def bar(s, mesh, p, q, w, h=None): mesh.bar(s.at(*p), s.at(*q), w, h)
    def sweep(s, mesh, profile, b0, b1): mesh.loft([s.at(a, b0, z) for a, z in profile], [s.at(a, b1, z) for a, z in profile])      # an outline (a, z) stretched from b0 to b1


def furnish(Mesh, material, materials, marker, new_text):
    """Builds everything and returns what the player bumps into, as outlines (x, y) with a bottom and a top, except for the table and the
    globes, which are round. new_text(string, size) gives the points and the triangles of a word."""
    materials.update(prop=material("Prop_Primer", (.34, .36, .385), .7, .1), prop_dark=material("Prop_Dark", (.085, .092, .10), .6, .2), prop_screen=material("Prop_Screen_Off", (.035, .10, .12), .25, 0, None, .35),
                     prop_paper=material("Prop_Dial_Face", (.80, .81, .78), .8), prop_label=material("Prop_Label", (.86, .88, .88), .8, 0, None, .25), seat=material("Prop_Seat", (.055, .06, .07), .85), map=material("Prop_Map_Light", (1.0, .34, .04), .5, 0, None, .8),
                     **{"c_" + k: material("Prop_Stripe_" + k, c, .6) for k, c in COLOURS.items()})
    solids = []

    class Prop:
        """The meshes of one post, one for each material."""
        def __init__(s, name): s.name, s.parts = name, {}
        def __getitem__(s, mat): return s.parts.setdefault(mat, Mesh("Prop_%s_%s" % (s.name, mat.replace("prop_", "").replace("c_", "stripe_")), mat))
        def done(s):
            for m, mesh in s.parts.items(): mesh.flat = m == "prop_label"; mesh.done(pixie_role="placeholder", pixie_id=mesh.name.lower())

    def solid(place, a0, a1, b0, b1, z0, z1): solids.append((place.outline(a0, a1, b0, b1), place.z + z0, place.z + z1))

    def word(prop, place, string, size, centre, right, up):
        """A word on a surface. right and up are in the post's own axes."""
        faces = new_text(string, size); at, r, u = place.at(*centre), [p - q for p, q in zip(place.at(*right), place.at(0, 0, 0))], [p - q for p, q in zip(place.at(*up), place.at(0, 0, 0))]
        mesh = prop["prop_label"]; n = len(mesh.v); mesh.v += [tuple(at[i] + x * r[i] + y * u[i] for i in range(3)) for x, y in faces[0]]; mesh.f += [tuple(n + i for i in f) for f in faces[1]]

    def rail(prop, points, z):
        """The rail of a chair on the floor, 12 cm wide and 2 cm high like V2's, along points (u, v), with a stop at each end."""
        left, right = P.mitred(points, .06), P.mitred(points, -.06); cuts = [[(-l[0], -l[1], z), (-r[0], -r[1], z), (-r[0], -r[1], z + .02), (-l[0], -l[1], z + .02)] for l, r in zip(left, right)]
        for a, b in zip(cuts, cuts[1:]): prop["steel"].loft(a, b)
        for (u0, v0), (u1, v1) in ((points[0], points[1]), (points[-1], points[-2])):
            d = math.dist((u0, v0), (u1, v1)); t, n = ((u1 - u0) / d, (v1 - v0) / d), (-(v1 - v0) / d, (u1 - u0) / d); stop = [(-(u0 + p * t[0] + q * n[0]), -(v0 + p * t[1] + q * n[1])) for p, q in ((-.07, -.11), (0, -.11), (0, .11), (-.07, .11))]
            prop["prop_dark"].loft([(*c, z) for c in stop], [(*c, z + .12) for c in stop])

    def floor_name(prop, place, string, a=-1.0): word(prop, place, string, .2, (a, 0, .007), (0, 1, 0), (1, 0, 0))

    def chair(prop, place, back=1.18):
        s = prop["seat"]; d = prop["prop_dark"]
        place.box(d, -.20, .20, -.20, .20, .02, .075); d.lathe(place.at(0, 0, 0), [(.09, .07), (.05, .11), (.05, .40)], 14)      # on a carriage, which rides the rail
        place.box(s, -.25, .26, -.26, .26, .40, .50); place.sweep(s, [(-.24, .50), (-.33, back), (-.25, back), (-.15, .50)], -.25, .25)
        for q in (-1, 1): place.box(s, -.20, .18, q * .33 - .04, q * .33 + .04, .66, .71); place.box(d, -.06, .0, q * .31 - .02, q * .31 + .02, .44, .66)
        solid(place, -.34, .27, -.37, .37, 0, back)

    def screens(prop, place, line, b0, b1, wide=1.0, gap=.08, t=(.12, .90)):
        """A row of dark screens between b0 and b1 on the slanted face from line[0] to line[1], both (a, z)."""
        (a0, z0), (a1, z1) = line; n = max(1, round((b1 - b0) / (wide + gap))); step = (b1 - b0) / n
        on = lambda k, out: (a0 + (a1 - a0) * k - out * (z1 - z0) / math.dist(*line), z0 + (z1 - z0) * k + out * (a1 - a0) / math.dist(*line))
        for i in range(n):
            x0, x1 = b0 + i * step + gap / 2, b0 + (i + 1) * step - gap / 2
            place.sweep(prop["prop_dark"], [on(t[0] - .03, -.01), on(t[0] - .03, .012), on(t[1] + .03, .012), on(t[1] + .03, -.01)], x0, x1)
            place.sweep(prop["prop_screen"], [on(t[0], 0), on(t[0], .018), on(t[1], .018), on(t[1], 0)], x0 + .025, x1 - .025)

    def keys(prop, place, line, b0, b1, seed=0):
        """Blocks of buttons on a desk, so that it reads as one."""
        (a0, z0), (a1, z1) = line; n = max(1, round((b1 - b0) / .62)); step = (b1 - b0) / n; z = lambda a, up: z0 + (z1 - z0) * (a - a0) / (a1 - a0) + up
        for i in range(n):
            c = b0 + (i + .5) * step; kind = (i + seed) % 3; d = prop["prop_dark"]
            if kind == 2: place.bar(d, (a0 + .16, c, z(a0 + .16, 0)), (a0 + .13, c, z(a0 + .16, .13)), .03); place.box(prop["seat"], a0 + .10, a0 + .17, c - .03, c + .03, z(a0 + .16, .12), z(a0 + .16, .17)); continue
            for j in range(5):
                for k in range(2 + kind): a = a0 + .06 + k * .075; x = c - .16 + j * .08; place.sweep(d, [(a, z(a, -.004)), (a, z(a, .014)), (a + .045, z(a + .045, .014)), (a + .045, z(a + .045, -.004))], x - .022, x + .022)

    def dials(prop, place, a, z, b0, b1, size=.13, every=.36):
        n = max(1, int((b1 - b0) / every)); step = (b1 - b0) / n
        for i in range(n):
            c = b0 + (i + .5) * step; axis = (-place.f[0], -place.f[1], 0)
            prop["prop_dark"].disc(place.at(a, c, z), axis, size, .03, 18); prop["prop_paper"].disc(place.at(a - .031, c, z), axis, size * .86, .002, 18)
            t = 2.4 + 1.7 * ((i * 37) % 10) / 10; place.bar(prop["prop_dark"], (a - .036, c, z), (a - .036, c + size * .7 * math.cos(t), z + size * .7 * math.sin(t)), .012)

    def wall_console(name, box, height, title, colour, place, look="screens"):
        """A console against a wall. box: its rectangle in the plan. The seat may be anywhere along it."""
        prop = Prop(name); near, far, b0, b1 = place.span(*box); body = prop["prop"]; n = near; slant = min(.2, (far - near) * .16)
        place.sweep(body, [(n + .30, 0), (n + .30, .60), (n, .69), (n, .75), (n + .42, .83), (far, .83), (far, 0)], b0, b1)
        face = ((n + .42, .83), (n + .42 + slant, height)); place.sweep(body, [face[0], face[1], (far, height), (far, .83)], b0, b1)
        for b in (b0, b1): place.sweep(prop["prop_dark"], [(n - .02, .60), (n - .02, .78), (n + .40, .87), (n + .40 + slant, height + .02), (far, height + .02), (far, 0), (n + .28, 0), (n + .28, .60)], b - .025, b + .025)
        band = .20; top = height - band; k = (top - .83) / (height - .83); place.sweep(prop["c_" + colour], [(n + .40 + slant * k, top), (n + .40 + slant, height + .012), (n + .47 + slant, height + .012), (n + .47 + slant * k, top)], b0 + .03, b1 - .03)
        word(prop, place, title, .15, (n + .385 + slant * k, (b0 + b1) / 2 if b1 - b0 < 6 else max(b0 + 1.6, min(b1 - 1.6, 0)), top + band / 2 + .005), (0, 1, 0), (0, 0, 1))
        solid(place, near, far, b0, b1, 0, height)
        if look is None: return prop
        rows = 2 if height > 2 else 1
        for r in range(rows):
            lo, hi = .04 + r * .5 * k, (r + 1) * k / rows - .03
            screens(prop, place, face, b0 + .08, b1 - .08, 1.25 if r == 0 else .84, .1, (lo + .03, hi - .03))
        keys(prop, place, ((n, .75), (n + .42, .83)), b0 + .1, b1 - .1, len(name)); return prop

    def desk(name, title, colour, place, width, sticks=False):
        """A low desk in front of a seat, so that the map shows over it."""
        prop = Prop(name); n, far, w = .55, 1.35, width / 2; body = prop["prop"]
        place.sweep(body, [(n + .28, 0), (n + .28, .58), (n, .66), (n, .72), (n + .30, .77), (far - .06, 1.0), (far, 1.0), (far, 0)], -w, w)
        for q in (-w, w): place.sweep(prop["prop_dark"], [(n - .02, .58), (n - .02, .75), (n + .29, .80), (far - .07, 1.03), (far + .02, 1.03), (far + .02, 0), (n + .26, 0), (n + .26, .58)], q - .025, q + .025)
        screens(prop, place, ((n + .30, .77), (far - .06, 1.0)), -w + .05, w - .05, .74, .06, (.08, .94)); keys(prop, place, ((n, .72), (n + .30, .77)), -w + .1, w - .1, 1 if sticks else 0)
        place.box(prop["c_" + colour], far, far + .012, -w + .03, w - .03, .72, .92); word(prop, place, title, .14, (far + .016, 0, .825), (0, -1, 0), (0, 0, 1))
        if sticks:
            for q in (-.42, .42): place.bar(prop["prop_dark"], (n + .04, q, .72), (n + .01, q, .92), .035); place.box(prop["seat"], n - .02, n + .04, q - .03, q + .03, .89, 1.0)
        solid(place, n, far, -w, w, 0, 1.02); return prop

    class Panel:
        """The slanted front of a console, between two heights, for instruments that go at a place of their own: b along it and z up."""
        def __init__(s, prop, place, low, high):
            s.prop, s.place, s.low = prop, place, low; d = math.dist(low, high); s.da, s.dz = (high[0] - low[0]) / d, (high[1] - low[1]) / d
        def at(s, z, out=0.0): a = s.low[0] + (z - s.low[1]) * s.da / s.dz; return a - out * s.dz, z + out * s.da
        def plate(s, mat, b0, b1, z0, z1, out=.012): s.place.sweep(s.prop[mat], [s.at(z0, -.01), s.at(z0, out), s.at(z1, out), s.at(z1, -.01)], b0, b1)
        def screen(s, b0, b1, z0, z1): s.plate("prop_dark", b0, b1, z0, z1, .012); s.plate("prop_screen", b0 + .03, b1 - .03, z0 + .03, z1 - .03, .018)
        def word(s, string, size, b, z): a, z = s.at(z, .004); word(s.prop, s.place, string, size, (a, b, z), (0, 1, 0), (s.da, 0, s.dz))

        def dial(s, b, z, size, reading=.4):
            """A round gauge. No zone on it is marked as safe or not: that is the owner's rule for every instrument."""
            axis = (-s.place.f[0] * s.dz, -s.place.f[1] * s.dz, s.da); a, h = s.at(z); s.prop["prop_dark"].disc(s.place.at(a, b, h), axis, size, .03, 20); a, h = s.at(z, .031); s.prop["prop_paper"].disc(s.place.at(a, b, h), axis, size * .87, .002, 20)
            on = lambda r, t, out: (s.at(z, out)[0] + r * math.sin(t) * s.da, b + r * math.cos(t), s.at(z, out)[1] + r * math.sin(t) * s.dz)
            for k in range(11): t = math.radians(225 - 27 * k); s.place.bar(s.prop["prop_dark"], on(size * .70, t, .035), on(size * .84, t, .035), .006 if k % 5 else .012, .003)
            t = math.radians(225 - 270 * reading); s.place.bar(s.prop["c_kit"], on(-size * .15, t, .04), on(size * .68, t, .04), size * .07, .005)

        def column(s, b, z0, z1, level):
            """A tall gauge that fills, like a thermometer."""
            s.plate("prop_dark", b - .055, b + .055, z0 - .03, z1 + .03, .02); s.plate("prop_paper", b - .032, b + .032, z0, z1, .024); s.plate("c_kit", b - .013, b + .013, z0, z0 + (z1 - z0) * level, .028)
            for k in range(6): h = z0 + (z1 - z0) * k / 5; s.plate("prop_dark", b + .018, b + .032, h - .002, h + .002, .026)

        def breaker(s, b, z, on=True):
            """A small breaker: its handle is up when it is on."""
            s.plate("prop_dark", b - .055, b + .055, z - .085, z + .085, .03); s.plate("prop_paper" if on else "c_kit", b - .022, b + .022, *((z + .005, z + .065) if on else (z - .065, z - .005)), .065)

    class Desk:
        """The desk of a console, for levers and switches."""
        def __init__(s, prop, place, n, front=.75, back=.83): s.prop, s.place, s.n, s.z = prop, place, n, lambda a: front + (back - front) * (a - n) / .42

        def step_lever(s, b, steps, at, colour, name):
            """A lever that stops at each step of a notched arc."""
            a, z = s.n + .20, s.z(s.n + .20) - .02; arc = [(a - .13 * math.cos(math.pi * k / 10), z + .13 * math.sin(math.pi * k / 10)) for k in range(11)]
            for q in (-1, 1): s.place.sweep(s.prop["prop_dark"], arc, b + q * .042 - .008, b + q * .042 + .008)
            for k in range(steps): t = math.radians(150 - 120 * k / (steps - 1)); s.place.bar(s.prop["prop_paper"], (a + .128 * math.cos(t), b, z + .128 * math.sin(t)), (a + .142 * math.cos(t), b, z + .142 * math.sin(t)), .10, .008)
            t = math.radians(150 - 120 * at / (steps - 1)); tip = (a + .27 * math.cos(t), b, z + .27 * math.sin(t)); s.place.bar(s.prop["steel"], (a, b, z), tip, .018); s.prop[colour].lathe(s.place.at(tip[0], b, tip[2] - .03), [(.014, 0), (.03, .015), (.03, .045), (.014, .06)], 10)
            word(s.prop, s.place, name, .036, (s.n - .004, b, .72), (0, 1, 0), (0, 0, 1))

        def switches(s, b0, b1, rows=2, every=.085, guards=False):
            n = int((b1 - b0) / every)
            for i in range(n):
                for k in range(rows):
                    b, a = b0 + (i + .5) * (b1 - b0) / n, s.n + .10 + k * .13; z = s.z(a); up = (i * 7 + k * 3) % 5 != 0; s.place.box(s.prop["prop_dark"], a - .022, a + .022, b - .02, b + .02, z - .01, z + .012)
                    s.place.bar(s.prop["steel"], (a, b, z + .01), (a + (.022 if up else -.022), b, z + .055), .010)
                    if guards and k == 0 and i % 3 == 0: s.place.box(s.prop["c_kit"], a - .03, a + .035, b - .027, b - .021, z, z + .05); s.place.box(s.prop["c_kit"], a - .03, a + .035, b + .021, b + .027, z, z + .05)

        def buttons(s, bs, colour):
            for b in bs: a = s.n + .18; s.prop["prop_dark"].lathe(s.place.at(a, b, s.z(a) - .01), [(.05, 0), (.05, .025)], 14); s.prop[colour].lathe(s.place.at(a, b, s.z(a) + .01), [(.036, 0), (.036, .03), (.028, .038)], 14)

    def shell(name, box, height, title, colour, place):
        """A console against a wall with nothing on it yet, for the ones whose instruments have places of their own."""
        prop = wall_console(name, box, height, title, colour, place, None); near, far, b0, b1 = place.span(*box); slant = min(.2, (far - near) * .16)
        return prop, Panel(prop, place, (near + .42, .83), (near + .42 + slant, height)), Desk(prop, place, near), b0, b1

    def motor_deck(post, box):
        """The turret's motor: the finest tuning there is. One screen, and the rest is gauges, step levers and switches."""
        title, colour, _ = POSTS[post]; prop, face, table, b0, b1 = shell(post, box, 2.2, title, colour, seat_of(post)); face.screen(-.75, .75, .92, 1.48)
        for b, name, k in ((-.5, "RPM", .3), (0, "TORQUE", .45), (.5, "LOAD", .35)): face.dial(b, 1.73, .15, k); face.word(name, .045, b, 1.545)
        for i in range(4): b = -1.12 - i * .52; face.word("GEAR %d" % (i + 1), .055, b, 1.93); face.dial(b, 1.68, .19, .25 + .1 * i); face.dial(b - .12, 1.30, .10, .5 - .07 * i); face.dial(b + .12, 1.30, .10, .3 + .1 * i); face.word("HEAT  WEAR", .036, b, 1.16)
        for i, name in enumerate(("BRAKE", "INJECTION", "CAPACITOR", "BUS")): b = 1.12 + i * .52; face.word(name, .055, b, 1.93); face.dial(b, 1.68, .19, .6 - .12 * i); face.dial(b - .12, 1.30, .10, .2 + .15 * i); face.dial(b + .12, 1.30, .10, .55)
        for q, name in ((-1, "OIL"), (1, "COOLANT")):
            face.word(name, .05, q * 3.13, 1.93)
            for d in (-.09, .09): face.column(q * 3.13 + d, 1.18, 1.82, .5 + d)
        for i in range(4): table.step_lever(-.62 - i * .30, 4, (2, 1, 2, 0)[i], "c_motor", "GEAR %d" % (i + 1))
        for i, (name, steps, at) in enumerate((("INJECT", 7, 1), ("POWER", 6, 4), ("BRAKE", 4, 0), ("PUMP", 5, 3))): table.step_lever(.62 + i * .30, steps, at, "c_kit" if name == "BRAKE" else "prop_paper", name)
        table.buttons((-.24, 0, .24), "c_know"); table.switches(b0 + .15, -1.80, guards=True); table.switches(1.80, b1 - .15, guards=True); return prop

    def engineering():
        """General engineering, in five parts: temperatures, the five drives, the screens, the two coolant loops, and the breakers, with the main one on its own."""
        title, colour, _ = POSTS["Engineer"]; prop, face, table, b0, b1 = shell("Engineer", (14.6, 15.8, *P.ENGINEERING), 2.6, title, colour, seat_of("Engineer"))
        for b in (-3.6, -1.2, 1.2, 3.6): face.plate("prop_dark", b - .015, b + .015, .86, 2.38, .03)
        face.word("INTERNAL TEMPERATURES", .075, -4.8, 2.29); face.word("DRIVES", .075, -2.4, 2.29); face.word("FLOW", .075, 2.4, 2.29); face.word("BREAKERS", .075, 4.8, 2.29)
        for i in range(10): face.column(-5.80 + i * .222, 1.36, 2.14, .3 + .05 * ((i * 7) % 9))
        for i in range(6): face.dial(-5.72 + i * .368, 1.08, .13, .2 + .1 * i)
        for i in range(5):                                                  # one column for each drive: thrust, heat, three lamps and a button to check it
            b = -3.32 + i * .46; face.word("%d" % (i + 1), .09, b, 2.15); face.dial(b, 1.89, .185, .5); face.dial(b, 1.52, .13, .3 + .06 * i); face.plate("prop_dark", b - .17, b + .17, 1.24, 1.33, .012)
            for k in range(3): face.plate("c_know", b - .15 + k * .105, b - .06 + k * .105, 1.26, 1.31, .018)
            face.plate("prop_dark", b - .09, b + .09, .98, 1.14, .02); face.plate("prop_paper", b - .07, b + .07, 1.0, 1.12, .035)
        face.word("CHECK", .045, -2.4, .925); face.screen(-1.12, 1.12, .92, 1.52); face.screen(-1.12, 1.12, 1.58, 2.36)
        for name, z, mat in (("LOOP A", 1.92, "c_fly"), ("LOOP B", 1.24, "c_know")):      # the pipes as they run, with a gauge and a valve on each branch
            for b, c, h0, h1 in ((1.38, 3.42, z + .19, z + .215), (1.38, 3.42, z - .215, z - .19), (1.38, 1.405, z - .215, z + .215), (3.395, 3.42, z - .215, z + .215)): face.plate(mat, b, c, h0, h1, .02)
            for i in range(3): face.dial(1.80 + i * .56, z + .20, .115, .4 + .1 * i)
            for i in range(3):
                b = 1.80 + i * .56; a, h = face.at(z - .20, .055); prop["c_kit"].hoop(place_e.at(a, b, h), (*place_e.r, 0), (place_e.f[0] * face.da, place_e.f[1] * face.da, face.dz), .075, .018, .018, n=16)
                for k in range(3): t = math.radians(60 * k + 15); d = [.075 * math.cos(t), .075 * math.sin(t)]; place_e.bar(prop["c_kit"], (a - d[1] * face.da, b - d[0], h - d[1] * face.dz), (a + d[1] * face.da, b + d[0], h + d[1] * face.dz), .012)
            face.word(name, .055, 2.36, z)
        face.plate("steel", 2.067, 2.092, 1.455, 1.705, .02); face.dial(2.08, 1.58, .07, .5)                       # the crossover that joins the two loops
        face.word("BUS A", .055, 3.96, 2.17); face.word("BUS B", .055, 5.66, 2.17); face.word("MAIN BREAKER", .075, 4.81, 2.14)
        for i in range(5):
            for d in (-.13, .13): face.breaker(3.96 + d, 2.00 - i * .20, (i + (d > 0)) % 4 != 3); face.breaker(5.66 + d, 2.00 - i * .20, i != 2 or d < 0)
        face.plate("prop_dark", 4.36, 5.26, 1.22, 2.05, .07); face.plate("prop_paper", 4.42, 4.60, 1.90, 1.99, .075); face.plate("c_kit", 4.42, 4.60, 1.28, 1.37, .075)                                 # the main breaker: a box, and a yoke with a grip that takes two hands
        for q in (-1, 1): p, t = face.at(1.62, .08), face.at(1.90, .30); place_e.bar(prop["steel"], (p[0], 4.81 + q * .26, p[1]), (t[0], 4.81 + q * .26, t[1]), .045); prop["steel"].disc(place_e.at(p[0], 4.81 + q * .26 - .04, p[1]), (*place_e.r, 0), .07, .08, 14)
        t = face.at(1.90, .30); place_e.bar(prop["c_kit"], (t[0], 4.81 - .32, t[1]), (t[0], 4.81 + .32, t[1]), .065); face.word("TIE", .055, 4.81, 1.14); face.breaker(4.81, 1.00, True)
        table.switches(b0 + .15, -3.75); table.switches(1.35, 3.45); table.switches(3.75, b1 - .15, guards=True); keys(prop, place_e, ((table.n, .75), (table.n + .42, .83)), -1.1, 1.1, 1)
        for i in range(5): table.step_lever(-3.32 + i * .46, 6, 3, "c_eng", "DRIVE %d" % (i + 1))
        return prop

    def navigator():
        """Her console turns the back right corner: a block on each wall, and the main screen on the diagonal between them."""
        title, colour, _ = POSTS["Navigator"]; prop = Prop("Navigator"); front, depth, height, slant = P.NAVIGATOR, P.NAVIGATOR_DEPTH, 2.2, .144; k = (height - .2 - .83) / (height - .83)

        def along(mat, profile):
            """An outline (a, z) taken along the whole edge, around the corners. a is measured from the edge toward the walls."""
            cuts = list(zip(*[[(-u, -v, z) for u, v in P.mitred(front, a)] for a, z in profile]))
            for p, q in zip(cuts, cuts[1:]): prop[mat].loft(p, q)
        along("prop", [(.30, 0), (.30, .60), (0, .69), (0, .75), (.42, .83), (depth, .83), (depth, 0)]); along("prop", [(.42, .83), (.42 + slant, height), (depth, height), (depth, .83)])
        along("c_" + colour, [(.40 + slant * k, height - .2), (.40 + slant, height + .012), (.47 + slant, height + .012), (.47 + slant * k, height - .2)])
        inner, outer = P.mitred(front, 0), P.mitred(front, depth); blocks = []
        for (p, q), face_ in zip(zip(front, front[1:]), "RCB"):              # each side has its own axes, .7 m in front of its edge like the seat
            m = ((p[0] + q[0]) / 2, (p[1] + q[1]) / 2); f = FACE[face_]; blocks.append((Place(m[0] + .7 * f[0], m[1] + .7 * f[1], 1, face_), math.dist(p, q) / 2))
        for (place, half), wide in zip(blocks, (.95, 2.4, .95)):
            line = ((.7 + .42, .83), (.7 + .42 + slant, height))
            if wide > 2: face = Panel(prop, place, *line); face.screen(-half + .06, half - .06, .92, 1.94); word(prop, place, title, .15, (.7 + .385 + slant * k, 0, height - .095), (0, 1, 0), (0, 0, 1))
            else: screens(prop, place, line, -half + .06, half - .04, 1.9, .1, (.07, .5 * k - .06)); screens(prop, place, line, -half + .06, half - .04, .86, .1, (.5 * k + .04, k - .06))
            keys(prop, place, ((.7, .75), (1.12, .83)), -half + .1, half - .1, 1 if wide > 2 else 0)
        for i, q in ((0, 1), (-1, -1)):                                     # the side panels at the two ends
            place, half = blocks[i]; b = -q * half; place.sweep(prop["prop_dark"], [(.68, .60), (.68, .78), (1.10, .87), (1.10 + slant, height + .02), (.7 + depth, height + .02), (.7 + depth, 0), (.98, 0), (.98, .60)], b - .025, b + .025)
        for i in range(3): solids.append(([(-u, -v) for u, v in (inner[i], inner[i + 1], outer[i + 1], outer[i])], 0, height))
        back = [(-u, -v) for u, v in (outer[1], outer[2], (P.X - .1, outer[2][1]), (P.X - .1, P.Y - .1), (outer[1][0], P.Y - .1))]; solids.append((back, 0, height)); prop["prop_dark"].loft([(*q, 0) for q in back], [(*q, height - .12) for q in back]); return prop

    seat_of = lambda post: Place(*P.SEATS[POSTS[post][2]])

    place_e = seat_of("Engineer")

    def finish(prop, post):
        title, _, seat = POSTS[post]; place = seat_of(post); chair(prop, place); floor_name(prop, place, title)
        if P.chair_rail(seat): rail(prop, P.chair_rail(seat), place.z)
        prop.done()
        marker("Station_" + post, place.at(0, 0, 0), "station", place.at(1, 0, 0), floor=round(place.z / L) + 1)

    # ------------------------------------------------ first floor: who flies and who keeps the ship going
    for post in ("Pilot", "Copilot_Right", "Copilot_Left"): finish(desk(post, *POSTS[post][:2], seat_of(post), 2.4, True), post)
    finish(desk("Logistics", *POSTS["Logistics"][:2], seat_of("Logistics"), 3.4), "Logistics")
    side = lambda pair, q, wall=P.WALL: (*pair, *sorted(q * v for v in wall))
    for post, box in (("Motor_Right", side(P.MOTOR, 1)), ("Motor_Left", side(P.MOTOR, -1))): finish(motor_deck(post, box), post)
    finish(engineering(), "Engineer"); finish(navigator(), "Navigator")
    for post, box in (("Radar", side(P.RADAR, -1)), ("Hull", (-15.8, -14.9, *P.HULL))): finish(wall_console(post, box, 2.2, *POSTS[post][:2], seat_of(post)), post)
    for i, (u0, u1, q) in enumerate(P.KITS, 1):                             # suits, oxygen and first aid, one set on each side
        place = Place((u0 + u1) / 2, q * 9.8, 1, "R" if q > 0 else "L"); near, far, b0, b1 = place.span(u0, u1, q * 10.8, q * 11.8); prop = Prop("Emergency_%d" % i); n = round(b1 - b0)
        place.box(prop["prop_dark"], near + .03, far, b0, b1, 0, 2.2); place.box(prop["c_kit"], near - .004, near + .03, b0, b1, 1.94, 2.2); word(prop, place, "EMERGENCY", .15, (near - .008, 0, 2.07), (0, 1, 0), (0, 0, 1))
        for j in range(n):
            c = b0 + (j + .5) * (b1 - b0) / n; place.box(prop["prop"], near, near + .03, c - .475, c + .475, .10, 1.92); place.box(prop["prop_dark"], near - .025, near, c + .36, c + .39, .9, 1.15)
            if j % 3 == 1: place.box(prop["c_kit"], near - .006, near, c - .05, c + .05, 1.35, 1.65); place.box(prop["c_kit"], near - .006, near, c - .15, c + .15, 1.45, 1.55)
        solid(place, near, far, b0, b1, 0, 2.2); prop.done()

    # the map's table and the map: lines of light for now, as wide as the hole in the glass ring
    prop = Prop("Map_Table"); t = P.TABLE
    prop["prop"].lathe((0, 0, 0), [(t * .72, 0), (t * .72, .12), (t * .62, .2), (t * .62, .70), (t, .80), (t, .93), (t - .05, .95)], 48); prop["c_know"].lathe((0, 0, 0), [(t + .008, .835), (t + .008, .885)], 48, caps=False)
    prop["prop_screen"].lathe((0, 0, 0), [(t - .16, .94), (t - .16, .957)], 48); prop["map"].hoop((0, 0, .962), (1, 0, 0), (0, 1, 0), t - .22, .02, .008, n=48); prop["prop_dark"].lathe((0, 0, 0), [(.22, .95), (.18, 1.0)], 24); prop.done()
    prop = Prop("Map"); c = (0, 0, P.MAP_Z); r = P.MAP - .02
    for k in range(-2, 3): e = math.radians(30 * k); prop["map"].hoop((0, 0, P.MAP_Z + r * math.sin(e)), (1, 0, 0), (0, 1, 0), r * math.cos(e), .022 if k else .04, .022, n=72)
    for k in range(6): e = math.radians(30 * k); prop["map"].hoop(c, (math.cos(e), math.sin(e), 0), (0, 0, 1), r, .018, .018, n=72)
    prop["map"].loft([(.34, 0, P.MAP_Z), (-.2, -.13, P.MAP_Z), (-.2, .13, P.MAP_Z)], [(.30, 0, P.MAP_Z + .06), (-.2, -.06, P.MAP_Z + .10), (-.2, .06, P.MAP_Z + .10)]); prop.done()      # the Lumen, pointing to the front

    # ------------------------------------------------ second floor: the weapon benches beside the two consoles, and communications
    finish(desk("Communications", *POSTS["Communications"][:2], seat_of("Communications"), 2.6), "Communications")
    for q in (1, -1):
        for e in (-1, 1):
            name = "%s_Guns_%s" % ("Front" if e < 0 else "Rear", "Right" if q > 0 else "Left"); place = Place(e * P.STOP, q * P.RAIL_V, 2, "R" if q > 0 else "L")
            prop = wall_console(name, (e * P.STOP - 1.75, e * P.STOP + 1.75, *sorted((q * 10.9, q * 11.7))), 1.6, "FRONT GUNS" if e < 0 else "REAR GUNS", "gun", place); prop.done()
            marker("Stop_" + name, place.at(0, 0, 0), "station", place.at(1, 0, 0), floor=2)      # where the chair stops on the rail

    # ------------------------------------------------ third floor: the two big guns, the firing globes and the virtual pilots
    for e, name in ((-1, "Top_Gun"), (1, "Rear_Gun")):                      # mechanical and hydraulic: levers, wheels, gauges and pressure bottles, with two seats
        place = Place(e * abs(P.SEATS["Arma de trás 1"][0]), 0, 3, "F" if e < 0 else "B"); near, far, b0, b1 = place.span(*sorted(e * d for d in P.GUN["depth"]), -P.GUN["half"], P.GUN["half"]); prop = Prop(name); n = near
        place.sweep(prop["prop"], [(n + .30, 0), (n + .30, .58), (n, .66), (n, .72), (n + .45, .82), (far, .82), (far, 0)], b0, b1); place.sweep(prop["prop"], [(n + .5, .82), (n + .62, 1.5), (far, 1.5), (far, .82)], -1.45, 1.45)
        place.sweep(prop["c_gun"], [(n + .575, 1.33), (n + .60, 1.512), (n + .68, 1.512), (n + .68, 1.33)], -1.43, 1.43); word(prop, place, name.replace("_", " ").upper(), .14, (n + .57, 0, 1.425), (0, 1, 0), (0, 0, 1))
        dials(prop, place, n + .555, 1.09, -1.4, 1.4, .15, .42)
        for q in (-1, 1):
            for j in range(2):                                              # capacitors and pressure, in the console's own wings
                p = place.at(n + .55 + .38 * j, q * (1.70 + .24 * (j % 2)), 0); prop["prop_dark"].lathe(p, [(.15, .80), (.15, 1.36), (.09, 1.47), (.04, 1.5)], 14); prop["c_gun"].lathe(p, [(.156, 1.12), (.156, 1.18)], 14, caps=False)
            c = q * .75; prop["prop_dark"].hoop(place.at(n + .20, c, 1.0), (place.r[0], place.r[1], 0), (-place.f[0] * .5, -place.f[1] * .5, .866), .19, .035, .035, n=20); place.bar(prop["prop_dark"], (n + .30, c, .76), (n + .20, c, 1.0), .05)
            for j in (-1, 1): place.bar(prop["prop_dark"], (n + .16, c + j * .42, .74), (n + .08, c + j * .42, 1.06), .03); place.box(prop["c_gun"], n + .045, n + .115, c + j * .42 - .035, c + j * .42 + .035, 1.03, 1.12)
        solid(place, near, far, b0, b1, 0, 1.5); prop.done()
        for i in (1, 2): post = "%s_%d" % (name, i); finish(Prop("%s_Seat_%d" % (name, i)), post)
    for q, where in ((1, "Right"), (-1, "Left")):
        prop = Prop("Globe_" + where); c = (0, -q * P.RAIL_V, P.GLOBE_Z); r = P.GLOBE - .03
        for k in range(-2, 3): e = math.radians(28 * k); prop["prop_dark" if k else "c_gun"].hoop((0, c[1], c[2] + r * math.sin(e)), (1, 0, 0), (0, 1, 0), r * math.cos(e), .05, .05, n=48)
        for k in range(4): e = math.radians(45 * k + 22.5); prop["prop_dark"].hoop(c, (math.cos(e), math.sin(e), 0), (0, 0, 1), r, .045, .045, n=48)
        for k in range(4): e = math.radians(45 + 90 * k); d = (math.cos(e), math.sin(e)); prop["prop"].bar((1.02 * d[0], c[1] + 1.02 * d[1], 2 * L), (1.30 * d[0], c[1] + 1.30 * d[1], P.GLOBE_Z - .90), .09)
        prop.done(); marker("Globe_%s_Centre" % where, c, "station", (0, c[1] - q, c[2]), floor=3)
    for q in (1, -1):
        for e in (-1, 1):
            name = "Hangar_%s_%s" % ("Front" if e < 0 else "Rear", "Right" if q > 0 else "Left"); prop = Prop(name); shell = [(-.75, 0), (-.75, .45), (-.35, 1.15), (.55, 1.42), (1.45, 1.30), (1.45, 0)]
            for i in range(P.PODS):
                post = "Piloto virtual %d%d%d" % (q > 0, e > 0, i + 1); place = Place(*P.SEATS[post])
                for b in (-.77, .77): place.sweep(prop["prop"], shell, b - .03, b + .03)
                place.sweep(prop["prop"], [(.62, 0), (.62, .55), (.95, .72), (1.45, .72), (1.45, 0)], -.74, .74); place.box(prop["prop"], 1.38, 1.45, -.74, .74, .72, 1.30); place.sweep(prop["c_fly"], [(-.75, .45), (-.35, 1.15), (-.35, 1.19), (-.78, .47)], -.80, -.74); place.sweep(prop["c_fly"], [(-.75, .45), (-.35, 1.15), (-.35, 1.19), (-.78, .47)], .74, .80)
                place.box(prop["prop_screen"], 1.355, 1.38, -.68, .68, .80, 1.24); place.sweep(prop["prop_screen"], [(.66, .58), (.93, .72), (.93, .735), (.66, .595)], -.5, .5)
                for b in (-.42, .42): place.bar(prop["prop_dark"], (.24, b, .60), (.21, b, .84), .035)
                chair(prop, place, 1.1); rail(prop, P.chair_rail(post), place.z); solid(place, -.75, 1.45, -.80, -.74, 0, 1.42); solid(place, -.75, 1.45, .74, .80, 0, 1.42); solid(place, .62, 1.45, -.74, .74, 0, 1.3)
                marker("Station_%s_%d" % (name, i + 1), place.at(0, 0, 0), "station", place.at(1, 0, 0), floor=3)
            middle = Place(e * (P.FIRST_POD + P.POD * P.PODS / 2), q * 10.3, 3, "R" if q > 0 else "L"); word(prop, middle, name.replace("_", " ").upper(), .24, (-1.3, 0, .007), (0, 1, 0), (1, 0, 0)); prop.done()
    return solids
