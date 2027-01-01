# Lumen roadmap

Each phase ends with something playable or verifiable.

## Dependencies

```mermaid
graph LR
    R001["R001<br/>CDC console export"] --> R002["R002<br/>PixieEngine verification"]
    R003["R003<br/>2D ship design"] --> R004["R004<br/>3D ship greybox"]
    R004 --> R007["R007<br/>Deck blueprints"]
    R005["R005<br/>Simulation walkthrough"] --> R006["R006<br/>Console redesign"]
    R010["R010<br/>One shot"] --> R011["R011<br/>The shot has a cost"]
    R011 --> R012["R012<br/>One encounter"]
    R012 --> R013["R013<br/>One short contract"]
    R013 --> R014["R014<br/>The next contract"]
    R014 --> R015["R015<br/>Life aboard"]
    R008["R008<br/>Crew definition"] --> R015
    R015 --> R016["R016<br/>Prologue and tutorial"]
    R017["R017<br/>Walk in the CDC"] --> R015
    R009["R009<br/>Repository housekeeping"]
```

The PixieEngine check uses the console and button exports from R001. Ship design
work can continue in parallel in the [Titan Class Design](<gdd/WorldDocs/Titan Class Design.md>).
The simulation walkthrough (R005) can run alongside the 3D greybox (R004).

## Game loop order

R010 to R016 are the order for building the game itself, added on 2026-12-21 and
confirmed by the owner on 2026-12-22. Later that day the owner put walking in the CDC,
[R017](#lumen-r017), ahead of R010, only to walk around once and see how much space there is
to fill. That was done the same night. The console pass in [R006](#lumen-r006) comes next, and
then R010. The game is a set of nested
loops: a shot, an encounter, a contract and the campaign. Each phase makes one
loop playable before the next one wraps around it. They can start before the
ship and console phases end, with plain panels and placeholder models.

- **Connect two systems** when both work alone and the connection gives the player
  a decision. Until then, a fixed value stands in for the missing neighbor, like
  the fixed power supply of the turrets today. Add one connection at a time.
- **Keep the simulation unaware of the screen.** The console reads the state and
  sends requests, so a new bench does not change the combat.
- **Run each step in one fixed order:** requests, ship, sensors, power, weapons,
  projectiles, damage, screen.
- **Report facts as events.** Combat reports that the cargo was destroyed. The
  contract and the crew react to it, and combat does not know about them.
- **Test risky ideas apart**, in a disposable prototype. The turning console with a
  camera globe is one. Its test fits after R010.

## Delivery overview

| Phase | Version | Status | Current outcome |
| --- | --- | --- | --- |
| [R001 — Verify the CDC console export](#lumen-r001) | Unassigned | Completed | Three.js confirmed button fit, press motion, and label orientation. |
| [R002 — Verify the CDC console in PixieEngine](#lumen-r002) | Unassigned | Planned | The exported assets are available for an engine check. |
| [R003 — Finish the 2D ship design direction](#lumen-r003) | Unassigned | Active | Design document and two approved schematics; the rear weapons deck is next. |
| [R004 — Build the 3D ship greybox](#lumen-r004) | Unassigned | Planned | Waits for the rear weapons deck in R003. |
| [R005 — Walk through the simulation and map the console](#lumen-r005) | Unassigned | Planned | The owner will explain the simulation. |
| [R006 — Redesign the CDC console bench](#lumen-r006) | Unassigned | Planned | Next: a first pass with clearer buttons and the turret controls. |
| [R007 — Draw per-deck blueprints](#lumen-r007) | Unassigned | Planned | Requested for later. |
| [R008 — Define the crew](#lumen-r008) | Unassigned | Planned | A first proposal is in the design document. |
| [R009 — Tidy the repository](#lumen-r009) | Unassigned | Planned | Three housekeeping decisions are pending. |
| [R017 — Walk in the CDC](#lumen-r017) | Unassigned | Active | The player walks in the room, which was the point. The owner approved the plans of the new bridge on 2026-12-30, and the room in the game follows them since that day. The ladders and the chair's rails do not work yet. |
| [R010 — Make one shot playable](#lumen-r010) | Unassigned | Active | A turret locks onto a contact, fires, and the console tells a hit from a miss. The owner still has to play it. |
| [R011 — Give the shot a cost](#lumen-r011) | Unassigned | Planned | The turrets have a fixed power supply today. |
| [R012 — Make one encounter playable](#lumen-r012) | Unassigned | Planned | Waits for R011. |
| [R013 — Make one short contract playable](#lumen-r013) | Unassigned | Planned | Waits for R012. |
| [R014 — Carry consequences into the next contract](#lumen-r014) | Unassigned | Planned | Waits for R013. |
| [R015 — Add life aboard](#lumen-r015) | Unassigned | Planned | Waits for R014 and for the crew in R008. |
| [R016 — Build the prologue and tutorial](#lumen-r016) | Unassigned | Planned | Comes last, once the game stops changing. |
| [Project documentation](#lumen-docs-r001) | Unassigned | Completed | Independent of gameplay phases. |

**Document ID:** LUMEN-DOCS-ROADMAP
**Lifecycle:** current
**Authority role:** non-normative
**Indexing:** include

<!-- vaw-tracking:1 -->

## LUMEN-R001

**Work ID:** LUMEN-R001
**Parent:** none
**Status:** completed
**Acceptance:** The exported bench and buttons demonstrate fit, press motion, and label orientation in the reference viewer.
**Evidence:** [CDC console export notes](assets/cdc_console/README.md#avisos).
**Child report:** LUMEN-REPORT-R001-1

### Verify the CDC console export

The 3D console prototype gives the project a bench and reusable button shapes
for the [approved console direction](<gdd/WorldDocs/Titan Class Design.md#the-cdc-console>).

#### Done when

The bench and buttons load in the reference viewer and a button fits its socket,
presses along the expected axis, and displays its label in the expected orientation.

#### What was verified

| Scenario | Result | Evidence |
| --- | --- | --- |
| Three.js r170 | Button fit, press motion, and label orientation were confirmed. | [Export notes](assets/cdc_console/README.md#avisos) |
| PixieEngine | Verification is pending. | [R002](#lumen-r002) |

## LUMEN-R002

**Work ID:** LUMEN-R002
**Parent:** none
**Status:** planned
**Acceptance:** The bench loads in PixieEngine, and its documented socket and button behavior can be demonstrated in a test scene.
**Child report:** none

### Verify the CDC console in PixieEngine

Use the exported bench and buttons to check the interaction in the engine used
by the game.

#### Done when

A test scene loads the bench, finds a socket by its documented `pixie_id`, and
shows a compatible button fitting, pressing, and displaying its label in the
expected orientation.

#### What remains

Run the engine check and record its result in [T002](.governance/tracking/TODO.md#lumen-t002).

## LUMEN-R003

**Work ID:** LUMEN-R003
**Parent:** none
**Status:** active
**Acceptance:** The 2D design direction covers every weapons deck, and each open question in the design document is answered or explicitly deferred.
**Child report:** none

### Finish the 2D ship design direction

The [Titan Class Design](<gdd/WorldDocs/Titan Class Design.md>) and its two
schematics record the ship as approved on 13/12/2026, on branch
`design/titan-class` (commits `c31dc20` and `f95aaf0`).

#### Done when

The rear weapons deck is designed, drawn in both schematics and recorded in the
design document, and the document's open questions and text-only proposals have
an owner decision.

#### What remains

- Design the rear weapons deck (drive defense) with the owner: its PDCs and
  interceptors, sensors, the L-shaped rear ammunition that also feeds the rear
  PDCs, and its connections.
- Answer or defer the open questions: overall scale (about 40 m decks in the
  middle, about 3 km long), the size ladder of hangar craft, crew count, a
  standard cargo container size, the ammunition detail the owner forgot, and
  whether Drive A and Drive B should be offset.
- Confirm, change or drop the proposals that exist only in the text, so the
  document's statuses match the approved schematics.

## LUMEN-R004

**Work ID:** LUMEN-R004
**Parent:** none
**Status:** planned
**Acceptance:** A Blender greybox of the whole ship follows the approved schematics, uses a module library on a structural grid and a 3 m human-scale grid, keeps sizes as parameters, and has its proportions reviewed with the owner.
**Child report:** none

### Build the 3D ship greybox

Model the ship as blocks with metadata from the approved layout, so the ship
can grow by scaling instead of by adding modules.

#### Done when

The greybox shows every zone and block from the schematics, the owner has
reviewed its proportions, and changing a size parameter rescales the layout.

#### What remains

Start after the rear weapons deck in [R003](#lumen-r003). Check the deck height
and the hangar: about 80 m tall or more, split into a front and a back section
by the main turret's motor and transmission.

## LUMEN-R005

**Work ID:** LUMEN-R005
**Parent:** none
**Status:** planned
**Acceptance:** The owner has walked through the whole simulation, and each simulated system is mapped to physical controls and screens on the CDC console, including the starting set of controls.
**Child report:** none

### Walk through the simulation and map the console

The owner explains the simulation. Each system becomes controls and screens.

#### Done when

A written mapping covers the turret motor, transmission and gears, thermal,
electrical, radar and lidar, targeting, external cameras and maneuver requests
to the captain, and it names the controls available at the start.

#### What remains

The whole walkthrough. It can run alongside [R004](#lumen-r004).

## LUMEN-R006

**Work ID:** LUMEN-R006
**Parent:** none
**Status:** planned
**Acceptance:** The CDC console bench is redesigned from the R005 mapping and loads with its controls in the PixieEditor.
**Child report:** none

### Redesign the CDC console bench

The current bench in [assets/cdc_console](assets/cdc_console/README.md) is a
first test prop and will be expanded a lot.

#### Done when

The new bench holds the starting controls and screens from
[R005](#lumen-r005), and an engine check like [R002](#lumen-r002) passes for it.

#### What remains

Everything after R005. The assets stay uncommitted until the starting buttons
are decided.

On 2026-12-22 the owner asked for a first pass ahead of that mapping, as the next piece
of work: a more ergonomic console, with buttons that are easier to identify and the
buttons that control the turret. The plan so far is one or two
[control sticks](<gdd/WorldDocs/Titan Class Design.md#the-cdc-console>), still to be confirmed.

## LUMEN-R007

**Work ID:** LUMEN-R007
**Parent:** none
**Status:** planned
**Acceptance:** A 2D blueprint exists for each deck, generated from the same layout as the 3D greybox.
**Child report:** none

### Draw per-deck blueprints

Requested by the owner for later.

#### Done when

Each deck from L1 to L5 has a blueprint that matches the greybox.

#### What remains

Everything, after [R004](#lumen-r004).

## LUMEN-R008

**Work ID:** LUMEN-R008
**Parent:** none
**Status:** planned
**Acceptance:** The crew is defined with the owner: count, teams, watches and the areas the protagonist can reach, with the crew commons as a central story space.
**Child report:** none

### Define the crew

The Crew section of the design document holds a first proposal.

#### Done when

The owner has confirmed or changed the proposal and the crew count is set.

#### What remains

The owner's review of the proposal.

## LUMEN-R009

**Work ID:** LUMEN-R009
**Parent:** none
**Status:** planned
**Acceptance:** Each housekeeping item below is done or explicitly dropped.
**Child report:** none

### Tidy the repository

#### What remains

- Merge `design/titan-class` into `main` after the owner's review.
- Delete the empty `$HOME\dev\PixieProtoGames\Lumen` folder once no
  process holds it.
- Decide when to commit `assets/`.

## LUMEN-R010

**Work ID:** LUMEN-R010
**Parent:** none
**Status:** active
**Acceptance:** In the running game, the player picks a contact on a radar display, aims a turret, fires, waits for the countdown and sees a hit or a miss, and can do it again without restarting.
**Child report:** none

### Make one shot playable

The smallest loop of the game: find a contact, aim, fire, wait and learn the result.

#### Done when

A contact appears on the radar, a turret follows the player's aim, and each shot
ends in a hit or a miss. The owner has played it and says whether it makes them
want to fire again.

#### What remains

| Task | Needs |
| --- | --- |
| [T003 — Describe a far contact in a few numbers](.governance/tracking/TODO.md#lumen-t003) | Nothing |
| [T004 — Show and pick the contact on a radar](.governance/tracking/TODO.md#lumen-t004) | T003 |
| [T005 — Export where each weapon points](.governance/tracking/TODO.md#lumen-t005) | Nothing |
| [T006 — Aim a weapon at the contact](.governance/tracking/TODO.md#lumen-t006) | T003, T005 |
| [T007 — Decide a hit or a miss](.governance/tracking/TODO.md#lumen-t007) | T003 |
| [T008 — Fire and follow the round](.governance/tracking/TODO.md#lumen-t008) | T004, T006, T007 |
| [T009 — Play the whole shot](.governance/tracking/TODO.md#lumen-t009) | T008 |
| [T013 — Let the turrets turn all the way round](.governance/tracking/TODO.md#lumen-t013) | Nothing |

T003 and T005 can start at the same time. The notebook settles the far contact in
[item 29](gdd/Autoria/gdd_wip.md#29-representação-do-distante-ao-local) and the flight
of 15 to 30 seconds in [item 140](gdd/Autoria/gdd_wip.md#140-o-tempo-de-um-disparo).

Since 2026-12-27 the whole shot runs in the game, as step S4 of the
[ship simulation](<gdd/WorldDocs/Ship Simulation.md#order-of-the-work>). What remains is the play test in T009.
The design document does not yet set how easily
each class notices a shot or how late it can still escape. Provisional values stand in for
these two until that play test.

## LUMEN-R011

**Work ID:** LUMEN-R011
**Parent:** none
**Status:** planned
**Acceptance:** Aiming and firing draw on shared power, heat and ammunition, and a play test shows at least one moment when the player has to choose between two useful actions.
**Child report:** none

### Give the shot a cost

Power, heat and ammunition turn a shot into a decision.

#### Done when

The player can run short of power, overheat or run out of rounds, sees which limit
was reached, and has a choice to make about it.

#### What remains

- Replace the fixed supply with shared power, then add heat, then ammunition, one at
  a time. The Weapons Lab already models power and heat without engine types.
- Use the prototype to answer the notebook's questions on cooling and limits:
  [item 1](gdd/Autoria/gdd_wip.md#1-indicação-do-resfriamento-no-encontro-final),
  [item 96](gdd/Autoria/gdd_wip.md#96-previsão-de-resfriamento-e-limite-atual) and
  [item 97](gdd/Autoria/gdd_wip.md#97-vários-motivos-para-uma-resposta-lenta).
- Get the owner's answer on power priority, [item 50](gdd/Autoria/gdd_wip.md#50-prioridade-quando-falta-energia-elétrica).

## LUMEN-R012

**Work ID:** LUMEN-R012
**Parent:** none
**Status:** planned
**Acceptance:** An encounter starts, develops and ends in the running game, with a contact of uncertain identity, return fire, damage to the ship and a maneuver request that the captain can refuse.
**Child report:** none

### Make one encounter playable

Shots become an encounter with a beginning, an end and something to lose.

#### Done when

The player identifies a contact that may be civilian, exchanges fire with a hostile
one, and the encounter ends with a clear result.

#### What remains

- Add return fire and damage that takes a system out of use.
- Add maneuver requests to the captain, who may refuse.
- Get the owner's answer on what counts as aggression, [item 28](gdd/Autoria/gdd_wip.md#28-o-que-conta-como-agressão).

## LUMEN-R013

**Work ID:** LUMEN-R013
**Parent:** none
**Status:** planned
**Acceptance:** The player completes one contract from departure to payment, with travel, an alert, an encounter and costs taken from the pay, and can save and resume it.
**Child report:** none

### Make one short contract playable

One encounter gains a reason, a route and a price.

#### Done when

A contract runs from departure to payment, and leaving at a station and coming back
keeps the state described in the notebook.

#### What remains

- Travel in cycles, with the alert that calls the player to the CDC.
- Pay for the contract and take fuel, ammunition and repairs out of it.
- Save and resume at a station, as in [item 6](gdd/Autoria/gdd_wip.md#6-retomada-do-progresso).
- Shorten the long trips with a hidden time skip, if the owner confirms the
  [proposal below](#proposal-the-trip-speeds-up-life-aboard-does-not).

#### Proposal: the trip speeds up, life aboard does not

An idea of the owner from 2026-12-22, not decided. It is a device of the game, not a
feature of the ship: these are internal rules for performance, fluidity and consistency.
Neither the player nor the protagonist ever learns about them. No dialogue, panel or
tutorial mentions them. A wiki of the game could, some day.

- Outside, the trip passes faster than normal. Aboard, the player walks, talks and works
  at the normal pace.
- It is automatic and hidden. The player has no button for it. Perhaps only the radar
  screens hint at it, with distant contacts that move too fast.
- What changes is the pace of time, never the ship's speed. The closer a contact is, the
  smaller the time dilation, down to the normal pace. "Close" is the time to target, not
  the distance.
- It works the same for every contact, enemy or not. Otherwise the pace would give the
  trick away.
- The change is continuous and very subtle. It must not feel like "contact found, skip
  cut".
- When a skip starts, the game projects every ship into the future, including the ones that
  cross the route sideways. A very wide bubble around the ship, the **time skip bubble**,
  decides which of them matter: only a contact that will enter it eases the pace.
- So the bubble says whether a contact counts, and the time to target says how much time
  slows down.
- The bubble is a sphere, since ships also come from above and below. Its radius is the reach
  of the ship's sensors multiplied by the time skip factor: the faster time passes, the
  farther the game has to look. Stealth ships can use a smaller factor, so they enter the
  bubble only when they are close.
- Once a contact is inside, the factor drops until the contact has covered a third of its
  way through the bubble. Why a third: it is the time the player needs to establish contact.
- At a third, the skip goes into a cooldown, or speeds up far more slowly than usual, to see
  whether there will be contact:
  - **There is contact:** time stays at the normal pace until it ends.
  - **There is none, and the ship is only passing by:** the factor rises again as usual. How
    far it rises comes from the smallest distance at which the two ships will pass each
    other: a close pass keeps time slow, and a distant one lets it speed up sooner.
- The projection is made again whenever the ship or a contact changes course.

![The owner's sketch: the ship in the middle of the bubble, a contact crossing it in a straight line, and a green dot a third of the way in, where the factor stops falling and starts to rise](gdd/Autoria/Intermediates/images/autor/bolha-do-timeskip.png)

*The owner's sketch of the bubble. In green, the factor falls until a third of the way. In red, it rises.*

**Benefits**

- Long trips keep their real distances without real waiting.
- The rest of the crew's day has room: breakfast, work and conversations happen while the
  ship travels, with no loading screen or "days later" card.
- Tension builds by itself. A player who watches the radar notices the pace change before
  any alarm.
- There is no moment that says "a fight is coming", because the player never sees a skip
  start or stop.
- It fits what the notebook already has: the crew counts time in cycles, not hours, and
  trips are measured in cycles too.

**Points of attention**

The owner asked for these, sorted by weight. They and the ways out are suggestions, not
decisions. **Serious** ones can open a hole in the plot or break a rule of the world.
**Medium** ones hurt the experience, but the story still holds.

| Weight | Point | What goes wrong | A way out |
| --- | --- | --- | --- |
| Serious | Two ages | Three days pass outside and half an hour aboard. Someone says "this morning" about something from three days ago. | The outside clock is the truth. A cycle played stands for a whole cycle, and most of its hours pass during sleep and between activities. Dialogue counts in cycles. |
| Serious | The game knows more than the ship | The pace drops because of an enemy the ship has not detected. The skip gives the ambush away, and stealth means nothing. | The bubble follows the ship's own sensors. An enemy they miss changes nothing, and the pace returns with the first warning or the first hit. |
| Serious | The future changes | The game looked ahead, and then the course, the lights or the active sensors change. It stops for a contact that no longer comes, or runs into one it did not foresee. | Look ahead again after any change that affects the trip, and never skip past the part already checked. |
| Serious | Supplies and repairs | Fuel follows one clock and repairs the other. A repair of one day ends in minutes, or the player waits out any problem for free. | Everything physical follows the outside clock: fuel, air, heat, ammunition, repairs and injuries. Only walking and talking follow the player's. |
| Serious | The world outside answers | A live call with the escorted ship goes on while days pass for it, or an answer that takes hours arrives in minutes. | Contact holds the normal pace until it ends, by the owner's rule. The same goes for docking and for ships that travel together. Message delays follow the outside clock. |
| Medium | Slowing down becomes the alarm | If the pace drops only before contacts, the player learns that slow means danger. | Settled by the owner's rule: every contact eases the pace, so a freighter or a station nearby does the same. |
| Medium | Maneuvers felt aboard | The ship turns around halfway through a trip, and nobody aboard feels it. | Return to the normal pace for every maneuver the crew would feel. |
| Medium | The bubble and the pace chase each other | A contact enters the bubble and time slows. The factor drops, the bubble shrinks, and the contact is outside again, so time speeds up. The pace wobbles. | The owner's rule for contacts that only pass by settles most of it: the pace follows the projected path, not the bubble's edge. Keep the bubble at the size it had when the contact came in. |
| Medium | Decisions with a deadline | An offer expires by the outside clock while the player is still reading it. | Deadlines the player has to meet follow the player's clock. |
| Medium | The crew's routine | Watches change every few minutes, or people skip sleep. | The stages of a cycle follow the pace aboard. |
| Medium | Radar, cameras and clocks | Contacts jump across the screen, or two panels show different times. | Limit how fast things move on screen, ease every change of pace, and show the stage of the cycle instead of the hour. |
| Medium | Nothing to do | A hidden skip leaves the player waiting, with no way to hurry. | Natural ways to pass time: sleep, or sit in the commons. |
| Medium | The same trip, twice | Looking ahead uses up random draws, so the trip changes because the game looked. | Look ahead on a copy, and test that a trip ends the same with and without the skip. |

**Still to decide**

- How long a played cycle lasts. At 0.3 g, three cycles between posts are about three
  days, so a cycle of 30 minutes means about 48 times the normal pace outside.
- How long the cooldown lasts, and what counts as contact: a call, a target lock, an
  identification in progress.
- How wide the bubble is, and how far ahead the game looks. The "10 steps" of the
  first note was only an example.
- Whether the radar keeps its hint.

The notebook asks about this in
[item 41](gdd/Autoria/gdd_wip.md#41-como-o-tempo-avança-dentro-de-um-ciclo) and
[item 139](gdd/Autoria/gdd_wip.md#139-quanto-tempo-dura-uma-viagem). The proposal reaches
the design document of the game only after the owner answers there.

## LUMEN-R014

**Work ID:** LUMEN-R014
**Parent:** none
**Status:** planned
**Acceptance:** Damage, debt, supplies and at least one upgrade from a first contract change how a second contract plays.
**Child report:** none

### Carry consequences into the next contract

The second contract shows whether the campaign works.

#### Done when

Two contracts played in a row differ because of what happened in the first one.

#### What remains

- Keep damage, money and supplies between contracts, and offer repairs and upgrades.
- Let the player swap turret parts, the motor included, so the same turret can play in
  different ways. The rules are in [GDD 4.3](gdd/Autoria/Intermediates/gdd.md#43-montar-a-torreta).
- Decide what chooses the next offers, [item 23](gdd/Autoria/gdd_wip.md#23-critérios-para-as-ofertas).

## LUMEN-R015

**Work ID:** LUMEN-R015
**Parent:** none
**Status:** planned
**Acceptance:** Between encounters the player walks through the spaces near the CDC, talks with the crew, and at least one conversation or absence changes a relation that shows up later.
**Child report:** none

### Add life aboard

The crew and the factions react to what the other phases already produce.

#### Done when

The breakfast, the conversations and the reputation work around a real contract,
and respond to its events.

#### What remains

- Extend the walk from the CDC, made in [R017](#lumen-r017), to the spaces near it.
- Add the breakfast, the conversations and the reputation.
- Start faction relations from the results of contracts.
- Define the crew first, in [R008](#lumen-r008).

## LUMEN-R016

**Work ID:** LUMEN-R016
**Parent:** none
**Status:** planned
**Acceptance:** A new player goes from boarding the ship to finishing the first contract without outside help.
**Child report:** none

### Build the prologue and tutorial

The opening teaches the finished game, so it comes last.

#### Done when

Someone who has never seen the game boards the ship, learns the CDC and finishes
the first contract alone.

#### What remains

- The story can be written earlier. The brief is in the
  [notebook](gdd/Autoria/gdd_wip.md#5-outras-ideias), and the playable part waits for R015.

## LUMEN-R017

**Work ID:** LUMEN-R017
**Parent:** none
**Status:** active
**Acceptance:** In the running game, the player walks through the three floors of the bridge, climbs its stairs without leaving the floors or crossing the walls, and the owner has walked through it and says whether the size feels right.
**Child report:** none

### Walk in the CDC

The owner wants to feel the size of the room on foot before filling it with stations.
On 2026-12-22 they put this ahead of [R010](#lumen-r010).

#### Done when

The player enters by the door on the second floor, reaches the ground floor and the
third floor by the stairs, and can still use the console. The owner has walked the
room and judged its size and its light.

#### What remains

| Task | Needs |
| --- | --- |
| [T010 — Export what the player can stand on and bump into](.governance/tracking/TODO.md#lumen-t010) | Done |
| [T011 — Walk in first person](.governance/tracking/TODO.md#lumen-t011) | Done |
| [T012 — Walk the room with the owner](.governance/tracking/TODO.md#lumen-t012) | Done |
| [T014 — Rebuild the bridge from the approved plans](.governance/tracking/TODO.md#lumen-t014) | The ladders and the chair's rails, in the runtime |

The [room](assets/cdc_room/README.md) is a greybox that follows the approved plans.

<!-- vaw:block id="LUMEN-DOCS-R001" -->
## LUMEN-DOCS-R001

**Work ID:** LUMEN-DOCS-R001

**Parent:** none

**Status:** completed

**Goal:** A contributor can find the installed tools and trace an observation from first report through verification.

**Acceptance:** Both adapters resolve from the project receipt. All earlier planning entries remain intact. The guide links to the eight tracked registers and the documentation check accepts the updated selection.

**Child report:** LUMEN-DOCS-REPORT-001

**Evidence:** [Project documentation check](docs/VALIDATIONS.md#project-documentation-check)
<!-- vaw:end -->
