# Bridge power distribution

General Engineering is on the lower floor of the Bridge. Face the two
displays beneath the Engineering sign and press **E**. The top display
shows generation, core heat and stored energy. The second shows the
ventilation speed, lift state and water level. The character stays at the
workstation while the district continues to run.

## Find a problem and act on it

| Location | Input | Result |
| --- | --- | --- |
| [Straight 8.4 m station](Bridge.md), seated | Shift + click | Select the power circuit for the displayed page. |
| Straight station, seated | Wheel, Q or Z | Change one display or open the page selector. The classic layout retains its four Q reports. |
| Straight station, seated | Middle click on a side switch | Inspect that part of the diagram without applying a setting. |
| Bridge engineering post or electrical maintenance | E | Open the power diagram. |
| On foot or at the straight desk | F5 | Open the power diagram from the district. |
| On foot | F7 | Open Habitat, or Panorama in Commons. Close any open crew panel. |
| Engineering Control desk | Q, then GRID | Open the same power diagram from the physical desk. |
| Diagram | Click a circuit or press Up or Down | Select a component. The meter and up to four keys follow the selection. |
| Diagram | Click a key or use Left or Right and Enter | Apply the selected setting. Standby and whole-branch isolation require confirmation within three seconds. |
| Diagram | R | Restore automatic routing, normal fuel, cruise demand and the local relay settings. Stored energy, fuel, heat, wear and reactor state are preserved. |
| Diagram | Tab | Switch to Habitat. |
| Diagram | Esc or E | Return to the character. |

Pixie owns **F3** and **F3+C**. The on-foot panel shortcuts are scoped to
the district. Existing observer and seated bindings keep their own contexts.

Read the four lamps on the straight station before changing pages. POWER
tracks supply, reserve and reactor availability. HEAT covers the core and
drive group. AIR and WATER report poor circulation, flooding or an
underpowered running pump. The short status at the top of every page
picks one condition. The two outer screens keep feed readings visible
throughout. More departments can publish three readings through
[BridgeReports](../../src/BridgeReports.hpp) without adding a new texture,
function key or always-open panel.

### Try a change

1. On the Bridge, press **E** at General Engineering. Select **AC inverter**.
   Observe the DC input, AC delivery and conversion loss.
2. Select **Isolate** and confirm. Circulation coasts down, the lift cannot
   depart and an active drain pauses. The lights keep their DC supply.
3. Select an available feed or **Auto**. The local relays retain their
   settings. A pump that was running resumes without a new drain command.
4. Select a bank and choose **Hold**. It may charge but will keep its
   energy in reserve. **Isolate** disconnects it in both directions.
   Press **R** to restore the normal policy.

## Simulation boundary

The [engineering model](../../src/sim/Engineering.cpp) belongs to one
ship. The [district](../../src/CrewDistrict.cpp) submits requests once per
simulation update. The ship applies the command once, advances and returns
a meter snapshot. Opening a view cannot consume fuel. Only a new ship
initializes the tank and banks.

The generator and two storage ports share a DC link. The
[distribution model](../../src/sim/Power.cpp) first limits requests to
local capacity. The plant accounts for all granted loads across both
feeds, then returns an available fraction per priority. This prevents two
feeds from each spending the full output. Air and drainage get priority
over lift departures. A lift already in transit finishes the trip.
Lighting retains an emergency floor for navigation.

The governor follows demand with a lag. Storage absorbs spare output or
covers shortfalls, with separate limits and losses for charge and discharge.
The inverter has a 94% conversion efficiency and a throughput limit.
AC feeds circulation, drainage and Lift A. DC supplies cabin lighting,
grow lighting and the Bridge displays. Each service has an independent
relay. The Fusion page compares output with the current ceiling after
wear, fuel and DC link limits. The governor can deliver less than that
ceiling while it responds to demand. The [service log](Bridge.md#read-an-electrical-event)
records AC and DC transients without changing the demand model.

These values are gameplay tuning for the current cutaway. Rated tank time
is two simulated hours. Extra fuel raises the generation ceiling along a
logarithmic curve, with a smaller gain above 30%. Demand still limits
actual output. Five drives share one simulated order. Their electrical
demand is linear, heat rises nonlinearly and hot drives lose useful thrust.
The reading does not steer or accelerate the exterior ship. Persistent
campaign inventory and individual drive models are outside this build.

| Core heat | District response |
| --- | --- |
| 60% | Wear accumulates and reduces available generation. |
| 70% | Panel lamps dim and a heat notice appears. |
| 80% | Interior lighting varies gently. |
| 85% | Service loads shed until heat drops below 78%. |
| 90% | Indicator illumination goes dark. Screen controls remain available. |
| 95% | The reactor stalls, disconnects the storage ports and waits for a cold start. |

Voluntary standby lets automatic banks carry the load. A thermal stop
keeps the link down until a restart. At or below 55% heat with fuel
remaining, select **Fusion reactor** and press **Start**. A separate
starter runs for eight simulated seconds. **R** never starts the reactor.

## Rebuild and verify

The [furniture pass](bridge_console.py) adds the straight cabinet finish
and chair trim to the original [V2 assembly](../cdc_console_v2/README.md).
The original source meshes, moving frames, chair rail and scene placement
stay intact. The adjacent Kestrel has its own assets. The district build
and the V2 export both apply the pass. To rebuild only this pair from
the checked-in inputs, run the following commands at the project root.

```powershell
python -B assets/crew_district/bridge_console.py
python -B assets/crew_district/bridge_console.py --check
cmake --build --preset lumen --target LumenEngineeringTests
ctest --preset lumen -R '^LumenEngineering$' --output-on-failure
```

[EngineeringTests](../../tests/EngineeringTests.cpp) checks energy and
fuel accounting, thermal stages, relay transitions, water response,
project input, screen placement and the finished meshes using the
Pixie CPU loader. To get the diagram and report proofs, run the test
executable with the project root and an existing output directory as its
two arguments. The optional output contains SVG drawings from the game
painters and the physical screen coordinates in CSV. These proofs do
not exercise the graphics driver or measure frame time.
