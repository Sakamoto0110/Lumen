# Ship Simulation

How the 2D simulation (Weapons Lab, commit `1c93676`) and the 3D game are brought together, what the ship needs
beyond both, and the order of the work.

**Status: proposal, 2026-12-27.** The owner supplied the list of what the 2D version controls and simulates, asked for
this reconciliation, and settled the points under [Decided by the owner](#decided-by-the-owner). Everything marked
*proposed* still waits for them. All the [steps, S0 to S6](#order-of-the-work), are implemented. Damage is not: it belongs to R012.

Rules used to settle a conflict, in order:

1. A decision in the [Titan document](<Titan Class Design.md>) or the
   [GDD](../Autoria/Intermediates/gdd.md) wins over the 2D version.
2. Otherwise the behavior of the 2D version wins over what the 3D game does today.
3. The numbers of the 2D version do not carry over. Its turret weighs hundreds of kilograms and the Titan's weighs
   83 million tonnes. What carries over is the proportions: how long it takes to heat up, what share of the
   reserve a salvo costs, how much faster than nominal a barrel can cycle.

## Where the two stand

| System | 2D | 3D today | Verdict |
|---|---|---|---|
| Motor, torque, inertia, friction | Full | Same code, one instance per axis, always at 100% power | Keep. Give the player the power lever, the requested RPM and the regulation |
| Gears | Four, automatic, three policies | One, and four since S2 | Done |
| Gear wear, jam and repair | Full | The code is present, with no way to see or repair it | Connect it |
| Brake when the transmission disconnects | Releases, and the turret coasts | Same as the 2D | **Conflict.** The GDD wins: the brake drops and stops the turret |
| Overload | A motor mode, 1.5 times the power | Absent | **Conflict.** The GDD wins: injection from 0 to 100%, and overload as the transmission's safety lock |
| Traverse range | Full circle | 60° to each side | The main turrets and front guns must turn all the way (T013), after checking the hull clearance |
| Elevation | None: the 2D version is flat | Its own drivetrain, on each mount | Keep the 3D. Every aiming rule needs both axes |
| Energy reserve, shared supply | Full | Absent: unlimited supply | Bring it, split into [distributors and local reserves](#power-and-its-distributors) |
| Cost of a salvo | All of it is paid, or the salvo waits | No firing | Bring it |
| Barrel cycle, salvo, cadence | Full | Absent | Bring it, with the cadence in the player's hands. The nominal pace is [open](#open-for-the-owner) |
| Barrel wear | Full | Absent | Bring it |
| Shared recoil absorber | Full | Absent | Bring it, one per mount |
| Temperatures | Motor, transmission, turntable, absorber, anchor, two per barrel, coolant | Motor and transmission, on each axis | Bring the rest |
| Coolant loop | One pump, one radiator, one branch per part | Absent | Bring it, as two loops |
| Radar | Range by power, arc, nine scales, blurred groups, ageing contacts | Separate code: range of 2 million km, returns at the speed of light, fixed 4 s sweep | Keep the 3D radar and add what it lacks |
| Reading a contact | Sensor lock, transponder read | Interrogate, 5 s | **Conflict.** The GDD wins: TRACK, INTERROGATE, STARE, LOCK TARGET, LOCK SOLUTION |
| Firing solution | Lead from two observations, one plane | Lead from two observations, in 3D, for manual aim | Keep the 3D. Add the solution's ageing |
| Automatic aim and fire | Four movement modes, two fire modes | Manual only | LOCK follows the target or the solution. Automatic fire comes as an [option](#decided-by-the-owner) that is easy to remove |
| Projectiles | Straight flight, collision, damage | None | Close range follows the 2D version. Long range follows the [GDD's rule of one shot](../Autoria/Intermediates/gdd.md#41-um-disparo-no-limite-do-alcance) |
| Traffic, identity, transponder, hails | Full | Five fixed contacts | Bring them last |
| Identification by camera | Three cameras | 16 weapon cameras, image only | Bring the rule, on the ship's own cameras |
| Top gun and rear gun | Do not exist | Move at a fixed speed, with no machinery behind them | New: hydraulic drive and capacitors |
| Workshop | Edits parts, energy and traffic in a paused round | Absent | Parts belong to the ports and the ship's workshop. Traffic belongs to a developer panel. Neither goes on the console |

In short, only the motor's half of one of the seven groups is shared today. The energy, the coolant, the firing cycle
and the wear are missing, and those are what force the player to choose.

## What unlimited power changes

In the 2D version the scarce thing is the energy that comes in. With an unlimited reactor nothing would ever be scarce,
and losing a distributor would cost nothing. So the limit moves one step down the line:

- **The reactor is unlimited.** It never heats up, wears or stalls for now.
- **What carries the power is limited:** each distributor has a rating, as the owner decided. Each weapon's local
  reserve also fills at a limited rate (*proposed*).

This keeps every rule of the 2D version alive, and the redundancy starts to matter. When the reactor becomes real, it
is one more limit above the distributors, and nothing below changes. A developer switch can lift the distributors'
limits, to test the rest without them.

## Power and its distributors

The ship already has two: distribution A on L1 and distribution B on L5, with a local distributor in each node and a
converter in each turret. **Decided:** the ship is made to operate with only one of them working, but not at 100%.

The owner will probably want to review them and add more, for redundancy. So the simulation takes a **list** of
distributors, each with its rating, its loads and its ties, and never assumes that there are two. Adding one means adding
an entry, and the rules below stay the same. Placing it in the ship is a separate change to the model.

The rules are *proposed*, after the way an aircraft handles its electrical buses, and are written for today's two.

```mermaid
flowchart TD
    R["Reactor (unlimited for now)"] --> A["Distributor A, L1"]
    R --> B["Distributor B, L5"]
    A <-->|"tie, normally open"| B
    A --> LA["Loads of A"]
    B --> LB["Loads of B"]
    A --> N["Local reserves"]
    B --> N
    N --> T["Converter of each turret"]
```

*Figure 1. Normal flow. The tie closes only when one side is lost.*

| Moment | What happens |
|---|---|
| Normal | Each distributor carries about 50% of the full combat load. The tie is open, so a fault stays on its side |
| One is lost | Its loads run on their local reserves for a moment. The brakes stay released, on hydraulic pressure |
| Transfer | With the tie on AUTO, it closes after half a second. On MANUAL, it waits for the operator |
| The other carries everything | It is now at up to 100% of the combat load, but rated for 70% without a time limit. Above that it heats up, and at full load it trips after about 60 s |
| The choice | The operator cuts loads to get under 70%, or keeps everything on and takes the risk. Nothing is cut for them |
| Repair | A tripped breaker can be reset once. If it trips again, the distributor stays out until it is repaired |

- **A short on the distributor itself locks the tie open.** Closing it would bring down the healthy side. The loads
  that have a second feed move one by one, and the others stay on their reserve.
- **Who runs short first** when there is not enough power, first to last: injection, stations that are not in use, faster reload and return, wide radar
  search, coolant pumps, the selected station's motors, fire control and sensors, brakes and console screens. The
  cameras are not a load, as already decided.
- **Within one priority the loads share what is left equally**, which is the rule of the 2D version.
- **Main turrets** draw from A, from B and from the local power. **Front guns** draw from routes A and B. Those are
  the feeds already drawn in the ship.

## An overheated barrel

**Decided** on 2026-12-27. Overheating is not only wear. It also costs accuracy, makes the barrel vibrate erratically and,
at the end, can burst the chamber. There are two thresholds:

| Barrel temperature | What happens | Can the player override it? |
|---|---|---|
| Up to the first threshold | Fires normally | |
| First threshold | The barrel locks until it cools, as in the 2D version | Yes, with a button |
| Between the two, unlocked | It keeps firing, less and less accurate, with erratic vibration and faster wear | |
| Second threshold | The barrel stalls until maintenance | No |
| Burst limit, never reached | The chamber could burst on the shot, or the barrel could jerk hard enough to hit the one beside it | |

- **The second threshold exists to keep the barrel from crossing the burst limit.** It is a physical protection of the gun, so
  it is the one lock the player cannot remove.
- **Its margin has to hold for one more shot** (*proposed*): the gap up to the burst limit is larger than the heat of the
  hottest shot that station can fire, so no single shot jumps over it. A test checks it.
- **Removing the first lock changes the chamber's status to UNSTABLE**, with an alert on the console. It is a state, like
  every other status there: a safety is off. It appears the moment the lock is removed, whatever the temperature.
- **Nothing announces that the second threshold is near** (*proposed*). The player feels it in the camera's vibration and in
  the spread of the shots, and can read the temperature.
- **The vibration also disturbs the other barrels of the same mount** (*proposed*), so one abused barrel costs the whole
  salvo some accuracy. At long range that enters the chance of a hit, where the GDD already counts the weapon's calibration.
- **A stalled barrel comes back only with maintenance.** The mount keeps firing with the others (*proposed*).

**An idea for later in the game, not to be built now:** removing the second lock too, and letting the barrel burst. That
would damage the whole structure around it.

## Other systems that need a second path

*Proposed*, each with the smallest rule that gives the player something to do:

| System | Two paths | When one is lost |
|---|---|---|
| Coolant | Loops A and B, each with its pump, joined by a valve | The other loop takes both at half the flow for each part. The operator chooses what to cool first |
| Hydraulics | Two pumps, and an accumulator in each node | Pressure lasts for a while. When it ends, the brake drops, and the turret stays where it is |
| Fire control link | Two data lines between the CDC and each weapon | With one, nothing changes but a warning. With none, the weapon keeps its last order, and only a local post can aim it |
| Ammunition | Two feeders with a crossover, already in the ship | The turret fires from its own buffer until it is empty, then at half the rate |
| Sensors | Radar arrays on several faces of the hull | A lost array leaves a blind arc on the radar. A faulty one gives a wrong reading, which a second array can expose |

**Two gaps in the ship itself.** The cooling plant is only on L1, and the hydraulic plant only on L5. One hit can take
all of either, whatever the number of pumps inside. Turret cooling on L4 and the hydraulic stations in the nodes cover
it for a while. A second, smaller plant on the opposite deck would close the gap, but that is a change to the
ship, so it needs a new generation and the owner's approval.

**Avoiding a chain collapse.** The pumps need power, the distributors need cooling, and the brakes need pressure. Each
of them keeps a store of its own, so one failure takes tens of seconds to reach the next. That time is the game.

## How it is built

- **One simulation, no screen.** Plain C++ in `src/sim/`, with no engine or drawing types. It has one entry
  point: commands in, one fixed step, then a read-only state and a list of events out.
- **Both consoles read the same state and send the same commands.** That is what makes the comparison between them
  fair, and a new bench never touches the simulation.
- **Fixed order in each step:** commands, ship, sensors, power, weapons, projectiles, damage, events.
- **Each mount owns its state**, and the ship owns the distributors, the coolant loops and the hydraulics. The four mounts
  and the two big guns run whether or not they are selected.
- **Reuse.** Energy, coolant, temperatures, barrels, cadence, firing and the absorber are seven headers of the 2D
  version with no engine dependency. They enter as they are, beside the four already in the game. The changed rules
  (brake, injection, overload) go in Lumen's own code, so the originals stay comparable.
- **The 2D version is the referee.** Its model tests come along. A Lumen turret set up with the 2D version's numbers has
  to give the 2D version's results, before any number is scaled.
- **Every fault can be injected** by a developer command, with a fixed seed, so that a test repeats it.

**Who does what:** Claude owns `src/sim/`, its tests, and the wire-up of both benches to it. Codex owns the new bench: its
design, its model and its gauges. The two work in parallel, and the wire-up comes at the end.

## Order of the work

Each step ends with something that can be seen on the present console.

**S0, 2026-12-27:** `src/sim/ShipSimulation` owns the four mounts, the two big guns, the radar and the ship's pitch. The
consoles send it commands and read its state. Its own test runs without the engine, and the 2D version's model tests
run unchanged inside Lumen. A script of 9,407 steps through every station, compared with the version before, gave the same
pose for every part, to the last digit. The aiming math is there too, but the game still hands it the muzzle's place, until
S4 gives the simulation the geometry of the mounts.

| Step | What it brings | Done when |
|---|---|---|
| **S0. Foundation** | `src/sim/`, the commands, the state and the events. Today's turrets, radar and aiming move into it unchanged | The game behaves as before, and the 2D version's tests pass inside Lumen |
| **S1. Power** | Distributors A and B, tie, local reserves, shedding, faults | Losing A in the middle of a turn moves its loads to B. The player can keep B from tripping, or let it trip. Tests cover AUTO, MANUAL, a short, and both lost |
| **S2. Turret drive** | Four gears, power, RPM, policies, injection, overload, the brake that drops, wear, jam and repair, full traverse | The GDD's turning times are reproduced, and a jam can be repaired from the console |
| **S3. Guns and heat** | Barrel cycle, salvo, absorber, wear, all temperatures, two coolant loops, turntable buffer | Firing too fast locks a barrel by heat, and changing the cooling priority brings it back sooner. Unlocked, its chamber reads UNSTABLE, it loses accuracy, and it stalls before the burst limit |
| **S4. The shot** | The salvo pays its energy, long flight, hit or miss, TRACK, STARE and LOCK, ageing solutions, radar arc and range by power | One hit and one miss are played from the contact to the result. R010 then waits only for the owner to play it |
| **S5. Big guns** | Hydraulics, capacitors, one shot with the ship shut down | The top gun fires once with both distributors out |
| **S6. Traffic** | Ships with an identity, transponder, hails, identification by camera | A false transponder is exposed by a camera |

Automatic fire comes in S4, in a file of its own that only sends the same commands the player sends. Taking it out means
deleting that file and its switch.

**S1, 2026-12-27:** `src/sim/Power` holds the distributors, the ties, the loads and the local reserves, and the ship runs
on it. What the numbers are today, all of them provisional:

- The full combat load is one main turret at full effort, the other mounts idling, and 35% for the rest of the ship: radar,
  cooling and hull services at 10% each, and 5% for the essential loads. The cooling and the hull services draw power, but
  cutting them costs nothing until S3 and the lighting exist.
- A distributor delivers up to 150% of its rating. Past that, the less important loads run short.
- A mount's reserve lasts 20 s at full effort and refills in 200 s. The essential loads have 120 s.
- With no fault, every part of the ship moves exactly as it did before.
- The POWER page of the present console shows it. Until the new bench exists, developer keys do the rest: F1 and F2 fail or
  repair A and B, with Shift for a short, F5 resets, F6 changes the tie, and F7 to F9 cut hull services, radar and cooling.

**S2, 2026-12-27:** `src/sim/TraverseDrive` turns the mounts with four gears, injection, overload, a brake that drops,
wear, jams and repairs. The elevation keeps its single gear.

- The injection table of the [GDD](../Autoria/Intermediates/gdd.md#43-montar-a-torreta) comes out the same: every time
  within 0.15 s, and every count of turns before a jam within 2. Its table of one gear against four does not say which
  ratios it used, so it could not be repeated.
- **The gears are a real choice.** At full injection, switching the two low gears off turns the turret just as fast with an
  eighth of the wear. The price is a motor at 77 °C instead of 42 °C, and 35% more energy.
- The gearbox avoids a worn gear by itself while it has another one. A jam needs the player to push past that.
- Injection is a load of its own, and the first to run short.
- With no power at all, the brake drops as well, once the hydraulic pressure is gone.
- The four mounts turn all the way round. `tools/check_barrel_clearance.py` measured the barrels against the hull: they
  first touch it 57° below their rest elevation, and the game stops them at 30°.
- A repair takes 40 s, a provisional number.
- Developer keys, seated at a mount's station: - and = for injection, comma and period for the RPM, O overload, K disconnect or
  connect, R repair, L policy, and Shift with 1 to 4 for each gear.

**S3, 2026-12-27:** `src/sim/GunBattery` fires the mounts' guns and `src/sim/CoolingPlant` cools them. Inside, they run on the
2D version's models with its own numbers. Time is stretched so that a barrel's nominal cycle takes 10 s, and energy is scaled to
each mount's reserve, so every proportion of the 2D version is kept.

- **Heat against pace**, three barrels firing without pause for 10 minutes:

  | Cadence | First barrel locks, cooling at 100% | Cooling at 50% | Unlocked, cooling at 50% |
  |---|---|---|---|
  | 33%, nominal | never | 190 s | keeps firing, at up to 195 °C |
  | 50% | 353 s | 107 s | first stall at 307 s |
  | 75% | 263 s | 107 s | first stall at 303 s |
  | 100% | 220 s | 87 s | first stall at 220 s |

- A barrel locks at 150 °C and stalls at 215 °C. The chamber would burst at 245 °C. A test fires the hottest shots there are, with
  random changes of cadence and cooling, and no barrel gets there.
- The turntable holds 6 rounds, and the feeders refill it 20% faster than the nominal pace. Past that pace, the rounds run out
  before the heat does.
- A salvo is paid whole from the mount's reserve, or it waits. This came earlier than planned, from S4.
- The two loops serve one side each: right and front right, left and front left. Joined, the pumps that still run serve all.
- The shaking of an overheated barrel shows in that mount's cameras.
- The front guns have a placeholder: one barrel, 2 rounds ready and 24 in all. Since 2026-12-30 they are a coverage weapon,
  weaker than the main turret, and no longer meant for one decisive shot. Their numbers still have to follow that.
  At the start they fire the same rounds as the main turret, and the barrel decides which other kinds they take.
- Developer keys, seated at a mount's station: M arms, Space fires, N changes the salvo, [ and ] the cadence, H the heat lock,
  B and Shift with B the coolant, J joins the loops, and U services the guns. The console's HULL page shows them.

**S4, 2026-12-27:** `src/sim/FireDirector` takes a contact from the radar to the result of a shot, by sections 4.1 and 4.2 of
the [GDD](../Autoria/Intermediates/gdd.md#41-um-disparo-no-limite-do-alcance). In the game, a turret locked onto a contact at 1
million km, fired, and hit it 22 s later.

- The GDD's two tables of how often a salvo is noticed come out the same, within 1%.
- TRACK gives a solution in 2.5 s and is noticed after 15 s in all. STARE takes 25 s from 200,000 km out, longer when closer, and
  reaches 500,000 km. An interrogation is noticed at once.
- **One switch chooses what the radar does:** standby, search, track or stare. It stays where it is put, so a new target is tracked
  as soon as it is picked. Standby and stare are silent, and the scope goes dark. The target stays picked, and its solution ages.
- LOCK TARGET follows the target, and LOCK SOLUTION the point where the weapon has to aim. A stick that is held wins over the
  lock. The big guns take no lock.
- **The left stick** is a counterweight to the right one: it pushes against it, axis by axis, and what is left of the movement is
  slower and finer, until it holds. On its own it moves nothing. As the owner asked, it weighs far more than the right one: half a
  pull leaves an eighth of the speed, and a full one stops a main turret in 1.4 s, against 3.4 s for letting go of the right stick.
- A target that notices in time may get away, and then it changes course for good. Until a sensor reads it again, the console
  still shows the old solution as sure: the age counts time, not truth.
- A trigger always fires. A shot at nothing, or away from the solution, goes wide.
- The radar sweeps the whole circle or one side, and sees as far as its share of power. The turret's cameras show a ring where
  the weapon has to point and a cross where it points.
- **Chosen to have something to play, and not in the GDD:** the reach and the time of STARE, 95% accuracy for a sound and well
  pointed barrel, an even chance of escape at the last moment that rises to certain, and 0.3° as well pointed.
- A hit is reported and does no damage yet. That is R012.
- Automatic fire is in `src/sim/AutoFire.hpp`, and only holds the trigger. *Visible* means closer than 20,000 km, as far
  as the target camera tells a hull apart.
- Developer keys, seated at a mount's station: Y for TRACK, X for STARE and the apostrophe for standby, each going back to search
  when pressed again. Z changes the lock, W and S move the left stick, the semicolon changes the radar's arc, and the slash
  changes the automatic fire.

**S5, 2026-12-27:** `src/sim/Hydraulics` keeps a pressure at each station, and the two big guns fire.

- Two pumps fill the accumulators. Without them, a full one keeps a brake released for almost 2 minutes, and moves a big gun for
  about 20 s. The pumps run on the essential loads, so they outlive the distributors by 2 minutes.
- The big guns gather speed and drift to a stop, unlike the turrets. They move at up to 4° per second, and slower as the pressure
  falls.
- A shot takes the whole capacitor bank, which route A charges in 5 minutes. The rounds are half as fast again as a main gun's.
  With both distributors out, the turrets stop and the top gun has exactly one shot left, as the GDD asks.
- They take no lock. The left stick slows them down for fine aim, like the turrets.
- One hoist and one minute load a round, with two ready. All of these numbers are provisional.
- The ship has one hydraulic plant, on L5. A second one is still the [gap](#other-systems-that-need-a-second-path) described above.
- Developer keys at the rear and the top gun: I installs, G extends, M arms, Space fires, and W and S move the left stick.

**S6, 2026-12-27:** `src/sim/Traffic` gives every contact an identity, with the 2D version's model and its illustrative table of
factions, companies and relations. In the game, a ship that read as a friendly freighter was exposed by the camera as a hostile one.

- **A transponder read is a claim:** the truth, a lie, or nothing. It comes from the interrogation, which the target notices.
- **The target camera sees the hull**, and that is the truth. It takes 3 s, up to 20,000 km. If it contradicts the claim, the contact
  is in CONFLICT and has no standing until the operator decides which one stands.
- A hail reaches 300,000 km, and the answer takes its time to come back. Who does not answer in 30 s is reported as silent.
- Authority patrols read our own transponder from 110,000 km in.
- The camera frames 40 km at any range, and the magnification on the screen is the one applied: 182 times at 10,000 km. A ship of
  1 km is then a few pixels high. On the main cameras it is a point of light.
- **Provisional, and not in the GDD:** the 20,000 km, the 3 s, the 40 km, and one size of 1 km for every ship. New ships appear
  and go in place, about one every two minutes and eight at most, until they follow routes.
- Developer keys, seated: the backslash interrogates, 7 switches the target camera, 8 asks for the intent, 9 warns, 0 confirms the
  sighting, and Shift with 0 accepts the claim. The camera takes the main screen while it is on.

**The next console, 2026-12-27:** the bench of [`assets/cdc_console_v3`](../../assets/cdc_console_v3/REQUIREMENTS.md#in-the-game) stands
opposite the first one and reaches all of this by its physical controls. The developer keys above work only at the first console.

S1 comes before the guns because the motors and the radar are already real loads, so the redundancy can be
played at once. The bench needs only the commands and the state from S0. What is not simulated yet reads as not
available, never as an invented number.

**Bus, clusters and recoil, 2026-12-30:** `src/sim/Bus.hpp` holds how the bus is set, and the guns follow the owner's rules
of the same day. The controls are on Kestrel, on the page BUS CONTROL, which its second screen shows from the start.
What was chosen to make it run is provisional:

- The bus releases up to 20 times the nominal share. It reaches four parts: the clusters' charging, the ammunition, the
  recoil brake and the coolant pumps. The turrets' motors already have their own, the injection. The radar and the hull
  services have nothing to gain from more, so they take no more.
- On its nominal power the brake stops half of a nominal shot's recoil, and friction the other half. The recoil's work grows
  with the square of the projectile's speed.
- Faster loaders and feeders cost far more than they gain, so releasing too much can starve the guns.
- With no energy for the brake, a gun still fires, on friction alone.
- With the bus on its nominal shares and the projectile at its nominal speed, the guns behave as before.

Measured on one main turret that stands still, three barrels, the fastest cadence, and the projectile at its nominal speed:

| Bus | Rounds in the first minute | Per minute in the next four | What holds it |
|---|---|---|---|
| Nominal | 28 | 22 | The cadence and the feeders |
| Released 4 times | 57 | 27 | The barrels' return, then the heat |
| Released 8 times | 60 | 32 | The heat |
| Released 20 times | 45 | 5 | It starves its own guns, and trips after 87 s |
| Tuned: clusters 8, ammunition 4, brake 2, pumps 20 | 64 | 38 | The barrels' return and the heat |

The game starts with one gun on each main turret, which gives a little under half of that in the first minute:

| Bus, with one barrel | Rounds in the first minute | Per minute in the next four | What holds it |
|---|---|---|---|
| Nominal | 13 | 7 | The barrel's return, then the feeders |
| Released 4 times | 25 | 13 | The barrel's return, then the heat |
| Released 8 times | 24 | 14 | The heat |

With three barrels and the projectile at half its speed, the first minute reaches 114 rounds at 8 times. Two turrets firing and turning trip both
distributors in about 2 minutes at 8 times. The tests in `tests/GunTests.cpp` cover each rule.

## Decided by the owner

On 2026-12-27:

- **Claude implements the simulation.**
- **The reactor gives unlimited power** until the simulation is stable.
- **The distributors have a limit.** The ship operates with only one, but not at 100%. More may be added later.
- **The player is free to decide, high risks included, with no hand-holding.** That is why they control almost every ship
  system that involves the weapons. The game does not mark a safe limit, warn of what a choice will cause, or make
  the choice for them. The instruments show what is happening now, and the consequences do the teaching.
- **The player controls the cadence.** Firing faster acts directly on the temperature, and nothing on the dial says where
  the heat stops being sustainable.
- **The main guns get automatic fire as an option**, for fun, built so that it is easy to remove later.
- **The left stick does the opposite of the right one**, like a counterweight, for precision. Its movement weighs far more, to
  compensate. The two are a pair.
- **A third stick may come later, to roll the ship** and follow the enemy. The [ship's design](<Titan Class Design.md#maneuvering>)
  already gives the roll that use, and estimates 19 s for 30°. The simulation only pitches for now.

On 2026-12-30:

- **Without the buses, the console's screens fail now and then.** When no bus has power, each screen waits a while and then
  blinks, shows static and comes back. The waits are drawn every time, so they never follow a fixed pace. They get shorter
  as the reserve of the essential loads runs down (*proposed*), and stop when a bus comes back. No screen stays off.
- **The main turrets' capacitors are clusters of banks,** with thousands or millions of cells, which is what lets the rate
  of fire go up a lot. The cells are not simulated one by one.
- **The clusters charge at a variable speed, so the rate of fire can go much higher. Its theoretical ceiling is how much
  energy can be carried to them.**
- **While the reactor gives unlimited power, the power bus sets that ceiling. The bus can be reconfigured to release more
  energy.** Pushed too far, it can trip and leave the ship without power.
- **Releasing the bus gives more energy to everything by default,** the ammunition rails included, so the reload gets
  faster too. Each part can also be tuned on its own.
- **Then the gun's recoil absorber is the only limit on the rate of fire.** As soon as the barrel is back in position it can
  be loaded and fired, if there is energy. After that, the last limit is the temperature.
- **The recoil is stopped by energy and friction.** A faster projectile means a faster recoil. Less energy means more
  friction and more wear. More energy means less wear and more heat.
  - A shot costs more with the square of its speed. The bench already has a control for that speed, from 50% to 150%.
  - On the nominal bus the feeders are the first limit, at 20% over the nominal pace.
  - *Proposed:* only whole clusters are simulated, 12 on each mount. Losing some makes the turret fire slower instead of
    stopping.

## Open for the owner

1. **The nominal pace of the main guns**, the middle of the cadence dial. The ship's documents do not give one. Proposed as
   a starting point, to be tuned by playing: each barrel fires once every 10 s, which is 18 rounds per minute with the
   three barrels. With the 2D version's limits on the loader, from 0.35 to 3 times nominal, the fastest is about one round
   every 3.3 s per barrel, or 54 per minute, for as long as the heat allows.
2. **How much one distributor carries alone.** Proposed: 70% of the full combat load without a time limit, and full load
   for about 60 s before it trips.
