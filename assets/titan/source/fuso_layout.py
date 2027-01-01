"""The Titan's layout. Two generations live here, chosen with the environment variable TITAN_GEN: 2.7, the standalone default,
and 2.8, approved by the owner on 2026-12-30: four sets of three hardpoints on each flank, each on its own turntable, and radiators on top of the hull.

Generation 2.7 of the spindle hull, approved by the owner on 2026-12-25 together with 2.6: the back of the hull stands about 40 m taller, and a second gun equal to the top one
lies in a well behind the citadel, looking back over the drives. Every weapon position is a slot (hardpoints()), closed, open or occupied, so that
the game can start with an emptier ship than the one drawn. The back cargo rings move out to make room for the second gun.

Generation 2.6: every lift has zigzag stairs beside it, for when the power fails; the crew district in human floors around
the CDC; nodes where the routes A, B and C meet; tanks for fusion fuel, water and air. networks.py draws the lines, the ammunition feed, the rail,
the cameras and the pressure zones. The top gun and the PDCs retract into the hull, and the captain's room stands against the CDC, one floor
higher, behind a plain window over it. Inside the CDC, rings on its second and third floors, two stair towers, and the console on the middle floor.
On top of generation 2.5: real armor, with slots for everything on the skin. On top of generation 2.4 (exterior lights, blackout) and 2.3: a far larger top gun, whose weight balances the ship, and passive and active sensors. And generation 2.2 (cells, corridors, workshops in the citadel, cargo rings).

Spindle hull for the Titan at 10 km: where the space is, where the weight is, and what that does to the pitch.

Plain Python, no Blender needed:  python fuso_layout.py
Metres and tonnes. Front is -X, the right flank is +Y, up is +Z. Densities are assumptions for comparing layouts.
"""
import json, math, os

GEN = os.environ.get("TITAN_GEN", "2.7"); assert GEN in ("2.7", "2.8"), GEN
G28 = GEN == "2.8"

G = 9.81
A = 700.0            # centre of the citadel
T = 400.0            # the turret sits this far behind it, on the centre of mass
THRUST = 0.5 * G * 5.0929e9      # all pitch thrusters together (t m/s2): half the weight, at 1 g, of the ship approved on 2026-12-16
THR = ((-4500, -3900), (3800, 4400))
DRIVES = (-700, -350, 0, 350, 700)     # five drives side by side, at these distances from the centre line
DECK = 154.0         # main deck height. Decks are flat: L3 runs the whole ship, the outer ones end where the hull gets thin
PSEUDO = 0.125       # pseudo deck (armor) at the top and the bottom, as a share of the hull's half height: 55 m at the citadel
FLANK_ARMOR = 35.0   # thickness of the armor on the flanks and on the slanted edges. On top and underneath it is the armor decks L0 and L6, PSEUDO of the half height
SLOTS = dict(panel=8.0, deep=30.0)      # how far the sensor panels and hangar doors sit inside the armor, and the depth of the slots for PDCs and interceptor mounts
PDC_X = (-4560, *range(-4350, 3300, 400))      # defence points along the four slanted edges; the rear deck takes over from there. The first one is as far forward as a slot fits
PDC = dict(width=36, x=(-44, 19), depth=24, lift=19, trunnion=12.5, rear=1.35)      # generation 2.6: each PDC folds into its own well, under two doors that fold down inside it, and rises on a lift. The well: width, ends along the hull (the barrels lie forward), depth; how far the lift rises; height of the gimbal's axis above the lift. The rear deck's are larger, except the ones on the nozzle recess, whose 26 m walls only hold a well of this size
COLLAR = dict(x0=4500, x1=5060, w=900, h=232, wall=26, plate=5.0, shield=8.0)     # armored recess around the nozzles; plate and shield: solid steel, m
TOP_GUN = dict(x=-950, rise=92, traverse=30, low=-3, high=40, mass=55,      # the ship's strongest gun, on the centre line in front of the citadel: pivot this far above the hull when extended; limits in degrees; mass of everything above the well, Mt
               hood=((-170, 100, -55), (-170, 100, 10), (-60, 130, 62), (150, 130, 62), (230, 95, 5), (230, 95, -55)),      # side outline of the gunhouse from the pivot: x, half width, z
               barrel=((100, 75), (300, 75), (301, 67), (900, 67)),      # distance from the pivot and radius: since generation 2.6 the envelope of the parts below
               em=((100, 300, 70, 26, 0), (300, 900, 22, 15, 43), (300, 900, 22, 15, -43)),      # an EM cannon: a flat breech, then two wide, flat barrels side by side, the round in the gap between them and the coils inside them, out of sight. Each part: from, to, half width, half height, offset to the side
               column=dict(r=120, length=150),      # the lift under the gunhouse, inside the well
               retract=dict(back=35, sink=35, room=10, channel=(75, 70), pit=110),      # closed: the pivot this far back, and the gun's axis this far under the skin, along the slope. It lies in a pit (open into the well, this deep) and a channel (half width, depth), the gunhouse half out and the barrels under the skin, and cannot turn
               name="Top_Gun", s=1)      # generation 2.7: the name of its blocks and objects, and which way it looks: s=1 toward the front (-X), s=-1 toward the back. Every x of the gunhouse and the barrels is measured toward the muzzle as -x
REAR_GUN = dict(TOP_GUN, x=2400, name="Rear_Gun", s=-1, retract=dict(TOP_GUN["retract"], channel=(75, 80)))      # generation 2.7: the same gun behind the citadel, looking back over the drives. Its well is the top gun's, mirrored, and stops short of the back hangars' node. Its channel is 10 m deeper, because the back of the hull flattens out behind x 3000
GUNS = (TOP_GUN, REAR_GUN)
TOP_ROUND = dict(length=100, across=40, room=0.5)      # its own rounds: eight times the volume of a main gun round. Assumptions, like ROUND
DOCK = dict(u=175, hall=(90, 215), half=35, core=(98, 122))      # docking port underneath, with one standard coupler (see coupler.py): its middle behind the turret's centre line, the hall above it on L5 and a lift with zigzag stairs up to the commons. They are not above the ring, so no straight line leads from the hull to the crew
BATTERY = 260.0      # length of a battery bank: a quarter of generation 2's
MAG = (-1170.0, 1140.0)      # front and back ends of the cells in the citadel, from its centre
AISLE = 30.0         # width of the corridors between cells
SPINE_END = 2978.0   # the spine stops at the reactor node, just in front of the buffer tanks
ROUND = dict(length=50, across=20, room=0.5)      # a main gun round, and the share of a magazine cell that rounds fill; the rest is racks, lifts and handling. Assumptions
CARGO_PORTS = (("Front", -2030, 0, 100), ("Back_R", 2575, 380, 50), ("Back_L", 2575, -380, 50))      # cargo rings on top of the hull: name, x, y, half width of the opening. The large one serves both sides of the front hold, the small ones one back bay each. Generation 2.7: the back ones moved out, over what is left of the back loading hall, clear of the rear gun
INTERCEPTORS = (-800, -560, 560, 800)      # four hardpoints beside each main turret, on the middle line of the flank (L3); empty at the start
DIVIDERS = (-525, -175, 175, 525)
CARGO = 0.5          # t/m3 in a full cargo bay
LIGHT_CARGO = 0.25   # the same in the front hold: weight there slows the pitch and pulls the centre of mass away from the turrets
HANGAR = 0.10        # t/m3 in the hangars, with 72 destroyers of 150 kt and the hangar structure itself

# Generation 2.8. Weapons on the flanks stand on one, two or three hardpoints. Three hardpoints make a triangle on a turntable, at the bottom of a well.
# A weapon of 3 turns with the turntable: three legs carry it out and forward. A weapon of 2 and one of 1 also turn on rings of their own. The weapon of 2
# stands higher, so its barrels pass over the weapon of 1 beside it, whose shorter barrel passes under its bridge and between its lifts (side_clear()).
# Three weapons of 1 stand at three heights (step), for the same reason.
# Heights are measured outward from the skin, with the weapon out. The owner chose the flanks, the triangle and the different heights; the numbers are the agent's.
TRI = dict(at=((-480, 205), (-200, -205), (80, 205), (360, -205)),      # x and z of each turntable: a zigzag, the same on both flanks
            table=100, floor=250, thick=20, joints=60, post=8,            # radius of the turntable, how deep it lies, its thickness, the circle its hardpoints stand on, radius of a lift
            well=(105, 670, 900), gap=5, density=1.66,                    # half side of the well and its y; clearance to the blocks around it; t/m3 with its weapons, as a main turret's well
            mix=(3, 2, 3, 1),                                             # what the drawings show on each set: a weapon of 3, one of 2 and one of 1 (2), or three of 1 (1)
            one=dict(base=6, top=34, axis=20, radius=18, barrel=80, bore=4, back=228, step=12), two=dict(base=44, bridge=8, top=82, axis=66, radius=26, barrel=150, bore=6, apart=13, back=266),
            three=dict(base=16, top=78, axis=48, radius=58, barrel=160, bore=8, apart=22, forward=50, back=230, feet=35))
RADIATORS_TOP = (("Turret_Inner", tuple(range(825, 1376, 50)), 340, 500), ("Turret_Outer", tuple(range(825, 1376, 50)), 520, 680),
                 ("Top_Gun", tuple(range(-550, -399, 50)), 45, 250), ("Rear_Gun", tuple(range(1725, 1926, 50)), 45, 250)) if G28 else ()      # fins on top, as RADIATORS underneath: name, x of each, y0, y1, on both sides
MAIN_CAPS = (850, 1350, 320, 620, (239, 329))      # the main turrets are EM cannons (the owner, 2026-12-30), so each has its own capacitors: one bank over its well on L1, one under it on L5, both below the closed radiators
RESERVE = (1450, 1845, 640, 760, (245, 360))      # the water that the wells take from the belt, on L1 and L5, beside the cooling and hydraulic plants


# Crew district, between the turret wells on L2-L4. Each room: name, label, deck, u0, u1 (metres behind the turret's centre line), y0, y1, density, colour.
# Rooms with y0 >= 0 exist on both sides. No room leads into another: streets() lists the corridors, and check_access() tests that every room has one.
CREW_X = 450.0        # half length of the rooms
AVENUE = 18.0         # half width of the central avenue on L2 and L4
ISLAND = 100.0        # half width of the middle rooms on L3, which stand between two avenues
SIDE = (AVENUE, 158.0)      # rooms beside the central avenue
WING = (134.0, 290.0)       # maintenance on L3, beside the turret wells
PLANT = (183.0, 290.0)      # local power on L2 and turret cooling on L4
CROSS = {2: (-255, -85, 85, 275), 3: (-255, -95, 215, 305), 4: (-315, -165, 165, 315)}      # middle of each cross street, 30 m wide. On L3 the third one runs behind the captain's room
MID = (-ISLAND, ISLAND)
ROOMS = [
    ("Life_Support", "LIFE SUPPORT", 2, -450, -270, *SIDE, 0.25, "support"),
    ("Medical", "MEDICAL", 2, -240, -100, *SIDE, 0.15, "support"),
    ("CDC_Equipment", "CDC EQUIPMENT", 2, -70, 70, *SIDE, 0.25, "cdc"),
    ("Quarters_Upper_1", "QUARTERS", 2, 100, 260, *SIDE, 0.15, "quarters"),
    ("Quarters_Upper_2", "QUARTERS", 2, 290, 450, *SIDE, 0.15, "quarters"),
    ("Engineers_Room", "ENGINEERS' ROOM", 3, -450, -270, *MID, 0.15, "engroom"),
    ("Engineering_Control", "ENGINEERING CONTROL", 3, -240, -110, *MID, 0.15, "engroom"),
    ("CDC", "BRIDGE", 3, -80, 80, *MID, 0.15, "cdc"),      # the whole room is the bridge; the CDC is its middle floor (2026-12-23). The code keeps the older name
    ("Captain", "CAPTAIN", 3, 80, 200, *MID, 0.15, "cdc"),      # generation 2.6: against the CDC's back wall, one floor higher, behind a window over the whole CDC
    ("Armory", "ARMORY", 3, 320, 450, *MID, 0.25, "armory"),
    ("Mechanical_Maintenance", "MECHANICAL MAINTENANCE", 3, -450, 15, *WING, 0.25, "mech"),
    ("Electrical_Maintenance", "ELECTRICAL MAINTENANCE", 3, 45, 450, *WING, 0.20, "elec"),
    ("Quarters_Front_1", "QUARTERS", 4, -450, -330, *SIDE, 0.15, "quarters"),
    ("Quarters_Front_2", "QUARTERS", 4, -300, -180, *SIDE, 0.15, "quarters"),
    ("Crew_Commons", "★ CREW COMMONS", 4, -150, 150, -SIDE[1], SIDE[1], 0.15, "commons"),
    ("Quarters_Back_1", "QUARTERS", 4, 180, 300, *SIDE, 0.15, "quarters"),
    ("Quarters_Back_2", "QUARTERS", 4, 330, 450, *SIDE, 0.15, "quarters"),
]
FLOOR = 4.0          # one human floor, slab included. Lifts are allowed; each one has zigzag stairs beside it, for when the power fails
BAND = -24.0         # bottom of the crew district's floors. They stand around the CDC, in the middle of L3, and keep the order of the old decks:
GROUPS = {4: (0, 3), 3: (4, 4), 2: (9, 3)}      # first floor and number of floors of each group, named after the deck it used to fill. Floors 3 and 8 are service floors for the lines
FLOORS = {"CDC": (0, 3), "Captain": (1, 2), "Engineers_Room": (0, 2), "Engineering_Control": (0, 2), "Armory": (0, 2), "Medical": (0, 2), "CDC_Equipment": (0, 2)}      # first floor and count inside the group, when not all of it. The captain's floor is one above the CDC's, under the same ceiling
ATTACHED = (("CDC", "Captain"),)      # rooms that share a wall on purpose: the window, and the captain's door onto the CDC's second-floor ring
WINDOW = dict(sill=0.8, head=0.4, door=(-85.0, -49.0), door_h=2.6, post=6.0, edge=15, wall=3.0)
# the captain's window, one plain sheet of glass: its sill above the captain's floor and its head below the ceiling; the door beside it (y), its height,
# and the wall between them; solid wall at the far end; thickness of the wall
CDC_IN = dict(ring=20.0, deck=1.0, balcony=(20.0, 10.0), console=(3.5, 1.5, 4.5, 1.6), lane=8.0, gap=1.0, run=30.0, landing=8.0, start=-10.0, steps=8)
# generation 2.6, as in the game's CDC room: rings along the CDC's walls on its second and third floors, the console on a balcony of the second
# floor at its right wall (+y), facing left, with the captain on its left, and a zigzag stair tower beside each end ring. A schematic at the scale
# of the blocks, like the whole plan: the ship is large to simulate its systems, and its interior is not drawn at real size. Depth of the rings
# and thickness of their decks; half width of the balcony and how far it reaches past the ring; console: half width, gap from the balcony's edge,
# depth and height; stair lanes: width and gap; run of a flight and length of a landing; y where the first flight starts; steps drawn per flight
CREW_CORES = [(u, u + 13, s * 108, s * 121) for s in (1, -1) for u in (-470, -97, 84, 457)]       # a lift and zigzag stairs, where the lifts of generation 2 were: four at the ends, four beside the CDC. The middle ones open into the commons
LIFT = 6.0           # the lift's share of a 13 m core or node shaft, at its front; the stairs take the rest
TANKS = dict(water=(28, 58), water_low=(28, 52), air=(62, 72), dock_gap=(90, 130), half=180)      # above and below the floors: water (shield and reserve) and liquid air. The lower water leaves a gap for the dock lift and stairs, and room under it for the main ammunition crossover


def floor_z(i): return BAND + FLOOR * i


def group_z(k): f, c = GROUPS[k]; return (floor_z(f), floor_z(f + c))


def room_z(n, k):
    f, c = GROUPS[k]; p, q = FLOORS.get(n, (0, c)); return (floor_z(f + p), floor_z(f + p + q))


def cdc_middle():
    """The CDC's floor up to the face of the captain's wall (u0, u1, half width), and its open middle inside the rings (a0, a1, half width)."""
    R = {q[0]: q for q in ROOMS}; u0, u1, r = R["CDC"][3], R["Captain"][3] - WINDOW["wall"] / 2, CDC_IN["ring"]; return (u0, u1, ISLAND), (u0 + r, u1 - r, ISLAND - r)


def cdc_inside():
    """The inside of the CDC (generation 2.6): (kind, u0, u1, y0, y1, z0, z1), kind ring, balcony, console, step or landing. At the scale of the blocks."""
    c = CDC_IN; (u0, u1, Y), (a0, a1, b) = cdc_middle(); z0 = room_z("CDC", 3)[0]; z2, z3 = z0 + FLOOR, z0 + 2 * FLOOR; d = c["deck"]
    out = []
    for z in (z2, z3): out += [("ring", u0, u1, b, Y, z - d, z), ("ring", u0, u1, -Y, -b, z - d, z), ("ring", u0, a0, -b, b, z - d, z), ("ring", a1, u1, -b, b, z - d, z)]
    h, reach = c["balcony"]; w, g, dep, ht = c["console"]; out += [("balcony", -h, h, b - reach, b, z2 - d, z2), ("console", -w, w, b - reach + g, b - reach + g + dep, z2, z2 + ht)]
    L, G, run, lg, ya, n = c["lane"], c["gap"], c["run"], c["landing"], c["start"], c["steps"]; yt = ya - run
    for edge, s in ((a1, 1), (a0, -1)):                                   # s points from the middle toward the ring
        outer = sorted((edge - s * .5, edge - s * (.5 + L))); inner = sorted((edge - s * (.5 + L + G), edge - s * (.5 + 2 * L + G))); span = sorted((edge, edge - s * (.5 + 2 * L + G)))
        for k in range(n):
            out.append(("step", *outer, ya - (k + 1) * run / n, ya - k * run / n, z0, z0 + (k + 1) * FLOOR / n))                       # up to the second floor, toward -y
            out.append(("step", *inner, yt + k * run / n, yt + (k + 1) * run / n, z2 + (k + 1) * FLOOR / n - d, z2 + (k + 1) * FLOOR / n))      # then back, up to the third
        out += [("landing", *span, yt - lg, yt, z2 - d, z2), ("landing", *span, ya, ya + lg, z3 - d, z3)]
    return out


def check_cdc():
    """Pieces of the CDC's inside that leave it or cross each other, and whether the captain's door opens onto the ring."""
    R = {q[0]: q for q in ROOMS}; u0, u1 = R["CDC"][3], R["Captain"][3] - WINDOW["wall"] / 2; z0, z1 = room_z("CDC", 3); P = cdc_inside(); bad = []
    for i, p in enumerate(P):
        if p[1] < u0 - .01 or p[2] > u1 + .01 or p[3] < -ISLAND - .01 or p[4] > ISLAND + .01 or p[5] < z0 - .01 or p[6] > z1 + .01: bad.append((p[0], "outside the CDC"))
        for q in P[i + 1:]:
            if p[0] != "ring" and q[0] != "ring" and min(p[2], q[2]) - max(p[1], q[1]) > .01 and min(p[4], q[4]) - max(p[3], q[3]) > .01 and min(p[6], q[6]) - max(p[5], q[5]) > .01 and {p[0], q[0]} != {"landing"} and "landing" not in (p[0], q[0]): bad.append((p[0], q[0], "cross"))
    f = room_z("Captain", 3)[0]; d0, d1 = WINDOW["door"]
    if not all(any(p[0] == "ring" and abs(p[6] - f) < .01 and p[2] >= u1 - .01 and p[3] <= y <= p[4] for p in P) for y in (d0 + .5, (d0 + d1) / 2, d1 - .5)): bad.append(("captain's door", "not on the ring"))      # its whole width
    return bad


def captain_wall():
    """The wall between the CDC and the captain's room: one plain sheet of glass and the door beside it, solid around them. (kind, u0, u1, y0, y1, z0, z1)."""
    u = {q[0]: q for q in ROOMS}["Captain"][3]; t = WINDOW["wall"] / 2; f, c = room_z("Captain", 3); low = room_z("CDC", 3)[0]; Y = ISLAND; d0, d1 = WINDOW["door"]; g0, g1 = d1 + WINDOW["post"], Y - WINDOW["edge"]
    s0, s1 = f + WINDOW["sill"], c - WINDOW["head"]
    out = [("wall", -Y, Y, low, f), ("wall", -Y, Y, s1, c), ("wall", d0, d1, f + WINDOW["door_h"], s1), ("glass", g0, g1, s0, s1), ("wall", g0, g1, f, s0),      # below the captain's floor, above the window and the door, under the glass
           ("wall", -Y, d0, f, s1), ("wall", d1, g0, f, s1), ("wall", g1, Y, f, s1)]                                                                          # at the ends, and between the door and the glass
    return [(k, u - t, u + t, a, b, z0, z1) for k, a, b, z0, z1 in out]


def streets():
    """Corridors of the crew district: name, deck, u0, u1, y0, y1."""
    E = CREW_X + 22; out = []
    for k in (2, 3, 4):
        if k == 3:
            out += [("Avenue_R", k, -E, E, ISLAND, 130), ("Avenue_L", k, -E, E, -130, -ISLAND)]; w = ISLAND
            R = {q[0]: q for q in ROOMS}; out += [("Wing_R", k, 15, 45, 130, WING[1]), ("Wing_L", k, 15, 45, -WING[1], -130), ("Plaza", k, R["Captain"][4] + 30, R["Armory"][3] - 30, *MID)]      # open floor between the captain's room and the armory
        else:
            w = SIDE[1] + 4; out += [("Avenue", k, -E, E, -AVENUE, AVENUE)] if k == 2 else [("Avenue_Front", k, -E, -150, -AVENUE, AVENUE), ("Avenue_Back", k, 150, E, -AVENUE, AVENUE)]      # on L4 it opens into the commons
            out += [("Service_R", k, -E, E, w, PLANT[0] - 3), ("Service_L", k, -E, E, 3 - PLANT[0], -w)]
        out += [("Cross_%d" % (i + 1), k, u - 15, u + 15, -w, w) for i, u in enumerate(CROSS[k])]
        out += [("End_Front", k, -E, -CREW_X, -w, w), ("End_Back", k, CREW_X, E, -w, w)]
    return out


def check_access():
    """Rooms that touch another room, or that have no street along one of their walls."""
    R = [(n, k, u0, u1, *q) for n, _, k, u0, u1, y0, y1, *_ in ROOMS for q in (((y0, y1), (-y1, -y0)) if y0 >= 0 else ((y0, y1),))]; bad = []

    def gap(p, q): return max(p[2] - q[3], q[2] - p[3], p[4] - q[5], q[4] - p[5])      # negative: they overlap
    for i, p in enumerate(R):
        if any(p[1] == q[1] and gap(p, q) < 25 and (p[0], q[0]) not in ATTACHED and (q[0], p[0]) not in ATTACHED for q in R[i + 1:]): bad.append((p[0], "too close to another room"))
        if any(p[1] == q[1] and q[0] != "Plaza" and gap(p, q) < -.01 for q in streets()): bad.append((p[0], "street inside the room"))
        if not any(p[1] == q[1] and -.01 <= gap(p, q) <= 4.1 for q in streets()): bad.append((p[0], "no street"))
    return bad


def grid(a, b, n, gap=AISLE):
    """n equal parts of a..b with a gap between them."""
    w = (b - a - gap * (n - 1)) / n; return [(a + i * (w + gap), a + i * (w + gap) + w) for i in range(n)]


def cells(name, xs, ys, zs, *rest):
    """One block per cell, named name__1a_L2: row from the front, column from the middle, deck. Drawings label the whole family once."""
    return [("%s__%s%s%s" % (name, i, "abcdef"[j], t), *x, *y, z, *rest) for i, x in xs for j, y in enumerate(ys) for t, z in zs]


def plan(a=A):
    """Where the divided modules are cut. blocks() fills the cells and aisles() the corridors between them."""
    t = a + T; P = {}
    P["front"], P["back"] = (a + MAG[0], t - CREW_X - 50), (t + CREW_X + 50, a + MAG[1])
    P["cells_front"], P["cells_back"] = list(enumerate(grid(*P["front"], 4), 1)), list(enumerate(grid(*P["back"], 2), 1))
    P["bays_front"], P["bays_back"] = list(enumerate(grid(*P["front"], 3), 1)), [(1, P["back"])]
    P["flank"], P["bay"] = grid(310, 800, 2), [(18, 280)]                      # cells on the flanks, workshops in the middle with an avenue between left and right
    P["hangars_front"], P["hangars_back"] = [(1, (a - 2260, a - 1875)), (2, (a - 1845, a - 1380))], [(1, (a + 1380, a + 1845)), (2, (a + 1875, a + 2260))]      # the longer bay, two berths deep, is the one beside the citadel
    P["split"] = grid(40, 480, 2)
    P["hold"], P["hold_split"], P["hall"] = list(enumerate(grid(a - 2950, a - 2320, 2, 4), 1)), grid(130, 480, 2, 4), 130      # one hold across the whole ship, around a loading hall. Its divisions are only movable partitions
    P["cargo_back"] = [(1, (a + 1380, a + 1780)), (2, (a + 1940, a + 2260))]                                               # on both sides of the loading hall under each back ring
    P["support"] = grid(-3150, -2350, 3); return P


def deck_z(k): return (DECK * (2.5 - k) + 2, DECK * (3.5 - k) - 2)      # floor and ceiling of a deck


def stations(a=A):
    """(x, half width, half height, chine). The spare room goes into the width: the flank view stays thin."""
    return [(-5000, 180, 60, 25), (-4400, 420, 130, 48), (-3000, 740, 215, 72), (-1900, 840, 280, 90), (a - 1300, 950, 440, 130), (a + 1300, 950, 440, 130),
            (3000, 800, 300, 82), (3500, 890, 278, 80), (4500, 890, 225, 80)]      # generation 2.7: the back 40 m and 38 m taller, so that the rear gun's channel clears the back cargo bay and the reactor


def blocks27(a=A):
    """name, x0, x1, y0, y1, z half height or (z0, z1), density, colour, role. y0 >= 0 blocks are mirrored on the left."""
    t = a + T; two = DECK / 2 + DECK - 2; one = DECK / 2 - 2          # half heights of L2-L4 and of L3 alone, with a small gap
    l1, l5 = (DECK * 1.5 + 14, DECK * 2.5 - 20), (20 - DECK * 2.5, -DECK * 1.5 - 14)
    up, low = (DECK / 2 + 2, two), (-two, -DECK / 2 - 2)              # L2 and L4
    P = plan(a); D3 = [("_L%d" % k, deck_z(k)) for k in (2, 3, 4)]
    return [
        # citadel
        ("Turret_Well", t - 330, t + 330, 300, 900, two, 1.66, "turret", "heavy"),
        # ammunition only beside the turret wells and behind the top gun. The other cells are modular: cargo by default
        *cells("Magazine_Front", P["cells_front"][-1:], P["flank"], D3, 1.6, "ammo", "heavy"),
        *cells("Magazine_Back", P["cells_back"][:1], P["flank"], D3, 1.6, "ammo", "heavy"),
        *cells("Magazine_Top_Gun", P["cells_front"][:1], P["flank"][:1], D3[:1], 1.6, "ammo", "heavy"),
        *[b for b in cells("Citadel_Hold_Front", P["cells_front"][:-1], P["flank"], D3, None, "cargo", "cargo") if not b[0].endswith("__1a_L2")],
        *cells("Magazine_Rear_Gun", P["cells_back"][-1:], P["flank"][:1], D3[:1], 1.6, "ammo", "heavy"),      # generation 2.7: the rear gun's rounds, mirroring the top gun's
        *[b for b in cells("Citadel_Hold_Back", P["cells_back"][1:], P["flank"], D3, None, "cargo", "cargo") if not b[0].endswith("__2a_L2")],
        # workshops in the middle, from the hangars to the crew district: bays as tall as the hangars, with stores and machine shops above them
        *cells("Workshop_Front", P["bays_front"], P["bay"], [("", (-two, one))], 0.20, "workshop", "workshop"),
        *cells("Workshop_Back", P["bays_back"], P["bay"], [("", (-two, one))], 0.20, "workshop", "workshop"),
        *cells("Workshop_Stores_Front", P["bays_front"], P["bay"], D3[:1], 0.35, "workshop", "workshop"),
        *cells("Workshop_Stores_Back", P["bays_back"], P["bay"], D3[:1], 0.35, "workshop", "workshop"),
        ("Transfer_Front", P["hangars_front"][1][1][1], P["front"][0], 80, 240, (-two, one), 0.05, "transfer", "workshop"),      # from the hangars, through a gate in the citadel wall
        ("Transfer_Back", P["back"][1], P["hangars_back"][0][1][0], 80, 240, (-two, one), 0.05, "transfer", "workshop"),
        *[(n, t + u0, t + u1, y0, y1, room_z(n, k), d, c, "crew") for n, _, k, u0, u1, y0, y1, d, c in ROOMS],
        ("Crew_Water_Upper", t - CREW_X - 22, t + CREW_X + 22, -TANKS["half"], TANKS["half"], TANKS["water"], 1.0, "tank", "heavy"),      # over the crew floors: a shield and the water reserve
        ("Air_Reserve", t - CREW_X - 22, t + CREW_X + 22, -TANKS["half"], TANKS["half"], TANKS["air"], 0.87, "air", "heavy"),      # liquid air, enough to fill about 2.5 km3 once; the water stands between it and the crew
        ("Crew_Water_Lower_Front", t - CREW_X - 22, t + TANKS["dock_gap"][0], -TANKS["half"], TANKS["half"], tuple(-z for z in TANKS["water_low"][::-1]), 1.0, "tank", "heavy"),
        ("Crew_Water_Lower_Back", t + TANKS["dock_gap"][1], t + CREW_X + 22, -TANKS["half"], TANKS["half"], tuple(-z for z in TANKS["water_low"][::-1]), 1.0, "tank", "heavy"),
        ("Local_Power", t - CREW_X, t + CREW_X, *PLANT, up, 0.8, "eng", "heavy"),            # narrower and longer than in generation 1, same volume
        ("Turret_Cooling", t - CREW_X, t + CREW_X, *PLANT, low, 0.8, "eng", "heavy"),
        ("Battery_Bank_A", a - 1100, a - 1100 + BATTERY, 40, 500, l1, 1.2, "eng", "heavy"),
        ("Battery_Bank_B", a - 1100, a - 1100 + BATTERY, 40, 500, l5, 1.2, "eng", "heavy"),
        ("Power_Distribution_A", t - 300, t + 300, 40, 280, l1, 0.5, "eng", "heavy"),
        ("Power_Distribution_B", t - 300, t + 300, 40, 280, l5, 0.5, "eng", "heavy"),
        ("Dock_Hall", t + DOCK["hall"][0], t + DOCK["hall"][1], -DOCK["half"], DOCK["half"], deck_z(5), 0.10, "dock", "dock"),      # on the centre line, in the gap between the two halves of power distribution B
        ("Cooling_Plant", t + 340, t + 815, 40, 500, l1, 0.6, "eng", "heavy"),
        ("Hydraulic_Plant", t + 340, t + 815, 40, 500, l5, 0.6, "eng", "heavy"),
        # separate tanks, so that one hole does not empty the belt
        *cells("Water_Belt_Front", list(enumerate(grid(a - 1250, t - 360, 5, 10), 1)), [(815, 900)], [("", two)], 1.0, "tank", "heavy"),
        *cells("Water_Belt_Back", list(enumerate(grid(t + 360, a + 1250, 2, 10), 1)), [(815, 900)], [("", two)], 1.0, "tank", "heavy"),
        # beside the citadel
        *cells("Hangar_Front", P["hangars_front"], [(40, 480)], [("", (-two, one))], None, "hangar", "hangar"),
        *cells("Hangar_Back", P["hangars_back"], [(40, 480)], [("", (-two, one))], None, "hangar", "hangar"),
        *[b for b in cells("Cargo_Bay_Front", P["hangars_front"], P["split"], [("", up)], None, "cargo", "cargo") if not b[0].endswith("__2a")],      # the top gun's well takes the inner cells beside the citadel
        ("Loading_Hall_Back", a + 1780, a + 1940, P["split"][1][0], 480, up, 0.05, "transfer", "hall"),      # generation 2.7: only its outer half; the rear gun's well takes the middle
        ("Cargo_Link_Front", a - 2320, a - 2260, 40, P["hall"], (up[0], 215), 0.05, "transfer", "hall"),      # from the front hall to the front cargo bays, which have no ring of their own
        *[b[:5] + ((up[0], 212),) + b[6:] if b[0].endswith("__2a") else b for b in cells("Cargo_Bay_Back", P["cargo_back"], P["split"], [("", up)], None, "cargo", "cargo") if not b[0].endswith("__1a")],      # generation 2.7: the rear gun's well takes the inner cells beside the citadel, and its channel the top of the inner cells behind the hall
        *cells("PDC_Magazine_Front", list(enumerate(grid(a - 2260, a - 1380, 4, 20), 1)), [(520, 690)], [("", two)], 0.8, "ammo", "slot"),
        *cells("PDC_Magazine_Back", list(enumerate(grid(a + 1380, a + 2260, 4, 20), 1)), [(520, 690)], [("", two)], 0.8, "ammo", "slot"),
        # front: light
        ("Loading_Hall_Front", a - 2950, a - 2320, -P["hall"], P["hall"], 215, 0.05, "transfer", "hall"),
        *cells("Hold_Front", P["hold"], P["hold_split"], [("_L2", (up[0], 215)), D3[1], ("_L4", (-215, low[1]))], None, "cargo", "cargo"),      # where the workshops were. Outside the citadel: nothing explosive
        ("Module_Side", a - 2950, a - 2320, 520, 680, 130, 0.05, "spare", "spare"),
        *[(n, *x, 40, 440, one, 0.25, c, "weapons") for n, x, c in zip(("Front_Magazine", "Front_Capacitors", "Front_Cooling"), P["support"], ("ammo", "eng", "eng"))],
        ("Front_Weapons_Deck", -3150, -2400, 480, 655, 110, 0.5, "turret", "weapons"),
        ("Top_Gun_Well", -1145, -680, -245, 245, (up[0], 322), 1.9, "turret", "weapons"),      # on L1 and L2, between the front cargo bays, with its magazine and battery bank A right behind it. As dense as a main turret's base
        ("Top_Gun_Capacitors", -1130, -700, 257, 557, (235, 307), 0.25, "eng", "weapons"),      # 2026-12-23: the top gun's own bank, one on each side of its well, on L1 over the front cargo bays. Charged, it fires one shot with the ship shut down
        ("Rear_Gun_Well", 2130, 2545, -245, 245, (up[0], 300), 1.9, "turret", "weapons"),      # generation 2.7: the top gun's well mirrored behind the citadel, over the back hangars
        ("Rear_Gun_Capacitors", 2150, 2470, 257, 620, (235, 307), 0.25, "eng", "weapons"),      # its own bank, shorter and wider than the top gun's, so that the back cargo rings still reach the loading hall
        ("Module_Front", -3860, -3200, 40, 440, one, 0.05, "spare", "spare"),
        ("Thruster_Plant", -4500, -3900, 60, 290, 60, 0.6, "eng", "heavy"),
        ("Nose_Sensors", -4930, -4560, -120, 120, 35, 0.2, "sensor", "weapons"),
        # back
        ("Reactor", 3000, 3480, -170, 170, 205, 0.95, "drive", "heavy"),
        *cells("Buffer_Tank", list(enumerate(grid(2980, 3500, 2, 10), 1)), grid(200, 520, 2, 10), [("", 205)], 1.0, "tank", "heavy"),
        ("Rear_Ammo", 2980, 3500, 545, 740, 100, 0.8, "ammo", "weapons"),
        ("Fusion_Fuel_Top", 3570, 3780, -120, 120, (174, 200), 0.2, "fuel", "heavy"),      # deuterium and helium-3, above and below the centre drive, right behind the reactor
        ("Fusion_Fuel_Bottom", 3570, 3780, -120, 120, (-200, -174), 0.2, "fuel", "heavy"),
        ("Drive_Centre", 3560, 4470, -150, 150, 170, 0.6, "drive", "heavy"),
        ("Drive_Inner", 3560, 4470, 200, 500, 170, 0.6, "drive", "heavy"),
        ("Drive_Outer", 3560, 4470, 550, 850, 125, 0.6, "drive", "heavy"),
    ]


def wells():
    """The wells of the side sets, on the right flank: x0, x1, y0, y1, z0, z1."""
    h, y0, y1 = TRI["well"]; return [(x - h, x + h, y0, y1, z - h, z + h) for x, z in TRI["at"]]


def carve(b, w, gap, least=30):
    """What is left of a block beside a well: the block in front of it, behind it, above or under it, and inside it. Pieces thinner than least are dropped."""
    x0, x1, y0, y1 = b[1:5]; z0, z1 = zr(b[5]); u0, u1, v0, v1, t0, t1 = w[0] - gap, w[1] + gap, w[2] - gap, w[3] + gap, w[4] - gap, w[5] + gap
    if b[3] < 0 or x1 <= u0 or x0 >= u1 or y1 <= v0 or y0 >= v1 or z1 <= t0 or z0 >= t1: return [b]
    m0, m1 = max(x0, u0), min(x1, u1); out = [(x0, m0, y0, y1, z0, z1), (m1, x1, y0, y1, z0, z1), (m0, m1, y0, y1, z0, min(z1, t0)), (m0, m1, y0, y1, max(z0, t1), z1), (m0, m1, y0, min(y1, v0), max(z0, t0), min(z1, t1))]
    out = [q for q in out if min(q[1] - q[0], q[3] - q[2], q[5] - q[4]) >= least]
    return [(b[0], *q[:4], q[4:], *b[6:]) for q in out]


def blocks(a=A):
    """The ship's blocks: name, x0, x1, y0, y1, z half height or (z0, z1), density, colour, role. y0 >= 0 blocks are mirrored on the left."""
    B = blocks27(a)
    if not G28: return B
    for w in wells(): B = [q for b in B for q in carve(b, w, TRI["gap"])]
    seen = {}
    for i, b in enumerate(B):                                           # the pieces of a cut block: name, name_p2, name_p3
        seen[b[0]] = k = seen.get(b[0], 0) + 1
        if k > 1: B[i] = ("%s_p%d" % (b[0], k), *b[1:])
    r = RESERVE; B += [("Side_Gun_Well__%d" % (i + 1), *w[:4], w[4:], TRI["density"], "turret", "weapons") for i, w in enumerate(wells())]
    q = MAIN_CAPS; B += [("Main_Gun_Capacitors_A", *q[:4], q[4], 0.25, "eng", "weapons"), ("Main_Gun_Capacitors_B", *q[:4], (-q[4][1], -q[4][0]), 0.25, "eng", "weapons")]      # density as the top gun's
    return B + [("Water_Reserve_Top", *r[:4], r[4], 1.0, "tank", "heavy"), ("Water_Reserve_Bottom", *r[:4], (-r[4][1], -r[4][0]), 1.0, "tank", "heavy")]


def joints():
    """The three hardpoints of a set, on the turntable: along the weapon's forward direction, and across it."""
    return [(TRI["joints"] * math.cos(math.radians(q)), TRI["joints"] * math.sin(math.radians(q))) for q in (0, 120, 240)]


def side_clear():
    """Smallest gaps between the weapons of one set, over every turn of each. The weapon of 1 stands on the first hardpoint, the weapon of 2 on the other two. Metres."""
    p, q, r = joints(); S = TRI; one, two = S["one"], S["two"]; d1 = math.dist(p, q); mid = ((q[0] + r[0]) / 2, (q[1] + r[1]) / 2); d2 = math.dist(p, mid)
    lift = one["axis"] + one["barrel"] * math.sin(math.acos(min(1, (d2 - 12) / one["barrel"]))) + one["bore"] if one["barrel"] > d2 - 12 else 0      # how high the weapon of 1 can reach at the bridge's near edge
    up = math.degrees(math.asin(min(1, (two["axis"] - two["bore"] - one["axis"] - one["bore"]) / one["barrel"])))
    return dict(barrel_of_2_over_1=two["axis"] - two["bore"] - one["top"], barrel_of_1_to_the_lifts_of_2=d1 - S["post"] - one["barrel"], barrel_of_1_under_the_bridge=two["base"] - max(one["axis"] + one["bore"], lift),
                barrel_of_1_to_the_next_1=d1 - one["radius"] - one["barrel"], barrels_of_two_1=one["step"] - 2 * one["bore"], one_may_rise_under_two_deg=round(up), barrel_of_3_to_the_next_set=min(math.dist(u, v) for i, u in enumerate(S["at"]) for v in S["at"][i + 1:]) - S["three"]["barrel"] - S["three"]["forward"] * 2 - S["three"]["radius"])


def aisles(a=A):
    """Corridors between the cells: name, decks, x0, x1, y0, y1. y0 >= 0 ones are mirrored on the left. Drawn as floors, like the streets of the crew district."""
    t = a + T; P = plan(a); h = AISLE / 2; out = []; E = CREW_X + 22; gap = lambda q: [(u[1][1], v[1][0]) for u, v in zip(q, q[1:])]
    for side, (x0, x1), end, wall in (("Front", P["front"], (t - CREW_X - 50, t - E), a - 1230), ("Back", P["back"], (t + E, t + CREW_X + 50), a + 1230)):
        lo, hi = min(x0, end[0]), max(x1, end[1]); s = side.lower()
        out += [("Workshop_Avenue_" + side, (2, 3, 4), lo, hi, -18, 18), ("Workshop_Entry_" + side, (3,), min(wall, lo if side == "Front" else hi), max(wall, lo if side == "Front" else hi), -18, 18)]
        out += [("Cells_Inner_" + side, (2, 3, 4), x0, x1, 280, 310), ("Cells_Middle_" + side, (2, 3, 4), x0, x1, P["flank"][0][1], P["flank"][1][0]), ("Cells_End_" + side, (2, 3, 4), *end, 18, 800)]
        out += [("Cells_Cross_%s_%d" % (side, i + 1), (2, 3, 4), *g, 280, 800) for i, g in enumerate(gap(P["cells_" + s]))] + [("Workshop_Cross_%s_%d" % (side, i + 1), (2, 3, 4), *g, 18, 280) for i, g in enumerate(gap(P["bays_" + s]))]
        H = P["hangars_" + s]; g = gap(H)[0]; u, v = H[0][1][0], H[1][1][1]
        y = P["split"][0][1], P["split"][1][0]; out += [("Hangar_Side_" + side, (2, 3, 4), u, v, 480, 520)]
        if side == "Front": out += [("Hangar_Cross_Front", (2, 3, 4), *g, 0, 520), ("Cargo_Aisle_Front", (2,), u, v, *y)]
        else: out += [("Hangar_Cross_Back", (3, 4), *g, 0, 520), ("Hall_Door_Back", (2,), *g, 0, P["split"][1][0])] + [("Cargo_Aisle_Back_%d" % i, (2,), *x, *y) for i, x in P["cargo_back"]]      # on L2 the loading hall takes the place of the cross corridor. Generation 2.7: the door runs from the node out to what is left of the hall, behind the rear gun's well
    u, v = P["hold"][0][1][0], P["hold"][1][1][1]
    out += [("Hold_Cross", (2, 3, 4), u - AISLE, u, 0, 520), ("Hold_Side", (2, 3, 4), u - AISLE, v, 480, 520)]
    out += [("Support_Cross_%d" % (i + 1), (3,), p[1], q[0], 0, 480) for i, (p, q) in enumerate(zip(P["support"], P["support"][1:]))] + [("Support_Side", (3,), -3150, -2350, 440, 480)]
    if not G28: return out
    cut = []                                                                  # generation 2.8: a corridor that would cross a side set's well stops in front of it, on that deck only
    for n, ks, x0, x1, y0, y1 in out:
        for k in ks:
            hit = [w for w in wells() if min(x1, w[1]) > max(x0, w[0]) and min(y1, w[3]) > max(y0, w[2]) and min(deck_z(k)[1], w[5]) > max(deck_z(k)[0], w[4])]
            cut.append((n, (k,), x0, x1, y0, min([y1] + [w[2] - TRI["gap"] for w in hit])))
    return cut


NODE = dict(half=6.5, y=(15, 28))      # a node: stairs and the risers of every line, in a shaft 13 m square on each side of the centre line, against the spine


def nodes(a=A):
    """Where the routes A, B and C meet and where people change decks: name, x, decks. The ones in the citadel reach L1 and L5."""
    t = a + T; c = {q[0]: (q[2] + q[3]) / 2 for q in aisles(a)}
    return [("Front", -3880.0, (2, 3, 4)), ("Hold", c["Hold_Cross"], (2, 3, 4)), ("Front_Hangars", c["Hangar_Cross_Front"], (2, 3, 4)), ("Citadel_Front", a - 1230, (1, 2, 3, 4, 5)),
            ("Workshops", c["Workshop_Cross_Front_2"], (1, 2, 3, 4, 5)), ("District_Front", t - CREW_X - 36, (1, 2, 3, 4, 5)), ("District_Back", t + CREW_X + 36, (1, 2, 3, 4, 5)),
            ("Citadel_Back", a + 1230, (1, 2, 3, 4, 5)), ("Back_Hangars", c["Hangar_Cross_Back"], (2, 3, 4)), ("Reactor", a + 2270, (2, 3, 4))]


def node_shafts(a=A):
    """Each node's shaft: name, x0, x1, y0, y1, z0, z1, on both sides. It stops short of the armor where the hull is thin."""
    t = stations(a); out = []
    for n, x, ks in nodes(a):
        w, h, c = at(t, x); lim = min(h * (1 - PSEUDO), h - c + w - NODE["y"][1] - 10) - 2
        out.append((n, x - NODE["half"], x + NODE["half"], *NODE["y"], max(deck_z(max(ks))[0], -lim), min(deck_z(min(ks))[1], lim)))
    return out


def check_aisles(a=A):
    """Cells that no corridor reaches, corridors that run into a block, and corridors that do not connect to the others."""
    t = a + T; bad = []; both = lambda y0, y1: ((y0, y1), (-y1, -y0)) if y0 >= 0 else ((y0, y1),); gap = lambda p, q: max(p[0] - q[1], q[0] - p[1], p[2] - q[3], q[2] - p[3])
    R = [(n, k, (x0, x1, *y)) for n, ks, x0, x1, y0, y1 in aisles(a) for k in ks for y in both(y0, y1)]; B = [(b[0], zr(b[5]), (b[1], b[2], *y)) for b in blocks(a) for y in both(b[3], b[4])]
    for n, k, q in R:
        z = deck_z(k)
        for m, w, p in B:
            if min(z[1], w[1]) - max(z[0], w[0]) > 5 and gap(p, q) < -.01: bad.append((n, "L%d runs into" % k, m))
    R += [(m, k, p) for m, w, p in B if m.startswith("Loading_Hall") for k in (2, 3, 4) if min(deck_z(k)[1], w[1]) - max(deck_z(k)[0], w[0]) > 5]      # the loading halls are open floors: they give access too
    need = ("Magazine_", "Citadel_Hold", "Workshop_", "Hangar_", "Cargo_Bay", "Hold_Front", "PDC_Magazine", "Front_Magazine", "Front_Capacitors", "Front_Cooling")
    for m, w, p in B:
        if m.startswith(need) and not any(min(deck_z(k)[1], w[1]) - max(deck_z(k)[0], w[0]) > 5 and gap(p, q) < .01 and (min(p[1], q[1]) - max(p[0], q[0]) > 5 or min(p[3], q[3]) - max(p[2], q[2]) > 5) for n, k, q in R): bad.append((m, "has no corridor"))
    N = R + [(n, k, (t + u0, t + u1, y0, y1)) for n, k, u0, u1, y0, y1 in streets()] + [("Spine", 3, (-4450, a - 1230, -15, 15)), ("Spine", 3, (a + 1230, SPINE_END, -15, 15))]
    for i, (x0, x1, y0, y1) in enumerate([q[1:5] for q in node_shafts(a)] + [(t + u0, t + u1, *sorted((y0, y1))) for u0, u1, y0, y1 in CREW_CORES]): N += [("lift %d" % i, k, (x0, x1, *y)) for k in (2, 3, 4) for y in both(y0, y1)]
    seen, todo = {0}, [0]
    while todo:
        i = todo.pop()
        for j in range(len(N)):
            if j not in seen and (N[i][1] == N[j][1] and gap(N[i][2], N[j][2]) < .01 or N[i][0] == N[j][0] and N[i][0].startswith("lift") and N[i][2] == N[j][2]): seen.add(j); todo.append(j)
    return bad + [(N[j][0], "L%d is cut off" % N[j][1]) for j in range(len(N)) if j not in seen]


def top_gun_poses(g=TOP_GUN):
    """A big gun's pivot and elevation, extended (ready, free to turn) and closed (back, low, along the slope, locked): x, z, degrees. Elevation is
    measured toward the muzzle, which is -X for the top gun and +X for the rear gun (g["s"])."""
    r = g["retract"]; s = g["s"]; t = stations(); xr = g["x"] + s * r["back"]; k = (at(t, xr + 5)[1] - at(t, xr - 5)[1]) / 10
    return dict(open=(g["x"], at(t, g["x"])[1] + g["rise"], math.degrees(math.atan(.03))), closed=(xr, at(t, xr)[1] - r["sink"], -math.degrees(math.atan(s * k))))


def top_gun_cut(g=TOP_GUN):
    """A big gun's opening in the top of the hull: a pit for the gunhouse and its lift, open into the well, and a channel for the barrel ahead of it.
    Each: name, corners (x, y) on the skin in order, depth, floor, and the sides with no wall, where the two meet."""
    r = g["retract"]; s = g["s"]; xr, _, er = top_gun_poses(g)["closed"]; hood = max(q[0] for q in g["hood"]); front = min(q[0] for q in g["hood"]); half, deep = r["channel"]
    p0 = s * (min(s * xr + front, s * g["x"] - g["column"]["r"]) - r["room"]); p1 = xr + s * (hood + r["room"]); w = g["column"]["r"] + r["room"]
    c0 = xr - s * (g["em"][-1][1] * math.cos(math.radians(er)) + 12 + r["room"] / 2)
    cuts = [p0] + sorted((q[0] for q in stations() if min(p0, c0) < q[0] < max(p0, c0)), reverse=s > 0) + [c0]      # generation 2.7: the channel is cut where it crosses a bend of the hull, one piece per facet
    return [(g["name"] + "_Pit", [(p1, -s * w), (p1, s * w), (p0, s * w), (p0, s * half), (p0, -s * half), (p0, -s * w)], r["pit"], False, (3,))] + \
           [(g["name"] + "_Channel" + ("_%d" % (i + 1) if i else ""), [(a, -s * half), (a, s * half), (b, s * half), (b, -s * half)], deep, True, (0,) if i == len(cuts) - 2 else (0, 2)) for i, (a, b) in enumerate(zip(cuts, cuts[1:]))]      # mirrored in y too, so the corners keep turning the same way


def top_gun_fit(g=TOP_GUN):
    """How a closed big gun fits: smallest gap above the channel's floor (barrel and breech), how far the gunhouse stands out of the skin, the gunhouse
    inside the well, and the smallest gap between the extended gunhouse and the skin over the whole traverse. Metres; negative is a collision."""
    s = g["s"]; t = stations(); xr, zr, er = top_gun_poses(g)["closed"]; xo, zo, _ = top_gun_poses(g)["open"]; e = math.radians(er); deep = g["retract"]["channel"][1]
    p0 = top_gun_cut(g)[0][1][2][0]; low = lambda d: max(q[3] for q in g["em"] if q[0] <= d <= q[1])      # lowest point under the axis: the breech, then the barrels
    floor = min(zr + d * math.sin(e) - low(d) - (at(t, xr - s * d * math.cos(e))[1] - deep / math.cos(e)) for d in range(g["em"][0][0], g["em"][-1][1] + 1, 10) if s * (xr - s * d * math.cos(e)) < s * p0)
    well = next(b for b in blocks() if b[0] == g["name"] + "_Well"); bottom = min(q[2] for q in g["hood"]); L = g["column"]["length"]; ends = sorted(xr + s * q[0] for q in g["hood"])
    inside = min(ends[0] - well[1], well[2] - ends[-1], zr + bottom - L - well[5][0], well[5][1] - (zo + bottom - L))      # closed in the well, and the extended lift still reaching into it
    clear = min(zo + bottom - at(t, xo + s * x * math.cos(math.radians(a)) - q * y * math.sin(math.radians(a)))[1] for x, y, _ in g["hood"] for q in (1, -1) for a in range(-g["traverse"], g["traverse"] + 1, 2))
    return dict(channel_floor=floor, gunhouse_out=zr + max(q[2] for q in g["hood"]) - at(t, xr)[1], well=inside, traverse_clear=clear)


def top_gun_room(g=TOP_GUN):
    """Blocks that reach into a big gun's pit or channel, apart from its own well."""
    t = stations(); out = set()
    for n, pts, deep, _, _ in top_gun_cut(g):
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        for b in blocks():
            ya = [(b[3], b[4])] + ([(-b[4], -b[3])] if b[3] >= 0 else [])
            if b[0] == g["name"] + "_Well" or not any(min(q[1], max(ys)) - max(q[0], min(ys)) > .01 for q in ya): continue
            for x in range(int(min(xs)), int(max(xs)) + 1, 5):
                k = (at(t, x + 5)[1] - at(t, x - 5)[1]) / 10; top = at(t, x)[1]
                if b[1] < x < b[2] and zr(b[5])[1] > top - deep * math.hypot(k, 1) and zr(b[5])[0] < top: out.add((n, b[0])); break
    return sorted(out)


def gun_clearance(g=TOP_GUN):
    """Smallest distance between a big gun's barrel and the hull, at its lowest elevation and over its whole traverse."""
    t = stations(); e = math.radians(g["low"]); z = at(t, g["x"])[1] + g["rise"]; out = []
    for d in range(230, 901, 10):
        r = next(r1 + (r2 - r1) * (d - a) / (b - a) for (a, r1), (b, r2) in zip(g["barrel"], g["barrel"][1:]) if a <= d <= b)
        out += [z + d * math.sin(e) - r - at(t, g["x"] - g["s"] * d * math.cos(e) * math.cos(math.radians(a)))[1] for a in range(0, g["traverse"] + 1, 5)]
    return min(out)


def gun_span(g):
    """Where a big gun's mass lies along the ship, from the back of its gunhouse to its muzzle: x0, x1."""
    return tuple(sorted((g["x"] + g["s"] * 230, g["x"] - g["s"] * 900)))


# Sensors. Passive arrays only listen, so they are always on: flush panels that never open. Lock directors are active: laser emitters that
# measure the exact distance and speed of one target, and give the ship away. They stay behind armored shutters until a weapon needs a lock.
PASSIVE = (("Front", "flank", -4250, -3350), ("Citadel", "flank", -1500, -850), ("Back_1", "flank", 3080, 3480), ("Back_2", "flank", 3790, 4010), ("Top", "top", -3800, -3250), ("Bottom", "bottom", -3800, -3250),
           ("Back_0", "flank", 2420, 2900),      # the only part of the flanks that looks a little to the back
           *[("Edge_%d" % (i + 1), "edge", a, b) for i, (a, b) in enumerate(((-3900, -3600), (-3500, -3200), (-1500, -1200), (-1100, -800), (2100, 2400), (2500, 2800), (3050, 3200), (3300, 3450), (3600, 4350)))])
# name, facet, x0, x1. Flank ones are on both sides, and edge ones on the four slanted edges, between the PDCs
XG = A + T
DIRECTORS = (("Nose", "nose", 0, 0, 32), ("Front_Weapons", "flank", -3250, 0, 40), ("Main_Turret_1", "flank", XG - 720, 190, 40), ("Main_Turret_2", "flank", XG + 720, -190, 40),
             ("Top_Gun_R", "top", -690, 420, 40), ("Top_Gun_L", "top", -690, -420, 40), ("Rear_Top_R", "top", 3640, 400, 40), ("Rear_Top_L", "top", 3640, -400, 40), ("Rear_Bottom_R", "bottom", 3640, 400, 40), ("Rear_Bottom_L", "bottom", 3640, -400, 40),
             ("Defence_1", "flank", 2180, 120, 30), ("Defence_2", "flank", 2180, -120, 30), ("Defence_3", "flank", 4090, 70, 26), ("Defence_4", "flank", 4090, -70, 26))      # name, facet, x, then y (top, bottom) or z (flank), half width of the emitter. Every weapon has its own, and the back has many, because its PDCs and interceptors have many targets at once
RADIATORS = dict(xs=tuple(range(2110, 2661, 50)), y=(480, 700), height=70, thick=6)      # fins underneath, on both sides, that slide out of the hull. Edge-on to the flanks, and far from the infrared sensors


def lights():
    """Exterior lamps: kind, facet, x, then y (top, bottom) or z (flanks). Facets "rim" and "collar" are the back and the sides of the nozzle recess, where the third number is (y, z) or z."""
    out = [(k, sd, x, 0) for k, sd in (("green", "right"), ("red", "left")) for x in (-4700, -3060, -450)] + [("green", "collar_r", 4860, 0), ("red", "collar_l", 4860, 0)]
    w, h = COLLAR["w"] - 13, COLLAR["h"] - 13; out += [("tail", "rim", COLLAR["x1"], q) for q in ((w, 0), (-w, 0), (0, h), (0, -h))]
    out += [("beacon", sd, x, 0) for sd, x in (("top", 600), ("top", 3340), ("bottom", 200), ("bottom", 3300))]      # generation 2.7: the top one at the back stands behind the rear gun's channel
    W = [("bottom", A + T + DOCK["u"] + 50 * math.cos(math.radians(45 * i + 22.5)), 50 * math.sin(math.radians(45 * i + 22.5))) for i in range(8)]      # around the docking port
    for _, x, y, half in CARGO_PORTS: W += [("top", x + s * (1.25 * half + 25), y + q * half * 1.2) for s in (1, -1) for q in (-1, 0, 1)]                 # around the cargo rings
    W += [("bottom", sum(b[1:3]) / 2, 0) for b in blocks() if b[8] == "hangar"]                                                                         # between the hangar exits
    W += [(sd, x, s * 600) for sd in ("top", "bottom") for x in (-2700, -1600, -250, 900, 1750, 3180) for s in (1, -1)] + [(sd, x, 0) for sd in ("right", "left") for x in (-2400, -1700, -150)]
    return out + [("white", *q) for q in W]


def sensor_numbers(million_km):
    """What the sensors can do at this distance: light delay there and back (s), error of a passive distance (km), width of the laser spot (m). The passive
    distance comes from the two ends of the ship, with angles good to 1e-8 rad; the laser has a wavelength of 1 micrometre."""
    R = million_km * 1e9; base = sum(PASSIVE[3][2:]) / 2 - sum(PASSIVE[0][2:]) / 2; return 2 * R / 2.998e8, R * R * 1e-8 / base / 1000, 2.44e-6 / 80 * R


def rounds():
    """Rounds per family of magazine cells: main gun rounds, and the top gun's own."""
    out = {}
    for b in blocks():
        if b[0].startswith("Magazine_"): n = b[0].split("__")[0]; q = TOP_ROUND if n in ("Magazine_Top_Gun", "Magazine_Rear_Gun") else ROUND; one = q["length"] * q["across"] ** 2 / q["room"]; out[n] = out.get(n, 0) + int(volume(b) / one)
    return out


def rear_weapons():
    """Rear deck, option D: (kind, position, outward normal). Half of the PDCs look out of the flanks, level with the ship."""
    t = stations(); W = []; C = COLLAR

    def slope(x, sg): d = (at(t, x + 5)[1] - at(t, x - 5)[1]) / 10; k = math.hypot(d, 1); return (-d / k, 0, sg / k)
    for sg in (1, -1):
        W += [("pdc", (x, y, sg * at(t, x)[1]), slope(x, sg)) for x, y in (((2900, -300), (2900, 300)) if sg > 0 else ((2950, -600), (2950, 600)))] + [("pdc", (4985, y, sg * C["h"]), (0, 0, sg)) for y in (-450, 450)]
        W += [("pdc", (4985, sg * C["w"], z), (0, sg, 0)) for z in (-110, 110)] + [("pdc", (4250, sg * at(t, 4250)[0], z), (0, sg, 0)) for z in (-90, 90)]
        W += [("icp", (x, y, sg * at(t, x)[1]), slope(x, sg)) for x, y in (((2350, -400), (2350, 400)) if sg > 0 else ((2800, -600), (2800, 600)))] + [("icp", (x, sg * (C["w"] if x > C["x0"] else at(t, x)[0]), 0), (0, sg, 0)) for x in (3700, 4680)]
    return W


# Generation 2.7: slots. The drawn ship is about the one of the middle of the game (2026-12-23), and at the start much of it is missing.
# The game's logic reads one list of weapon positions instead of the model: closed (a plain plate, nothing cut), open (the hardpoint is there,
# empty) or occupied. A main turret's slot is a motor mount: motor, transmission and the turntable's junction have to fit together.
SLOT_KINDS = dict(big_gun="an EM cannon in its well, pit and channel", motor="a main turret on its motor mount", front_gun="a casemate in the front weapons deck",
                  interceptor="an interceptor turret", pdc="an 8-barrel rotary cannon folding into its well")
if G28: SLOT_KINDS["triangle"] = "three hardpoints on a turntable: a weapon of 3, one of 2 and one of 1, or three of 1"
PDC_START = dict(x=(-3550, -1150, 850, 2850), rear=(2, 3, 14, 15))      # the owner, 2026-12-30: only some of the PDCs are there at the start. Which ones is the agent's: four places along the ship, on all four edges, and four around the nozzles (indices in rear_weapons())
MAIN_GUNS = dict(most=3, start=1)      # barrels on a main turret: how many fit, and the one basic gun it starts the game with (the owner, 2026-12-30)
SLOT_START = dict(Top_Gun="closed", Rear_Gun="closed", interceptor="open", triangle="open")      # all the owner's: the top gun's plate, the empty interceptors, and since 2026-12-30 the rear gun's plate, the empty side sets, the main turrets' single gun the front guns in place and the few PDCs (PDC_START), all in 2.8. In 2.7 the rest is open: None


def hardpoints():
    """Every weapon position: id (the object's name in build.py), kind, facet, x, state at the start of the game (closed, open, occupied, or None
    while the owner has not decided). Facets as build.py's: top, right, left, the edges ur, ul, lr, ll, and rear for the rear deck."""
    out = [(g["name"], "big_gun", "top", g["x"], SLOT_START[g["name"]]) for g in GUNS]
    out += [("Main_Turret_" + f, "motor", sd, A + T, "occupied" if G28 else None) for f, sd in (("R", "right"), ("L", "left"))] + [("Front_Gun_" + f, "front_gun", sd, -2775.0, "occupied" if G28 else None) for f, sd in (("R", "right"), ("L", "left"))]
    out += [("HP_ICP_%s_%02d" % (f, i + 1), "interceptor", sd, A + T + dx, SLOT_START["interceptor"]) for f, sd in (("R", "right"), ("L", "left")) for i, dx in enumerate(INTERCEPTORS)]
    out += [("PDC_%03d" % (4 * i + 2 * j + k), "pdc", "ul"[sg < 0] + "rl"[s < 0], x, ("occupied" if x in PDC_START["x"] else "open") if G28 else None) for i, x in enumerate(PDC_X) for j, s in enumerate((1, -1)) for k, sg in enumerate((1, -1))]
    if G28: out += [("Side_Set_%s_%d" % (f, i + 1), "triangle", sd, x, SLOT_START["triangle"]) for f, sd in (("R", "right"), ("L", "left")) for i, (x, _) in enumerate(TRI["at"])]
    hp = 0
    for i, (kind, pos, _) in enumerate(rear_weapons()):
        if kind == "pdc": out.append(("Rear_PDC_%02d" % i, "pdc", "rear", pos[0], ("occupied" if i in PDC_START["rear"] else "open") if G28 else None))
        else: hp += 1; out.append(("HP_ICP_REAR_%02d" % hp, "interceptor", "rear", pos[0], SLOT_START["interceptor"]))
    return out


def slot_counts():
    """How many slots of each kind, and how many of them start closed, open, occupied or undecided."""
    out = {}
    for _, kind, _, _, st in hardpoints(): d = out.setdefault(kind, {}); d[st or "undecided"] = d.get(st or "undecided", 0) + 1
    return out


def at(t, x):
    for a, b in zip(t, t[1:]):
        if a[0] <= x <= b[0]:
            f = (x - a[0]) / (b[0] - a[0]); return [p + (q - p) * f for p, q in zip(a[1:], b[1:])]
    return [0, 0, 0]


def inner(x, t=None):
    """Half width, half height and chine of the inside of the armor."""
    w, h, c = at(t or stations(), x); e = h * PSEUDO; return w - FLANK_ARMOR, h - e, c + FLANK_ARMOR * math.sqrt(2) - FLANK_ARMOR - e


def check_armor(a=A):
    """Blocks that reach into the armor: name, position and by how many metres."""
    bad = []; t = stations(a)
    for n, x0, x1, y0, y1, z, *_ in blocks(a):
        for x in (x0, x1):
            w, h, c = inner(x, t); y, q = max(abs(y0), abs(y1)), max(abs(v) for v in zr(z)); over = max(y - w, q - h, (y + q - (w + h - c)) / math.sqrt(2))
            if over > .5: bad.append((n, round(x), round(over)))
    return bad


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
    full = lambda b: LIGHT_CARGO if b[0].startswith("Hold_Front") else CARGO
    load = sum(vol(b) * full(b) for b in B if b[8] == "cargo")
    ends = ((-3860, -3500), (3500, 3860))
    C = COLLAR; ring = (2 * (2 * C["w"] + 2 * C["h"]) * C["plate"] + len(DIVIDERS) * 2 * C["h"] * 4) * 7.8      # t per metre of collar
    for i in range(int((5000 + C["x1"]) / DX)):
        x = -5000 + DX * (i + .5); w, h, c = at(t, x); s = 0.0
        if w:
            area = 4 * w * h - 2 * c * c; used = 0
            for b in B:
                cut = (min(b[2], x + DX / 2) - max(b[1], x - DX / 2)) / DX      # share of the slice that the block fills
                if cut > 0:
                    ar = cut * vol(b) / (b[2] - b[1]); used += ar
                    d = b[6] if b[6] is not None else (full(b) if cargo == "middle" else 0.05) if b[8] == "cargo" else (0.05 if far else hangar)
                    s += ar * d
            for g in GUNS: g0, g1 = gun_span(g); s += max(0, min(g1, x + DX / 2) - max(g0, x - DX / 2)) / DX * g["mass"] * 1e6 / (g1 - g0)      # the big guns themselves, outside the blocks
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
    out["roles_km3"] = {r: sum(volume(b) for b in B if b[8] == r) / 1e9 for r in ("heavy", "crew", "dock", "cargo", "hall", "hangar", "workshop", "slot", "weapons", "spare")}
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
    out["crew_edge_g"] = al * max(math.hypot(x - c, z) for b in B if b[8] == "crew" for x in b[1:3] for z in b[5]) / G
    return out


def crew_areas():
    """Footprint of each kind of room, in m2, both sides together."""
    out = {}
    for n, t, k, u0, u1, y0, y1, *_ in ROOMS: out[t] = out.get(t, 0) + (u1 - u0) * (y1 - y0) * (2 if y0 >= 0 else 1)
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
    print("outside the hull:", check() or "none", "| in the armor:", check_armor() or "none", "| overlaps:", overlaps() or "none", "| crew access:", check_access() or "all rooms have a street", "| inside the CDC:", check_cdc() or "rings, balcony and stairs fit, the captain's door opens onto the ring", "| cells:", check_aisles() or "every cell has a corridor, all connected", "| rounds:", rounds(), "| turret minus centre of mass: %.0f m" % (A + T - solve_com(mass())))
    for g in GUNS: print("%s: clears the hull by %.0f m | closed and open (m): %s | in its pit or channel: %s" % (g["name"], gun_clearance(g), {k: round(v, 1) for k, v in top_gun_fit(g).items()}, top_gun_room(g) or "nothing"))
    print("slots:", slot_counts())
    if G28: print("side sets, gaps in m:", {k: round(v, 1) for k, v in side_clear().items()})
    print(json.dumps(json.loads(json.dumps(report()), parse_float=lambda v: round(float(v), 3)), indent=None))
