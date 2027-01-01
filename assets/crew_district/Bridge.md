# Straight Bridge desk

Approach the rail chair on deck 05 and press **E**. The middle bay has
the ship overview. Tap **A** for distribution or **D** for habitat.
Each tap moves one stop. Wait for the chair to settle before using a
switch. The end bays widen the framing slightly on narrow windows.
**Backspace** changes seats. From the starting position on foot, two
presses take you to the straight desk.

## First minute

1. Click **Air** on the central glass. The expanded view shows fan speed,
   the delivered fraction, electrical draw and a history of the last 30
   simulated seconds. The plot starts empty and fills from right to left.
2. Select **Inspect** to open the plant. Change the fan speed. Press
   **Esc** to watch it settle. Click the plot to return to the four tiles.
3. Point at the same tile and press **Z**. Select **Water**. The other
   tiles, gauge and end screens keep their assignments. The small tags in
   the selector show where each page is already displayed. A repeated
   page is allowed and reads the same instruments.
4. Press the physical **Save** key below the touch panel. Choose **Plant**,
   then **Mine** to recover the layout. The largest changes, including an
   entire preset, take one **Undo** each. Layout controls affect display
   assignments only. Change a system setting at its own controls.

## Reading the desk

| Surface | Contents |
| --- | --- |
| A to D | Four independent pages. Click one to expand and click the plot or press Esc to return. |
| E | A dial with primary value, unit and two supporting readings. |
| F | Three compact readings. |
| Left, Right, Shelf | Full readings with a 30 second plot. The shelf is the smaller inclined screen on the right. |
| Upper ribbon | Highest priority status, clock and layout feedback. LIVE counts active electrical events. Once they settle, LOG shows the unread count in blue. Click to open the log. |
| Fixed instruments | Bank levels, DC link, drive heat, feed loads, AC and DC routing, and water levels in four rooms. |
| Touch panel | Power distribution, event log, habitat controls and station directory. |

The **Bridge**, **Plant** and **Habitat** keys replace all nine page assignments.
Use **Save mine** in the selector to replace your saved layout. The operator
has one saved layout and the last 16 assignment changes for the current
session. Standing up, switching seats and returning from classic mode keep
them. Restarting the player starts a new session.

| Input | At the straight desk |
| --- | --- |
| Wheel | Change the page under the pointer. Fractional scroll increments accumulate on that display. Scrolling over a bezel leaves the camera in place. |
| Q or Shift + Q | Next or previous page under the pointer, falling back to the focused display. The Prev and Next keys operate on that focus. |
| Z or middle click on a display | Open the selector. The physical Pages key opens it for the focused display. |
| Tab or Shift + Tab in the selector | Change the receiving display. You can also click any of the nine display names without moving the chair. Use arrows and Enter to choose a page. |
| Click a dial, summary, end page or Inspect | Visit the related system. Water opens flow controls. Air and Garden open the plant. Alerts opens the electrical log. |
| Shift + click a page | Inspect its power circuit. The display network supplies the Alerts and Displays pages. |
| Middle click a wing key | Inspect its electrical circuit without pressing the switch. |
| Ctrl + wheel | Zoom around the pointer. Hold the right mouse button to look around. |
| Enter or F5 | Open the Bridge directory or the power diagram. These remain reachable when the desk has no power. |
| X | Switch this station between service and classic mode. The other seat keeps its own controls. |
| Esc or E | Close a panel. E at the desk stands up. |

The left bay selects automatic routing or feed A or B for DC and AC.
Each bank can support the link automatically or hold its charge in
reserve. The right bay sets circulation and room lighting and tests
the indicator lamps. Changes made at [General Engineering](Electrical.md)
also appear on these keys. The service desk does not accept commands
while it sleeps or loses power.

## Read an electrical event

On the Bridge, **Enter** opens the directory. Press **D** in the directory
or click the desk's **Log** key. Select a row to view the source, timing
and peak excursion. **Enter** opens the relevant part of the power diagram.
**A** marks an event as read. Acknowledging it leaves any underlying
condition active. **Home** follows the latest entry. **Page Up** and
**Page Down** move through history.

For a controlled exercise in the game, choose one AC or DC test and
confirm that same test within three seconds. The recorder sees the
temporary load through the normal district simulation. Wait for the
cooldown before requesting another test. The log retains 32 completed
events plus active conditions.

Press **B** to return to the directory. Select a station on the plan or
with the arrow keys. **L** lights its border for five seconds. **Space**
changes its standby state. Sleeping displays retain their assignments
and draw standby power. Stations that accept a new feed offer five
channels. The straight desk and General Engineering have dedicated
instruments. Their directory entries retain local control of the pages.

## Implementation and checks

The [desk](../../src/BridgeWatch.cpp) stores assignments and samples
the district twice per simulated second. The [painters](../../src/BridgeWatchFace.hpp)
read the same district. Changing pages does not issue a plant command.
The [station directory](../../src/BridgeNetwork.hpp) covers 37 posts
and counts 117 physical displays. It charges the shared circuit by
post and physical glass count. Splitting a screen into four tiles does
not create four additional electrical loads.

The [drawer](../../src/CrewDesk.cpp) uses one shared 2048 by 2912 atlas
and one instanced draw for the visible Bridge service panels. New views,
pointer changes and commands invalidate the image immediately. Ordinary
readings refresh about four times per second. The second seat and
classic displays use their existing renderer. The cabinet is built from
the original V2 assembly. Its furniture pass and the display bindings
have separate reproducibility checks.

```powershell
python -B assets/crew_district/bridge_console.py --check
python -B assets/crew_district/bridge_glass.py --check
cmake --build --preset lumen --target LumenBridgeWatchTests LumenBridgeServicesTests LumenEngineeringTests LumenPowerQualityTests
ctest --preset lumen -R '^Lumen(BridgeWatch|BridgeServices|Engineering|PowerQuality)$' --output-on-failure
```

[BridgeWatchTests](../../tests/BridgeWatchTests.cpp) exercises the seat,
the real display planes and the input dispatcher at six viewport sizes.
Pass the project root and an existing output directory to the test
executable to save SVG proofs. The proof data is synthetic. In-game
captures use the player's simulation. See also [service integration tests](../../tests/BridgeServicesTests.cpp)
and [generated panel locations](../../src/BridgeGlass.generated.hpp).

### Replay one watch

After building Release, run the [native walkthrough](../../tools/crew_tour.py)
from the checkout. It starts a hidden player with a 15 FPS rendering cap
and steps the simulation at 60 Hz. It visits all three bays, reads the fan
response at high, quiet and normal speed, opens the directory and event log,
then stands up. Each run gets a new local evidence directory under
`.governance/state/qualification/crew-district/`.

```powershell
python -B tools/crew_tour.py --route watch --size 1280x720
```

For a development bundle, append `--root build/handoff-crew --player build/handoff-crew/Lumen.exe`.
Inspect the player log for the effective graphics settings. The capture
sequence is an interaction check. Its frame times include deliberate pauses.
