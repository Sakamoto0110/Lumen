"""Draws the plans of the bridge that the owner approved on 2026-12-30: one sheet for each floor and two sections, to scale.

    python assets/cdc_room/source/draw_plans.py

It writes bridge-*.svg into gdd/Autoria/Intermediates/blueprints/atual and prints what it checks: whether things fit, and who sees
whom. It needs no Blender. The labels are in Portuguese, as the owner approved them.

Metres, in the ship's directions. u runs along the ship, with the front at -u. v runs across it, with the right side at +v. z is the
height above the first floor. In build_room.py, x = -u and y = -v. The shell of the room, the diagonal stairs and the captain's room
come from build_room.py. The rest is here, and build_room.py and furniture.py read it, so the room and the plans always agree.
"""
import ast
import math
import os
import random

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "..", "gdd", "Autoria", "Intermediates", "blueprints", "atual")
STAMP = "APROVADA · 30/12/2026"


def room():
    """The sizes at the top of build_room.py, read without running it, because it needs Blender."""
    found = {}
    for node in ast.parse(open(os.path.join(HERE, "build_room.py"), encoding="utf-8").read()).body:
        if not isinstance(node, ast.Assign): continue
        target, value = node.targets[0], node.value
        if isinstance(target, ast.Tuple) and [getattr(e, "id", "") for e in target.elts] == ["W", "D", "H"]: found["size"] = ast.literal_eval(value)
        elif isinstance(target, ast.Name) and target.id in ("LEVEL", "RING", "STAIRS", "CAPTAIN"):
            found[target.id] = {k.arg: ast.literal_eval(k.value) for k in value.keywords} if isinstance(value, ast.Call) else ast.literal_eval(value)
    return found


R = room(); (W, D, H), L, RING, STAIRS, CAPTAIN = R["size"], R["LEVEL"], R["RING"], R["STAIRS"], R["CAPTAIN"]
X, Y = W / 2, D / 2; IU, IV = X - RING, Y - RING                        # half sizes of the room and of its open middle
SLAB, EYE, STANDING = .36, 1.2, 1.65                                    # thickness of the rings; eyes of someone seated and of someone standing


def across(pair): return tuple(sorted(-y for y in pair))                # from build_room.py's y to v


# The captain: his window, his door and his room (v), how far it reaches behind the wall (u), and where he stands in it
WINDOW, DOOR, OFFICE, DEPTH = across(CAPTAIN["window"]), across(CAPTAIN["door"]), across(CAPTAIN["ends"]), (X + .2, X + .2 + CAPTAIN["depth"])
SILL, HEAD = L + CAPTAIN["sill"], L + CAPTAIN["head"]
CAPTAIN_EYE = (-CAPTAIN["post"][0], -CAPTAIN["post"][1], L + STANDING)

# The map: a sphere of light over a table on the first floor, as wide as the open middle of the glass ring around it
MAP, MAP_Z, TABLE = 3.0, 4.2, 1.2
HOLE, RIM = 3.2, 4.6                                                    # the glass ring on the second floor: its inner and outer radius
WALKWAY = (1.5, 2.55)                                                   # glass too, straight from the captain's door to the ring (v)
POST = (HOLE + RIM) / 2                                                 # where the captain walks on it
CAPTAIN_STAIRS = dict(half=1.0, risers=20, tread=.25)                   # straight, on the axis of the map, from the second floor's ring down
FOOT = IU - (CAPTAIN_STAIRS["risers"] - 1) * CAPTAIN_STAIRS["tread"]    # where it reaches the first floor

# The chair: a rail beside the consoles on each side, and one across the room
RAIL_V, RAIL_END, STOP = 9.8, 11.6, 9.5
BRIDGE, BRIDGE_DECK = .6, .12                                           # the footbridge beside the rail across: half width and thickness. Over the map only the rail goes on
CONSOLE = ((-3.0, 10.62), (-1.4, 10.9), (1.4, 10.9), (3.0, 10.62)); CONSOLE_DEPTH = .8      # the edge toward the chair (u, v): straight, with the ends turned 10 degrees
GLOBE, GLOBE_Z = 1.6, 2 * L + 1.72                                      # over each console, on the third floor
LADDER = (13.2, RAIL_V)

# The diagonal stairs: two flights over each other, beside the ring, at the front on the right and at the back on the left
RUN = (STAIRS["risers"] - 1) * STAIRS["tread"]; TOP = IU - .2 - RUN; LANE = (IV - .1 - STAIRS["width"], IV - .1); TOWERS = ((-1, 1), (1, -1))

# Consoles along the walls of the first floor, from the owner's drawing, and what stands against them
WALL = (10.9, 11.8); MOTOR, RADAR, ENGINEERING, HULL = (-3.4, 3.4), (-14.2, -6.2), (-5.3, 6.7), (-4.2, 4.2)
NAVIGATOR, NAVIGATOR_DEPTH = ((11.2, 10.9), (13.2, 10.9), (14.9, 9.2), (14.9, 7.2)), .9      # her console turns the back right corner: its edge toward the chair, a block on each wall and the diagonal between them
KITS = ((5.0, 13.0, -1), (-14.2, -6.4, 1))
GUN = dict(half=2.2, depth=(14.65, 15.8))                               # the consoles of the top gun and of the rear gun, with two seats each
PODS, POD, FIRST_POD = 4, 2.15, 3.1                                     # virtual pilots: for each hangar, the room each one takes along the wall, and where the first starts

# name: u, v, floor, the way the seat faces: front, back, right, left, or the back right corner
SEATS = {
    "Piloto": (4.6, 0, 1, "F"), "Piloto auxiliar 1": (-5.0, 2.45, 1, "B"), "Piloto auxiliar 2": (-5.0, -2.45, 1, "B"),
    "Motor direito": (0, 10.2, 1, "R"), "Motor esquerdo": (0, -10.2, 1, "L"), "Navegadora": (13.555, 9.555, 1, "C"),
    "Comandante dos radares": (-10.2, -10.2, 1, "L"), "Engenheiro": (13.9, .7, 1, "B"), "Casco e avarias": (-13.9, 0, 1, "F"), "Logística": (0, 5.6, 1, "L"),
    "Comunicações": (13.9, -2.8, 2, "F"), "CDC direito": (0, RAIL_V, 2, "R"), "CDC esquerdo": (0, -RAIL_V, 2, "L"),
    "Canhão de cima 1": (-14.1, -.75, 3, "F"), "Canhão de cima 2": (-14.1, .75, 3, "F"), "Arma de trás 1": (14.1, -.75, 3, "B"), "Arma de trás 2": (14.1, .75, 3, "B"),
}
CDC = ("CDC direito", "CDC esquerdo")
# Every chair rides a rail of its own along its console, so that nobody comes loose (2026-12-30): how far it goes to each side of the
# seat, or its points (u, v). The two seats of a gun share one, and each virtual pilot's goes from the way in to the screens
CHAIR_RAILS = {"Piloto": .8, "Piloto auxiliar 1": .8, "Piloto auxiliar 2": .8, "Logística": 1.3, "Comunicações": .9, "Motor direito": 2.9, "Motor esquerdo": 2.9, "Casco e avarias": 3.7,
               "Navegadora": ((11.6, 10.2), (12.91, 10.2), (14.2, 8.91), (14.2, 7.6)), "Comandante dos radares": ((-13.7, -10.2), (-6.7, -10.2)), "Engenheiro": ((13.9, -4.8), (13.9, 6.2)),
               "Canhão de cima 1": ((-14.1, -1.8), (-14.1, 1.8)), "Arma de trás 1": ((14.1, -1.8), (14.1, 1.8))}
for q in (1, -1):
    for e in (-1, 1):
        for i in range(PODS): SEATS["Piloto virtual %d%d%d" % (q > 0, e > 0, i + 1)] = (e * (FIRST_POD + POD * (i + .5)), q * 10.3, 3, "R" if q > 0 else "L")


def chair_rail(name):
    """The rail of a chair, as points (u, v), or nothing when it has none of its own."""
    u, v, _, face = SEATS[name]; way = CHAIR_RAILS.get(name)
    if "virtual" in name: return ((u, v - math.copysign(.65, v)), (u, v))
    if way is None or isinstance(way, tuple): return way or ()
    return ((u, v - way), (u, v + way)) if face in "FB" else ((u - way, v), (u + way, v))


def mitred(path, off):
    """A path moved off to its left, corners and all. For the navigator's console, positive is toward the walls."""
    left = [((a[1] - b[1]) / math.dist(a, b), (b[0] - a[0]) / math.dist(a, b)) for a, b in zip(path, path[1:])]; out = []
    for i, (u, v) in enumerate(path):
        p, q = left[max(i - 1, 0)], left[min(i, len(left) - 1)]; k = off / (1 + p[0] * q[0] + p[1] * q[1]); out.append((u + k * (p[0] + q[0]), v + k * (p[1] + q[1])))
    return out


# ---------------------------------------------------------------- drawing
K, MX, MY = 38, 96, 128                                                 # pixels in a metre, and the margins
WIDE, TALL = int(2 * MX + (2 * X + CAPTAIN["depth"] + .6) * K), int(MY + 2 * Y * K + 150)
STYLE = """<style>text{fill:#222;font-family:'Segoe UI',Arial,sans-serif}.t{font-size:25px;font-weight:600}.sub{font-size:16.5px;fill:#555}.b{font-size:16px;font-weight:600}.n{font-size:14px;fill:#555}
.floor{fill:#eef1f4;stroke:none}.void{fill:#fff;stroke:#9aa3ad;stroke-width:1.2}.wall{fill:#3b444e}.ghost{fill:none;stroke:#9aa3ad;stroke-width:1.4;stroke-dasharray:7 5}.edge{fill:none;stroke:#59636e;stroke-width:2.4}
.cdc{fill:#f3b9b0;stroke:#a33025;stroke-width:1.8}.fly{fill:#b7d2f2;stroke:#2f5f9e;stroke-width:1.8}.know{fill:#ffe08a;stroke:#a07800;stroke-width:1.8}.gun{fill:#d9a3b4;stroke:#7a2340;stroke-width:1.8}
.cap{fill:#d8ccec;stroke:#5b4291;stroke-width:1.8}.eng{fill:#d3e6b5;stroke:#5b7f2a;stroke-width:1.8}.motor{fill:#f6c9a0;stroke:#a35a24;stroke-width:1.8}.kit{fill:#dfe3e8;stroke:#5f6b77;stroke-width:1.8}
.sug{fill:#fff;stroke:#777;stroke-width:1.6;stroke-dasharray:6 4}.stair{fill:#e2d3a4;stroke:#8a6d00;stroke-width:1.4}.lad{fill:#8a6d00;stroke:#5c4900}.rail{fill:none;stroke:#1d7f74;stroke-width:7;stroke-linecap:round}
.rail2{fill:none;stroke:#fff;stroke-width:2.2}.track{fill:none;stroke:#1d7f74;stroke-width:3.4;stroke-linecap:round;stroke-linejoin:round}.globe{fill:#1d7f74;fill-opacity:.13;stroke:#1d7f74;stroke-width:2;stroke-dasharray:8 5}.map{fill:#ffb347;fill-opacity:.16;stroke:#c97a10;stroke-width:2;stroke-dasharray:3 6}
.table{fill:#ffd08a;stroke:#c97a10;stroke-width:2}.pane{fill:#cdeefb;fill-opacity:.75;stroke:#2a7fb0;stroke-width:2}.glass{fill:#7fd3ff;stroke:#2a7fb0}.door{fill:#fff;stroke:#222;stroke-width:1.8}
.hatch{fill:#fff;stroke:#1d7f74;stroke-width:2}.chair{fill:#2b333c;stroke:#fff;stroke-width:1.5}.sight{stroke:#5b4291;stroke-width:1.6;stroke-dasharray:3 5;fill:none}.lead{stroke:#666;stroke-width:1.1;fill:none}</style>"""
SEAT = '<path d="M-10,-11 h14 l10,11 l-10,11 h-14 z" class="chair"/>'


def px(u): return MX + (u + X) * K
def py(v): return MY + (Y - v) * K


class Sheet:
    def __init__(s, title, note, width=WIDE, height=TALL):
        s.width, s.height, s.out = width, height, ["<title>%s</title>" % title, STYLE, '<rect width="%d" height="%d" fill="#fff"/>' % (width, height)]
        s.words(MX, 42, title, "t"); s.words(MX, 69, note, "sub"); s.words(width - 40, 42, STAMP, "n", "end")

    def add(s, code): s.out.append(code)
    def words(s, x, y, text, look="b", anchor="start"): s.add('<text x="%.1f" y="%.1f" class="%s" text-anchor="%s">%s</text>' % (x, y, look, anchor, text))
    def shape(s, points, look, tag="polygon"): s.add('<%s points="%s" class="%s"/>' % (tag, " ".join("%.1f,%.1f" % p for p in points), look))

    def upright(s, x, y, text):
        s.add('<g transform="translate(%.1f %.1f) rotate(-90)"><text class="b" text-anchor="middle" y="5">%s</text></g>' % (x, y, text))

    def save(s, name):
        head = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 %d %d" width="%d" height="%d">' % (s.width, s.height, s.width, s.height)
        with open(os.path.join(OUT, name + ".svg"), "w", encoding="utf-8", newline="\n") as f: f.write("\n".join([head, *s.out, "</svg>", ""]))


class Plan(Sheet):
    """One floor, seen from above, with the front of the ship on the left."""
    def __init__(s, floor, title, note):
        super().__init__(title, note); s.box(-X, X, -Y, Y, "floor")
        if floor == 1: s.box(-IU, IU, -IV, IV, "ghost")
        else: s.box(-IU, IU, -IV, IV, "void"); s.box(-IU, IU, -IV, IV, "edge")
        for box in ((-X - .2, X + .2, Y, Y + .2), (-X - .2, X + .2, -Y - .2, -Y), (-X - .2, -X, -Y, Y), (X, X + .2, -Y, Y)): s.box(*box, "wall")
        s.words(px(0), py(Y) - 18, "lado direito da nave", "n", "middle"); s.words(px(0), py(-Y) + 32, "lado esquerdo da nave", "n", "middle"); s.upright(px(-X) - 31, py(0), "FRENTE DA NAVE ▲")
        s.add('<path d="M%.1f,%.1f v8 h%.1f v-8" fill="none" stroke="#222" stroke-width="1.8"/>' % (px(X) - 5 * K, py(-Y) + 18, 5 * K)); s.words(px(X) - 2.5 * K, py(-Y) + 46, "5 m", "n", "middle")

    def text(s, u, v, text, look="b", anchor="middle"): s.words(px(u), py(v) + 5, text, look, anchor)
    def box(s, u0, u1, v0, v1, look): s.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="%s"/>' % (px(u0), py(v1), (u1 - u0) * K, (v1 - v0) * K, look))
    def disc(s, u, v, radius, look): s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="%s"/>' % (px(u), py(v), radius * K, look))
    def poly(s, points, look): s.shape([(px(u), py(v)) for u, v in points], look)
    def line(s, points, look): s.shape([(px(u), py(v)) for u, v in points], look, "polyline")

    def seat(s, name):
        u, v, _, look = SEATS[name]; s.add('<g transform="translate(%.1f %.1f) rotate(%d)">%s</g>' % (px(u), py(v), {"F": 180, "B": 0, "R": -90, "L": 90, "C": -45}[look], SEAT))

    def tracks(s, floor):
        for name in SEATS:
            if SEATS[name][2] == floor and chair_rail(name): s.line(chair_rail(name), "track")

    def desk(s, name, look, width):
        """A seat with its desk in front of it."""
        u, v, _, face = SEATS[name]; q = -1 if face in "FL" else 1; near, far = .55, 1.35
        if face in "FB": s.box(*sorted((u + q * near, u + q * far)), v - width / 2, v + width / 2, look)
        else: s.box(u - width / 2, u + width / 2, *sorted((v + q * near, v + q * far)), look)
        s.seat(name)

    def towers(s, floor):
        for e, q in TOWERS:
            lane = sorted(q * v for v in LANE); s.box(*sorted((e * (IU - .2), e * TOP)), *lane, "stair")
            for i in range(1, STAIRS["risers"] - 1): u = e * (IU - .2 - i * STAIRS["tread"]); s.line([(u, lane[0]), (u, lane[1])], "lead")
            s.box(*sorted((e * TOP, e * (TOP - STAIRS["landing"]))), *lane, "ghost" if floor == 1 else "stair"); s.arrow(e * (IU - .6), e * (TOP + .4), sum(lane) / 2)

    def captain_stairs(s):
        half = CAPTAIN_STAIRS["half"]; s.box(FOOT, IU, -half, half, "stair")
        for i in range(1, CAPTAIN_STAIRS["risers"] - 1): u = IU - i * CAPTAIN_STAIRS["tread"]; s.line([(u, -half), (u, half)], "lead")
        s.arrow(IU - .35, FOOT + .35, 0)

    def arrow(s, u0, u1, v):
        q = 1 if u1 > u0 else -1; s.add('<path d="M%.1f,%.1f H%.1f m%d,-7 l%d,7 l%d,7" fill="none" stroke="#5c4900" stroke-width="2.4"/>' % (px(u0), py(v), px(u1), -9 * q, 9 * q, -9 * q))

    def ladders(s):
        for e in (1, -1):
            for q in (1, -1): s.box(e * LADDER[0] - .4, e * LADDER[0] + .4, q * LADDER[1] - .4, q * LADDER[1] + .4, "lad"); s.text(e * 13.4, q * (LADDER[1] + .75), "escada vertical", "n")

    def glass(s):
        """The captain's walkway and the ring around the map, in one outline."""
        a, b = math.asin(WALKWAY[0] / RIM), math.asin(WALKWAY[1] / RIM) - 2 * math.pi
        out = [(IU, WALKWAY[1]), (IU, WALKWAY[0])] + [(RIM * math.cos(a + (b - a) * i / 90), RIM * math.sin(a + (b - a) * i / 90)) for i in range(91)]
        hole = [(HOLE * math.cos(i * math.pi / 45), HOLE * math.sin(i * math.pi / 45)) for i in range(90)]
        s.add('<path d="%s" class="pane" fill-rule="evenodd"/>' % " ".join("M" + " L".join("%.1f,%.1f" % (px(u), py(v)) for u, v in ring) + " Z" for ring in (out, hole)))
        for q in (1, -1):                                               # he can walk around it
            way = [(POST * math.cos(q * t), POST * math.sin(q * t)) for t in (.22 + i * .05 for i in range(19))]; s.line(way, "sight"); (u0, v0), (u1, v1) = way[-2:]
            s.add('<path d="M-9,-5 L0,0 L-9,5" fill="none" stroke="#5b4291" stroke-width="2" transform="translate(%.1f %.1f) rotate(%.0f)"/>' % (px(u1), py(v1), math.degrees(math.atan2(v0 - v1, u1 - u0))))

    def legend(s, *items):
        x, y = MX, s.height - 34
        for look, text in items:
            if look == "rail": s.add('<path d="M%.1f,%.1f h26" class="rail"/><path d="M%.1f,%.1f h26" class="rail2"/>' % (x, y - 6, x, y - 6))
            elif look == "chair": s.add('<g transform="translate(%.1f %.1f)">%s</g>' % (x + 13, y - 6, SEAT))
            else: s.add('<rect x="%.1f" y="%.1f" width="26" height="17" class="%s"/>' % (x, y - 14, look))
            s.words(x + 34, y, text, "n"); x += 34 + len(text) * 7.0 + 28


class Section(Sheet):
    """A cut. a runs along the cut: v in the one across the ship, and u in the one along it."""
    def __init__(s, title, note, width, half): super().__init__(title, note, width, 700); s.half = half; s.shell()
    def x(s, a): return MX + (a + s.half) * K
    def y(s, z): return 620 - z * K
    def box(s, a0, a1, z0, z1, look): s.add('<rect x="%.1f" y="%.1f" width="%.1f" height="%.1f" class="%s"/>' % (s.x(a0), s.y(z1), (a1 - a0) * K, (z1 - z0) * K, look))
    def text(s, a, z, text, look="b", anchor="middle"): s.words(s.x(a), s.y(z), text, look, anchor)
    def disc(s, a, z, radius, look): s.add('<circle cx="%.1f" cy="%.1f" r="%.1f" class="%s"/>' % (s.x(a), s.y(z), radius * K, look))
    def shell(s): h = s.half; s.box(-h, h, 0, H, "floor"); s.box(-h - .2, h + .2, -.2, 0, "wall"); s.box(-h - .2, h + .2, H, H + .2, "wall"); s.disc(0, MAP_Z, MAP, "map")

    def person(s, a, z, eye=EYE):
        s.add('<circle cx="%.1f" cy="%.1f" r="7.5" class="chair"/><path d="M%.1f,%.1f v%.1f" stroke="#2b333c" stroke-width="10" stroke-linecap="round"/>' % (s.x(a), s.y(z + eye), s.x(a), s.y(z + eye - .28), (eye - .7) * K))

    def table(s): s.box(-TABLE, TABLE, 0, .95, "table"); s.text(0, .35, "mesa"); s.text(0, 6.5, "mapa"); s.text(0, 2.3, "esfera de 6 m", "n")
    def floors(s, first, rest):
        for i, name in enumerate(("1º andar", "2º andar · CDC", "3º andar")): s.text(rest if i else first, i * L + 3.2, name, "sub", "start")


# ---------------------------------------------------------------- who sees whom
def slabs():
    """What hides one post from another: the rings, the footbridge and the rail over the map. The map is light and the captain's floor is glass."""
    rings = [(-X, X, IV, Y), (-X, X, -Y, -IV), (-X, -IU, -IV, IV), (IU, X, -IV, IV)]
    return ([(*r, z - SLAB, z) for z in (L, 2 * L) for r in rings] + [(-BRIDGE, BRIDGE, *sorted((q * RIM, q * IV)), L - BRIDGE_DECK, L) for q in (1, -1)]
            + [(q * .39 - .06, q * .39 + .06, -HOLE, HOLE, L - BRIDGE_DECK, L) for q in (1, -1)])


SLABS = slabs()


def blocked(p, q, box):
    t0, t1 = 0.0, 1.0
    for i in range(3):
        a, b, d = box[2 * i], box[2 * i + 1], q[i] - p[i]
        if abs(d) < 1e-9:
            if not a < p[i] < b: return False
        else: near, far = sorted(((a - p[i]) / d, (b - p[i]) / d)); t0, t1 = max(t0, near), min(t1, far)
    return t1 - t0 > 1e-6


def clear(p, q, boxes=SLABS): return not any(blocked(p, q, b) for b in boxes)
def eye(name): u, v, floor, _ = SEATS[name]; return u, v, (floor - 1) * L + EYE


def from_window(name):
    """From where the captain stands in his room, through his window."""
    q = eye(name); t = (X + .1 - CAPTAIN_EYE[0]) / (q[0] - CAPTAIN_EYE[0]); v, z = (CAPTAIN_EYE[i] + t * (q[i] - CAPTAIN_EYE[i]) for i in (1, 2))
    return WINDOW[0] < v < WINDOW[1] and SILL < z < HEAD and clear(CAPTAIN_EYE, q)


def on_ring(degrees): return POST * math.cos(math.radians(degrees)), POST * math.sin(math.radians(degrees)), L + STANDING


def check():
    crew = [n for n in SEATS if "virtual" not in n]; ride = lambda d: 2 * math.sqrt(d / (.15 * 9.81))      # the chair speeds up and slows down at a gentle 0.15 g
    fits = {"ladder beside the rail": LADDER[0] - .4 - RAIL_END, "pods before the ladder": LADDER[0] - .4 - FIRST_POD - POD * PODS, "globe under the ceiling's beams": H - .33 - GLOBE_Z - GLOBE,
            "globe over its floor": GLOBE_Z - GLOBE - 2 * L, "globe to the wall": Y - RAIL_V - GLOBE, "way behind the chair": RAIL_V - .45 - IV, "captain's stairs to the pilot's back": FOOT - SEATS["Piloto"][0] - .45,
            "captain's stairs to communications": -CAPTAIN_STAIRS["half"] - SEATS["Comunicações"][1] - 1.3, "map inside the ring": HOLE - MAP, "headroom under the second floor": L - SLAB, "navigator's console to engineering's": min(v for _, v in NAVIGATOR) - ENGINEERING[1], "navigator's console to the back wall": X - max(u for u, _ in mitred(NAVIGATOR, NAVIGATOR_DEPTH))}
    for name, gap in fits.items(): print("%-38s %.2f m" % (name, gap)); assert gap > 0, name
    print("chair: console to console %.1f s, console to a stop %.1f s, up to the globe %.1f s" % (ride(2 * RAIL_V), ride(STOP), ride(GLOBE_Z - L - EYE)))
    print("not seen from the captain's window:", ", ".join(n for n in crew if not from_window(n)))
    print("navigator's console: %.1f m along its edge" % sum(math.dist(a, b) for a, b in zip(NAVIGATOR, NAVIGATOR[1:])))
    around = {w: [n for n in crew if clear(on_ring(w), eye(n))] for w in range(0, 360, 15)}
    print("not seen from his place on the ring:", ", ".join(n for n in crew if n not in around[0]), "| walking around it he sees", len(set(sum(around.values(), []))), "of", len(crew))
    for c in CDC: print("%s, turning the chair, sees: %s" % (c, ", ".join(n for n in crew if n not in CDC and clear(eye(c), eye(n)))))
    assert all(clear(eye(c), on_ring(w)) for c in CDC for w in around), "a console loses sight of the captain"
    random.seed(1); points = [p for p in ([random.uniform(-MAP, MAP) for _ in range(3)] for _ in range(6000)) if sum(x * x for x in p) < MAP * MAP]
    print("of the map, hidden by the rail and the footbridge:", {n: "%.0f%%" % (100 * sum(not clear(eye(n), (u, v, MAP_Z + z), SLABS[8:]) for u, v, z in points) / len(points)) for n in ("Piloto", "Piloto auxiliar 1", "Navegadora", "Comandante dos radares")})


# ---------------------------------------------------------------- the sheets
def first_floor():
    s = Plan(1, "Ponte · 1º andar: quem voa e quem mantém a nave", "Pilotos em volta do mapa. Nas paredes, os consoles grandes. A navegadora e os radares ficam em lados opostos."); s.towers(1); s.captain_stairs(); s.tracks(1)
    s.disc(0, 0, MAP, "map"); s.disc(0, 0, TABLE, "table"); s.text(0, .1, "MESA DO"); s.text(0, -.38, "MAPA"); s.text(0, 2.0, "o mapa sobe pelo vão", "n"); s.text(0, -2.2, "esfera de 6 m", "n")
    for name in ("Piloto", "Piloto auxiliar 1", "Piloto auxiliar 2"): s.desk(name, "fly", 2.4)
    s.text(5.1, -.95, "PILOTO", "b", "start"); s.text(5.1, -1.4, "principal", "n", "start"); s.text(-5.4, 4.2, "piloto auxiliar"); s.text(-5.4, -4.55, "piloto auxiliar")
    s.desk("Logística", "know", 3.4); s.text(2.0, 5.0, "LOGÍSTICA", "b", "start"); s.text(2.0, 4.55, "munição, peças, combustível", "n", "start")
    for (a, b), q, look, name, label in ((MOTOR, 1, "motor", "Motor direito", "MOTOR DA TORRETA DIREITA"), (MOTOR, -1, "motor", "Motor esquerdo", "MOTOR DA TORRETA ESQUERDA"),
                                         (RADAR, -1, "know", "Comandante dos radares", "COMANDANTE DOS RADARES")):
        s.box(a, b, *sorted(q * v for v in WALL), look); s.text((a + b) / 2, q * sum(WALL) / 2, label); s.seat(name)
    s.poly([*NAVIGATOR, *mitred(NAVIGATOR, NAVIGATOR_DEPTH)[::-1]], "know"); s.seat("Navegadora"); s.add('<g transform="translate(%.1f %.1f) rotate(45)"><text class="b" text-anchor="middle" y="5">NAVEGADORA</text></g>' % (px(14.37), py(10.37)))
    s.text(7.3, 11.3, "parede livre, 7,8 m", "n")
    s.box(14.6, 15.8, *ENGINEERING, "eng"); s.upright(px(15.2), py(sum(ENGINEERING) / 2), "ENGENHARIA GERAL"); s.seat("Engenheiro"); s.text(13.9, -5.75, "12 m, o maior", "n")
    s.box(-15.8, -14.9, *HULL, "eng"); s.upright(px(-15.35), py(0), "CASCO E AVARIAS"); s.seat("Casco e avarias")
    for a, b, q in KITS: s.box(a, b, *sorted((q * 10.8, q * 11.8)), "kit"); s.text((a + b) / 2, q * 11.3, "trajes, oxigênio e emergência")
    s.box(-X - .2, -X, -9.6, -8.2, "door"); s.text(-X + .3, -8.9, "porta para a sala da engenharia, sugestão", "n", "start"); s.text(-IU + .2, -IV + .35, "borda dos andares de cima", "n", "start")
    s.text(-8.6, 8.55, "escada ao 2º andar", "n"); s.text(8.6, -8.55, "escada ao 2º andar", "n"); s.text(9.6, 1.4, "ESCADA DO CAPITÃO")
    for i, line in enumerate(("a sala do capitão", "fica um andar", "acima")): s.words(px(X) + 14, py(OFFICE[1]) + 16 + 18 * i, line, "n")
    s.legend(("fly", "pilotos"), ("motor", "motor da torreta"), ("know", "informação e logística"), ("eng", "engenharia e casco"), ("kit", "emergência"), ("map", "mapa"), ("stair", "escada"), ("rail", "trilho da cadeira"), ("chair", "assento")); s.save("bridge-floor-1")


def second_floor():
    s = Plan(2, "Ponte · 2º andar: o CDC, quem luta", "Durante operações, o capitão fica no anel em volta do mapa. A cadeira cruza pelo meio."); s.towers(2); s.captain_stairs(); s.tracks(2); s.disc(0, 0, MAP, "map")
    end = math.sqrt(RIM ** 2 - BRIDGE ** 2)
    for q in (1, -1):
        s.box(-BRIDGE, BRIDGE, *sorted((q * end, q * IV)), "floor")
        for w in (1, -1): s.line([(w * BRIDGE, q * end), (w * BRIDGE, q * IV)], "edge")
    s.glass()
    for look in ("rail", "rail2"):
        for q in (1, -1): s.line([(-RAIL_END, q * RAIL_V), (RAIL_END, q * RAIL_V)], look)
        s.line([(0, -RAIL_V), (0, RAIL_V)], look)
    for q, side in ((1, "DIREITO"), (-1, "ESQUERDO")):
        s.poly([(u, q * v) for u, v in CONSOLE] + [(u, q * (v + CONSOLE_DEPTH)) for u, v in CONSOLE[::-1]], "cdc"); s.text(0, q * 11.3, "CONSOLE " + side); s.disc(0, q * RAIL_V, .72, "hatch")
        for e, label in ((-1, "ARMAS DA FRENTE"), (1, "ARMAS DE TRÁS")): s.box(e * STOP - 1.75, e * STOP + 1.75, *sorted((q * 10.9, q * 11.7)), "cdc"); s.text(e * STOP, q * 11.3, label, "n"); s.box(e * STOP - .35, e * STOP + .35, q * RAIL_V - .35, q * RAIL_V + .35, "ghost")
    s.ladders()
    for name in CDC: s.seat(name)
    s.text(2.0, 7.0, "protagonista", "b", "start"); s.line([(1.95, 7.25), (.4, RAIL_V - .35)], "lead"); s.text(-1.0, -7.0, "sobe para o globo", "n", "end"); s.line([(-1.6, -7.3), (-.5, -RAIL_V + .55)], "lead"); s.text(.85, -4.95, "ponte a pé, junto do trilho", "n", "start")
    s.text(-1.5, .1, "MAPA"); s.text(-1.5, -.38, "livre no meio", "n"); s.disc(POST, 0, .24, "chair"); s.text(4.85, .1, "CAPITÃO", "b", "start"); s.text(4.85, -.35, "anda em volta", "n", "start")
    s.text(9.6, -1.45, "ESCADA DO CAPITÃO"); s.text(9.6, -1.9, "desce ao mapa", "n"); s.text(8.4, 2.9, "PASSARELA, DE VIDRO"); s.desk("Comunicações", "know", 2.6); s.text(13.95, -4.65, "COMUNICAÇÕES")
    s.box(*DEPTH, *OFFICE, "cap"); s.box(X, X + .2, *WINDOW, "glass"); s.box(X, X + .2, *DOOR, "door"); s.text(sum(DEPTH) / 2 + .1, 9.2, "SALA DO"); s.text(sum(DEPTH) / 2 + .1, 8.7, "CAPITÃO")
    s.disc(CAPTAIN_EYE[0], CAPTAIN_EYE[1], .24, "chair"); s.text(CAPTAIN_EYE[0] + .4, CAPTAIN_EYE[1], "capitão", "n", "start"); s.text(X - .25, 7.1, "janela", "n", "end"); s.text(X - .25, sum(DOOR) / 2, "porta dele", "n", "end")
    s.box(-X - .2, -X, -1, 1, "door"); s.text(-15.7, 0, "ENTRADA", "b", "start"); s.text(-15.7, -.45, "porta dupla, 2 m", "n", "start")
    s.legend(("cdc", "armas"), ("know", "informação"), ("cap", "capitão"), ("pane", "piso de vidro"), ("map", "mapa"), ("rail", "trilho da cadeira"), ("lad", "escada vertical ao 3º"), ("stair", "escada"), ("chair", "assento")); s.save("bridge-floor-2")


def third_floor():
    s = Plan(3, "Ponte · 3º andar: a mão na arma", "Globos, consoles hidráulicos das duas armas de cima e pilotos virtuais, um grupo para cada hangar."); s.towers(3); s.ladders(); s.disc(0, 0, MAP, "map"); s.text(0, .2, "mapa"); s.text(0, -.3, "visto de cima", "n")
    for q in (1, -1):
        s.box(-2.8, 2.8, *sorted((q * (IV - 1.5), q * IV)), "sug"); s.text(0, q * (IV - .75), "balcão para contornar o globo", "n"); s.disc(0, q * RAIL_V, GLOBE, "globe"); s.text(0, q * RAIL_V + .12, "GLOBO DE TIRO"); s.text(0, q * RAIL_V - .35, "3,2 m", "n")
    for q, name in ((-1, "Canhão de cima"), (1, "Arma de trás")):
        near, far = GUN["depth"]; s.box(*sorted((q * near, q * far)), -GUN["half"], GUN["half"], "gun")
        for w in (1.45, -1.45): s.line([(q * near, w), (q * far, w)], "lead")
        s.text(q * 13.95, -2.6, name.upper()); s.text(q * 13.95, -3.05, "dois assentos", "n"); s.text(q * 13.95, 3.05, "capacitores e pressão", "n"); s.text(q * 13.95, 2.6, "no próprio console", "n")
    for name, (u, v, _, _) in SEATS.items():
        if "virtual" in name: q = 1 if v > 0 else -1; s.box(u - .8, u + .8, *sorted((q * 9.55, q * 11.75)), "fly")
    s.tracks(3)
    for name in SEATS:
        if SEATS[name][2] == 3: s.seat(name)
    for q, side in ((1, "direito"), (-1, "esquerdo")):
        for e, where in ((-1, "da frente"), (1, "de trás")): s.text(e * (FIRST_POD + POD * PODS / 2), q * 8.75, "pilotos virtuais · hangar %s, %s" % (where, side), "n")
    s.legend(("gun", "console da arma"), ("fly", "piloto virtual"), ("globe", "globo de tiro, a testar"), ("map", "mapa"), ("sug", "sugestão"), ("lad", "escada vertical ao 2º"), ("stair", "escada diagonal"), ("chair", "assento")); s.save("bridge-floor-3")


def section_across():
    s = Section("Ponte · corte de lado a lado", "Visto de trás, no meio da sala. A cadeira sobe do console para o globo. Embaixo, os decks do motor.", int(2 * MX + 2 * Y * K), Y)
    s.box(-Y - .2, -Y, 0, H, "wall"); s.box(Y, Y + .2, 0, H, "wall")
    for q, side in ((1, "direito"), (-1, "esquerdo")):
        s.box(*sorted((q * IV, q * Y)), L - .3, L, "wall"); s.box(*sorted((q * RIM, q * IV)), L - BRIDGE_DECK, L, "wall"); s.box(*sorted((q * HOLE, q * RIM)), L - BRIDGE_DECK, L, "pane")
        for a, b in ((IV, RAIL_V - .72), (RAIL_V + .72, Y)): s.box(*sorted((q * a, q * b)), 2 * L - .3, 2 * L, "wall")
        s.box(*sorted((q * (IV - 1.5), q * IV)), 2 * L - .3, 2 * L, "sug"); s.disc(q * RAIL_V, GLOBE_Z, GLOBE, "globe"); s.text(q * RAIL_V, GLOBE_Z + .35, "globo de tiro"); s.text(q * RAIL_V, GLOBE_Z - .12, "3,2 m", "n")
        s.box(*sorted((q * 10.9, q * 11.7)), L, L + 1.6, "cdc"); s.box(*sorted(q * v for v in WALL), 0, 2.2, "motor"); s.person(q * RAIL_V, L); s.person(q * 10.2, 0)
        s.add('<path d="M%.1f,%.1f V%.1f m-6,10 l6,-10 l6,10" fill="none" stroke="#1d7f74" stroke-width="2.6"/>' % (s.x(q * RAIL_V), s.y(L + 1.55), s.y(GLOBE_Z - .95)))
        s.text(q * 7.6, L + 2.3, "console " + side); s.text(q * 7.7, 1.0, "motor da"); s.text(q * 7.7, .55, "torreta")
    for look in ("rail", "rail2"): s.add('<path d="M%.1f,%.1f H%.1f" class="%s"/>' % (s.x(-RAIL_V), s.y(L), s.x(RAIL_V), look))
    s.table(); s.person(-POST, L, STANDING); s.text(-POST - .4, L + 1.35, "capitão", "b", "end"); s.text(6.3, L + .3, "trilho e ponte a pé", "n"); s.floors(-5.7, -7.4); s.save("bridge-section-across")


def section_along():
    s = Section("Ponte · corte ao longo da nave", "Visto do lado esquerdo. A escada desce até o mapa, e a passarela de vidro leva ao anel em volta dele. Linhas roxas: quem ele vê da janela.", WIDE, X)
    s.box(-X - .2, -X, 0, H, "wall"); s.box(X, X + .2, 0, SILL, "wall"); s.box(X, X + .2, HEAD, H, "wall"); s.box(X + .05, X + .15, SILL, HEAD, "glass"); s.box(*DEPTH, L, L + CAPTAIN["height"], "cap")
    for q in (1, -1):
        for z in (L, 2 * L): s.box(*sorted((q * IU, q * X)), z - .3, z, "wall")
        s.box(q * .39 - .06, q * .39 + .06, L - BRIDGE_DECK, L, "wall"); s.box(*sorted(q * u for u in GUN["depth"]), 2 * L, 2 * L + 1.5, "gun"); s.person(q * 14.1, 2 * L)
    s.box(-RIM, -HOLE, L - BRIDGE_DECK, L, "pane"); s.box(HOLE, IU, L - BRIDGE_DECK, L, "pane")
    rise, tread, steps = L / CAPTAIN_STAIRS["risers"], CAPTAIN_STAIRS["tread"], [(IU, L)]
    for i in range(CAPTAIN_STAIRS["risers"]): u, z = steps[-1][0], L - (i + 1) * rise; steps += [(u, z), (u - (tread if i < CAPTAIN_STAIRS["risers"] - 1 else 0), z)]
    s.shape([(s.x(u), s.y(max(z, 0))) for u, z in steps + [(FOOT + .55, 0), (IU, L - .5)]], "stair")
    for name in ("Piloto auxiliar 1", "Comunicações"): q = eye(name); assert from_window(name); s.add('<path d="M%.1f,%.1f L%.1f,%.1f" class="sight"/>' % (s.x(CAPTAIN_EYE[0]), s.y(CAPTAIN_EYE[2]), s.x(q[0]), s.y(q[2])))
    s.table()
    for name, look in (("Piloto", "fly"), ("Piloto auxiliar 1", "fly"), ("Comunicações", "know")):
        u, _, floor, face = SEATS[name]; q, z = -1 if face == "F" else 1, (floor - 1) * L; s.box(*sorted((u + q * .55, u + q * 1.35)), z, z + 1.0, look); s.person(u, z)
    s.box(14.6, 15.8, 0, 2.6, "eng"); s.person(13.9, 0); s.box(-15.8, -14.9, 0, 2.2, "eng"); s.person(-13.9, 0); s.person(CAPTAIN_EYE[0], L, STANDING); s.person(POST, L, STANDING)
    for a, z, text, anchor in ((4.9, 1.75, "piloto", "middle"), (-5.4, 1.75, "auxiliares", "middle"), (15.8, 2.85, "engenharia geral", "end"), (-13.7, 2.5, "casco e avarias", "middle"), (13.6, L + 2.0, "comunicações", "middle"), (-13.9, 2 * L + 2.0, "canhão de cima", "middle"),
                               (13.9, 2 * L + 2.0, "arma de trás", "middle"), (sum(DEPTH) / 2, L + 2.6, "capitão", "middle"), (POST + .4, L + 1.5, "capitão, na beirada", "start"), (8.7, 3.1, "escada do capitão", "end")): s.text(a, z, text, "b", anchor)
    s.floors(-11.6, -11.6); s.upright(s.x(-X) - 31, s.y(6), "FRENTE DA NAVE ▲"); s.save("bridge-section-along")


if __name__ == "__main__":
    check(); os.makedirs(OUT, exist_ok=True)
    for sheet in (first_floor, second_floor, third_floor, section_across, section_along): sheet()
    print("wrote 5 sheets to", os.path.normpath(OUT))
