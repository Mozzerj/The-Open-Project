# The Open Project

A C++20 military sandbox in early development. Explore Meridia in Free Roam, build missions with the public package tools or use the diagnostic range to test equipment, vehicles and injuries. The simulation runs at 100 Hz independently of rendering.

[Content standard](docs/CONTENT_STANDARD.md) · [Current review](docs/architecture/REVIEW_2026_12_30.md) · [Progress](docs/PROGRESS.md) · [Performance](docs/PERFORMANCE.md) · [File index](docs/FILES.md) · [Roadmap](docs/ROADMAP.md) · [Master design](docs/MASTER_DESIGN.md) · [Open tasks](docs/TODO.md)

**Play → Flight Test → Fjell** offers five observer missions. Try the
[A-10 and C-130H](docs/results/fw06.md) alongside the three F-16C flights.
All start at the apron, fly the [mountain circuit](docs/results/fw03.md)
and perform a [touch-and-go](docs/results/fw04.md). Choose any *Touch and go*
to stop after the second climb. *Intact comparison* and *Staged surface loss*
continue through the same bank check. In the [damage test](docs/results/fw05.md),
watch the left flaperon and then the right stabilator separate. The pilot
responds to measured motion. Use Reset (F9 by default) to repeat.

## Creating content

Official assets are working examples of the [public format](docs/CONTENT_STANDARD.md).
Edit the same files and run the same [builder](tools/build_package.py) as a mod author.
[Replace simulation calculations](docs/CONTENT_STANDARD.md#replace-simulation-calculations)
with JavaScript or WebAssembly using the [Simulation template](assets/templates/Simulation).
The first source build downloads a verified Wasmtime 52.0.1 C SDK into the build cache.

Start with [ball ammunition](assets/Packages/ammunition/ammunition/ball/definition.json), [the rifle](assets/Packages/arms/weapons/rifle/definition.json),
[H-45](assets/Packages/aviation/vehicles/h45/definition.json), [Skarv](assets/maps/skarv) or
[Outpost](assets/templates/Outpost). The [collection](assets/collection.json)
chooses what ships. Keep the generated compatibility manifests with their sources.

## Development progress

[![M01 through M04 closed, M05 through M07 in verification, M08 in development, M09 through M11 planned](docs/milestones.svg)](docs/PROGRESS.md)

**M04 passed both Windows routes.** The [M05 verification record](docs/results/m05.md) covers mission visibility, authorised state changes and recovery. The [M06 spatial review](docs/results/m06.md) compares moving sight lines, doors and crowded areas. [M07 campaigns](docs/results/m07.md) add optional saves and recovery. Keep LAN tests on trusted networks using matching protocol 15 builds.

[All 11 milestones](docs/PROGRESS.md) · [Package source tree](docs/tree.svg) · [Folder map](docs/FILES.md) · [Planned layout](docs/architecture/LAYOUT.md) · [Latest handover](docs/HANDOVER.md)

[![Repository overview from authored content to runtime and checks](docs/map.svg)](docs/FILES.md)

## Start here

| Goal | First step |
|---|---|
| Play | Run [Build.bat](Build.bat) on a configured Windows development machine. Open **build/Game/TheOpenProject.exe → Play → Free Roam → Meridia**. |
| Create a mission | Start with the [Outpost template](assets/templates/Outpost) and [package guide](docs/PACKAGES.md). |
| Explore the landscape studies | Choose Play → Free Roam → [Emerald Estuary, Citadel Lake, Amber Narrows or High Meadow](docs/results/landscapes.md). Press F2 to fly. |
| Explore a flat range | Choose Play → Sandbox → Proving Ground → Free Practice. The [Windows test guide](docs/WINDOWS.md) covers the separate Meridia diagnostics. |
| Test multiplayer | Follow the [trusted LAN setup](docs/PACKAGES.md#trusted-lan-test). |
| Work on the engine | Read the [project rules](AGENTS.md), [architecture](docs/architecture/README.md), [audit](docs/architecture/AUDIT.md) and [handover](docs/HANDOVER.md). |

## Performance

[![Windows mean, p95 and p99 frame times for the reference and Meridia routes](docs/frames.svg)](docs/PERFORMANCE.md)

[27 December results](docs/results/meridia-windows.md) · Meridia on the RTX 3060 Ti improved from 80.7 to 108.7 frames/s of measured work. Frames above 16.67 ms fell from 179 to 34 of 3,000. Severe stalls increased. The chart above shows earlier milestones.

[Phase breakdown and memory](docs/PERFORMANCE.md) · [Benchmark instructions](docs/WINDOWS.md#automatic-benchmark) · [All result reports](docs/results)

## Range and build guide

<details>
<summary>Expand the build instructions, controls, screenshots and engineering tests</summary>

In **Play**, choose a game mode and then a map. When a map has several
missions for that mode, choose one more row. The details show the required
packages and the active systems. **Esc** goes back one step.

| Mode | Maps | Activity |
| --- | --- | --- |
| Mage Marines | Arena, Freight Yard | Local infantry team deathmatch with AI and respawns |
| SAR | Meridia, Training Airfield | Fly a helicopter, land near the patient and bring the medic and patient to hospital |
| Free Roam | Meridia, Skarv | Explore the islands |
| Sandbox | Proving Ground | Pick a training mission or a character study |

Start a fresh campaign slot with this build. Older campaign saves stay on disk.
See [campaign compatibility](docs/PACKAGES.md#campaign-slots) and
[adding maps to a mode](docs/CONTENT_STANDARD.md#reusable-game-modes).

The Windows diagnostic preview opens Meridia. The older grid
walkthrough below documents development fixtures and historical screenshots.
The simulation runs at 100 Hz independently of rendering. The game, live
menus and graphics tests use one Vulkan 1.3 renderer. The dedicated
server runs without a graphics device.

Double-click **Build.bat** from the repository root. [Automatic setup](docs/WINDOWS.md)
reuses installed tools and downloads missing dependencies, including standalone
C++ Build Tools if needed. Allow internet access and any Windows installer prompts.
The Visual Studio editor is optional. Open **build/Game/TheOpenProject.exe**
for Play, Content, Creator and Settings. It starts in borderless fullscreen
unless your profile selects windowed mode. **Alt+Enter** switches modes.
The same build supports solo play, [trusted LAN](docs/PACKAGES.md#trusted-lan-test)
and a dedicated **Server.exe**. Share **build/TheOpenProject.zip** with players.
See [Creating and installing packages](docs/PACKAGES.md) for authoring examples.
For local script preview, select a mission in Play, press **P** and use **F10**
after editing a script.

Select **Play → Free Roam → Meridia** for the [current island](docs/results/meridia-phase-g.md). The first build
bakes the terrain and may fetch NumPy, SciPy and Pillow with pip into the local
build directory. Unchanged terrain is reused. Players need no Python or
separate map install. F2 toggles the free camera in this local mission.
Koivu and Test range remain developer fixtures outside the playable release.
Mods and Missions can extend these modes or supply new ones. Copy the exported Templates/Outpost folder into Missions and enable mods in Content. The game embeds JavaScript. See [mission authoring](docs/PACKAGES.md#create-a-mission). See [current package checks](docs/results/content-layout.md)
for supported components and remaining limits.

Run `.\tests\Windows-Test.bat rescue` for the [automated 1080p rescue flight](docs/WINDOWS.md#rescue-flight-benchmark).

Run `.\tests\Windows-Test.bat benchmark` for the [Meridia 1080p performance check](docs/WINDOWS.md#automatic-benchmark). Run `.\tests\Windows-Test.bat` to explore the same map.

[Open development tasks](docs/TODO.md)

Turn around on the grid for the [4×4 driving course](docs/WINDOWS.md#driving-the-44).
Use **Space** at the left front door. Ignition and direction are automatic.
Drive with **WASD**, hold **Shift** for the handbrake and try the
[soft ground lanes](docs/results/ridge-soil.md) beyond the bumps.
Keep [assets/terrain.rgb](assets/README.md) in the checkout.
The first build compiles
[the bundled MIT-licensed Jolt source](third_party/Jolt-LICENSE.txt).

For [casualty transport](docs/WINDOWS.md#casualty-transport) look at the
chest of the body on the right, scroll to drag or shoulder carry, and tap
**Space**. **X** releases immediately. **F5** starts a live casualty drill
to the left on a fresh grid.

The [handling bay](docs/WINDOWS.md#doors-and-cargo) is to the right,
past the stairs. Tap **Space** on a door or hold it and move the mouse
to control the swing. Scroll over a case to choose a handling action.

![View from the firing line](docs/range-lane.jpg)

Press **1**, click **right mouse** to aim and click **left mouse** to fire.
The pale steel plates on the left spark and ring. The four bullseyes
ahead record scores. Fire at the ground in quick succession to see
overlapping impacts. Shoot the **yellow X on the right** to test the
flash, bouncing debris, dust, drifting smoke and delayed sound. Each
impact emits independently simulated particles. Blast smoke, dust and
soil form a 3D volume shared by the main view and the optic. The blast
is an effects test with no damage or destruction.

![In-engine blast at the marked plate](docs/range-blast.gif)

The soldier on the left [walks and turns](docs/infantry-walk.jpg).
The [guard on the right](docs/infantry-guard.jpg) scans the road, raises
the rifle and [crouches](docs/infantry-crouch.jpg). Both soldiers block
movement and intercept rounds. Step into the patrol route to make the
walker wait. Step aside to let the patrol continue.

**F6** freezes the patrol and guard. **F7** removes or restores all soldiers,
including the casualty on the grid. **F9** resets the range and all equipment. Behaviour is scripted. Compare shoulder, torso
and leg hits with the soldiers moving. The pose responds to contact
position, incoming direction and speed. Injuries now persist after the flinch.

## Self-care in the inventory

On the default grid, press **F8** once to try a left forearm injury.
Press **I** and hover over the marked area on your character. With the
model facing you, its left arm is on your right. Scroll to an action and
**left-click once** to begin. A drag turns the model instead. You can
move the pointer away after starting. Right-click or close the inventory
to cancel. **F9** restores health and gear.

![Self-treatment choices on the worn player model](docs/ridge-self-care.jpg)

The next two **F8** impacts target the right shin and right forearm.
The drill is grid-only. Player and soldier injuries share wound and
recovery rules. See the [Windows checks](docs/WINDOWS.md#self-care)
and [scope and limitations](docs/results/ridge-self-care.md).

## Physical consequences

After **F8** once, select **1** and compare unsupported aim with lying
still on **Z**. One-handed reloads need support. Fire a round, then try
**R** while stationary and prone on the flat grid. After **F9**, press
**F8** twice. Crawl, stop, then use **I** to splint the right shin.
Expect a limp after standing. See [checks and limits](docs/results/ridge-capabilities.md).

## Medical range test

The patrol and guard can limp, lose the use of an arm, collapse,
regain consciousness or die. A soldier can be conscious and unable
to stand. Blood loss continues while you browse inventory. There are
no world-space bleeding effects yet.

Look directly at an injured soldier's limb from within 2.15 m. Use the
**mouse wheel** to choose an action, **Space** once to start and
**right-click** to cancel. Stay on the same limb until the line fills.
The [marker](docs/ridge-care.jpg) follows the body part. The middle row is
the current action. Wheel up chooses the smaller row above it and wheel
down chooses the row below. Open a medical pouch in the inventory to
see its individual supplies.

Scroll to **Equipment** when access is permitted. A dead soldier still
uses the bag prompt. If someone wakes, their normal equipment access
rules return. Use **F9** for a fresh test.
See the [Windows walkthrough](docs/WINDOWS.md#injury-and-recovery)
and [simulation notes](docs/results/ridge-medical.md).

## Equipment and inventory

On the grid, take two short steps right from spawn and look down at
the casualty’s torso. When the [small bag and Space prompt](docs/range-interaction.jpg)
appears, press **Space**. Use **Open** on the field vest to take its magazine,
or drag the rifle onto your primary slot to exchange weapons. The
[friendly patrol shares only its backpack contents](docs/RIDGE.md#soldier-equipment).
The hostile guard denies access.

![Searching the casualty on the grid](docs/soldier-inventory.jpg)

Press **I** to manage your kit. From the starting position, look down
and left at the green case with the yellow label. The bag icon follows
the lid as you move. On the ground it marks the visible item nearest
your aim. **Space** opens the relevant inventory. The range keeps running.

![Range equipment and inventory](docs/ridge-inventory.jpg)

Drag an item or click it and then its destination. Each move takes one
item from a stack. Right-click to cancel. Click **ALL** to cycle the
crate filter. Scroll longer lists with the wheel. Press **I** or **Esc**
to return to the game.

**Rifle attachments**. The reflex sight starts fitted. Move it to a
container to remove the hood and dot. Drag the muzzle brake and vertical
grip from the backpack to the muzzle and lower rail. The matching slot
lights up. Let the change finish before closing. Both reduce recoil.
The brake also requires more clearance near cover.

**Ammunition**. Click **ALL** once to show both boxes in the case.
One holds 60 ball rounds. The other holds 20 tracers with room for 40 more.
Drag a magazine onto the tracer box to unload it. Drag the box back onto
the magazine to refill it. The same gesture works between two magazines
or two boxes. The item you drag supplies the rounds.

![Transferring rounds from a magazine into a box](docs/ammo-transfer.jpg)

- Hold **Shift** when dropping to transfer one round.
- Right-click or close the inventory to interrupt. Completed rounds stay put.
- Drop on a storage header or empty space to move the whole item.
- Drop a carried magazine on the carbine to reload. **R** selects a spare
  magazine automatically. Boxes never count as reloads.

Read the feed from left to right. White marks indicate ball and amber marks
indicate tracer. The chamber fires first. Repacking leaves both the chamber
and the seated magazine alone.

**Ground equipment**. Drag gear to **Ground** to drop it. Beside the
case, use the Ground tab in the Crate header. Look down at an item
within 2.15 m, open **I** and drag it to storage or its equipment slot.
Drag the rifle or rangefinder back to its own slot. The rifle keeps
its parts, seated magazine and chamber. **Shift+R** requests a reload
that drops the old magazine. **R** still retains it.

**Uniforms, vests and backpacks**. Drag a field item from the supply
case onto its matching column. Your patrol gear returns to the case
with everything inside it. Drag a column header onto Ground to drop
that piece of kit. Look down and drag it back to the matching column
to wear it again. If you're already wearing another one, that item
takes its place on the ground.

**[Open gear in a crate](docs/crate-storage.jpg)**. Look at the case
and press **I**. Click **Open** beside a uniform, vest or backpack.
Drag items between the source column beside the model and your kit. Click **Crate** to
return to the list. You can drag an item straight onto **Open** to
store it, or onto the **Crate** back button to leave it loose in the
case. Dragging the garment itself still swaps it.

**[Open dropped storage](docs/ground-storage.jpg)**. Look at the dropped
uniform, vest or backpack within 2.15 m. Press **I** and click **Open**
on its Ground row. Drag items into or out of the source column without
wearing the gear. Click **Ground** to return to the list. You can also
drag an item straight onto **Open** to stow it. You can repack accessible magazines in place.
Only carried magazines supply reloads.

Medical supplies, tools
and electronics can be carried but have no use actions yet.

## Engine architecture

The [engine design](docs/architecture/README.md) describes the proposed shared
simulation, client effects, multiplayer, persistence and creator tools.
The [migration plan](docs/architecture/VALIDATION.md) distinguishes existing
range code from proposed systems and lists the evidence needed for each change.

## Windows diagnostic checks

Update the complete project and open **tests/Windows-Test.bat**. You
need Visual Studio 2022+ or Build Tools with Desktop development with C++,
a Windows SDK, a Vulkan 1.3 driver, the [x64 Vulkan SDK](https://vulkan.lunarg.com/sdk/home#windows)
and Python 3.10+ for asset staging and shader compilation. Open a new terminal after installation.
See [Windows setup and benchmark commands](docs/WINDOWS.md#developer-diagnostics).

The preview and both benchmarks use the packaged Meridia map.
The preview starts in borderless 1080p. **Alt+Enter** switches window modes,
**F3** toggles timing and memory readings. On the BTR use **Space** at a
side door, lower the step, climb in and walk forward to the driver's seat.
See [vehicle assets](assets/README.md#rigid-vehicles) for rebuilding the model.

Use **Settings → Controls** to change keys, alternate bindings and tap timing.
In **Play → Sandbox → Proving Ground → Free Practice**, open **I** and drag a weapon from the backpack onto
the primary slot. Press **1** for a long gun or **2** for the pistol.
Double-tap **Ctrl** for low ready. Click **right mouse** to toggle sights
and hold it to focus. **F** selects a fire mode and **Ctrl+F** toggles safety.
Check the magazine with **Alt+R** and the chamber with **Ctrl+R**.
See the [C08 controls and package guide](docs/PACKAGES.md#c08-weapons-and-controls).

Use **WASD** and the mouse. **C** toggles combat pace and **Ctrl+C**
toggles walking. In a vehicle **C** changes camera. Hold **Shift** to sprint.
**X** toggles crouch when no emergency release applies. **Z** toggles prone.
Hold **Q** or **E** to lean
left or right. The view tilts and dips while your feet stay planted.
Hold **Left Alt** to look around independently of the rifle. Use
**Ctrl + wheel** to adjust your height through nine positions. Tap
**V** to jump or hold **V** near an edge to cross it. The window and
rail are beyond the low walls to the left of spawn. See the
[movement walkthrough](docs/WINDOWS.md#advanced-movement).

**Space** interacts, **F8** runs a grid injury trial, **F9** resets, **Ctrl + Tab** releases the mouse,
and **Esc** opens the session prompt.

For an endless daylight match, open **Play → Mage Marines → Arena** or **Freight Yard**.
Move right around your spawn wall and follow your team into the arena.
Hold **Tab** for team scores and individual kills, deaths and assists.
While unconscious, hold **K** to give up or wait for treatment.
See the [mission settings](docs/PACKAGES.md#c13-individual-reinforcements).

[Leaning past the container](docs/ridge-peek.jpg) · [Crawling under cover](docs/ridge-bench.jpg)

Look down while walking to see [your boots, webbing and sleeves](docs/player-walk.jpg).
Try crouching and crawling. The body follows movement without adding
camera bob.

Press **1** to equip the prototype rifle. Click **right mouse** to aim,
click **left mouse** to fire and press **R** to reload. The rifle stays
low while the support hand changes magazines below your line of sight.
The rifle starts with 19 rounds in the magazine, one chambered and
three full 20-round spares. **R** takes the fullest carried spare if it holds
more than the current magazine. Ties favour faster access. A vest reload
takes 1.5 seconds, a uniform reload 1.75 and a backpack reload 2.5.
You keep the partial one. A chambered
round stays in the rifle, so a fresh magazine can bring the count to 21.

Press **B** during a reload to interrupt it. If you hear the release
but no insertion, switch back with **1**. You can fire any chambered
round once. Press **R** to fit a magazine. **F9** resets the range,
including ammunition, equipment and scores.

Hold **T** to inspect your shot groups on all four panels. The latest
hit is gold. Earlier hits are turquoise. Each hit scores 10, 7, 4 or
1 point from the centre outwards. Accuracy includes all shots fired.

![Range card from a ten-shot replay test](docs/ridge-card.jpg)

**M** toggles sound. The client mixes positional audio in stereo with
Windows XAudio2.

[Hip-fire flash](docs/ridge-flash.jpg)

The rifle lowers near obstacles and during sprints. While lowered, the
rifle cannot fire. Keep sights selected as you
step back or lean past the edge. Wait for the sight to return, then
click again to fire.

[Close to the container](docs/ridge-lowered.jpg) · [Leaning clear](docs/ridge-raised.jpg)

![First-person shot and magazine change captured in Ridge 01](docs/player-reload.gif)

[View through the red dot](docs/ridge-ads.jpg)

Press **B** to return to the rangefinder, selected by default.
Click **right mouse** for 4× picture-in-picture magnification.
Press **P** to switch between PiP and full-screen magnification. **AZ** is the clockwise
bearing from north. **RNG** is the distance in metres to the centre of
the reticle. Aim at the sky to see a missing return, displayed as dashes.

![Ridge 01, picture-in-picture rangefinder](docs/ridge-pip.jpg)

[Inside the sheds](docs/ridge-shed.jpg) · [Full-screen optics](docs/ridge-optics.jpg)

[Windows test instructions](docs/WINDOWS.md) · [3D engine notes](docs/RIDGE.md)

## Build and test

From the repository root with GCC and Python 3 on Linux

```sh
python3 tests/build.py
python3 tests/measure.py build/probe build/run-001.csv
```

From a Visual Studio developer prompt with Python 3 on Windows
(awaiting Windows verification)

```bat
py -3 tests\build.py
py -3 tests\measure.py build\probe.exe build\run-001.csv
```

The first command runs the C++20 regressions, including the earlier top-down
yard test. Windows also builds the native Ridge window. The standard Linux
suite uses Cairo for UI checks and needs no Vulkan installation.

For [offscreen graphics checks](docs/RIDGE.md#evidence-and-limits) on Linux,
run `python3 tests/build.py --vulkan` (`--render` is an alias). Install Vulkan
headers, the loader, a Vulkan 1.3 driver with dynamic rendering, glslang
and Cairo. This suite also builds `build/scenic` for mission captures.

Python is only used for tooling. The expected negative test prints a work
mismatch at tick 3001. Measurement is optional and requires a new output
filename each time. It alternates steady and stalled runs and rejects missing
metrics or changed workload counts before writing results.

Run the probe directly with `--stall` to batch 37 intervals midway through
the distant observer run. The clock allows four updates per call, carries
the rest forward and must end with no outstanding time. The 10 ms interval
and catch-up limit are experimental settings. Timing includes validation.
Peak resident memory is sampled after both runs through Linux procfs or
Windows process counters. Exit code 3 means the memory metric was unavailable.

## Sustained movement

Run `build/movement` (Windows `build\movement.exe`) to move 768 points
across cells, split them by altitude and compare every neighbour list
with a full scan. [Movement results](docs/MOVEMENT.md) cover allocation
costs, tail timings and the Meridia benchmark.

## Spatial queries

Run `build/spatial` (Windows `build\spatial.exe`) to test exact 3D point
queries, movement, overlapping positions, slot reuse and dependent jobs.
Record five validated runs with
`python3 tests/measure_spatial.py build/spatial build/spatial-001.csv`.
Use a fresh output path. Run `build/spatial --reuse` to follow the same
output buffers through crowd formation and dispersal. The standard suite
also checks capacity recovery. See [measurements and limitations](docs/SPATIAL.md).

## Entity experiment

Run `build/entities` (Windows `build\entities.exe`) to compare 4,096 entities
over 100 ticks at four change rates. Zero workers means direct execution.
The test compares every result against a full scan after each tick. It also
checks slot reuse, duplicate writes, stale references, rejected batches,
failure recovery and equivalent results with one and four worker threads.
See the [results and limitations](docs/ENTITIES.md).

The original probe’s 264 slots are synthetic counters and positions. The probe runs independently of live gameplay. See the [foundation review](docs/FOUNDATION.md)
and [handover](docs/HANDOVER.md) for the evidence and outstanding tests.

</details>
