# Titan Class Design

Design direction for Lumen's ship, its Combat Direction Center (CDC) and the
player's role aboard it. It collects the decisions made so far and marks what
is still a proposal or an open question.

**Bridge and CDC (2026-12-23):** the bridge is the whole room, three floors tall. The CDC is its middle floor,
with the weapons console. Until that day this document and the drawings called the whole room the CDC. The
approved drawings and the names of files, such as `assets/cdc_room`, still do.

This document is the source for the ship. The crew, the story, the contracts and the rest of the game are in the
[GDD](../Autoria/Intermediates/gdd.md), and the owner's own words are in the [notebook](../Autoria/gdd_wip.md).

Status labels used below:

- **Decided**: the owner chose it.
- **Proposed**: a suggestion that still needs the owner's choice.
- **Open**: nobody has answered it yet.

**Approved: generation 2 (2026-12-17).** The owner approved the generation 2 model
and its three blueprints: the top view, the deck sections and the deck plans.
Everything drawn in them is decided, except what the drawings themselves list as
open. Proposals that exist only in the text stay proposals. The owner may still
change anything later.

**Approved: generation 2.2 (2026-12-18).** The owner approved it together with generation
2.1, which it includes. The drawings and the model show both. Where they differ from the
generation 2 text in this document, they are the current layout. As before, what is
drawn is decided, except what this document lists as open or as a placeholder.

- [Generation 2.1](#generation-21-docking-port-and-smaller-batteries): much smaller
  battery banks, and a docking port, because the ship had no way in or out.
- [Generation 2.2](#generation-22-cells-corridors-and-cargo-rings): the large modules are
  divided into cells with corridors, the workshops move into the citadel, the main
  magazines shrink, and the cargo gets its own rings on top of the hull.

**Approved: generation 2.5 (2026-12-18).** It includes generations 2.3 and 2.4. Its drawings are now in
`gdd/Autoria/Intermediates/blueprints/historico/gen2.5/`.

**Approved: generation 2.8 (2026-12-30), the current layout.** It adds four sets of three hardpoints on each flank and
radiators on top of the hull. See [Generation 2.8](#generation-28-weapons-in-triangles-and-radiators-on-top). Its
drawings are in `gdd/Autoria/Intermediates/blueprints/atual/`, and the model in
`gdd/Autoria/Intermediates/models/atual/titan-gen2.8.blend`. This is the default source for the game export.

**Approved: generations 2.6 and 2.7 (2026-12-25).** Generation 2.6 brings lifts with zigzag stairs,
the crew district in human floors with the captain's room against the bridge, the lines of the ship, a redundant
ammunition feed, cameras, a rail cart, the pressure zones, and a top gun and PDCs that retract. See
[Generation 2.6](#generation-26-access-lines-ammunition-and-pressure). Generation 2.7 makes the back of the hull about
40 m taller, adds a rear gun equal to the top one, and makes every weapon position a slot that can be closed, open or
occupied. See [Generation 2.7](#generation-27-the-rear-gun-and-the-slots). The owner approved the drawings of 2.7, which
include everything in 2.6. They are in `gdd/Autoria/Intermediates/blueprints/historico/gen2.7/`, and the model in
`gdd/Autoria/Intermediates/models/atual/titan-gen2.7.blend`.

**Approved: generation 2.3 (2026-12-18).** It adds a far stronger and heavier top gun, and
passive and active sensors. What is drawn is decided, except what this document lists as open. Generation 2.4
adds [exterior lights](#generation-24-exterior-lights) to it, and generation 2.5
[real armor with slots](#generation-25-armor-with-slots). See
[Generation 2.3](#generation-23-the-great-top-gun-and-the-sensors). The approved 2.2
drawings are in `gdd/Autoria/Intermediates/blueprints/historico/gen2.2/`.

Generation 2 keeps the spindle hull and the layout approved on 2026-12-16 as
generation 1, including option D for the back of the ship. It changes the crew area,
the main magazines and the weapon that covers the front. See
[Generation 2](#generation-2-crew-district-and-top-gun). The older drawings stay as
a record in `gdd/Autoria/Intermediates/blueprints/historico/`: generation 2 in `gen2/`, generation 1 in
`gen1/`, and the two schematics approved on 2026-12-13 in `2026-12-13/`. The Git tags `titan-gen1` and
`titan-gen2` hold each generation with its model and scripts.

Directions are always front, back, left, right, up and down. Nautical terms are
not used.

![Top view of the Titan class, spindle hull](../Autoria/Intermediates/blueprints/atual/titan-zones.svg)

The blueprint is to scale. Front is on the left, back on the right, and the two
flanks are the top and bottom edges.

## Premise

**Decided.**

- The protagonist commands the weapons side of the CDC. They never control the
  ship. The captain owns the route, the rotation and every maneuver.
- The bridge has no windows. The only view outside is through physical external
  cameras that the player selects on the console.
- The ship works for a corporation that does not ask questions. Jobs are
  escorting very important or very rich people, transporting cargo (usually
  illegal), or escorting a supercargo ship when the cargo is too large to carry.
- The game leans toward simulation: turret motors, transmissions, gears and
  their temperatures, gun temperatures, electrical power, resources, radar, and
  long-range Doppler lidar.
- The realism follows The Expanse, with one shortcut: down is the floor and the
  decks are horizontal, as in the series.

**Why this ship exists (decided 2026-12-16).**

- The Titan belongs to an earlier generation than the other ships of its
  universe. Its main offensive power is an analog gun turret. The navies that
  modernized moved to missiles.
- They moved because a turret like this is complex to operate. That complexity
  is part of the simulation.
- They also moved because of a war (2026-12-28). In the [great war](<Base do Mundo.md#a-grande-guerra>), saturation
  missiles beat the Federation's battleships. Orders for analog ships fell, and the company that built the Titans, which
  imported most of its parts, went bankrupt. Some makers still produce parts on demand.
- Much of the Lumen has been replaced with more modern versions since then, the guns included (2026-12-28).
- The ship is still worth running because it costs far less to resupply with
  ammunition, as long as the crew knows how to handle it.
- The ship is built to protect the turret and its components.
- **It never lands** (2026-12-25). A ship this size could not lift off again. At most it stays in orbit, flies
  suborbital, or docks at the ring of access stations that almost every moon and planet has.
- It works in the shadows, in the clandestine market. It has to be
  self-sufficient, without a navy behind it. That is why it has hangars.

## The ship

### Class

**Decided.**

- **Titan** (Titã) is the player's ship class. In this generation it sits below battleships, and the sizes of the two
  classes may overlap (2026-12-28). It is kilometers long. Before that day it was placed between capital ships and
  megaships. See the [ship classification](<Base do Mundo.md#como-as-naves-são-classificadas>).
- **Lumen** is the name of the player's ship, not of the corporation
  (2026-12-19). The four owners gave it that name on the night they bought it (2026-12-28).
- **The class has several similar ships** (2026-12-28). The ones on the Federation's front line in the great war were pure
  arsenal, far more aggressive. The Lumen was built before that war, was not one of them, and has a defensive layout.
- **Raptor** is a fully stealthy variant built for single strikes. It is the
  biggest threat in the game. *Open since 2026-12-28:* whether it is still a variant of the Titan, because a
  stealth ship is now another category, with another hull.
- The ship is mirrored left to right. Whichever flank faces the target has a
  full weapons set, and a badly damaged flank can be turned away.
- The hull is long. Its front extends forward and narrows toward the nose.
  It is not a true triangle.
- The hull is widest at the citadel, folds inward behind it, and widens again
  at the back, to fit five drives side by side.
- The exterior is made of flat, faceted stealth panels, inspired by the
  F-117 Nighthawk. All weapons retract behind closed panels.
- **The Lumen is not a stealth ship** (2026-12-28). It only uses stealth tactics. A stealth ship has another hull geometry,
  another paint and no exposed weapons. The shape is a soft, geometric stealth, with too many exposed points to count as
  more. The owner leaves small hull changes open, to improve it, as long as the ship keeps its look and does not become
  another ship. It will never be classed as a stealth ship.
- The whole hull is an armor shell wherever possible. Only antennas and
  radiators are left without it.

### Hull topology

**Decided (2026-12-16).**

- The hull is the **spindle** (option B below), at 10 km.
- The heavy parts stay in the middle. The ends stay light, for a high pitch
  speed.
- The hull keeps spare room for modules, cargo bays and corridors.
- The hangars do not go at the ends, because they can become very heavy.
- The side profile stays low. There are **five drives**, side by side, because
  the thrust the ship needs does not grow in step with its size.

**Decided: the layout**, as approved in the blueprints:

- `titan-zones.svg`: top view;
- `titan-decks.svg`: lengthwise section, four cross-sections and a plan of the
  crew district;
- `titan-deck-plans.svg`: a plan of each deck, L1 to L5.

The 3D model is `assets/titan/source/titan.blend`. The drawings and the model come
from the same file, `assets/titan/source/fuso_layout.py`. After a change there, the
drawings and the model have to be generated again; see
the Titan asset notes in `assets/titan/README.md`.

- **Decks:** flat, 154 m tall each. L3 runs the whole ship. L2 and L4 end near
  the front thrusters. L1 and L5 exist only around the citadel. A turret base of
  460 m across fits L2–L4 exactly.
- **Spare room** goes into the width, not the height, so the flank the enemy
  sees stays thin.
- **Citadel:** the turret wells, the main magazines and the crew district on L2–L4.
  Battery banks, power distribution, the cooling plant and the hydraulic plant
  move into it, on L1 and L5. Battery banks A and B are then a full ship's
  height apart.
- **Main turrets** on the center of mass. Their recoil then does not turn the
  ship, which matters because the yaw thrusters are weak.
- **Hangars** on L3–L4, right in front of and right behind the citadel, with the
  exits underneath and the cargo bays above them on L2.
- **PDC magazines** beside the hangars, as four mission-module slots. They feed
  the defence points along both edges, on L2 and L4.
- **Water belt** along the citadel's flanks. It is reaction mass that also works
  as armor, and it keeps that weight in the middle.
- **Front weapons** farther back than before, 3.8 km from the center of mass.
  They add about 0.4 s to the 30° pitch.
- **Rear weapons:** 16 PDCs and 8 interceptor hardpoints around the drives, with
  the nozzles in an armored recess. See [Rear weapons](#rear-weapons).
- **Front 3 km:** about 14% of the volume and 4% of the mass. No crew, because
  the nose peaks at about 4 g in a fast pitch.
- **Corridors:** one along the ship on L3. At the citadel walls it splits into
  route A on L1 and route B on L5.

In this model a 30° pitch takes about 17 s, against 22 s with the same mass
spread evenly. The nozzle recess and its shield cost 1.7 s of that. The densities
behind these numbers are assumptions.

**Drives.** Scaling a ship 3.3 times multiplies its mass by about 37 and its
nozzle area by about 11. Two scaled drives would give 30% of the old
acceleration, and five give 75%. Matching it would take about seven drives, or
five that are a third stronger. Five in a row can also turn the ship by
throttling one side, and losing one outer drive can be balanced by shutting
down the opposite one.

**Options considered (2026-12-16).** Three hull shapes at 10 km. All three put
the turret machinery, the main magazines and the CDC in one armored box, the
citadel. The comparison sheet is `assets/titan/studies/renders/titan_topologies.png`.

| | A: current line | B: spindle | C: spine |
|---|---|---|---|
| Idea | The older hull at 10 km | Everything vital in the middle, thin ends | Armored block on a thin beam |
| Target seen from the flank | 6.2 km² | 6.0 km² | 4.8 km² |
| 30° pitch | 27 s | 20 s | 19 s |
| Acceleration at the nose | 1.4 g | 2.7 g | 3.1 g |
| Flank to the CDC | 428 m | 690 m | 710 m |
| 200 m destroyers, one layer | 24 | 70 | 36 |
| Hangar exits | On the flank, beside the turret | Underneath | Underneath |

The numbers compare shapes only. They assume the same density everywhere and
pitch thrusters that push with half the ship's weight at 1 g, with the ship at
rest before and after the turn. The front and rear weapons are not drawn.

### Scale and decks

**Decided:**

- There are five main decks (L1 to L5).
- Two **armor decks**, L0 and L6, close the hull at the top and the bottom, one above L1
  and one below L5. They are only armor and part of the outer hull. They are
  not usable decks and do not count among the five.
- Each deck is very tall. Only the access corridors are human height.
  Hangars, the reactor and turret machinery rooms are huge.
- Some modules span several decks: the hangars use L3–L4, and the main turret
  wells and main magazines use L2–L4.
- The crew lives and works around the middle of the ship. In flight, automated systems
  handle repair, sealing and redundancy everywhere else, so nobody walks
  kilometers. They cannot fix everything: see [Redundancy and damage](#redundancy-and-damage).
- The ship may grow as needed to fit what it carries.
- **Length: about 10 km** (2026-12-16), the owner's conservative estimate. The
  hull is 1,840 m wide and 880 m tall at the citadel.
- **Deck height: 154 m.** The decks are flat. L3 runs the whole ship. L2 and L4
  end near the front thrusters. L1 and L5 exist only around the citadel.
- **The size is there for the simulation** (2026-12-21). The ship is absurdly large
  only so that its systems can be simulated, so its interior does not need real sizes.
  The crew district, the bridge and their stairs are drawn as schematics at the scale of
  the blocks. The space the player walks through is the
  [bridge in the game](#the-bridge-in-the-game). On 2026-12-21
  the owner left showing the ship's true size as a slim maybe. The idea below brings it back.

**Owner's idea (2026-12-27):** in normal play the player sometimes has to leave the citadel, for
a repair, to talk to someone in the crew or for another need. Some of those trips need a space
suit, because the areas outside the citadel do not have to be pressurized. They show the size of
the ship little by little. Later, an optional tour lets the player cross the ship at its canonical
scale, without the compression used in the rest of the game, even if it takes hours. See
[item 36](../Autoria/gdd_wip.md#36-notas-livres-e-correções).

**Decided (2026-12-27):** the player sometimes repairs something outside the citadel. It is always
very close to the citadel, because the player must not be made to walk the whole ship for nothing.
The work is trivial, such as adjusting a system, and rarely serious. For example, a junction that
connects a system to the citadel drops out, and the player goes there and reconnects it. These
events are rare: they add variety and must never become a chore.

**Proposed:**

- A two-level grid for modeling:
  - a large structural grid for decks, hangars, turrets and the reactor;
  - a 3 m human-scale grid for rooms and corridors in the crew district.

  The large grid is a multiple of the small one, so modules snap together.

### Deck use

The top view stacks all five decks into one picture. These sections show which
decks each block spans. L1 is the top main deck.

![Lengthwise section, cross-sections and crew district](../Autoria/Intermediates/blueprints/atual/titan-decks.svg)

The third blueprint has a plan of each deck.

![Plan of each deck, L1 to L5](../Autoria/Intermediates/blueprints/atual/titan-deck-plans.svg)

**Decided:**

- **Armor decks**, L0 above L1 and L6 below L5: armor and outer hull only. They were called
  pseudo decks before generation 2.5.
- **L1 and L5**, the outermost main decks: route A on L1 and route B on L5. A
  shot from the side cannot cut both, because they are a full ship's height
  apart. Inside the citadel they also hold the engineering machinery:
  - **L1:** battery bank A, power distribution A and the cooling plant;
  - **L5:** battery bank B, power distribution B, the hydraulic plant and, since
    generation 2.1, the dock hall.
- **Main turret wells:** L2–L4, with the turret base and its motor at the side
  wall.
- **Main magazines:** L2–L4, in cells in front of the turret wells and behind them.
  The other cells in the citadel are modular.
- **Interceptor hardpoints beside the main turrets:** L3, in line with the turret,
  on the middle of the flank. The ammunition line still runs on L4, one deck below.
- **Crew district**, over three decks between the turret wells. See
  [Generation 2](#generation-2-crew-district-and-top-gun):
  - **L2:** the CDC's equipment, life support (air and water), medical and
    quarters;
  - **L3:** the bridge, with the CDC in it, the most protected point of the ship, with the captain one level
    above the bridge's floor, engineering control, the engineers' room, the armory, and mechanical and
    electrical maintenance;
  - **L4:** the **crew commons**, under the bridge, and more quarters. See
    [Crew spaces](#crew-spaces).
- **Top gun:** at the height of L1, above the front cargo bays, right in front of the
  citadel.
- **Hangars:** L3–L4, with the exits underneath. **Cargo bays:** L2, above the
  hangars.
- **PDC magazines:** L2–L4, beside the hangars. Their feed lines run along both
  edges of the hull, on L2 and L4.
- **Workshops:** L2–L4, in the middle of the citadel, in front of the crew district and
  behind it.
- **Front hold:** L2–L4, in front of the front hangars.
- **Front:** weapons L2–L4, with their magazine, capacitors and cooling together
  on L3. Nose sensors, pitch thruster plant and light modules on L3.
- **Back:** reactor, buffer tanks and drives L2–L4, rear ammunition L3.
- **Main corridor:** L3, along the centerline. At the citadel walls it splits
  into routes A and B.

### Zones

**Proposed.** The ship is split by how dangerous each area is, from back to
front:

| Zone | Contents | Crew |
|---|---|---|
| Hot | Fusion reactor, five drives | None in flight; automated maintenance, and a team in port |
| Buffer | Buffer tanks, fusion fuel, radiators | Rare visits |
| Engineering | Battery banks, cooling plant, hydraulic plant, power distribution, inside the citadel | Maintenance visits; run from engineering control |
| Habitable | CDC, captain, engineering control, life support, commons, quarters, medical, corridors | Yes |
| Light front | Thruster plant, nose sensors, light modules, front weapons | None in a fast pitch |

The buffer tanks sit on both sides of the reactor. Water and hydrogen block
reactor radiation well. Nothing that holds people sits next to the reactor, and
the rear ammunition has a buffer tank between it and the reactor.

### Layout from front to back

**Decided**, as approved in the blueprints:

1. **Nose sensors**, dedicated to the front weapons.
2. **Pitch thrusters and their plant**, on the top and the bottom of the hull.
3. **Light modules**, free to use.
4. **Front weapons decks** along the two edges of the front, one on each side,
   with their magazine, capacitors and cooling between them.
5. **Front hold** for light cargo, with light modules beside it.
6. **Front hangars** with the cargo bays above them, two PDC magazines beside them,
   and the **top gun** above the cargo bays.
7. **The citadel**, about 2.5 km long, with the center of mass inside it:
   - the **main turrets**, one on each flank, on the center of mass;
   - the **main magazines** and modular cells in front of and behind the turret wells;
   - the **workshops** on the centerline, between the hangars and the crew district;
   - the **crew district** on the centerline, between the turret wells;
   - the **engineering machinery** on L1 and L5;
   - the **water belt** along both flanks.
8. **Back hangars** with the cargo bays above them, and two more PDC magazines.
9. **Reactor** on the centerline, with a buffer tank on each side and the rear
   ammunition outside them.
10. **Five drives** side by side, with the back pitch thrusters above and below
    them.

The back hangars stand between the citadel and the reactor, so the CDC does not
crowd it.

The crew district is centered on the point the ship rotates around, so the crew feels
little of each rotation. In the fast pitch it is about 0.1 g in the CDC and up to
0.35 g at the ends of the district, against 4 g at the nose.

## Weapons

### Hardpoints

**Decided:**

- Every weapon retracts into a hardpoint for stealth. That includes the top gun (2026-12-19).
- A hardpoint needs internal structure that matches its size.
- **The ship is modular.** A hardpoint is part of the ship from the start, and the
  weapon is installed into it. At the start of the game the interceptor hardpoints
  are empty.
- Each weapons deck (front, lateral, rear) has its own sensor suite,
  specialized for that deck's task. The nose sensors serve only the front
  weapons.

**Proposed:**

- Size hardpoints by the depth of their well, because a turret's well holds
  much more than the gun:
  - the retraction mechanism;
  - the turntable and its bearing ring;
  - the rotation motor and gearbox;
  - the barrel cooling loop;
  - the ammunition hoist.
- Lateral turrets sit in the side wall. Their rotation axis points outward and
  they retract inward, horizontally, so their wells take width inside the
  citadel.

**Decided (2026-12-30):** weapons that stand on several hardpoints, so that the single main turret stops
being the whole focus. They go on the flanks, by the owner's choice of the same day, and are drawn in
[generation 2.8](#generation-28-weapons-in-triangles-and-radiators-on-top), approved on 2026-12-30.

- **Hardpoints in triangles.** The owner thinks it only works that way, because otherwise the weapon cannot retract. A
  weapon takes 1 hardpoint, 2 connected ones or 3. With 3, it can rise and also extend forward. This is the latest
  version of the idea. The [larger sets](../Autoria/Intermediates/descartadas.md#armas-em-conjuntos-de-quatro-ou-mais-hardpoints)
  came first.
- **One triangle can mix weapons,** such as one of 2 hardpoints and one of 1.
- **Every triangle has a turntable,** with the hardpoints on it. Besides it, the weapons of 2 and of 1 have a turn of
  their own, and the weapon of 2 stands higher so they do not collide.
- The front gun on each side could be an example of a weapon of 3 hardpoints. The main turret would be worth about 4.
- The weapons in mind are high-caliber turrets with an extreme rate of fire, for medium range.
- Missiles get special slots of their own, probably only for torpedoes.
- **Measured, with the front gun as the size of a weapon of 3:** a turntable 200 m across and a barrel of 330 m, spaced
  so that no barrel reaches the next weapon.

  | Where | How many fit | Depth | What it costs |
  |---|---|---|---|
  | Each flank, in front of the main turret | 5 | 280 m, as the front gun's | Four on each flank take 12% of the water belt, 2.5% of the cargo space and 4% of the front main magazines |
  | On top, over L1 | 13 | 209 m | No block. Some power and hydraulic lines have to go around |

  The first triangles, drawn with 230 m between hardpoints, do not work: their turntable would be 500 m across, larger
  than the main turret's.
- **Proposed: how each one moves.** With 1 hardpoint, a lift raises the weapon straight up. With 2, two lifts raise a
  bridge between them, for a longer or heavier weapon. With 3, three legs carry it up and 50 m forward. Three points
  are also the most that stay firm when the hull flexes.
- **Proposed: the triangle as the unit.** Each one holds a weapon of 3, or one of 2 and one of 1, or three of 1.
- **Proposed: who turns.** A weapon of 3 turns with the turntable, so its legs always lean toward the target. The
  smaller ones aim with their own turn, at different targets if needed. The main turret would then be the same system:
  motor, turntable, and the weapon on top.
- **Open:**
  - Whether the main turret stays on its motor mount, as decided on 2026-12-23. The agent reads the 4 hardpoints as a
    measure of its size only.

### The six ballistic cannons

**Decided (2026-12-29).** The ship has six ballistic cannons, not counting the interceptors. They are the ones already
drawn in generation 2.7:

| Where | How many | In the drawings |
|---|---|---|
| Central turret of each flank | 2 | The main turrets |
| Front turret of each flank | 2 | The front guns |
| On top, at the front | 1 | The top gun |
| On top, at the back | 1 | The rear gun, for defense |

The same day the owner first counted eight, with a back turret on each flank, and then dropped those two: in an
engagement the ship only has to align the front and the central ones. See
[the discarded ideas](../Autoria/Intermediates/descartadas.md#uma-torreta-de-trás-em-cada-lado).

### Retraction study

**Study, nothing decided (2026-12-19).** The owner asked to see in the model whether the top gun
and the other turrets have what they need to retract. In generation 2.5 they do not: every
weapon is modeled outside the hull, and only the PDCs and interceptor mounts have a slot. The
study folds the barrels, sinks each weapon until all of it is 5 m below the full thickness of the
armor, and lists what it runs into.

![Every weapon outside and inside the hull](../Autoria/Intermediates/images/historico/estudos/study_retract.png)

| Weapon | Sinks | Result |
|---|---|---|
| Top gun | 172 m | Fits in its well. The barrel takes up to 52 m of the ceiling of the front loading hall and grazes two cargo cells. Its opening is about 1.1 km long |
| Main turrets | 160 m | Fit in their wells, with the barrels lying forward. The barrels need a niche in the water belt, and they hit the nearest interceptor mount |
| Front guns | 122 m | Fit in the front weapons decks |
| 8 interceptors beside the main turrets | 84 m | Fit, with a niche in the water belt |
| 84 PDCs on the slanted edges | 66 to 76 m | Fit |
| 24 rear weapons | 65 to 97 m | 2 fit as drawn and 6 need a module or the mount to move. 16 have no room: 10 stand on the nozzle recess, whose walls are 26 m thick, and 6 run into the outer drives |

**Proposed:**

- Lower the ceiling of the front loading hall under the barrel, and trim the two cargo cells.
- Move the two interceptor mounts in front of each main turret 100 m forward.
- Leave niches in the water belt for the main barrels and the interceptors.

**Open:**

- What to do with the 16 rear weapons: move them in front of the drives, make the recess thicker,
  or accept that they stay outside.
- How the doors move, how thick they are, and the weight of the lifts.

Files: `assets/titan/studies/study_retract.py`, and `study_retract.blend`, where frame 0 is ready
to fire and frame 100 is hidden.

**Proposed in [generation 2.6](#generation-26-access-lines-ammunition-and-pressure):** the top gun closes
into a pit and a channel instead of sinking whole, and every PDC folds flat into a shallow well inside the
armor, so all of them fit, the rear ones included.

### Lateral weapons

**Decided.** Each flank has:

- the **main turret** in the middle;
- four **interceptor hardpoints** in line with the main turret, on the middle of
  the flank (L3): two in front of the turret and two behind it, evenly spaced. They
  are empty at the start, and interceptor turrets are installed into them later. The
  interceptors are much smaller than the main turret;
- **point-defense cannons (PDCs)**, 8-barrel rotary guns against missiles and
  craft that get too close. They sit on the hull chines, the angled facets along
  the four edges of the hull. The ship needs many of them. Their number and
  places are open.

The hangar exits are not on the flanks anymore. They open underneath, out of the
line of fire.

**PDC placement:**

- Each PDC covers the flank and, from its chine, the top or the bottom of the
  hull. A PDC level with the main turret would see only outward from the
  flank and leave the top and bottom of the hull blind.
- Their fields of fire cross, so the ship can lose several PDCs before a gap
  opens in its defense.
- They sit on all four edges and along the whole hull, so one raking shot cannot
  take them all. It is the same rule as the redundant lines.
- They retract into the chine facets, keeping the faceted stealth look.
- Their rate of fire is very high, so they need high-rate ammunition feeders that
  reach both the upper and the lower edge.
- Their wells are oddly shaped because the chines are angled, which needs care
  in 3D.

**Interceptors:**

- They shoot incoming projectiles down before they reach the ship.
- Their ammunition differs from the main turret's, but they share its ammo
  feeders.
- They can use the same motor type as the main turret, with a different
  transmission that allows extreme turret RPM.
- They stay next to the main turret for tactical reasons.

**Firepower:** the lateral main turret is stronger than the front weapon and
more precise. The two have different jobs; see
[Weapon roles and growth](#weapon-roles-and-growth).

**Growth space:** the main turret shown is the early-game weapon and will grow a
lot. The older layout reserved space for it above the hangars. The spindle
blueprints do not mark a reserved area yet. The free room on L1 and L5 around the
turret wells is the natural place (proposed).

### Main turret machinery

**Decided (2026-12-16).** The analog main turret is made of parts that the
simulation treats separately:

- **Guns:** the turret carries N guns, normally up to three. Each gun has its
  own weight.
- **Turntable:** it has its own weight, which includes its internal modules.
  Those modules will probably not be rendered.
- **Drive chain:** the turntable is coupled to a driveshaft and a transmission,
  driven by a motor. The simulation covers power, torque, force transmission,
  jams and similar faults.
- **Base:** it is fixed to the ship and is the heaviest part of the turret. The
  motor connects to it, and may sit inside it.
- High g loads at the ends of the ship are already planned in the simulation.
- **Every part can be swapped during the game** (2026-12-23), the whole motor included. The mix of barrels,
  cooling and ammunition feeders gives the turret its role, from a "bullet hell" to a long-range duel with
  single shots.
- **The motor needs more power** (2026-12-23), because the weights are going up. The game still uses the
  masses of the first study, with three guns.
- **Spare motors aboard** (2026-12-23): the player will want to keep different ones, because the ideal motor
  is hard to find for sale. Medium ports and stations swap parts, but do not sell them. In the study, the
  motor and its gearbox weigh 5.6 Mt, about 2% of the ship's cargo.
- **The junction with the turntable has to be compatible** (2026-12-23), because the motor's power reaches it
  through the transmission. With that, the motor can in theory be swapped in flight.
- **What the 2D simulation does** (Weapons Lab, the owner's reference): a motor that is too strong fits, and
  the transmission caps its torque, with no wear. It has four automatic gears, gear health, jams and repairs.
  The game's turrets still use one gear. The numbers are in the
  [GDD](../Autoria/Intermediates/gdd.md#43-montar-a-torreta), in Portuguese.
- **"Fuel" injection and overload** (2026-12-23):
  - Injection starts at 0 and works like an afterburner for the electric motor: more current from
    the reactor, through the ship's power distributors and a converter in the turret, and coolant straight into
    the winding, vented to space. The motor has to be compatible. Capacitors are for the weapons. The
    converters are in the drawings of [generation 2.6](#generation-26-access-lines-ammunition-and-pressure).
  - Overload is a safety lock. It unlocks the transmission for even higher injection. The transmission has to
    be compatible.
  - Every transmission is locked by default. Too much electrical load makes it cap the torque and wear.
  - A transmission without overload disconnects by itself above a threshold.
  - The turntable has automatic active braking.
- **The brake is hydraulic and fails safe** (2026-12-23): power keeps it released. If the transmission fails,
  it drops onto the turntable at full force and stops it by friction. The energy to keep it released is not
  counted. The 2D simulation does the opposite today: disconnecting releases the brake.
- **The base stays straight for now**, with the traverse axis pointing straight
  out of the flank. Tilting it is left for later, because it would change the
  simulation of the motors and actuators.

**Proposed model** (`assets/titan/studies/titan_turret.blend`, sheet in
`assets/titan/studies/renders/titan_turret.png`, numbers in `assets/titan/studies/turret_spec.json`):

- The base, the turntable, each gun's elevation and each gun's recoil have their
  own axes. The motor, shaft, pinion and ring gear turn together at the modeled
  ratios: 40:1 in the gearbox and 6:1 at the ring gear.
- The motor sits inside the base.
- **Imbalance:** the barrels weigh in front of the axis, so the main drives'
  acceleration tries to turn the turntable. With three guns at 45° this is more
  torque than holding the aim during the fast pitch. A counterweight at the back
  of the gunhouse would cut the peak power by more than half.
- **Blind cone on the axis:** the turret turns about an axis that points
  straight out of the flank. A target close to that axis needs a very fast
  turntable: 5.8 times the normal rate at 10° off the axis, 29 times at 2°. The
  captain can keep the target 20° to 30° off the axis, which is a natural use of
  [maneuver requests](#the-captain-and-maneuver-requests).

All sizes, weights and ratios in the model are assumptions.

### Front weapons

**Decided:** the front weapons decks stay, as approved in the blueprints.

- It covers the front at medium and long range, which nothing else does (2026-12-30). See
  [Weapon roles and growth](#weapon-roles-and-growth).
- It runs along the two narrowing edges of the front, one deck on each side.

- It takes the same mainstream rounds as the main turret, and also extremely specialized ones, with the right barrel.
  See [Ammunition](#ammunition).

**Open since the role changed on 2026-12-30.** The deck was drawn around a single strong shot. The owner has not said
what happens to this part:

- the small magazine, with one round ready in each gun.

The capacitor banks stay: these guns are [EM cannons](#ammunition) (2026-12-30).

**Decided (2026-12-30): shared rounds come by rail.** The rail cart already stops beside the front main magazines and
again at the front weapons, 3.4 km ahead. One way takes about 3 minutes, so the front guns cannot be resupplied quickly
in a fight. The special line stays for the specialized rounds. A main gun round is taken as 20 m across. For it to fit
in the spine, route C's lines there have to run about 7 m higher than drawn.

**Decided:** the front magazine, the capacitor banks and the front weapons'
cooling system sit together on L3, between the two front weapons decks. The
weapons sit farther back than in the older layout, 3.8 km from the center of
mass, to keep the nose light.

**Decided:** each front weapons deck reads as a casemate built into the hull, with
the barrel leaving through the armor. The front gun is a heavy, bulky turret: the
depth carries it and gives it room to hide when retracted. That weight and power
are why these weapons need their own cooling. The older schematic drew each deck
as a trapezoid. The blueprints show only the block it occupies, so its final shape
is a modeling detail.

**Decided (2026-12-20):** the front guns keep their round barrel. The gun with two rails is the top gun; see
[Generation 2.3](#generation-23-the-great-top-gun-and-the-sensors). Since 2026-12-30 the front guns are EM cannons too.

**Decided: connections of each front weapons deck.**

- A **fire-control sensor** of its own, to track the target and hold the lock.
  It needs no search sensors: the nose sensors are dedicated to it.
- **Power** from the capacitor bank on its side.
- **Cooling lines** from the front cooling system to the weapon and to its
  capacitor bank.
- **Specialized ammunition** from the front magazine, through its isolated line.
- **Sensor data** from the nose sensors.

### Rear weapons

**Decided.**

- The rear deck has a single job: keep anything from reaching the drives,
  which are the most critical point of the ship. While the drives run, the
  rear shield is open and the nozzles are exposed, so the rear deck guards
  exactly what cannot be armored.
- It carries several PDCs and interceptor turrets.
- Its turrets need ammunition buffers.
- The **rear ammunition** connects straight to the rear PDCs, so it is magazine
  and PDC feeder in one, with no separate feeder. The blueprints place it on L3,
  outside the buffer tanks.

**Decided (2026-12-16): option D**, the mix, out of four options compared in
`assets/titan/studies/renders/study_rear.png`:

- 16 PDCs. Eight look out of the flanks, level with the ship, where the enemy is in
  a broadside fight. Guns on the top and the bottom cannot reach that band. Four sit
  on the slopes behind the citadel and four on the top and bottom rim of the recess.
- 8 interceptor hardpoints: four on the slopes behind the citadel and four on the
  flanks. Like the ones beside the main turrets, they are empty at the start.
- The weapons are spread out, so one hit takes about two of the 16 PDCs.
- The nozzles sit in a light armored recess, with a divider between each pair.
- The shield is **one sliding shutter per drive**. Each runs on rails from the roof
  of the recess down over its nozzle. If one jams, the other four still close.

The recess plates are light to spare the pitch, so they take less punishment than a
heavy collar would. A small area right beside the exhaust has no cover. The number
of weapons and the plate thickness are assumptions.

**Note:** while the drive is running its exhaust already destroys anything
directly behind the ship. The rear deck matters most when the drive is off, in
stealth or while stopped.

### Weapon roles and growth

**Decided:**

- **Top gun: extremely strong** (2026-12-18). It is in another class from the lateral
  and front weapons, which is why it is so large and heavy. See
  [Generation 2.3](#generation-23-the-great-top-gun-and-the-sensors).
- **The two guns on top: one decisive shot** (2026-12-30). The single, very strong strike is their job, and they have
  their own capacitors for it. The one at the back stays for defense.
- **Front weapons: coverage** (2026-12-30). They are weaker in general than the main turret, and there to widen what
  the ship can reach. Without them it has no medium or long range coverage at all toward the front. Using one as the
  main weapon takes a lot of fine tuning. The single decisive shot was
  [once theirs](../Autoria/Intermediates/descartadas.md#canhões-da-frente-de-golpe-único).
- **Lateral weapons: sustained fire.** The lateral main turret is technically
  stronger than the front weapon. Its strength is keeping up fire for a long
  fight, fed by the large magazines, feeders and buffers.
- **Torpedo bays: secondary** (2026-12-28). The ship carries few torpedoes, because they are expensive. No generation
  draws the bays yet, so they need a new one, approved by the owner.
- **The ship grows by scaling, not by adding modules.** The layout stays as
  drawn. Installing a weapon into an empty hardpoint does not change the layout,
  because the hardpoint is already there. As the game goes on, the lateral weapon
  grows a lot, and the ship scales up in size around it. The top gun is the exception since 2026-12-23: see
  [What is fixed and what is installed](#what-is-fixed-and-what-is-installed).

**Decided:** the drawn layout is the topology and sizes are parameters. Scaling
the ship means changing numbers in the layout file, and the blueprints and the 3D
model are generated from it.

## Ammunition

**Decided.**

- Only the main turret has a dedicated buffer. Its cycle is:
  1. the pipeline takes rounds from the magazine to the turret;
  2. the preloader inserts them into the buffer inside the turntable;
  3. the gun fires only rounds that are already in the turntable buffer.
- The other turrets feed without that cycle. Exceptions:
  - the rear turrets need buffers;
  - the front weapon has an isolated line of its own, for its special ammunition.
- The interceptors share the main turret's ammo feeders.

**Decided (2026-12-30): the barrel is one of the things that decide the ammunition.**

- The main turret and the front guns both take different kinds of rounds.
- At the start of the game both use the same, mainstream kinds.
- While their barrels take the same rounds, the two can share them.
- The front guns have more barrels to choose from, for specific kinds of rounds, including extremely specialized ones.
- The rounds they share with the main turret come by the [rail cart](#generation-26-access-lines-ammunition-and-pressure).

**Decided (2026-12-30): the rounds of each kind of weapon.**

| Weapon | Rounds | Kinds to choose from | Which weapons |
|---|---|---|---|
| PDC | Low to medium caliber | | The PDCs |
| Interceptor | High caliber, specialized | | The interceptors |
| Low power cannon | Medium to high caliber | Small variations | The high-caliber turrets of the [side sets](#hardpoints), in the agent's reading |
| Mid power cannon | EM pallet rounds | This is where the kinds vary | The main turrets and the front guns |
| High power cannon | EM pallet rounds | This is where the kinds vary | The two guns on top, in the agent's reading |

**Decided (2026-12-30): the main turrets and the front guns are EM cannons too.** The owner gave two reasons:

- without that, the ship would have no room for enough ammunition;
- the speed of the projectile could not be controlled.

Their barrels stay round. In the agent's reading they have coils around them, while the guns on top use two rails.

**The main turrets' capacitors,** added to generation 2.8 on 2026-12-30: one bank over each turret's well, on L1, and one
under it, on L5, so that one hit cannot take both. Each is charged from the main distributor beside it. The closed
radiators still fit above them, with 41 m to spare. The rule about a full shutdown does not change: only the guns on top
can still fire.

**Decided (2026-12-30): inside, they are clusters of capacitor banks,** with thousands or millions of cells. That is what
lets the main turret raise its rate of fire a lot. The clusters charge at a variable speed, and the theoretical ceiling of
the rate of fire is how much energy can be carried to them. While the reactor gives unlimited power, the power bus sets
that ceiling, and it can be reconfigured to release more. Pushed too far, it can trip the ship's power. By default it
releases more for everything, the ammunition rails included. Then the recoil absorber limits the rate of fire, and at the
end the temperature does. The game does not simulate the cells one by one. See the
[simulation](<Ship Simulation.md#decided-by-the-owner>).

**Open:** what "EM pallet" means exactly. The speed of the projectile already has a control in the simulation, from 50%
to 150% of the nominal one.

**Decided:** the main magazines are in the citadel, right beside the turret wells,
and the rear deck has its own ammunition, because it is far from the middle.

**Proposed:**

- Redundant pipelines (2–3 routes) to each feeder, with a cross-connection
  between the left and right feeders, so that either feeder can supply both
  flanks.
- The turntable buffer becomes visible gameplay: when the pipeline is cut, the
  main turret keeps firing until its buffer empties, while automated repair
  looks for another route.

**Decided:** the PDCs need a further, large place to store ammunition. Their
small-caliber rounds take a huge volume.

**Decided:** four **PDC magazines** on L2–L4, beside the front and the back
hangars on both flanks, close to the center of mass because they are heavy. Feed
lines run from them along both edges of the hull, on L2 and L4, separate from the
main turret's ammunition line. The PDCs' very high rate of fire needs matching
feeders.

**Proposed:** the feed lines of the four magazines connect to each other, so that
any active magazine can supply any PDC when the others are emptied for a mission
or lost to damage.

**Decided (2026-12-20):** the ammunition feed is the priority. It should be redundant roughly the way an
aircraft is, without changing the ship's design much. It is drawn, and approved, in
[Generation 2.6](#generation-26-access-lines-ammunition-and-pressure).

**Open:** a further ammunition detail the owner forgot while describing the
front weapon. It may be the rule about the barrels, given on 2026-12-30.

### Mission modules

**Decided:**

- The four PDC magazines and the light modules are modular. Their space can be
  swapped between missions.
- By default, the four magazines hold PDC ammunition and the light modules stay
  free.
- A mission that needs fewer PDCs can empty a PDC magazine to carry more cargo. A
  mission that needs something more important can use the light modules for it.
- The modules at the front have to stay light, because weight there slows the
  pitch.
- The cargo bays above the hangars stay dedicated to cargo.

**Proposed:** loading the ship becomes a pre-mission choice with a cost. Fewer
PDC magazines means the PDCs run out sooner in a long fight.

## Power, propulsion and heat

**Decided:**

- The reactor is a fusion reactor. A cold boot is dangerous, so it is normally
  turned down, not off.
- **Forcing the reactor only stalls it** (2026-12-23). It does not melt or explode. As it heats up, the ship
  loses things in steps, by share of the temperature it can take:

  | Temperature | What happens |
  |---|---|
  | 60% | The reactor starts to wear |
  | 70% | Panels and buttons dim, and the ship is less stable, so aiming is harder |
  | 80% | Lights flicker, without getting in the way |
  | 85% | Non-essential power is cut, lights and life support included |
  | 90% | Buttons go dark but still work. Only the console screens stay on |
  | 95% | Full shutdown, and then a cold start, which takes time and preparation |

- **In a full shutdown** (2026-12-23), the turrets lose power, except the [top gun](#generation-23-the-great-top-gun-and-the-sensors).
  Only the console screens and the ship's displays stay on, in emergency mode. The cameras still work through
  the console, because they do not count as a power load.

- **Prepared cold start** (2026-12-23): for real stealth, the reactor can be off with the ship ready. It then
  goes from 0 to 100% power in 0.01 s, together with the five drives at 100%.
- **The reactor has its own internal batteries for the cold start** (2026-12-23). They are part of it, and
  nothing else can drain them.
- There are five drives, numbered 1 to 5 from the right flank to the left. Each
  is a fictional Epstein drive, the fusion torch from The Expanse.
- Each drive has two parts:
  - the **reaction chamber**, where the fusion is held by magnetic fields,
    stays inside the armored hull;
  - the **nozzle**, which shapes the plasma exhaust, sticks out behind the
    hull. The exhaust must leave without touching the ship, and the nozzle
    sheds a lot of heat by radiation.
- **Stealth:** idling the reactor and shutting the main drive off cuts the
  thermal signature drastically. For gameplay, the main torch cools on its own
  in moments.
- **Drive cooling:** the drive uses regenerative cooling, like current rocket
  engines. The fluid flows through the drive and cools it before it is used.

**Clarification:** two fluids are involved.

- The **fusion fuel** (deuterium, helium-3) is small in volume and feeds the
  reactor.
- The **reaction mass** (water or hydrogen) is large in volume. It cools the
  drive and is then injected into the exhaust, not into the reactor, where it
  would quench the fusion.

Each fluid has its own tanks and lines.

**Proposed:**

- The electrical reserve becomes the clock that limits how long the ship can
  stay in stealth, since the reactor is idling or off.
- Retractable radiators, because the reactor, the drives and the gun barrels
  all need to shed heat.

### Radiators on top of the hull

**Approved (2026-12-30)** with [generation 2.8](#generation-28-weapons-in-triangles-and-radiators-on-top), from the
owner's idea: radiators over the main turrets' motors and one pack for each gun on top.
The [12 fins on each side underneath](#generation-23-the-great-top-gun-and-the-sensors) stay as decided.

![The radiators on top of the hull, extended](../Autoria/Intermediates/images/atual/radiators_top.png)

| Pack | Where | Fins on each side | Free depth, for a fin of 70 m |
|---|---|---|---|
| Main turrets | Two packs over each turret well | 24 | 111 m, over the turret's capacitors |
| Top gun | Behind it, up to battery bank A | 4 | 75 m |
| Rear gun | In front of it, over the cooling plant | 5 | 75 m |

- The fins are the ones already underneath, with the same height, thickness and spacing. They are edge-on to an enemy
  on the flank and slide into the hull.
- On top alone they have about twice the area of today's radiators, so the ship would have three times as much.
- Closed, they touch no block and no line. Open, they stay out of the field of view of every passive array, and both
  guns on top turn without reaching them.
- **The outer packs moved in by about 120 m** from where the owner marked them. There, an open fin would hide the top
  of the ship from the PDCs on the upper edges: they would see only above 46°, instead of 26°.
- The same packs also fit underneath.
- **The cost:** the fins need slots in the armor right over the turret wells.

**Open:** whether the packs underneath exist. The owner allowed them if there is room, and they are not drawn.

### Drive internals

**Proposed.** The Epstein drive is fictional, so this follows real
fusion-propulsion concepts:

- **Magnetic nozzle.** The plasma is far too hot for any solid wall to touch.
  The nozzle is a skeleton of superconducting coil rings whose magnetic field
  forms the bell and guides the exhaust. The visible structure is a narrow
  throat at the hull that flares into a wide parabolic bell.
- **Bell size is about efficiency, not raw thrust.** Thrust comes from the
  reaction chamber: its power and how much mass it pushes out. A larger
  chamber needs a wider throat, which is why the back of the ship was widened
  for bigger drives. The bell turns the plasma's sideways motion into
  straight-back motion. A wider bell wastes less, with smaller gains the wider
  it gets. The magnetic field also reaches past the last coil ring, so the
  physical bell can be shorter than the effective nozzle.
- **Fixed nozzles in armored recesses.** Each nozzle is fixed to its drive and
  sits inside an open recess at the back of the hull. While the drives are
  off, in stealth or outside combat, an armored rear shield slides over the
  recess mouths, like a hardpoint closing. Only the shield moves: nothing in
  the thrust path has a moving joint. The torch cools quickly, so the shield
  can close soon after shutdown. Because the plasma follows the field, the
  recess walls stay clear of the exhaust. Stealth aircraft such as the B-2 and
  the F-117 hide their engine exhausts inside the airframe in a similar way.
  On the spindle the shield is one shutter per drive, decided with the
  [rear weapons](#rear-weapons).
- **Rejected: retracting the nozzle.** Pulling the nozzle into the hull would
  put a moving joint in the thrust path, move the cryogenic coil lines, and
  push the nozzle toward the drive itself. It is too delicate and dangerous.
- **Cryogenic cooling.** The coils must stay extremely cold right next to the
  hottest thing on the ship. Cryogenic reaction mass flows past the coils and
  the nozzle structure first, then is injected into the plasma. This is the
  regenerative cooling decided above.
- **Reaction-mass injection** at the throat, where the reaction mass is added
  to the exhaust.
- **Thrust structure.** Each drive pushes the whole ship through a thrust ring
  and long beams that carry the load forward into the hull's main structure.
  The beams run from the drives through the reactor and buffer zones.
- **Steering by field.** Changing the coil currents bends the exhaust, so the
  nozzle needs no mechanical gimbal and the armor around it has no moving
  joint.
- **Neutron shield** between each reaction chamber and the rest of the ship,
  backed by the reaction-mass tanks.
- **Startup power.** The reactor's internal batteries hold the energy to bring the coils and the
  reaction back up, which ties into the risk of a reactor cold boot.
- **Maintenance crawlways** around the chamber and the throat for repair
  drones.

### Maneuvering

**Decided (2026-12-16):**

- The vertical thrusters are extremely strong, for pitch control.
- The lateral thrusters, for yaw, do not need as much force.
- The usual evasive maneuver is to rotate the ship about its center of mass
  together with the main drives.

**Why it works:** in combat a flank faces the target, so the pitch axis points
at the target. Pitching keeps the flank, and the main turret, on the target at
any angle. Yaw would turn the flank away. Rotation alone does not move the
center of mass, so the main drives have to push the ship off the line of fire.

**Losing a drive:** the five drives push along parallel lines, and drive 3 is on
the centerline. If an outer drive is lost, the ship turns unless the opposite
drive is shut down, the field steers the remaining exhausts, or the thrusters
compensate. The captain has to handle that. Throttling one side on purpose also
helps the weak yaw thrusters.

**Decided (2026-12-19):** the pitch thrusters also roll the ship. High pitch speed, a
moderate to high roll and a high throttle make the Titan more maneuverable in combat than
most ships of its size. It can escape at high g while the main turret stays on the enemy.

**Decided (2026-12-23):** the roll also tracks targets and changes turrets, bringing the other flank to the enemy.

- **Decided (2026-12-29):** with advanced maneuvers, the ship brings its front or lateral guns onto a target quickly. That is
  how its cannons cover the whole ship. The back is only for defense.
- **Decided (2026-12-29):** the pitch and the roll together do it. A high pitch speed with a fast roll quickly aligns the
  four side turrets: the central one and the front one of each flank. See
  [the six ballistic cannons](#the-six-ballistic-cannons).
- **Proposed study:** how many of the four side turrets can fire at one target. With the target level with a flank, only the
  two on that side reach it. With the target above or below the ship, both sides could reach it, if the barrels can lie almost flat
  against the hull. The clearance has not been measured.
- **Each small thruster is a small drive.** It uses much more energy, but that only matters in the high tiers of
  the middle and late game, when maneuvers become part of the game. Before that the ship rarely turns more than 30°.
- **In the middle and late game, a half turn takes 10 s**, with the thrusters at 400% to 800% of their full power.
  This overload exists only in the high tiers and almost melts them: renewing every thruster becomes routine.

**Study (2026-12-19):** a long-range shot takes 15 to 30 seconds in the game. The table shows
how hard the main drives have to push for the ship to clear the shot by 50 m, depending on
how much time is left when the crew notices it.

| Time left | Pitching while accelerating | Straight ahead | Pitching, with the mass spread evenly |
|---|---|---|---|
| 15 s | 0.7 g | 3.7 g | 0.9 g |
| 10 s | 2.9 g | 8.2 g | 3.4 g |
| 7 s | 8.7 g | 16.8 g | 10.8 g |
| 5 s | 28 g | 33 g | 28 g |

- The ship moves forward first and then turns, so the point where the shot was aimed ends up
  above or below the hull instead of inside it. That is why pitching helps so much.
- A 30° roll takes about 19 s from rest to rest, close to the 17 s of the pitch. Both use the
  same thrusters, so doing them together is slower. The estimate treats the mass as spread across the
  whole width.
- From the same estimate, a 90° roll takes about 33 s and a half turn, to change main turrets, about 47 s.
- A half turn in 10 s needs 22 times today's force: thrusters 2.7 times stronger at 800%, or 5.4 times at 400%.
  At its fastest, someone at the edge of the bridge feels 0.6 g. In the crew rooms, 290 m from the axis, it would
  be 12 g for a moment, which is why everyone outside the bridge is strapped in during an engagement.
- It assumes that the enemy sees the flank and aims at the center of mass.

The script is `assets/titan/studies/study_escape.py`.

**Open:** the highest acceleration of the main drives. Escaping with 7 to 10 seconds left
needs about 3 to 9 g.

## Redundancy and damage

**Decided:**

- Power, cooling, hydraulic, supply and ammunition lines always have 2 or 3
  routes.
- A hit may cut one line; it should be very hard for a hit to cut all of them.
- A strong shot can go through the ship and tear components in the middle.
- **Travel wears the ship** (2026-12-27): just by travelling all the time, a ship wears heavily, outside
  and inside, even without a fight. That is why it needs regular maintenance. At rest it hardly
  wears. The drives and the course corrections do the damage. The corrections are light, not the
  aggressive evasive maneuvers. *Checked:* a correction of 5° in 30 s gives about 0.2 g at the nose, against
  the 4 g peak of a [fast pitch](#layout-from-front-to-back). On a ship this long even that strains the hull.
- **Who repairs** (2026-12-27): in flight, repair can be automatic. Depending on the system and on
  how serious the damage is, the ship has to dock at a specialized port for a maintenance team. When
  a team is available, using it is almost always mandatory, since the corporation pays. The drives,
  for example, need repair all the time.
- **The first repairs** (2026-12-27): when the four owners bought the ship it was technically
  operational, but it needed a round of heavy repairs, with people working outside the citadel.

**Proposed:**

- **Separate routes by height and by front-to-back position, not by flank.**
  Shots usually arrive from the side and cross the ship's width. A route on
  the left and one on the right at the same height can both be cut by one shot.
- Lay the lines out as rings with cross-connections at many points along the
  ship, so that damage at one point can be bypassed through the next.
- **Water belt as armor.** A shot from the side crosses the hull, the water belt
  and the magazines or the turret well before it reaches the crew district, which is
  about 800 m inside the flank.

## Sensors and antennas

**Decided:** each weapons deck has its own specialized sensors. The nose
sensors serve only the front weapons.

**Decided (2026-12-18):** the ship has passive sensors, and active sensors for target
lock. Fights happen across millions of kilometres. The game will probably abstract those
distances to keep the calculations simple. Where the sensors are and how they could work
is in [Generation 2.3](#generation-23-the-great-top-gun-and-the-sensors).

**Proposed:** split the sensors into two layers.

- **Fire-control sensors** belong to each weapons deck: narrow, precise
  trackers that aim that deck's guns at a target already found.
- **Ship sensors** are a separate system owned by the CDC: long-range search
  radar, the Doppler lidar, passive arrays, the external cameras and the
  communications antennas. They are spread over several hull facets and feed
  one combined picture.

Why the lateral search sensors should not be part of the lateral weapons set:

- If a flank's weapons deck is destroyed, the ship would also go blind on that
  side, exactly when it most needs to see.
- Searching and tracking are different jobs. Search needs wide coverage and
  long range; fire control needs precision on one target.
- In stealth the active search radar goes quiet while passive sensors keep
  listening. That is easier to manage as one ship system than spread across
  every weapons deck.
- The CDC needs a full picture even while the weapons are retracted.

The search arrays and antennas are part of the hull areas the armor shell
leaves open. Placement in the blueprints:

- **Flanks:** a search array on each flank, in front of the citadel.
- **Back:** three search arrays on each side, right behind the citadel, where the hull widens again and beside
  the drives. The drive exhaust blinds anything looking straight back, so these
  arrays watch the rear around the plume.
- **Front diagonals:** passive arrays along the two narrowing front edges,
  sharing the facets with the front weapons. See below.
- **Cameras:** spread around the hull, including the nose. A first placement is in
  [Generation 2.6](#generation-26-access-lines-ammunition-and-pressure).

**Why passive sensors on the front diagonals make sense:**

- They emit nothing, so they keep working in stealth, when the active radar is
  off.
- The front is the coldest and quietest part of the ship, far from the reactor,
  the drives and the exhaust, which would dazzle sensitive infrared sensors.
- Each diagonal sees forward and to one side, so together they cover the
  direction of travel and both forward quarters.
- A passive sensor gives only a direction, not a distance. Two arrays far
  apart, one on each diagonal, can triangulate a distance, and the flank arrays
  add more baselines.
- The cost: firing the front weapons can dazzle them briefly. That was acceptable while those weapons were rarely
  used. Since 2026-12-30 they are a regular weapon, so it is open again.

## The captain and maneuver requests

**Decided:**

- For gameplay, the ship is always rotated correctly for firing.
- The captain may maneuver at any moment. In combat everyone is strapped into a
  seat, and a high-g maneuver gets an audible warning.
- **During an engagement the ship warns of possible extreme high-g maneuvers** (2026-12-23), and everyone outside
  the bridge has to be strapped in. The ship's lighting tells the crew: its colors show the state. When the reactor cuts
  the lights, the warning goes dark too, and the dark itself means that nobody unstraps.
- The CDC has full weapons authority and can send requests to the captain:
  - adjust the ship's rotation when a target is out of the weapons' arcs;
  - order the escorted ship to move away;
  - change course temporarily to allow a maneuver.
- The captain may refuse a request for his own reasons. The protagonist never
  controls the ship.

**Proposed:** the console shows each answer with its reason, for example
"Denied: the client is exposed".

**Decided (2026-12-23):** the captain gives the orders, but does not fly the ship himself. A pilot does. See
[Crew](#crew).

**Decided (2026-12-23), the route:** route orders come from the captain, even with pilots flying. In a battle the
ship often leaves its route a little. After a normal engagement it stops for a brief on damage and reports, and
then returns to the route, unless the captain has other plans. The captain can announce another route at any
moment, and the player has no say in it. Before a trip the player can sometimes suggest one, and the captain
listens when it rests on something that already happened.

## Hangar complement

**Decided.**

- The hangars carry uncrewed corvettes, frigates and destroyers, plus fighters
  and drones for short-range combat.
- Larger craft approach capital-ship firepower but not capital-ship size.
- Combat craft have slimmer layouts, with no cargo space beyond ammunition.
- Example: against a pirate swarm, launch fighters and perhaps a corvette.

The story treats every one of these craft as uncrewed. Since 2026-12-30, virtual pilots on the
[bridge's third floor](#the-approved-plans-2026-12-30) fly them.

**Who launches them (2026-12-30):** the player or the captain. The large ones are usually the captain's, and never come as a
surprise, because the launch is normally part of the mission's plan.

**Hangar shape (decided):**

- There are four hangars, one on each side of the centerline in front of the
  citadel and one on each side behind it. Each is about 880 m long, 440 m wide and
  300 m tall, on L3–L4.
- Each hangar has two exits underneath, out of the line of fire. Since generation 2.2
  it is divided into two bays, one for each exit.
- In one layer they hold 72 destroyers of 200 m, with a 230 m by 65 m berth for
  each.
- The hangars stay next to the citadel because they can become very heavy. Full or
  empty, they barely move the center of mass there.

## Engineering

**Decided:** the ship needs control of the cooling system and of the
hydraulic system. The battery backup's place in the cargo bays was only a
placeholder.

**Decided**, as approved in the blueprints:

- The engineering machinery is inside the citadel, on its two outer decks. It is
  unmanned:
  - **battery banks A and B**, A on L1 and B on L5, so one hit cannot take both. They
    are a quarter of their older size since generation 2.1;
  - the **cooling plant** on L1: pumps and heat exchangers for the coolant loops;
  - the **hydraulic plant** on L5: pumps and accumulators;
  - **power distribution** A on L1 and B on L5.
- **Local power** on L2 and **turret cooling** on L4, beside the crew district, so the
  main turrets and the CDC keep running for a while if the mains are cut. A full reactor shutdown is
  different: there the main turrets lose power (2026-12-23).
- **Engineering control** on L3 in the crew district, beside the CDC. The crew
  runs the plants from there, the way the CDC runs the weapons. It is the
  place to watch power, cooling, hydraulics and the reactor.
- **Life support** (air and water) on L2 in the crew district.

**Links:**

- **Power:** the reactor feeds power distribution, which charges battery banks
  A and B and feeds the rest of the ship. The reactor also powers the drives'
  magnetic coils.
- **Reaction mass:** the water belt feeds the buffer tanks, and the buffer tanks
  feed the five drives. The reaction mass cools each drive first and is then
  injected into its exhaust. Using up the belt thins that part of the armor.
- **Cooling:** the cooling plant serves the reactor and sends heat to the
  radiators.
- **Mains to the rest of the ship:** power, cooling and hydraulic mains run on L1
  and L5 inside the citadel, as redundant routes A and B. The hydraulic mains
  drive the hardpoint covers and retraction, the hangar exits and the sliding rear
  shield.

## Crew spaces

**Decided:** the crew needs a shared space for meals that is more than a mess.
It is where people talk, unwind and tell stories during long voyages in a
large ship. It matters for the story and the lore.

**Proposed:**

- Call it the **crew commons**: mess and lounge in one place, on L4 under the
  CDC, next to the quarters. The blueprints mark it with a star and its own
  color, as one of the most important places on the ship. Generation 2 also makes
  it larger. The Brazilian navy calls the
  officers' version the *praça d'armas*; a wardroom in English.
- The ship has no windows, so a large screen in the commons can show the
  external cameras. For most of the crew it would be the only view outside.
- The commons is a place for scenes: who sits with whom, what is on the
  screen, what people talk about after a fight.

### Generation 2: crew district and top gun

**Approved by the owner on 2026-12-17**, as drawn in the generation 2 blueprints.

**Decided (2026-12-17):**

- A larger crew area, with larger quarters and commons, an armory, an engineers'
  room, and mechanical and electrical maintenance.
- Corridors between the rooms. No room leads into another.
- The captain's room is one level above the CDC, to show rank, with stairs going
  up from the CDC. The stairs are roomy, not cramped.

**Decided (2026-12-23):** a secret room inside the captain's room, soundproof and with extra armor, like a vault.
Only the captain and the navigator know about it. **No drawing or model may show it**: on a blueprint, it would
not be secret.

- The sizes and the arrangement below, as drawn.

The crew core of generation 1 becomes a **crew district** between the turret wells,
on L2–L4. It is 900 m long instead of 220 m, with about 5.7 times the volume.

| Deck | Rooms, from front to back | On both sides |
|---|---|---|
| L2 | Life support, medical, CDC equipment, quarters, on both sides of a central avenue | Local power |
| L3 | Engineers' room, engineering control, **CDC**, captain (one level up), armory, between two avenues | Mechanical and electrical maintenance |
| L4 | Quarters, **crew commons**, quarters, along a central avenue | Turret cooling |

- **Corridors:** avenues 30 to 36 m wide run along each deck, with 30 m cross
  streets between the rooms. Every room has its own way in from one of them,
  except the captain's, which is reached by the stairs.
- **Lifts:** eight between L2 and L4: four at the ends and four beside the CDC.
  The middle four open into the commons.
- The CDC stays on L3, on the center of rotation, with its equipment above it and
  the commons below it.
- The floor below the captain's room is open space. The stairs and the height
  difference are drawn at the scale of the blocks, far larger than real.
- Each main turret has its own mechanical and electrical maintenance. Electrical
  maintenance is below local power, and mechanical maintenance is beside the
  turret machinery.
- **Engineering control** runs the plants. The **engineers' room** is where the
  engineers plan the work, brief and lead the repair drones.
- Quarters are on two decks, so one hit cannot take everyone who is off watch.
- The main magazines become shorter and wider (1,600 m instead of 1,360 m), with
  about 3% more ammunition. They stay about 30 m away from the crew's corridors,
  but they now leave only 15 m to the water belt on each side.
- The turrets stay on the center of mass, and the 30° pitch stays at about 17.5 s.
  In the fast pitch the crew feels 0.1 g in the CDC and up to about 0.35 g at the
  ends of the district.

**Decided: the top gun.** It is a gun on the centerline, on top of the hull, to
shrink the blind spot straight ahead. It is buried in the slope in front of the citadel, close to the
main ammunition, and its traverse is limited. It does not need to cover the whole
blind spot.

- It stands 860 m in front of the middle of the ship, at the height of L1, above the
  front cargo bays. The hull falls away at 7° there, so the barrel comes out of the
  slope while most of the gun stays inside.
- The **main magazine** and **battery bank A** are right behind it, through the
  citadel wall. It uses the main turrets' ammunition, not the front weapons' special
  ammunition, so it can keep firing.
- It turns 30° to each side, and elevates from 3° down to 40° up.
- The flank guns turn about axes that point out of the flanks, so they have to lie
  almost flat against the hull to shoot ahead. If they need 10° of clearance from
  it, they reach 23% of the 10° cone ahead of the ship at 20 km. With the top gun
  it is 69%. The clearance is an assumption.
- What stays uncovered ahead is mostly below the ship's level, and the first
  4.2 km in front of the nose. The PDCs and a small pitch cover it.
- When the top front thrusters fire, their plumes leave a lane about 80 m wide along
  the centerline. Turned to the side, the gun has to wait for them.
- It adds less than 0.02 s to the 30° pitch. The turrets stay on the center of mass.

**Open:** how many floors each room has. A deck is 154 m tall, so the blocks are
envelopes. A few inhabited floors facing the avenue would be enough, with water,
supplies and machinery in the rest.

Files: the model `assets/titan/source/titan.blend`, the layout
`assets/titan/source/fuso_layout.py`, the views in `assets/titan/renders/`, and the
drawings `titan-zones.svg`, `titan-decks.svg` and `titan-deck-plans.svg`.

### Generation 2.1: docking port and smaller batteries

**Approved by the owner on 2026-12-18**, as drawn. Sizes marked as placeholders can still change.

**Decided (2026-12-18):**

- The battery banks above and below the citadel were exaggerated, so they shrink.
- The ship gets a **docking port** for space stations and ports. It is underneath
  and leads to the crew commons first, the most comfortable place on the ship.
- **One standard coupler.** Every ship and every station uses the same docking
  coupler, whatever its size. It is a common convention, so that no station breaks a
  ship in half by accident. A smaller ship docks with the Titan. If the other ship is
  larger, the Titan docks with it.
- **Two concentric rings** on the same axis, with **one airlock** behind both:
  - the **outer ring** is for stations and ports;
  - the **inner ring** is retractable and is for other ships.
- The rings can be octagons instead of circles.
- **Hidden until needed.** The coupler is too vulnerable to stay exposed. All of it
  stays inside the ship, and the whole coupler extends when the ship docks. This
  replaces the earlier idea of an outer ring fixed to the hull.
- **Simulation:** at most, the coupler and its inner ring extend and retract. There are
  no mechanisms, actuators or working hooks behind them.

![Standard docking coupler: front view and sections](../Autoria/Intermediates/blueprints/atual/titan-docking-port.svg)

**Decided: how it comes out**, as drawn:

1. **Hidden:** an armored hatch, 5.7 m thick, closes the well 0.3 m under the hull's
   skin. Nothing sticks out of the hull.
2. **Hatch:** each of its two halves slides 13 m to the side, inside the hull.
3. **Coupler:** the whole coupler slides 17.2 m, until the outer ring stands 10 m out
   of the hull. For a station or a port, that is all. The inner ring stays just behind
   the outer one, so the port touches only the outer ring.
4. **Inner ring:** for another ship, it then slides 24 m more.

The inner ring cannot leave before the coupler does, so it never meets the closed hatch.

**Decided: the coupler's parts**, as drawn:

| Part | Across | Opening |
|---|---|---|
| Opening in the hull | 25 m | |
| Outer ring | 24 m | 19.2 m |
| Inner ring | 15.6 m | 10 m, the pressurized passage |

- The airlock does not move. It is 12 m deep, at the bottom of the well, against the dock
  hall. A hollow tunnel in three stages joins it to the rings, and the stages stay at
  least 4.9 m inside each other.
- Moving parts stay at least 0.4 m away from the others during the whole sequence.
- All sizes are placeholders, because the coupler must also fit small ships. They are at
  the top of `assets/titan/source/coupler.py`.

**Decided: the port on the Titan**, as drawn:

- The coupler is on the centerline, underneath, 175 m behind the middle of the main
  turrets. Its well goes through L6, the bottom armor deck.
- The airlock leads into the **dock hall** on L5, between the two halves of power
  distribution B. The hall is 125 m long and 70 m wide, and holds the security check.
- A lift at the front end of the hall goes up into the commons. It is 65 m in front of
  the coupler and not under the CDC, so no straight line leads from the hull to
  the crew.
- Route B crosses the hall, with an armored door on each side.

**Decided (2026-12-28): safety and manual docking.**

- Nobody stays near the airlock while the ship docks, under any circumstances. The sirens of the whole area stay on until
  it ends.
- Docking is automatic. The fallback, for a ship without power, is hydraulic: someone goes to the door and moves the ship
  by centimeters or millimeters with monopropellant thrusters, controlled by hydraulics, until it fits. It spends so
  little that the game treats it as unlimited, with no tank to simulate.
- A mistake does not break a 10 km ship. It destroys at least the airlock.
- The event is extremely rare. See the [GDD](../Autoria/Intermediates/gdd.md#28-a-atracação-manual).

**Checked:** this does not reopen the decision against [monoprop](#generation-26-access-lines-ammunition-and-pressure) in the
attitude thrusters. That one fell because a 30° turn would burn about 190 million tonnes. Moving the ship 1 cm in one
minute takes less than 0.001% of that, and monopropellant burns on its catalyst without any power.

**Decided: the battery banks**, as drawn:

- Each bank is 260 m long instead of 1,045 m. Both together are 0.06 km³ instead of
  0.23 km³, a little less than the reactor.
- They stay at the front end of the citadel, so bank A is still right behind the
  top gun.
- The main magazines sit 60 m farther to the front, with the same ammunition. Without
  that, the center of mass would move 29 m behind the main turrets. Now it is
  within 2 m of them.
- The ship is 200 Mt lighter, about 4%. The 30° pitch stays at 17.5 s.
- The room this frees on L1 and L5 is in front of the turret wells, where the
  main turrets could grow.

**Open:** the size of the standard coupler, how the ship holds its position while
docked, and whether a second port is needed.

### Generation 2.2: cells, corridors and cargo rings

**Approved by the owner on 2026-12-18**, as drawn. Sizes marked as placeholders can still change.

**Decided (2026-12-18):**

- The large modules are divided into smaller ones, with access corridors between them.
- The main workshops take part of the old main magazine. They belong to the citadel,
  between the hangars and the crew.
- The place they leave becomes extra cargo space. It is modular, but holds cargo
  by default.
- The main magazine was far too large. Even with rounds 30 to 50 m long, it would
  hold an absurd number of them.
- **Cargo rings** to load the ship:
  - one large ring at the front covers both sides of the hold, so the division there is
    only internal;
  - two smaller rings at the back, each lined up with one cargo bay.

**Decided: the main magazines**, as drawn:

- Ammunition is only in the cells beside the turret wells, and in one cell on each side
  behind the top gun. That is 0.16 km³ instead of 0.96 km³.
- It still holds about 4,000 rounds. The count assumes rounds 50 m long and
  20 m across, filling half of each cell. The rest is racks, lifts and handling.
- The other 0.33 km³ of cells in the citadel are modular, and hold cargo by
  default. They are the best protected place for valuable or dangerous cargo.

**Decided: the workshops**, as drawn:

- They run along the centerline from the hangars to the crew district, with an avenue in
  the middle: three bays on each side at the front, and one on each side at the back.
- The bays are on L3–L4, as tall as the hangars, and each one fits a 200 m destroyer.
  Stores and machine shops are above them, on L2.
- Four armored gates in the citadel wall lead to the hangars.
- They also stand between the crew and the ammunition.

**Decided: cells and corridors**, as drawn:

- Corridors are 30 m wide. `fuso_layout.py` checks that a corridor reaches every cell, and
  that all corridors connect to each other.
- The hangars have two bays each, and still hold 72 destroyers. The cargo bays have four
  cells each, and the PDC magazines four.
- The water belt and the buffer tanks are separate tanks, so one hole does not empty
  them.
- The front weapons' magazine, capacitors and cooling are three modules on each side.
- The turret wells, the reactor and the drives stay whole.
- The avenue through the workshops is a third way into the citadel, besides routes A
  and B.

**Decided: the cargo rings**, as drawn:

| Ring | Opening | Across | Serves |
|---|---|---|---|
| Front, on the centerline | 200 m | 236 m | The front hold, and the front cargo bays through a passage on L2 |
| Back, one on each side | 100 m | 118 m | The back cargo bay under it |

- They are octagons on top of the hull. Like the docking coupler, they stay hidden behind
  an armored hatch, 8 m thick, and come 8 m out when they are needed.
- Each ring opens into a **loading hall**. At the front, the hall runs through the middle of
  the hold, with movable partitions on both sides.
- The sizes are placeholders.

**Balance:**

- The ship weighs about 4,080 Mt with full cargo and 3,810 Mt without it,
  against 5,165 Mt in generation 2.1. A 30° pitch takes 16.7 s and 16.2 s.
- The main turrets and the crew district move 115 m to the back, to follow the center of
  mass. It is still 42 m behind the turrets with full cargo, and 123 m without cargo.
  Loading the front bays before the back ones brings it closer.
- The front hold takes only light cargo, at half the density of the other bays, because
  weight at the front slows the pitch.

**Open:** the real size of a main gun round, the size of the cargo rings and whether they
follow a common standard too, and what the modular cells can hold besides cargo.

### Generation 2.3: the great top gun and the sensors

**Approved by the owner on 2026-12-18**, as drawn. The parts still marked as proposed are ideas for the
game, not part of the drawings.

**Decided (2026-12-18):**

- The top gun becomes much larger and heavier. It is meant to be extremely strong, unlike
  the lateral and front weapons.
- **Decided (2026-12-20):** the top gun is an **EM cannon**, not a round barrel. Two rails on the sides
  make the electromagnetic field, and the round travels between them. The front guns on the sides keep
  their round barrel. See [Generation 2.6](#generation-26-access-lines-ammunition-and-pressure).
- **Decided (2026-12-23):** the top gun, which the owner also calls the front turret, turns by hydraulics and
  has its own capacitor bank. It can fire one shot with the whole ship shut down, and still turns, very
  slowly. Nothing steadies the ship then. The bank is in the drawings of
  [generation 2.6](#generation-26-access-lines-ammunition-and-pressure). The front capacitors belong to the
  two front guns.
- **Decided (2026-12-23):** the top gun does not support LOCK, so it is aimed by hand. Its two lock directors, as
  drawn, can still read the target for whoever aims.
- **Decided (2026-12-23):** the top gun has far more energy for a single shot, so its rounds fly faster. Rounds
  specialised in stealth also exist.
- The ship gets passive sensors, and active sensors for target lock, made for distances of
  millions of kilometres.
- The slanted edges of the hull need passive sensors too.
- The back gets many active sensors, because it has many PDCs and interceptors.

**Decided: the top gun**, as drawn:

| | Generation 2.2 | Generation 2.3 |
|---|---|---|
| Muzzle, from the pivot | 450 m | 900 m |
| Outside width of the barrel | 24 to 40 m | 72 to 108 m |
| Weight with its well | about 5 Mt | about 160 Mt |
| Rounds | The main guns' | Its own, 100 m long and 40 m across |

- Each round has eight times the volume of a main gun round. The two cells behind the gun
  hold about 52 of them, so every shot is a decision.
- It turns 30° to each side, and elevates from 3° down to 40° up. The barrel clears
  the hull by at least 8 m.
- Its well goes down to L2 between the front cargo bays, and takes the place of one cargo
  cell on each side.
- The gunhouse stands about 69 m above the top of the citadel, so it can be seen from the side while the gun
  is out. It retracts like every other weapon (2026-12-19). See the [retraction study](#retraction-study).
- The coverage percentages given for the generation 2 gun have not been calculated again.

**Balance:** the gun's weight is the counterweight that the ship was missing. The center of
mass is now 31 m in front of the main turrets with full cargo, and 35 m behind them
without cargo. In generation 2.2 it was 42 m and 123 m behind. The ship weighs about
4,220 Mt with full cargo, and a 30° pitch takes 17.1 s.

**Decided: passive arrays.** They only listen for heat and light, so they are always on and
do not give the ship away. They are flush panels on the hull:

- on the flanks: at the front, in front of the citadel, and three on each side at the back;
- on the four slanted edges, between the PDCs: at the front, in front of the citadel and
  along the whole back;
- one on top and one underneath, at the front.

The flank right behind the citadel is the only one that looks a little to the back. If a
panel sees 60° to each side, its array cuts the blind cone behind the ship from
30° to 21° on each side. What is left is mostly behind the drives, where the plume
would blind any sensor.

**Decided: active lock directors.** They are laser emitters that measure the exact distance and
speed of one target. They give the ship away, so they stay behind armored shutters until a
weapon needs a lock. They are flat and steer the beam without moving. Every weapon has
its own:

| Weapon | Directors |
|---|---|
| Front weapons | One in the nose and one on each flank |
| Main turrets | Two on each flank, one in front of the turret and one behind it |
| Top gun | Two, one on each side behind it |
| Rear weapons | Two on top and two underneath |
| PDCs and interceptors at the back | Four on each flank, so several targets can be locked at once |

That makes 21 directors, 12 of them at the back.

**Decided: the radiators**, as drawn: they move from the flanks to the underside, behind the
citadel, because their heat would blind the new arrays beside them. There are 12 fins on
each side. They slide into the hull when they are not needed, and they are edge-on to an
enemy on the flank. They also stay outside the 60° field of view of every passive array.

**Proposed: what they can do.** These numbers only set the scale. They assume that passive
angles are good to 0.00000001 radians, that the two ends of the ship give the passive
distance, and that the laser emitter is 80 m across:

| Distance | Light, there and back | Error of a passive distance | Width of the laser spot |
|---|---|---|---|
| 1 million km | 7 s | about 1,300 km | 31 m |
| 5 million km | 33 s | about 32,000 km | 152 m |
| 10 million km | 67 s | about 130,000 km | 305 m |

**Proposed: how the game could abstract it.** A contact goes through three states:

1. **Detected:** passive, direction only.
2. **Tracked:** passive, with a rough distance that improves with time and with the number of
   arrays that see it.
3. **Locked:** active, exact, and the target knows it. It needs a working director of
   the weapon that will fire, and the answer arrives late because of the light delay.

**Decided (2026-12-23), and it replaces the three states above:** the owner separated five actions, three to read
a target and two to lock the weapons. The rules are in the
[GDD](../Autoria/Intermediates/gdd.md#42-ler-um-alvo-e-travar-as-armas), in Portuguese. For the ship, this means:

- An active reading of speed and course takes about 2 to 3 seconds. The target only notices after 15 seconds
  in total, and turning the emitter off does not reset the count.
- A passive reading (STARE) takes 25 to 30 seconds, needs a steady line of sight and does not work at long
  range. The ship has to match the target's angular motion.
- STARE also produces a firing solution. The farther the target, the faster it comes, down to a minimum time.
- Arrays that face the same way may make it faster. Arrays at different angles do not, unlike the **Tracked**
  state above: the ship is covered in sensors, and it would be too easy.

**Measured on the current model:** no two of the five arrays on a flank face exactly the same way. They are
turned from 13° towards the front to 8° towards the back, so the rule needs a tolerance. The nine small ones
on each slanted edge go from 11° to the front to 11° to the back. The top and the bottom have one each.

**Open:** how strong the top gun is in numbers, its rate of fire, how many rounds it should
carry, and how far apart two arrays can face and still work together.

### Generation 2.4: exterior lights

Generation 2.3 with lights. The owner asked for them on 2026-12-18, after the approval: lights that
follow the aviation rules, and white lamps around the hull. All of them can be turned off.
Their places, as drawn and approved with generation 2.5:

- **Green** on the right flank and **red** on the left one, four on each side, so another ship
  can tell which way the Titan is facing.
- **White** at the back, four around the nozzle recess.
- **Red beacons**, two above and two below, against collisions. In the game they should blink.
- **White lamps**, 60 of them: around the docking port and the cargo rings, between the
  hangar exits, and along the top, the bottom and the flanks.

The navigation lights and the white lamps have separate switches.

**Decided (2026-12-18): the blackout button.** When it is pressed, **every** light goes out,
whatever the other switches say, because the ship is trying to be invisible. It is there
mostly for immersion.

The lamps are drawn far larger than real, so that they can be
seen on a 10 km ship.

### Generation 2.5: armor with slots

**Approved by the owner on 2026-12-18**, as drawn.

**Decided (2026-12-18):** the hull is real armor, with small slots for the sensors, the PDCs and
the other parts on the skin. It protects them, and it keeps surfaces from lying on each other,
which flickered in the editor and in the game. The drawings and `titan.blend` show it.

**Decided: the sizes**, as drawn:

| Part of the armor | Thickness |
|---|---|
| L0, the armor deck on top, and L6, underneath | 12.5% of the half height, 55 m at the citadel |
| Flanks and slanted edges | 35 m |

- L0 and L6 are the old pseudo decks with a name. There are five main decks between them, so the
  lower one is L6.
- The citadel is 60 m wider, to make room for the armor beside the water belt. No module
  reaches into the armor, and `fuso_layout.py` checks it.
- 252 parts have a slot. Sensor panels and hangar doors sit 8 m inside the armor. PDCs and interceptor
  mounts stand on the floor of slots 30 m deep.
- The parts on the nozzle recess have no slot, because its walls are only 26 m thick.
- The exterior lights still stand on the skin.

**Places that changed:**

- Two interceptor mounts and two PDCs underneath, at the back, stood on hangar doors. They are
  now beside the doors.
- The outer interceptor mounts beside the main turrets moved 80 m towards the turret, away
  from the bend of the hull.
- The four PDCs at the nose moved 190 m to the back, where the slanted edges are wide
  enough for a slot.

The center of mass is 32 m in front of the main turrets with full cargo and 33 m behind them
without cargo. The armor does not change the mass estimate yet: the model still counts 5 to 15 t
of plating for each square metre, far less than solid metal this thick would weigh.

**Open:** what the armor is made of, and how much of its thickness is solid.

### Generation 2.6: access, lines, ammunition and pressure

**Approved by the owner on 2026-12-25, together with [generation 2.7](#generation-27-the-rear-gun-and-the-slots).** The drawings are in
`gdd/Autoria/Intermediates/blueprints/atual/`: the seven sheets, including three new ones,
[lines and nodes](../Autoria/Intermediates/blueprints/atual/titan-networks.svg),
[access and pressure](../Autoria/Intermediates/blueprints/atual/titan-access.svg) and
[ammunition feed](../Autoria/Intermediates/blueprints/atual/titan-ammunition.svg). They differ from the
approved text in [Deck use](#deck-use), where the crew district fills L2, L3 and L4.

**Decided by the owner (2026-12-20):**

- The ship needs well-defined access corridors, stairs, electrical links, hydraulics, coolant piping,
  fuel lines, local power distributors and the line between pressurized and unpressurized areas, in the
  2D blueprints and in the 3D model. Interiors come after that.
- **Lifts are allowed, but every lift has zigzag stairs beside it**, for when the power fails. This
  replaces "no internal lifts", decided earlier the same day.
- The interior will probably be shrunk for gameplay, if that is possible.
- The crew district keeps the same rooms in the same order from top to bottom, as human floors of
  about 4 m stacked around the CDC, in a band a few tens of metres tall. The rest of the decks' height
  holds structure, tanks and the lines.
- Every area can be filled with air or emptied as it is used, the modular cells and the workshops
  included.
- A rail cart runs along the main corridor on L3, for people and parts. It only moves horizontally. Since 2026-12-30 it
  also takes the front guns the rounds they share with the main turret.
- **No monoprop.** The thrusters do not burn it, replacing the decision of the same day. What they
  burn is open.
- The PDCs are 8-barrel rotary cannons.
- **The top gun, the upper front gun, is an EM cannon**, not a round barrel: two rails on the sides
  make the electromagnetic field, and the round travels between them. The front guns on the sides keep
  their round barrel. This corrects a misreading earlier the same day, which had put the EM cannon on the
  front guns.
- The cameras get a first, rough placement now.
- **The priority is the ammunition feed.** It should be redundant roughly the way an aircraft is,
  without changing the ship's design much.

**Decided by the owner, later the same day (2026-12-20):**

- **The top gun has two wide barrels**, wider than tall and lying side by side, with the round between them
  and the coils inside them, out of sight. A first try drew thin upright rails with the coils showing, and the
  owner corrected it. Closed, it sits partly blended into the hull and a little inside it, and cannot turn at all. Extending it moves it
  a little forward and up, which brings the barrels completely out and unlocks its traverse. This is how the
  [decision of 2026-12-19](#retraction-study) that the top gun retracts takes shape.
- **The PDCs follow two rotary cannons the owner showed**, above all in the length of their barrels. Each
  sits on a high-precision gimbal so it can turn freely at high speed. It needs no sensors of its own: the
  ship gives it its targets. Every PDC retracts completely.
- **The bridge and the captain's room do not need to be far apart.** They stand against each other at
  different heights, with a window through which the captain sees the whole bridge. Now and then the crew can
  see the captain too: look to the side, and there he stands, staring at them in judgment.

**Decided by the owner (2026-12-21):**

- The ship's bridge takes the arrangement of [the bridge in the game](#the-bridge-in-the-game): three
  floors, rings along the walls on the second and third, stairs up them, the console on the middle floor,
  and a plain window for the captain.
- The ship's size is there for the simulation of its systems, not for walking: see
  [Scale and decks](#scale-and-decks).

**Approved: the crew district**, as drawn:

| Level | Floors | Rooms |
|---|---|---|
| Upper | 9 to 11 | Life support, medical, CDC equipment, quarters |
| Service floor | 8 | Lines |
| Middle | 4 to 7 | Bridge (three floors tall, with the CDC on its middle floor), the captain against it one floor higher, engineering control, engineers' room, armory, mechanical and electrical maintenance |
| Service floor | 3 | Lines and route C |
| Lower | 0 to 2 | Crew commons (three floors tall), quarters |

- 12 floors of 4 m, 48 m in all, from 24 m below the middle of the ship to 24 m above it. The whole
  district now fits inside L3. Over it, on L2 and L4, only local power and turret cooling remain.
- Above the floors: 30 m of water, a shield and the reserve, and then 10 m of liquid air, with the
  water between it and the crew. Below: 24 m of water, with a gap for the dock lift and stairs, and
  under it the main ammunition crossover.
- Where generation 2 had its eight lifts there are now eight cores, each with a lift and zigzag
  stairs. The dock has one too, 359 m from the dock hall up into the commons.
- **The captain's room stands against the bridge's back wall**, one floor higher than the bridge's floor and under
  the same ceiling. The wall between them is 3 m thick. Its window is one plain sheet of glass, from 0.8 m above
  the captain's floor almost to the ceiling, over most of the wall's width: from there the captain sees the
  whole bridge, and the bridge sees the captain. The captain's door is beside the window, at its right end as
  seen from the bridge, and opens onto the bridge's second-floor ring, the CDC's floor. Behind the captain's room, an open floor reaches
  the armory.
- **Inside the bridge, as in [the bridge in the game](#the-bridge-in-the-game):**
  - Rings run along its walls on its second and third floors, at the captain's floor and one floor above.
    The middle stays open from the floor to the ceiling.
  - A zigzag stair tower stands beside each end ring. The one on the captain's side lands next to his door.
  - The console stands on the second floor, on a balcony at the right wall. It faces left, so the captain is
    on the operator's left, as in the game.
  - It is all drawn as a schematic at the scale of the blocks (see [Scale and decks](#scale-and-decks)):
    rings 20 m deep, flights 30 m long, a balcony 40 m wide. The game's room is 32 × 24 m.

**Approved: nodes, routes and lines**, as drawn:

- **Ten nodes** along the ship: front, hold, front hangars, citadel front, workshops, crew district front
  and back, citadel back, back hangars and reactor. Each is a pair of shafts 13 m square, one on each side
  of the spine, with a lift, zigzag stairs and the risers of every line. The five in the citadel reach L1 to L5.
- **Local power distributors:** one in each node, on L3 above the spine, with a hydraulic station below
  it. Each one is fed by at least two routes and keeps its area running for a while if the mains are cut.
  The two main distributors stay on L1 and L5, and local power still serves the crew district and the
  main turrets.
- **Three routes, far apart in height**, as the proposal in [Redundancy and damage](#redundancy-and-damage)
  asks:
  - **A, high:** on L2 outside the citadel and on L1 inside it. It bends around the top gun's well along
    the front cargo aisle;
  - **B, low:** on L4 outside the citadel and on L5 inside it;
  - **C, middle:** in the spine on L3 and in the service floor of the crew district.

  A and B carry power, hydraulics, coolant, reaction mass for the thrusters and air. C carries power and
  air, beside the rail. The routes change deck only inside the nodes.
- **Top gun capacitors** (added on 2026-12-23): one bank on each side of its well, on L1 over the front cargo
  bays, 430 m long, 300 m wide and 72 m tall. Route A charges them from the cargo aisle below, and battery
  bank A from behind. They weigh 4.6 Mt in all.
- **Power converters** (added on 2026-12-23): one inside each main turret and each front gun, against the inner
  wall. A main turret draws from both main distributors and from the local power. A front gun draws from
  routes A and B.
- **Edge feeders:** power and hydraulics along the four slanted edges, for the PDCs and the mounts, fed
  from six nodes.
- **Coolant:** between the cooling plant and the reactor along A and B. A header underneath feeds the
  radiators from the back hangars node. Turret cooling connects at the two crew district nodes.
- **Reaction mass:** a manifold over each water belt, on L1 and on L5. Two lines on each side, on L2 and
  L4, run from the back of the belt to the buffer tanks.
- **Thrusters:** with monoprop gone, the drawing feeds them reaction mass along A and B, heated by the
  reactor. Since 2026-12-23 each thruster is a small drive, so they also need fusion fuel. Those lines are
  not drawn yet.
- **Fusion fuel:** two tanks, above and below the centre drive right behind the reactor, each with its own line.
- **Air:** from life support to the nodes, and from there along A, B and C. The liquid air over the crew
  fills about 2.5 km³ once. Emptying an area pumps its air back into the tanks.
- In all, both sides together: 74 km of power lines, 61 km of hydraulics, 19 km of coolant, 39 km of
  reaction mass, 22 km of air and 0.2 km of fusion fuel.

`assets/titan/source/networks.py` holds the lines. It checks that none of them runs through a block or out
of the hull, and that every node is reached by at least two routes.

**Approved: the ammunition feed**, as drawn on the [ammunition sheet](../Autoria/Intermediates/blueprints/atual/titan-ammunition.svg).
The aircraft rules it follows:

- **Two sources for every weapon:**
  - each flank's PDCs hang on a ring: the line along the upper edge and the one along the lower edge,
    joined at the front and closed at the back through the rear magazine. The front PDC magazine, the
    back one and the rear magazine feed it, each at two points;
  - the main turret draws from the magazine in front of its well and the one behind it;
  - the interceptors draw from the main turret's feeders and from the magazine on their side;
  - the top gun draws from one magazine on each side;
  - each front gun draws from the front magazine on its side and, through the crossovers, from the other one.
- **Two paths, far apart in height:** the upper and the lower edge of each ring, and an upper and a lower
  feed for the main turret and for the interceptors. One shot from the side cuts one of them.
- **Crossovers between the flanks**, so either flank can feed the other: under the front and the back
  hangars for the PDC rings, between the two rear magazines, under the crew district for the main rounds,
  and two isolated ones for the front special rounds. Six in all.
- **Isolation gates:** 56 on the rings, at every node and at every magazine link. A hit closes the gates on
  both sides of the cut, and the PDCs beyond it are fed from the other end of the ring.
- **A ready buffer in every weapon**, so it keeps firing while the automated repair finds another path.
  Assumed: PDC 20 s of fire, interceptor 30 s, the main turret's 6 rounds in its turntable, top gun 2 rounds,
  front gun 1 round ready, rear deck 40 s.
- No block moved. The lines run in the galleries, in the gaps between cells and under the hangars. Only the
  lower water tank over the crew floors is 6 m thinner, to make room for the main crossover.
- In all: 55 km of PDC and interceptor feed, 2 km of main round pipelines, 0.9 km for the top gun's rounds
  and 0.5 km for the front special rounds.

**Approved: weapons in the model**, as drawn:

- **Each PDC** is an 8-barrel rotary cannon with barrels 34 m long, more than twice its 14 m receiver, on a
  gimbal: a ring around the receiver turns on a yoke, and the yoke turns on a bearing, so the gun can point
  anywhere above the hull. It has no sensors of its own.
- **Every PDC folds into its own well**, 63 m long, 36 m wide and 24 m deep, inside the armor, under two doors
  that fold down against the walls. The doors open, a lift raises the gun 19 m, and then it stands up.
  Closed, it lies flat with its barrels forward. The rear deck's PDCs are 1.35 times larger, except the eight
  on the nozzle recess: their wells are in the recess's 26 m walls, which only hold the edge size. So all 100
  PDCs retract, the 16 at the back included, where the [retraction study](#retraction-study) found no room
  for most of the rear weapons.
- **The top gun** is an EM cannon: a flat breech 200 m long and 140 m wide, then two barrels 600 m long, each
  44 m wide and 30 m tall, side by side with a 42 m gap where the 40 m round travels. The coils are inside the
  barrels and do not show.
- **Extended**, its pivot stands 92 m above the hull (48 m before), so the gunhouse clears the skin over the
  whole 30° traverse, by 6 m at its worst corner. The barrels are all in the open.
- **Closed**, it moves 35 m back and down, and its barrel lies along the 7° slope, 35 m under the skin, in a
  pit for the gunhouse and its lift (420 m by 260 m, open into the well) and a channel for the barrels (730 m
  long, 150 m wide, 70 m deep). The gunhouse stands 27 m out of the skin and the barrels lie 20 m under it. It
  cannot turn. The barrels clear the floor of the channel by 9.5 m, and nothing else in the ship moved for it.
- The pivot moved 20 m forward, to 950 m in front of the middle of the ship, so that the closed gunhouse fits
  in the well that was already there.
- The front guns keep their round barrel. The main turrets and the interceptors do not retract in the model yet.
- In the model, `top_gun_extend` brings the top gun out, and only then does `top_gun_traverse` turn it.
  `pdc_extend` opens every PDC and stands it up, and `pdc_aim` swings them all on their gimbals.

**Approved: cameras**, a rough first placement:

- 16 stations of two cameras, 40 m apart, so one hit leaves the other: four on the front slanted edges,
  four on the back ones, two on each flank, two on top and two underneath. Two long-range telescopes,
  one on top and one underneath, slaved to the search sensors' tracks, to identify contacts. 34 cameras.
- They sit in small slots in the armor, behind shutters, clear of the sensors, the lock directors, the PDCs
  and the lights. They emit nothing, so they can stay open in stealth.
- Each weapon carries its own boresight camera. The dock, the cargo rings, the hangar exits and the
  nozzles have service cameras, and the nodes and galleries have internal ones. Those are not drawn yet.
- The feeds reach the CDC, where the player selects them, and the screen in the commons.

**Approved: the rail**, as drawn:

- Two lines on the floor of the spine: 5.0 km from the front to the crew district, about 4 minutes at
  72 km/h, and 1.4 km from the crew district to the reactor, about a minute. Ten stops.
- People walk across the crew district, about 900 m.

**Approved: pressure**, as drawn:

| Zone | Areas | Volume of the blocks |
|---|---|---|
| With air by default | Crew district, nodes and their lifts and stairs, the spine, dock hall, workshop stores and machine shops | 0.11 km³ |
| Empty by default, filled when someone needs to work inside | Hangars, cargo, workshop bays, modular cells, magazines, plants, the galleries between cells, the corridors of routes A and B | 2.95 km³ |
| Never filled | Tanks, the reactor and the drives | 0.77 km³ |

- Airlocks between each node and each deck it serves, at the floor of the spine, and at both ends of the
  crew district, toward the workshop avenues.

**Getting around:** by lift at 5 m/s, L1 to L5 takes about 2 minutes and the dock hall to the commons about
1. If the power fails, the zigzag stairs at a steady 0.3 m/s take about 9 minutes per deck, 34 from L1 to L5
and 20 from the dock hall to the commons. Shrinking the interior for gameplay would shorten all of it.

**Balance:** about 4,240 Mt with full cargo and 3,980 Mt without it. The center of mass is 34 m in front
of the main turrets with full cargo. A 30° pitch takes 17.2 s.

**Open:**

- The fuel lines of the thrusters, which are small drives since 2026-12-23.
- What the free space over the crew district, on L2 and L4, holds.
- Hoists for ammunition and cargo inside the magazines and bays were not discussed. The magazines already
  count racks and lifts for the rounds.
- The ready buffers and the size of the feed lines are assumptions.
- How the main turrets, the front guns and the interceptors retract.
- The mass of the PDC lifts and doors, and how fast they open and close. The sizes of the top gun's barrels
  and of its pit are drawn, not calculated.

### Generation 2.7: the rear gun and the slots

**Approved by the owner on 2026-12-25.** The owner asked for the ship to be modelled with room for the rear gun
and with all its hardpoints, and chose to do it as generation 2.7, on top of 2.6. It answers the owner's ideas under
[What is fixed and what is installed](#what-is-fixed-and-what-is-installed): a second gun at the back equal to the top
one, and a slightly taller hull without a new deck. The drawings are in `gdd/Autoria/Intermediates/blueprints/atual/`,
the model in `gdd/Autoria/Intermediates/models/atual/titan-gen2.7.blend`, and the views in `gdd/Autoria/Intermediates/images/atual/`.

![The rear gun, out and ready to turn](../Autoria/Intermediates/images/atual/rear_gun_open.png)

**Approved: a taller back.** The hull stands 40 m taller at 3 km behind the middle of the ship and 38 m taller at
3.5 km, as measured in the growth study. The middle and the front do not change. That is what lets the rear gun's
channel clear the back cargo bay and the reactor.

**Approved: the rear gun**, the top gun's twin:

- **Its job is defense** (decided 2026-12-29). It defends the back of the ship, as the rest of the
  [rear weapons](#rear-weapons) do.
- The same EM cannon, gunhouse, lift and retraction as the top gun, on the centre line 1.7 km behind the middle of
  the citadel, looking back over the drives. It turns up to 30° to each side once it is out.
- Its well (465 m by 490 m, L1 and L2) is the top gun's, mirrored. It stops just short of the back hangars' node,
  so the node keeps all three decks.
- Closed, it moves 35 m forward and down into its pit, with the barrels along the back slope in a channel 80 m
  deep, 10 m deeper than the top gun's, because the hull flattens out behind 3 km. The barrels clear the floor of the
  channel by 6 m. The channel is cut in two where it crosses that bend of the hull.
- Extended, it clears the hull by 33 m at its lowest elevation, and the gunhouse clears the skin by 2 m at its worst
  corner over the whole traverse. That is less than the top gun's 6 m.
- Its rounds are the top gun's, in its own magazine in the back cell of the citadel, on L2. The cell is smaller than
  the top gun's, so it holds about 22 rounds, 42% of the top gun's 52. The feed runs out of the citadel and across the
  back transfer bay into the well, one on each side.
- Its own capacitor bank on L1, one on each side of the well, over the back cargo bays. It is shorter and wider than
  the top gun's, so that the back cargo rings still reach their hall. Route A charges it on both sides. Unlike the top
  gun's, no battery bank is near enough to charge it too.
- In the model, `rear_gun_extend` brings it out, and only then does `rear_gun_traverse` turn it.

**Approved: what moved for it:**

| What | Generation 2.6 | Generation 2.7 |
|---|---|---|
| Back cargo bays | four cells | three: the inner cell beside the citadel is the well. The inner cell behind the hall is 17 m lower, under the channel |
| Back loading hall | across the whole middle | only its outer half on each side. A door from the back hangars' node reaches it |
| Back cargo rings | 260 m from the centre line | 380 m, over what is left of the hall |
| Route A at the back | straight along the centre line | bends around the well, along the back cargo aisle, as it does around the top gun |
| Camera station on top at the back | 2.9 km behind the middle | 3.4 km, behind the end of the channel |

- The back cargo bays lose 30% of their volume. All the ship's cargo space together loses 5%.

**Approved: slots.** Every weapon position is one entry in a list, `hardpoints()` in
`assets/titan/source/fuso_layout.py`, as the [three layers](#what-is-fixed-and-what-is-installed) ask. Each one says
what it is and how it starts. In the model each has an empty, `Slot_...`, in the collection `G2_Slots`, and the build
writes them all to `assets/titan/renders/slots.json` with their place and their outward direction, for the game.

| Slot | How many | At the start of the game |
|---|---|---|
| Big gun: top gun | 1 | Closed, a plain plate. Decided by the owner |
| Big gun: rear gun | 1 | Closed, a plain plate. Came with generation 2.7, and the owner confirmed on 2026-12-30 that it starts without the gun |
| Side set, since generation 2.8 | 8: four on each flank | Open, empty, behind closed doors. Decided by the owner on 2026-12-30 |
| Main turret, on its motor mount | 2 | Occupied. Each has one basic gun, a single barrel, of the three that fit. Decided by the owner on 2026-12-30 |
| Front gun, in its casemate | 2 | Occupied. Decided by the owner on 2026-12-30 |
| Interceptor | 16: 8 beside the main turrets, 8 at the back | Open, empty. Decided by the owner |
| PDC | 100: 84 on the four edges, 16 at the back | Only some, decided by the owner on 2026-12-30. Proposed: 20 of them |

- In the model, `game_start` shows the ship as the game starts: no top gun and no rear gun, a plain plate over each
  opening, and the interceptor hardpoints empty. The rest stays as drawn until the owner says what exists at the start.

![The ship as the game starts: a plain plate where the rear gun will be](../Autoria/Intermediates/images/atual/start_rear.png)

**Balance**, with `assets/titan/studies/study_growth.py` and the layout itself:

| | Generation 2.6 | Generation 2.7 |
|---|---|---|
| Mass, full cargo | 4,241 Mt | 4,388 Mt, 3.5% more |
| Centre of mass, full cargo | 34 m in front of the main turrets | 14 m behind them |
| Centre of mass, no cargo | | 84 m behind them |
| 30° pitch | 17.2 s | 17.4 s, 1% slower |

The rear gun's weight brings the centre of mass back, close to the main turrets, which is where the top gun's weight
had brought it in [generation 2.3](#generation-23-the-great-top-gun-and-the-sensors).

**Open:**

- When in the game the rear gun arrives. It is not there at the start.
- Which of the PDCs are there at the start of the game.
- The plates: the hull's panels as the third layer, with their ids, hit points and attributes, are not drawn yet.
- The rear gun's traverse clearance, 2 m at its worst corner, could be widened by raising it a little more when
  extended.
- Whether the rear gun's capacitors need a second source, as the top gun's battery bank is for its own.

### Generation 2.8: weapons in triangles and radiators on top

**Approved by the owner on 2026-12-30.** It puts together the [hardpoints in triangles](#hardpoints), on the flanks as
the owner chose, and the [radiators on top](#radiators-on-top-of-the-hull). Everything else is as in generation 2.7.

![Generation 2.8: the left side, the top view, cross-sections and the heights of the weapons](../Autoria/Intermediates/blueprints/atual/titan-side-guns.svg)

**Approved:**

- **Four sets of three hardpoints on each flank,** between the front of the citadel and the main turret, in a zigzag so
  that no barrel reaches the next weapon. Each has its own turntable, 200 m across, at the bottom of a well.
- **A weapon of 2 stands higher than a weapon of 1,** so they do not collide. Besides the turntable, each has a turn of
  its own. This is the owner's rule.
- The interceptor hardpoints, the lock directors, the lamps and the PDCs stay where they are.
- **At the start of the game every set is empty,** as both guns on top are missing. The turntables and hardpoints are
  there, behind closed doors. That the doors stay closed is the agent's reading.
- **Each main turret starts with one basic gun,** a single barrel, on both flanks.
- **The front guns are installed from the start.** Without them the ship has no medium or long range coverage toward the
  front.
- **Only some of the PDCs are there at the start.** Proposed by the agent: 20 of the 100. Sixteen stand at four places
  along the ship, on all four edges, and four around the nozzles. Along the edges they are 2,000 to 2,400 m
  apart, instead of 400 m. The other wells are empty, behind closed doors.

![A weapon of 2 hardpoints over a weapon of 1](../Autoria/Intermediates/images/atual/side_set_2_1.png)

**As built in the model.** The numbers are the agent's:

| Weapon | How it stands | Top, above the hull | Barrel |
|---|---|---|---|
| Of 1 hardpoint | On one lift | 34 m | 80 m |
| Of 2 | On two lifts, with a bridge between them | 82 m | 150 m, two barrels |
| Of 3 | On three legs that lean forward, toward the target | 78 m | 160 m, two barrels |

- Three weapons of 1 stand at three heights, 12 m apart, for the same reason.
- **Tested with the meshes:** with level barrels, a weapon of 2 and a weapon of 1 never touch over 5,184 pairs of turns,
  and three weapons of 1 never touch over 3,888. Closed, every weapon fits in its well under two doors.
- A weapon of 1 can raise its barrel up to 27° while the barrels of the weapon of 2 are over it. Above that, the
  controls have to prevent it.

**What the ship pays:**

| | Generation 2.7 | Generation 2.8 |
|---|---|---|
| Mass, full cargo | 4,388 Mt | 4,512 Mt, 2.8% more |
| Centre of mass, full cargo | 14 m behind the main turrets | 8 m in front of them |
| 30° pitch | 17.4 s | 17.4 s |
| Cargo space | | 3.8% less |
| Front main magazines | | 5% less |

- The water that leaves the belt goes to new tanks on L1 and L5, beside the cooling plant and the hydraulic plant. The
  belt is also armor, and that part of it is lost where the wells are.
- **Lines:** the belt's manifolds step in behind the wells. Each well has power and hydraulics from the edge feeders,
  coolant from route A or B, its own power converter, and two ways to its rounds. The radiators on top have their
  coolant headers. No line runs through a block.

**In the model**, `titan-gen2.8.blend`, on `TITAN_GEN2`: `side_extend` brings the side guns out, `side_turn` turns the
turntables, `side_spin` turns the weapons of 2 and of 1 on their own, `side_loadout` chooses what stands on every set,
and `radiators` also opens the ones on top.

**Game export.** The player uses the 2.8 hull. The exporter selects the matching layout and keeps the same Space entity ID. Generation 2.7 remains available through `-Generation Gen27`.
The player gets the ship as the game starts: one gun on each main turret, the side sets and the interceptors empty, and 20 of the
100 PDCs. `-Loadout Full` exports every weapon that is drawn. The exporter leaves out what the model hides.
In the view from outside, a temporary menu changes the weapons while the game runs: one, two or three guns on each main turret,
the side sets of each flank, and the two big guns. The side guns only show on the hull. They have no station and do not fire yet.

**Open:**

- The main turret and the last set could reach each other's barrels when both lie along the hull, pointing at each
  other. The controls have to prevent it.
- The cameras of the side guns.

## What is fixed and what is installed

**Decided (2026-12-23):**

- The ship as drawn is roughly the one of the middle of the game. At the start much of it is missing: weapons,
  hardpoints and small hardpoints. The power distribution, the place of the modules and the like stay.
- At the start the top gun does not exist, and neither does its hardpoint. There is only a closed panel, because
  that gun has to cut the hull.
- The armor drawn is not the final one. It will probably have to hold thicker plates.
- The hull is divided into panels. Each has hit points, a share of the damage it blocks and other attributes, such
  as its effect on stealth, heat absorption, which is good against explosions, and protection against
  anti-armor rounds. The game does not simulate real explosive reactive armor.
- **Broken panels:** above a damage threshold, a panel breaks into a mosaic of very weak small panels. One
  medium-caliber round destroys the one it hits and its neighbours, without going through. The next one there
  reaches the hull and pierces it. It can cut lines and damage, disable or destroy whole modules, but it never
  kills anyone.
- **Shots and the crew** (2026-12-25): a high-caliber salvo can do enough damage inside, with shrapnel, to wound
  the crew. An internal rule, never told to the player, keeps a stray round from killing someone by accident. If the
  round that opens the hull is lined up with a crew member, it is destroyed on impact. If a later round passes
  exactly through an open hole and is lined up with one, an invisible barrier destroys it, as if it had clipped the
  hull's edge.
- **The armor's weight bends physics.** The plates use other alloys, invented if needed, so the ship stays able to
  move.
- **The main turrets are installed too**, but on motors, not on a hardpoint. The whole set has to be compatible:
  motor and transmission, and both with the turntable's junction.

**The owner is considering:**

- a second gun at the back, equal to the top one;
- raising the middle of the hull a little, without a new deck. It may be what makes room for the gun at the back;
- how the impact simulation works.

The first two are drawn in [generation 2.7](#generation-27-the-rear-gun-and-the-slots), with the back
raised instead of the middle. The owner approved it on 2026-12-25.

**Measured** on generation 2.6 with `assets/titan/studies/study_growth.py`, which changes nothing in the layout. Run on 2.7, it starts from the taller back and the rear gun already in place:

| Ship | Mass | Balance, from the main turrets | 30° pitch |
|---|---|---|---|
| Today, full cargo | 4,241 Mt | 34 m in front | 17.2 s |
| Middle 40 m taller, on top and underneath | 4,272 Mt | 37 m in front | 17.2 s |
| Back 40 m taller, with a second gun | 4,413 Mt | 20 m behind | 17.4 s |
| Start: no top gun, its space empty | 4,054 Mt | 59 m behind | 16.7 s |
| Start, with that space full of cargo or water | 4,157 Mt | 8 m behind | 16.9 s |
| Armor with 10% of its thickness in solid steel | 5,097 Mt | 156 m in front | 19.8 s |

- **A taller hull is almost free.** Most of what it adds is open space.
- **The gun at the back needs the taller hull.** Its channel is 70 m deep, and today it would run into the back
  cargo bay by 37 m and into the reactor by up to 31 m. About 40 m more height at the back solves both. The two
  back cargo rings and the back loading hall stand in its way and would have to move.
- **The armor is what weighs.** The model counts plating equal to about 3% of the drawn thickness in solid steel.
  So thicker plates fit in the space that is already drawn. To use 10% of that thickness at today's mass, the
  invented alloy has to be 3.4 times lighter than steel.

**Proposed: three layers**, so the game's logic does not depend on what is installed:

1. **Fixed:** the outer shape, decks, routes, nodes and the space reserved for every weapon, even the ones that
   do not exist yet.
2. **Slots:** one list with every weapon position. Each one is closed, open or occupied. A main turret's slot also
   checks that its motor, transmission and turntable fit together. The top gun starts closed,
   with its pit and well already reserved under the panel.
3. **Plates:** the hull's panels, each with an id, its hit points and its attributes. At about 200 m a side, the
   40 km² of hull make some 1,000 panels.

A story reason that needs no new hole: the top gun was lost in the accident at Jupiter, and the port closed the
opening with a plate.

**In the engine**, as of 2026-12-23:

- A placed model has a file, a position and a `visible` switch. Whatever has to appear, disappear or be swapped
  on its own needs a file of its own. The four weapons already have one, and the hull is a single file.
- The hull's panels can stay in one file: the engine keeps the name and the metadata of each part, so the game's
  code can read them by id.
- Sockets, where one asset mounts on another, exist only for buttons.
- `tools/export-titan.ps1` writes `scenes/main.scene` again on every export. Anything changed by hand in that scene
  in the Editor is lost. This has to change before the owner edits it.

## Crew

**Proposed.** The crew count is still open; this is the shape of the crew. The characters the owner already described,
including the logistics officer that this list does not name, are in the
[GDD](../Autoria/Intermediates/gdd.md#12-tripulação-inicial).

**Teams:**

- **Command:** the captain, who gives the orders and owns the route. He does not fly the ship himself.
- **Pilots and navigator** (decided on 2026-12-23): three pilots and a navigator, in the crew that works on the
  bridge. Their posts are on [its first floor](#the-approved-plans-2026-12-30).
  - One pilot controls where the ship goes. The other two regulate its systems, to balance it and so on. With
    so many variables, flying a ship this size alone is almost impossible.
  - Only one of the three pilots is a command officer, although all three are on the bridge.
  - The navigator finds the routes, weighing the risk, and makes the advanced ballistic projections, where
    putting numbers into the computer is not enough. She knows more about combat tactics than anyone aboard.
- **CDC:** the protagonist, in charge of weapons, with the sensor and
  communications operators.
- **Engineering:** runs the reactor, drives, power, cooling and hydraulics from
  engineering control, and leads the repair drones.
- **Virtual pilots** (decided on 2026-12-30): they fly the uncrewed craft of the hangars from the bridge's third floor.
- **Flight:** launches the uncrewed craft and drones from the hangar side, and
  maintains them in the hangar workshops.
- **Medical** and **support**: the medical bay, the galley that feeds the
  commons, and supplies.

**The CDC is inside the bridge** (2026-12-23, it replaces the opposite, said earlier that day). The bridge is
the three-floor room, and the CDC is its middle floor. The pilots and the navigator work on the bridge. Every post is
in [the approved plans](#the-approved-plans-2026-12-30).

**The owner is considering (2026-12-22), nothing decided yet:**

- The pilots also check the thrusters' parameters, the fuel flow rate and the like.
- **Weapons control:** the idea of two more people for the ammunition ended on 2026-12-30. The logistics officer has a
  post beside the map instead.

**Daily life:**

- Watches rotate in shifts, so the CDC and engineering control are always
  manned. Off-watch time happens in the quarters and the commons.
- In combat everyone is strapped into a seat at their station. A high-g
  maneuver comes with an audible warning, and the ship's lighting shows the state (2026-12-23).
- The commons is where the teams meet. Who sits with whom, and what the crew
  talks about after a fight, carries much of the story.

**Movement:** the protagonist starts with access to the CDC, their quarters,
the commons and the corridors between them. Other areas open as the story
goes on.

## The CDC console

**Decided:**

- The 2D control panels are being migrated to a 3D console bench.
- Not every control is available at the start: empty sockets show outlines
  until a control is installed. The ship's empty hardpoints follow the same idea.
- The first 3D console test asset is in `assets/cdc_console/`.

**Proposed:**

- **Screens.** Panels that show information stay 2D and are drawn on in-world
  screens: the log-scale radar, track table, event log, thermal, electrical and
  camera feeds.
- **Physical controls.** Gestures become physical: the FIRE switch with a
  safety cover, gear selection, turret rotation, detented selector knobs, the
  camera selector bank and the maneuver request.
- A destroyed external camera keeps its button, and its screen shows static.
- Installing a weapon in a hardpoint also installs its controls in an empty socket
  of the console. In the 3D model each hardpoint is a socket like the console's, with
  `pixie_role` = `socket`, its own `pixie_id` and `module_type` = `interceptor`.

**Names (2026-12-30):** *drive* means the ship's engines, and nothing else. The machinery that turns a turret is its
*motor* and its *transmission*. The first consoles still say DRIVE for the turret's motor, and the next one corrects it.

**Shape (2026-12-30):** the owner wants a straight console, or one with very little curve, and a chair that slides along
it. Kestrel, the second bench, works, but the owner finds it clunky and too round, with controls that belong to other
departments.

**Each department has its own consoles (2026-12-30),** with more advanced control than the CDC has. A deck for the motor
of each turret has the finest tuning of that turret, and it is separate from general engineering, which has the ship's
drives and the power rating. *Proposed:* the CDC keeps what has to change within seconds, and the departments keep the
fine tuning before and after a fight.

**The owner's plan for the turret controls (2026-12-22), probable and not final:**

- A control stick turns the turret: up and down for elevation, sideways for rotation.
- An advanced mode uses two sticks. The mouse moves the right one, and WASD moves the left one, which
  controls the braking.
- Each stick has a trigger at the thumb and another at the back. Which one fires depends on how the shots
  are set up.
- Both sticks have safety locks.

### The owner's idea: a console that turns, and a globe

**An idea to test (2026-12-21), not decided.** The owner wants the CDC to have a new kind of weapons console
and interface, unique, never seen in any game. They do not know yet whether it will work, but think it is
worth trying:

- The player's console may stand in the middle of the CDC.
- Turning the chair around switches from the weapons on one flank to those on the other. Since 2026-12-23 the
  chair rides a [rail](#the-bridge-in-the-game) to the other side instead.
- Turning the chair and the console together docks them into a virtualization globe, connected to the
  external cameras. There the player controls the turret almost in first person, seeing the guns on the
  screens as if sitting on top of the gun.

**Place (2026-12-30):** there are two smaller globes, one over each console, on the third floor. The chair rises from the
console into the globe. One 3.2 m wide fits, and the chair takes about 3.5 s. One for each flank suits the rule below, that
a globe covers 180° and does not change flank. Inside, the controls are completely different. The globe is still something
to test. Whether the main screen goes up with the chair is open. Until that day it was a single sphere in the middle of the
bridge, on the chair's rail, where the map is now.

The view and the way of controlling the turret take their inspiration from the ball turret of the old
bombers, where a gunner hung upside down in a glass globe outside the plane, with machine guns to defend it. It keeps the [premise](#premise) that the CDC has no
windows: the globe shows the physical cameras, and a destroyed camera shows static. Nothing of it is built.

The owner added the same day:

- The globe is a virtualized space that covers only 180°. Its virtualization cannot be switched from one flank
  to the other, and it cannot be calibrated again in the middle of a fight.
- Within it the player can switch to other guns. Against two large ships and several small ones, for example,
  the player can take the front guns, which are faster. The globe is for specific cases.
- The ship's roll is very strong, so it can turn over to bring the target to the calibrated side and keep
  the target lock. That can cause motion sickness.
- It has no assists. At most the radar shows where to shoot. Assists may come as an upgrade in the middle of
  the game.
- The two share the work by pace. The console is for acquiring targets, calibrating and calculating: the
  moment of tension, closer to a real-time strategy game. The globe breaks that monotony now and then with
  action and a little frenzy.
- Swarms of small ships are the most obvious case for the globe. Even with a low rate of fire, one round goes
  through several small ships.

Still open:

- Who covers the other flank while the player is in the globe. It depends on how many crew work in the CDC,
  which the owner has not settled yet.

### The bridge in the game

`assets/cdc_room` is a greybox for walking in first person. Its file keeps the older name.

On 2026-12-22 the owner put walking in this room ahead of the first playable shot. The room now has a collision
mesh, and the player walks in it from that day on, starting at the corridor door. The owner accepts its
size and light for now, and will decide later what to change.

**Decided by the owner (2026-12-21):**

- The bridge stays three floors tall, as in the
  [generation 2.6](#generation-26-access-lines-ammunition-and-pressure). It is far larger than
  the first greybox, which was 8 m by 6 m: 32 m wide and 24 m deep. For now the room is there to give a
  sense of its size when walking through it.
- For now, scaffolding marks the floors: on the second and third floors, a ring runs along the walls
  around the room, with stairs to climb.
- The console stands on the middle floor, which is the CDC (2026-12-23). The reason (2026-12-25) is how it feels:
  the turret seems to be straight ahead, not above or below, which makes it easier to control, and the player
  seems to be in the middle of the ship. It does not have to be exact.
- **The plans of 2026-12-30** give every post its place. See [The approved plans](#the-approved-plans-2026-12-30).
- **Vertical ladders lead from the second floor to the third** (2026-12-25), one at each of the second floor's four
  corners. They take up little space, and they are the fast way up: the chair's side rails bring the player close to
  them, so in an emergency, such as having to take a rear weapon by hand, the player can almost jump from the chair
  onto the ladder instead of running to the diagonal stairs. Those will probably stay, somewhat rearranged.
- **The player's chair runs on a rail across the bridge** (2026-12-23), to the CDC on the other side. That is how
  the player changes flank. The CDC has a console on each side. The two mirror each other: the screens and radars
  are identical, and the buttons and controls follow what is installed on that side.
- **Side rails lead to the front and the rear weapons** (2026-12-23). The console's screens move along with the
  chair.
- **The top guns** (2026-12-23) normally work in a semi-automatic mode, from anywhere: the player delegates the
  shot to someone. The player can also take full manual control from a post of its own on the bridge's third
  floor, with its own chairs and controls. They are hydraulic, not electric, so they feel quite different, and
  they do not support LOCK: the player aims by hand at the firing solution, shown as a mark on the screen. At their
  range not even a dot of the target can be seen.
- The captain's window has no frame: a plain sheet of glass, at most with a very thin edge.

#### The approved plans (2026-12-30)

**Decided.** The owner placed every post over the drawings and approved them on 2026-12-30:
[first floor](../Autoria/Intermediates/blueprints/atual/bridge-floor-1.svg),
[second floor](../Autoria/Intermediates/blueprints/atual/bridge-floor-2.svg),
[third floor](../Autoria/Intermediates/blueprints/atual/bridge-floor-3.svg),
[section across the ship](../Autoria/Intermediates/blueprints/atual/bridge-section-across.svg) and
[section along it](../Autoria/Intermediates/blueprints/atual/bridge-section-along.svg). Their labels are in Portuguese.
`assets/cdc_room/source/draw_plans.py` draws them and checks that everything fits.

![Second floor of the bridge: the two consoles, the map, the glass ring around it and the captain's room](../Autoria/Intermediates/blueprints/atual/bridge-floor-2.svg)

| Floor | Post | Where |
|---|---|---|
| First | Three pilots | Around the map table, facing it, in a triangle. The main pilot is at the back, facing the front of the ship |
| First | Logistics officer | Beside the map: ammunition, parts and fuel |
| First | Motor of each turret | Under the console of that turret, on its wall. The mechanic runs both. It is no common console: one screen, and the rest is gauges, step levers and switches |
| First | Navigator | The back right corner. Her console turns it, with a block on each wall and the main screen on the diagonal between them |
| First | Radar commander | A large console on the left wall, towards the front. The owner wants the two on opposite sides |
| First | General engineering | The engineer, on the whole middle of the back wall. It is the largest console of all, 12 m, with the main breaker, the breakers of the two buses, the checks of the five drives, the internal temperatures and the coolant flows |
| First | Hull and damage | The front wall |
| Second | Protagonist | One console on each side wall, facing outward, towards the turret it controls |
| Second | Communications | At the back, beside the captain's stair |
| Second | Captain, at times | On the glass ring around the map |
| Third | Top gun and rear gun | A console each, at the front and at the back, with two seats. It is larger than the others because it is purely mechanical and hydraulic, and it includes the capacitors and the pressure |
| Third | Virtual pilots | Along the side walls. There are 16 places, four for each hangar, and how many are taken is up to the gameplay |
| Third | Globes | One over each console, to be tested |

- **The map.** A holographic table in the middle of the first floor shows a spherical map, which rises through the open
  middle. The drawing gives it 6 m. *Proposed:* it shows only what the radar has read, with the age of each contact, and it
  looks as old as the ship.
- **The captain during an operation.** He can leave his room and stand at the edge of the map, on a ring of glass 1.4 m
  wide on the second floor. A glass walkway leads there from his door. He walks around the map and never stands in
  its middle. *Proposed:* he holds on to the inner railing, with a belt, during a hard maneuver.
- **The captain's stair.** Straight, on the axis of the map, from the second floor down to the first.
- **The chair.** It slides along the consoles, from the front weapons to the rear ones. In the middle it crosses the room,
  through the light of the map, or rises into the globe. A footbridge runs beside the rail, up to the ring.
- **Every other chair** rides a rail of its own along its console, for safety. The two seats of a gun share one, and a virtual
  pilot's chair slides from the way in up to the screens.
- **The entrance.** A double door in the middle of the front wall, on the second floor. Whoever comes in faces the map, a
  console on each side and the captain's window at the far end. On the ship's plan, a cross corridor already runs there.
- **Emergency gear** (suits, oxygen) is in two places on the first floor, on opposite sides, for redundancy.
- **The diagonal stairs** now stand beside the rings, at the front on the right and at the back on the left.

**Measured on the plans:**

- Turning the chair, the player sees the pilots from both consoles, the radar commander from the right one and the
  navigator from the left one. Both always see the captain on the ring.
- From his window the captain does not see the main pilot, the navigator, the engineer or the motor deck on the right.
  From the ring he sees everyone, walking around it.
- The chair crosses from console to console in about 7 s.
- The rail and the footbridge hide about 5% of the map from the pilots.

**Proposed, and drawn as such:** a small balcony on the third floor to get around each globe, and a door on the first
floor towards engineering control.

**The room in the game follows the plans since 2026-12-30.** Every post is there as a raw stand-in, with nothing connected. The
2.7 drawings still show the bridge as a schematic block with the older arrangement.

**As built:**

- The room is 12 m high, in three floors of 4 m.
- The rings are 4 m deep and leave the middle open, 24 m by 16 m, from the floor to the ceiling.
- The stairs, the glass ring, the rails, the ladders and the entrance are where the plans have them. The player cannot climb the
  ladders yet, and the chair does not leave its console.
- V2.3 stands against the left wall of the second floor and Kestrel against the right one, both facing outward. Both work.
- The captain's room is behind the back wall on the second floor, at the ring's level, and its door opens
  onto the ring. The captain is one floor above the bridge's floor, as in the ship, and level with the CDC. A stand-in captain
  stands behind the glass, arms crossed, looking at the map.
- The room has 26 lights.
- There are still no windows to the outside.

**The captain's room** (2026-12-23): for now it stays on the same floor as the CDC, one floor above the bridge's
floor. The decision of 2026-12-17 had put it one level above the CDC, to show rank. Its purpose will change: it
will be the room where the paperwork happens. The owner will decide later what to do with it.

Since 2026-12-21 the ship's bridge in the [generation 2.6](#generation-26-access-lines-ammunition-and-pressure)
has the same arrangement, drawn at the scale of the blocks.

**The ladders are not built yet** (2026-12-25). In the game's room and in the 2.6 drawings, the two zigzag towers
still go up to the third floor, in their old places. The room as it stands is only scaffolding.

**Measured in the 2.6 layout:** the bridge is centred on the main turrets' centre line, along the ship. The CDC's
floor is 4 m below the middle of the turrets' height, so the player's eyes are about 2 m from it. The alignment is
real in the drawing, too.

## Player movement

**Decided:**

- At the start the character can only walk the modules near the CDC, so those
  corridors and rooms need the most detail.
- **Later:** 2D blueprints of each deck. Modeling on the grid, with metadata
  on each module, lets those plans be generated from the 3D model. The [deck plans](#deck-use) already exist, drawn
  from the layout file.

## Open questions

- **Crew district floors:** decided by the owner on 2026-12-20, as human floors of about 4 m around
  the CDC. See [Generation 2.6](#generation-26-access-lines-ammunition-and-pressure).
- **Starting loadout:** see [What is fixed and what is installed](#what-is-fixed-and-what-is-installed). Which
  PDCs are there at the start is still open. The basic gun with a single barrel that the
  owner described in November, bought in a hurry to be allowed to work again, is on the main turret, one
  on each flank (2026-12-30).
- **Main turret growth:** how much space to reserve around the turret wells.
- **PDCs:** how many, and where along the four edges, outside the rear deck.
- **Main turret tilt:** whether to tilt the base towards the front later. It
  moves the blind cone away from a target straight off the flank, but it
  changes the motor and actuator simulation, loses some fire to the back and
  puts more sideways recoil on the bearing. The study is in
  `assets/titan/studies/study_tilt.blend`, with a sheet in `assets/titan/studies/renders/study_tilt.png`.
- **L0 and L6:** their thickness. The blueprints draw it as 12.5% of the hull's
  half height, which is 55 m at the citadel.
- **Size ladder:** typical sizes of fighters, corvettes, frigates and
  destroyers, and how many of each a hangar holds. A ladder is proposed in the
  [ship classification](<Base do Mundo.md#como-as-naves-são-classificadas>) (2026-12-28): the 200 m destroyers are
  rating B, and the Lumen is a Titan C.
- **Crew count**, which sizes quarters, mess and medical areas. The owner kept it open on 2026-12-19.
- **Cargo:** a standard cargo container size, if any.
- **Ammunition:** the detail the owner forgot.
- **Drives:** whether five drives are enough. They give about 75% of the older
  layout's acceleration.
