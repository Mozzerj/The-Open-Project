# Development handover · 2 January 2027

**[GR07 · Citadel Lake](results/gr07.md)** · Rebuild the player, shaders,
server and maps together through the normal build. In Play → Free Roam
choose Citadel Lake. Review the southern cove with the original wind, then
try wind in both directions. In Creator use World → Lake surface and the
lake seed. See [public controls](PACKAGES.md#open-water). Keep Citadel 1
saves with their original package and engine. Version 2 changes ground
and the optional water span data. Buildings remain deferred. See the
[remaining checks](TODO.md#gr07--citadel-lake).

**[GR06 · Vegetation and foliage lighting](results/gr06.md)** ·
Rebuild the shaders, client, server and public assets together. Meridia
uses bothnia 19 and the matching NightSignals example. Keep 18 saves
with their old profile. A fixed `broadleaf` overrides the map calendar.
Check Kuusela in June and winter. Walk the road towards and away from
the barn, then circle a leafless birch. Distance transitions and switches
between four baked directions are different issues. AI now queries
physical streamed stands even when the observer is outside rendered cells.
See the [pending hardware and network checks](TODO.md#gr06--vegetation).

**[GR05 · Terrain materials and transitions](results/gr05.md)** ·
Rebuild the client and both terrain shaders together with the regular
build. Use bothnia 18 to reproduce the GR05 baseline. Keep old
saves and locks with the corresponding package versions. In Creator,
use **Connect drive** on a property building. Check the workshop and
croft barn in Kuusela, including the inside of the bend. The other ten
yards keep the gate approach. Windows timings and the small 4× tracking
regression need review in the next Meridia batch. A separate LAN test
loses the last traffic time during soil replication. See [TODO](TODO.md).

**[Vulkan consolidation](results/vulkan-only.md)** · Use the normal
`Build.bat` for the player and Creator. Launcher 39 and the Linux
[graphics checks](RIDGE.md#evidence-and-limits) share Vulkan with the
game. The shader build now reads native GLSL. Package names and formats
are unchanged. Historical references to the second renderer describe
earlier revisions. Use the GR04 Vulkan views as the baseline for GR05.
Native Windows qualification remains on the Meridia schedule.

**[GR04 · Shadows and indirect light](results/gr04.md)** · Rebuild the
player and shaders together. Fixed and streamed walls use local shelter.
The sun continues to move every tick. Static views reuse tree placement
when light alone moves. Vulkan submits 409 draws instead of 431 on the
first workshop frame. The moon keeps its near map when a flare appears.
Do not ship the experimental ground footprints. They showed hidden
actors through walls. The [renderer decision](results/vulkan-only.md) followed GR04.
Hardware timing remains open.

**[GR03 · Lighting and exposure](results/gr03.md)** · Rebuild the
player and all four shader stages together. The uniform byte count
is unchanged but the old overcast slot now carries sunlight and cover.
Keep the existing tone curve. At the workshop boundary the change in
Vulkan pixels fell from 90.377% to 2.571%, matching nearby steps.
Weather can be disabled without losing the calendar. Review AI perception
separately. Keep Windows qualification on the usual Meridia schedule.
GR04 covers stable shadows, contact shading and indirect light.

**[GR02 · Shared materials](results/gr02.md)** · Rebuild the player,
model compiler, native adapters and four shaders together. Use Creator's
model reports for UVs and sampler overrides. TOP2 v1 remains readable.
Recompile original art to recover authored sampler choices. New explicit
policies need a v2 reader. To try the workshop finishes on a copy of
Meridia, follow [the package instructions](PACKAGES.md). Installed v17
and the 1.8× terrain footprint stay unchanged. Check hardware costs in
the next batched Windows runs.

**[GR01 · Rendering corrections](results/gr01.md)** · Rebuild the executable
and all four shader stages together. The current [Meridia runs](WINDOWS.md#automatic-benchmark)
start the driving-v2 and rescue-v2 series. Keep the older series separate.
Gameplay defaults to 120 FPS with Auto VSync. New backgrounds default to
native scale at 60 FPS. Existing preferences carry over. Check presentation
and cold forest generation on hardware at the next Windows batch.
The [original audit](architecture/GR01.md) preserves the prior baseline.
The [graphics sequence](ROADMAP.md#graphics) continues with materials.

**[ME03 · Kuusela village](results/me03.md)** · The ME03 baseline used bothnia 17 with
the matching NightSignals example, client and server. In Creator copy
Meridia, save and build, then use **Settlement layout → Review plots →
Frame settlement**. The [settlement guide](PACKAGES.md#settlements-in-creator)
covers regeneration and manual lots. The village has 19 accessible shells
on 12 properties. One automatic slot exceeds its relief limit. Preview
both seasons. Finished interiors, operable doors, live traffic and Windows
minimum PC measurements remain open. Keep old games, projects and session
locks with their matching versions.

**[ME02 · Kuusela roads and airfield](results/me02.md)** · The original
airfield shipped in bothnia 16. Use Airfield layout → Kuusela → Centre view.
Choose **3D at pin** for the local preview. Inspect **local 12** for
the approach profile. See the [public workflow](PACKAGES.md#roads-and-airfields-in-creator).

**[ME01 · Creator projects](results/me01.md)** · Run Creator → Meridia →
Create copy → Save & build → 3D at pin. Kuusela is the first authoring
area, with site and airfield markers. ME01 left stock play unchanged. ME02 adds the airfield.
Check the [workflow](PACKAGES.md#creator-projects) and the Windows preview
before treating this as hardware-qualified. Keep personal work in Projects,
outside the release assets. Existing markers and roads remain the starting point for the settlement.

**[FW06 · Flight comparison](results/fw06.md)** · Play → Flight Test →
Fjell. Select A-10 or C-130H / Touch and go. The three F-16C choices
remain available. Build flighttest 6 with flightstudy 4, a10study 1,
c130study 1 and fjell 11. Use `c63c49a` with its original packages for
the FW05 baseline. The new flights use combined thrust and unarmed placeholder
art. Preserve the [deferred debris work](TODO.md#flight-test) separately.

**[FW05 · Fjell surface loss](results/fw05.md)** · Play → Flight Test → Fjell
now offers the touch-and-go checkpoint, intact comparison and staged loss.
Use flighttest 5, flightstudy 4 and Fjell 11 together. Preserve `7a3fbeb`
for the previous package lock. Both runs complete the same second climb.
The damaged pilot stabilised and recommended returning. No damaged
landing was tested. The owner deferred [debris collision streaming](TODO.md#flight-test)
to a separate change. Keep this run as the reference. Review the paired
footage before another aircraft.

**[FW04 · Fjell touch-and-go](results/fw04.md)** · Play → Flight Test → Fjell.
Use flighttest 4 with flightstudy 3 and Fjell 11. The public approach pilot
runs after the return gates, then hands back to the existing departure logic.
Review ends after the second stable climb. Preserve `a17863d` for circuit-only
locks. Keep staged damage and a second aircraft separate from this intact test.

**[FW03 · Fjell mountain circuit](results/fw03.md)** · Play → Flight Test →
Fjell. Ship flighttest 3 with flightstudy 3 and Fjell 11. It continues
through 16 gates and holds for review. Keep the previous profile at
`1bb8ff7` for older locks. FW04 now continues after that checkpoint.
Aircraft variants and target hardware qualification remain open.

**[FW02 · AI departure](results/fw02.md)** · Build the collection, then choose
Play → Flight Test → Fjell. [flightstudy 3](../assets/studies/f16) and
[flighttest 2](../assets/Packages/flighttest) extend the [FW01 brake check](results/fw01.md)
on the unchanged Fjell 11 strip. The departure checkpoint was accepted.
FW03 now continues from the stable climb. F9 repeats it by default. Windows Vulkan
and minimum PC timing remain open. Keep the preceding profile for locked sessions.

**[Four landscape studies](results/landscapes.md)** · Run Build.bat and choose Play → Free Roam.
F2 enables the existing free camera. Creator edits channels, lake seeds and ridges.
The public collection includes all four new packages. Rebuild clients and servers together.
Keep the old build for older locked sessions. Windows and minimum PC qualification remain open.

**[P03 · Replaceable calculations](results/p03.md)** · See [API 1](CONTENT_STANDARD.md#replace-simulation-calculations).
Use the Simulation template to exercise the public path. The standard build prepares
the pinned Wasmtime C SDK once and distributes its runtime and licence. No new player
tools are required. Ordinary missions keep native behaviour and their P02 save layout.
Windows build and minimum hardware checks remain open.

**[P02 · Gameplay packages](results/p02.md)** · Build the entire collection.
The foundation delegates gameplay IDs to [19 members](CONTENT_STANDARD.md#split-a-collection-into-packages).
Creator, Play and the server use the same public packages. Start fresh slots after
migration and keep the previous build for earlier campaigns. Network matching
still covers the installed profile. [P01 results](results/p01.md) are historical.

**Content migration** · Use the [same package tool](CONTENT_STANDARD.md) for official work and mods.
Sources live under [assets](../assets) including [maps](../assets/maps), [studies](../assets/studies)
and [templates](../assets/templates). Edit the individual records. Run the public check on each
changed package and use the [collection](../assets/collection.json) to select a release.
[Migration checks](results/content-layout.md) cover the preserved exports and the staged game.

**[Play and campaigns](results/play-modes.md)** · Select mode → map, then a
mission when several share a map. Mage Marines and SAR each have two maps.
Use [public mission presets](CONTENT_STANDARD.md#reusable-game-modes) for more.
M08.4 replaces the global lock with the owning package and its dependencies.
Use fresh slots. Old campaigns remain on disk with no importer. Keep their
original build and packages for rollback. LAN checks remain strict.
[Follow-ups](TODO.md) also cover physiology, LAN visibility and benchmark inputs.
Earlier entries below are dated observations. Current publishing instructions take precedence.

**[Skarv vegetation](results/skarv-vegetation.md)** · Play → Free Roam → Skarv. Check the clearing at (−20, −148) and forest floor at (−36, −244).
Use F2 above the lake to check distant stands. For a summer comparison set
the explore mission environment to `skarv.summer` in a local package copy.
[Public surface settings](PACKAGES.md#surface-settings) apply to all regional
maps. Check grass transitions in motion and through the optic in the next
combined Windows run. Some distant clusters remain recognisable. Contact
shadows use the resting pose. Minimum GPU performance remains open.

**[VOL01 · Skarv weather](results/vol01.md)** · Choose Play → Free Roam → Skarv, then F2. Ascend over the lake through 620–1,130 m and check the
ridge edges through the optic. Inspect the same valley from above. The
cloud pattern advects with wind. The rock textures and map bake are unchanged.
Check the six GPU timing columns during the next combined Windows run.
Minimum GPU performance, live multiplayer and sustained memory remain open.
[Public controls and rollback](PACKAGES.md#volumetric-weather).

**[G11 Skarv valley](results/g11.md)** · One valley is ready for visual review.
Use Play → Skarv / Alpine Survey and F2. Check the repeated distant trees,
snow boundary on the left wall, frozen banks and fast movement into
unprepared stands. The first scope placement costs less. A jump to a new
area after scoping costs more. Keep the rest of the rollout on hold until
review. Windows Vulkan frame time, full host load and 8 GB qualification
remain open. See [creator controls](PACKAGES.md#valley-authoring-with-regional-habitats)
and the [eight landform checks](results/g11-glacier.md).

**Inspection and diagnostics** · [F2](PACKAGES.md#free-camera) starts at 5 m/s,
uses a 3× boost and half the previous mouse rate. One Windows notch changes
speed by a factor of 1.2. The old event adapter issued 120 steps.
[Incident capture](results/incidents.md) runs only in explicit diagnostics
and benchmarks. Check manual Vulkan scope timing and the ZIP on the next
Windows run. [Skarv rendering research](results/skarv-render-review.md)
reproduced cache pressure with no outstanding jobs. G11 now supplies the optional regional environment grid.

**World editor and G10.5** · [Skarv / Alpine Survey](../assets/maps/skarv) is a separate winter exploration mission. [Creator](../tools/Creator.html) edits source layers, ridges and geological controls, with optional compiled elevation, slope and guide profiles. See [authoring](PACKAGES.md#world-editor-and-shared-map-build) and [eight cases, cost and real terrain](results/g105.md). The old Fjell source stays unchanged. Check the F spire, A and E chutes, D and H hollows and steep northern Skarv faces before further rollout. Verify spawn, ice margins, routes and visibility in the next Windows play session. Manually imported surveys are unverified. Linked projects compare source and compiler fingerprints.

**G10.4** · [Rock fracture and angularity](results/g104.md) reviewed across eight cases and five seeds. Keep Fjell unchanged. Preserve broad crowns on D, address excessive face detail on G and review thin spires on F before rollout.

**G10.3** · [Differential erosion](results/g103.md) used one setting across A–H and four seeds. Check excessive sharpening in F and repeated grooves in G before extending beyond studies. Production Fjell remains unchanged.

**G10.2** · [Geological structure and drainage](results/g102.md) reviewed across A–H. Keep Fjell at v10. Check the D shelf and H basin spill depths and reduce repeated grooves on G before rollout.

**G10.1** · [Bare geometry review](results/g101.md) covers three seeds and a structure-off control across eight cases. The production Fjell map remains at v10. Review the weaker A and E chutes and the D shelf before adding erosion. Private images stay outside the project.

**Terrain review** · Use [mountain cases A–H](results/mountain-references.md) on each iteration. The initial photo study is a fitted single view. Compare future geometry against all eight private photos and prior results. [G10 bare geometry](results/g10.md) adds opt-in crest guides to the public compiler. The eight study inputs are separate from the game. Review repeated fins, the D shelf and G ramps before adding erosion or changing Fjell.

**G04–G09** · [Fjell v10 evidence and open limits](results/g04-g09.md). Rebuild through the normal package tools. Official and renamed community bakes match. Six wide captures cost 0.2% more triangles overall. Check the pass, distant snow, ledge repetition and mixed-resolution joins in motion on Windows Vulkan. Profile packed page residency and ground lookups before raising detail again. Keep the 288 m study for comparison.

**G03.9** · [Fjell v9](results/g039.md) covers the survey with seasonal rock and 698 generated faces plus the original wall. Six wider views submit 20.6% fewer triangles combined. Close geometry and storage increase. Check repeated bands, angular edges, terrain seams in motion and Vulkan upload cost in the regular batch. ME01 remains separate.

**G03.7 and G03.8** · [Fjell v8](results/g037.md) reaches the stage 110 review with matching settled geometry counts and new scanned materials. Review the stepped toe, shelf coverage and fracture pattern. Windows Vulkan timings remain open. The [map editor](architecture/ME01.md) has its own scope for 111–170 and awaits the visual checkpoint.

**G03.5 and G03.6** · [Fjell v7 measurements](results/g035.md) cover the 84 m fault and summer and winter profiles. The nearby wall costs 7.7% more triangles than v6 and the wider face costs 5% fewer. Keep the single slope for review. Inspect snow bands at the toe, transitions in motion and the older distant rock clusters. Include Windows Vulkan timing in the next normal batch. No new mission.

**G03.3 and G03.4** · [Fjell v6 review](results/g033.md) covers one generated fault face, its public recipe, collision and three detail levels. Inspect the join, remaining hard edges and camera transitions before extending coverage. Original face draws rose from 184 to 197. Keep Windows timing in the normal batch. No new mission.

**G03.2 slope review.** [Fjell v5 results](results/g032.md) supersede v4. The settled ridge reached 158 draws and 121,906 triangles. Inspect the eroded face and its transition into surrounding legacy terrain before further rollout. Windows GPU time and camera motion remain open. No mission added.

**G03.1 slope review.** [Fjell v4](results/g031.md) replaces the local stack of blocks with a 2 m differential erosion bake and 128 scanned stones. Review the face and its transition into G03 terrain before expanding. The preview mission stays local. Check distant page refinement and Windows GPU cost before rollout.

**G03 stage 60 review.** [Fjell v3](results/g03.md) adds geological formations, longer erosion and two Creator brushes. Verify the current silhouettes and rock contacts before adding winter cover. The local preview mission is a test fixture only. No new playable entry. Windows GPU timing, memory and field traversal remain open.

**G02 stage 60 review.** [Fjell v2](results/g02.md) bakes historical erosion from optional public erosion.json. Source edits precede the solve. The central lake retained its level and expanded to 12.86 km². The independent mod, legacy map, protection masks, continuous reference and navigation preparation passed. No new mission. Review relief before further graphics work. Windows and end-to-end rendering remain pending. G01 below is historical.

**G01 stage 30 review.** [Fjell](results/g01.md) ships as a World 2 survey and world definition. No new mission or menu entry. The editor exports strokes to layers.json. The full map bakes with the portable game and Meridia is unchanged. Review the lake and surrounding ridges before G02. Pending Windows editor and hardware checks remain on the normal cadence.

**Windows rescue build.** The Windows range tests passed at 3f80e77.
The desktop build then failed because the Windows near macro removed a
local variable name in response.hpp. Renamed it to atDoor. GCC with
empty near and far macros passed three headless rescue shifts through
the next dispatch. Native MSVC and Vulkan results are still pending.

**Rescue benchmark prerequisite.** MSVC C2664 blocked the range test before
Vulkan startup. Ground vehicle tests now name throttle, steer and brake
so they cannot initialise the cockpit switch accidentally. The Linux range
suite passed, five additional translation units passed syntax checks and
three rescue simulations reached the next call. Windows retest pending.

**Rescue diagnostics.** [Windows instructions](WINDOWS.md#rescue-flight-benchmark).
Three Linux headless runs of the rescue-v1 pilot completed all 20,392 ticks
each, ending on Lost Walker. The release staging and ZIP validation tests
passed, including rejection of missing handover evidence. Native Windows
Vulkan frame times and hardware qualification are pending.

**SAR04–10 · Pilot-led local rescue.** Bothnia 15 extends Meridia / Rescue
Flight through the public mission registry. See the [guide](PACKAGES.md#meridia--rescue-flight).
A call identifies a patient. Pick a clear touchdown outside both pads.
The medic leaves via crew interaction, uses foot navigation, dresses
the wound and leads the patient back. Keep the aircraft in place with
the rear door clear. Wait for HOSPITAL before flying back. The hospital
takes the patient on exit, resupplies a dressing and dispatches again.
This version covers walking casualties, one aircraft and one local pilot.
It does not include stretcher, hoist, multiplayer or save support.
A blocked route retries. Use reset if a member of the crew cannot continue.

The staged rotorcraft test accepts arguments flight response. Ground
fixtures move the receiving point after boarding to isolate pickup and
handover. They do not simulate full cross-country sorties. The package
test inherits a changed call interval and site list in a separate mod
and rejects two occupants assigned to the same seat.
All six locations and the hospital pad passed. The first two pickups
started 32 metres away on opposite sides of the aircraft. Lowering the
hospital slab to 16 cm kept it within the foot navigation step limit.

Linux Mesa OpenGL offscreen at 1920 × 1080, 10 km view, actual crew and
scene passes, no menu or presentation. With streaming caught up, recorded
141,044 submitted triangles / 155 draws on the pad, 129,988 / 149 external
at about 27 m and 129,412 / 157 in the cockpit. Turning to the cockpit
produced 227,757 / 339 on the first frame. The earlier external capture
without crew was 115,592 / 134 at about 31 m. Those are different
heights and workloads. No native Vulkan timing or laptop FPS claim.

**Meridia rescue placeholder · 28 December 2026.** The H-45 now uses an
original [editable airframe](../assets/README.md#rescue-airframe) with
EC 135 styling via the public GLB path. The third-party model below
remains excluded. Four main blades instead of five also change the
blade sweep count. Kept flight tuning, collision boxes, the four-blade
tail rotor, six seats, controls, door travel and live displays. The
tail shroud is visual only. Windows are open apertures.

Linux package, Creator, flight and staged Meridia checks passed, including
opening the door, entry, cockpit controls, takeoff and forward flight.
OpenGL software captures checked the exterior and seated view. In the
rotorcraft geometry test with the flight model loaded, near and far draws
contain 2,936 and 712 triangles excluding occupants and dynamic display
pages. GCC -O1 CPU expansion over 10,000 iterations measured about 53 and
10 microseconds versus 15 and 5 with the four-blade box fallback on this
host. These are mesh expansion timings only. Windows Vulkan is pending.

**EC 135 selection · hold for adaptation.** Keep the H-45 playable. The
owner selected [GRIP420’s EC 135](https://sketchfab.com/3d-models/ec-135-ec30f802c6ac43a8843948fbadb674d2).
The listing and embedded [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)
metadata agree. The [Objaverse copy](https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/000-111/ec30f802c6ac43a8843948fbadb674d2.glb)
has SHA-256 `711d58fe5d3e6addd2895405fabf3d38ab8b2fedb3832ab45635ec0c4d90230d`.
Only inspected outside game content. Verify retained component provenance
and include author, source, licence and changes before distribution.

* Counting indexed GLB triangles gives 201,260 including two pilots and
  115,296 without them. The catalogue figure is unsuitable for budgeting.
  The two pilot seats and cockpit buttons alone cost 62,534. Replace
  those with simple seats and live instruments. Remove fixed people.
* Aim for 50,000 triangles at the closest level including cabin, moving
  parts and controls, excluding occupants. This is an aircraft art target,
  not a mod limit or measured performance result. Preserve curved glazing,
  skids, four blades and the enclosed fan. Proposed finish uses off-white,
  rescue orange and charcoal with original Meridia markings.
* The two animation channels rotate the rotors. No independent doors.
  Side rays hit continuous outer geometry on both sides. Separate the
  cabin openings and check clearance with all six seats. Correct scale
  and origin. The H-45 has five blades and an exposed tail rotor.
  Use matching public vehicle data and validate rotor pivots, collision,
  damage, views, door travel and live displays before replacement.
  Check lower detail levels and frame cost through the same tools as mods.

**Asset sourcing · 28 December 2026.** CC BY 4.0 with credit is approved
alongside verified CC0 and public domain assets. See Master Design §4.8
and AGENTS.md. Automatic credits and export notices are pending. Check
credits manually meanwhile. Helicopter selection remains under review.
No models or importer changes are included in this policy update.

**SAR03 · Functional H-45 cabin in local verification.** See
[controls and authoring](PACKAGES.md#meridia--rescue-flight) and
[delivery order](ROADMAP.md#sar03-helicopter-interiors-and-instruments).

* 01–25. Replaced the solid box covering four rear eyes with a bulkhead.
  Checked all six anchors and door offers. The shared crew path checks the
  adjacent seat, physical capability, reach, speed and sliding door state.
  Rear seats use direct access. Panels have ray boxes and travel obstruction
  checks. They do not add independent Jolt bodies.
* 26–50. Placeholder seats, panel housings, pedals, cyclic and collective
  follow the assembly. Public rows select sources, sensor and screen
  sections, scale, units and refresh period. Analogue rotor, altitude and
  fuel gauges use the same panel path as digital instruments.
* 51–75. Project cached pages into one local geometry stream. Map refresh
  reads terrain and route spans with a 256-segment display budget. Points
  are mission-published coordinates only. Heading, ground speed, datum,
  skid clearance, drift and captured hover target use the simulation pose.
* 76–95. Tested physical cursor activation and recentering, power cycling,
  generator cut-in, sensor loss, acknowledgement and recovery on staged
  Meridia. The pilot can also use contextual Space and assigned controls.
  The centre cursor turns the view while held. The combined power load
  and temperature are simplified. No independent engine temperatures.
  Renamed mod, broken door reference, disabled map, alternate gauge,
  package regressions, Creator's 152 presets and virtual SDL devices passed.
* 96–100. Linux GCC -O1 display preparation averaged 67.4 microseconds for
  600 samples at the pad, including map refreshes. One sample used 3,252
  local vertices. Separate CPU mesh expansion measured 28.9 microseconds
  nearby and 9.0 distant versus 8.4 and 8.5 before. Vulkan uses rigid
  draws for intact parts. The 100-aircraft baseline median/p95 was
  1.24/2.13 ms. The first run gave 1.18/3.34 and three repeats ranged
  1.21–1.26 median and 1.39–1.89 p95. No consistent change established.
  Staged flight climbed 10.39 m and advanced 7.38 m. Checked the pilot
  view in offscreen Mesa OpenGL and syntax-checked the Windows Vulkan
  client. Neither measures native Vulkan GPU time.

**Open checks for the next batched Windows run.** Inspect each seat,
door obstruction and egress, day/night lighting, approach readability,
physical HOTAS and view switching. Measure GPU time, draw and allocation
counts and memory on hardware. The display CPU figure excludes submission
and rendering. The map currently scans authored spans on refresh and
projects cached geometry each frame. Check dense mod maps separately.
Aircraft remain local only. SAR02 physical device checks also remain open.

**SAR02 · Mouse flight and HOTAS.** [Setup and bindings](PACKAGES.md#meridia--rescue-flight).
The local H-45 now uses Arma-style defaults. Shift starts and raises
collective, Z lowers, Alt looks around, X holds hover, Numpad Enter changes
view. Existing J remains available. Settings → Controls → Flight / HOTAS
stages assignments per device. Choose Done then Apply.

* 01–20 — Baseline, SDL3 joystick probe and player-only build integration,
  public analogue channels and connection handling.
* 21–40 — Multiple devices, calibration, curves, flight context 32,
  gesture migration and separate helicopter defaults.
* 41–60 — Fixed-tick relative and virtual cyclic, camera-only mode,
  keyboard and physical lever paths, pedals, buttons and hats.
* 61–80 — Collective pickup, trim, assist permissions, low-speed hover
  using the flight model, calibration panel, curve and raw input display.
* 81–100 — Profile import, export and upgrade, mission restrictions,
  virtual device, package, flight, network and distribution regressions.
  The Windows syntax check also found a default-initialised character
  placement reading its role before assignment. Default it to patrol.

Linux EPYC 9V74 proxy, GCC -O2, baseline 4e558f9a. With 100 synthetic
hold bindings, 200,000 polls and one event every ten polls, three paired
runs averaged 0.18–0.28 µs per update before and 0.19–0.31 µs after.
The shared host cannot distinguish a small regression. SDL 3.2.28 with
a virtual flight stick and gamepad, four axes, one hat and one button,
10,000 samples per run, gave 0.50–0.86 µs median and 0.52–0.99 µs p95
across three runs. This measures warmed input polling and mapping only.
The 100-aircraft physics test measured 0.742 ms median, 0.896 ms p95.
The still-air hover test started with a diagonal drift and finished
within 5 cm after 16 seconds. The staged mission checked startup, climb,
free look, mouse cyclic, forward travel and shutdown by interaction.

Windows x64 Clang syntax passed with Vulkan, SDL and networking enabled.
Verify MSVC build, settings interaction and axis directions on the physical
T.Flight HOTAS X. Hardware mapping is manual. Identical devices without
serials can depend on connection order. Check gusts, payload extremes and
pilot feel. Flight remains local. Network tests cover existing LAN modes.

**SAR01 · Local rescue flight.** [Controls and creator contract](PACKAGES.md#meridia--rescue-flight).
Play → Meridia / Rescue Flight. The H-45 uses the vehicle compiler, crew
authority and one Jolt body. The older assembly remains a bench exercise.

* 01–20 — Measured the existing ground adapter and added the rotorcraft
  vehicle definition, shared component references and Creator preview.
* 21–40 — Applied six-axis motion, fuel and payload moments, governor,
  shared transmission, engine output, consumption and spool response.
* 41–60 — Computed mean inflow, cyclic and tail forces at 100 Hz with
  wind, density, translational lift and four ground-effect samples.
* 61–80 — Modelled vortex loss, freewheel power and component failure.
  The compound skid boxes make physical contacts. Blade sweeps sample
  span, midspan and tip. Crash damage estimates the leading face.
* 81–100 — Used placeholder geometry, shared bindings and the Meridia
  airfield pad. Added tests/rotorcraft.cpp to tests/build.py. Running
  the test binary with argument real from the staged game directory
  also checks entry, power, climb, forward motion and shutdown.

Linux proxy, EPYC 9V74, GCC -O1 test driver and -O2 vehicle object.
Baseline 01cb5966 vs SAR01 development build, tests/vehicle_cost.cpp,
300 moving ticks per independent world, two interleaved repeats each.
All ended at Z 41.0301. One moving vehicle took 44–55 vs 38–74 µs.
100 took 4.74–7.00 vs 4.64–5.44 ms. The shared host varied too much
to resolve a small regression. The handling and LAN loopback suites
passed during development. LAN tests cover existing network content.

Final shared-world test, airborne aircraft, 20 warm-up and 200 measured
ticks. Median / p95 physics time in ms was 0.010 / 0.015 for one,
0.040 / 0.082 for six, 0.077 / 0.146 for twelve, 0.213 / 0.388 for
thirty and 0.754 / 1.176 for one hundred. No rendering or mission AI.
Staged flight reached 10.39 m above pad level and 34.11 m forward.

Open checks include Windows controls and view, handling with changing
loads and weather, slope limits, hard landings and piloted autorotation.
This is a mean-disc approximation. Rotor strikes can miss thin obstacles.
Flight stays local until snapshot, campaign and control formats carry
rotor state. HOTAS, detailed interior, base, dispatch and rescue AI remain
later work.

**C13 · Continuous solo combat.** [Creator guide](PACKAGES.md#c13-individual-reinforcements).
Play → Sandbox - Team Deathmatch. Leave spawn to the right, hold Tab
for standings, hold K while unconscious to give up, Ctrl + Tab for the
cursor. F9 still deliberately resets the whole session.

- Rules, teams and lives. The public sandbox package opts into authority
  replacements. Individual deaths use recorded wounds, team penalties
  and a separate assist interval. Replacement invalidates the old actor
  generation, clears care and contact references and preserves other lives.
- Spawns, recovery and kit. Search only on a due replacement. Reject
  occupied, obstructed, exposed and close enemy positions. Retry without
  forcing an unsafe spawn. Old kits stay accessible under dead-body
  permissions. Released gear expires unless transferred. Reuse vacant
  slots of the same equipment definition. No campaign or LAN slots.
- Arena and AI. The daytime arena uses 140 box primitives and five
  packaged navigation pages. Rifle, automatic, marksman and extra medical
  issues use ordinary stock. The medic issue adds supplies only. Script
  patrols retry failed routes. Suspend path progress during combat so
  fighting does not consume the stuck timeout. Initial observation weights
  stopped both sides at about 200 m. Patrol now outranks observation and
  the mission sets a 68 m engagement range.
- Standings and scripting. Local HUD reads authority totals and per-life
  state. Script events expose both scores. No separate combat VM or
  executable. A legacy unchanged cursor default migrates on profile read.
- Verification. tests/deathmatch.cpp exercises scoring, delayed replacement,
  unsafe sites, give up, loot, cleanup, repeated reuse and full reset.
  Linux also passed decisions, navigation, package staging, client syntax,
  legacy key gestures and LAN regression. The LAN check covered existing
  missions before the final patrol and reset adjustments.

Linux AMD EPYC 9V74 shared host, GCC -O1, 100 Hz authority, one stationary
player and 15 AI. Three alternating 5,000-tick runs per configuration
using the same arena and orders produced 50 shots each. Median of run
p50/p95/p99 in ms was 0.794/1.178/3.560 with replacement rules off and
0.748/1.057/2.822 on. Variable host load prevents a speedup claim.
An instrumented 180,000-tick run with visual assets loaded, no rendering,
ended at 41–48 with 0.443/0.894/1.216 ms and 26.4 MiB peak process RSS.
Equipment slots went from 369 to 653 including reusable slots. This run
preceded the reset-only ordering fix. It did not test unlimited accumulation
of collected gear or GPU cost. Reproduce with the deathmatch test executable
and arguments `180000 trace visuals`.

Outstanding checks include Windows HUD and handling under actual play,
longer loot stress and map balance. No multiplayer match, AI medic
behaviour or role selection screen in this pass. The standings layout
shows 16 entries per side. Check Windows with the next grouped playtest.

**C11 · Navigation expansion.** See [public fields](PACKAGES.md#c11-navigation).
Play → Sandbox - Navigation. The third assigned guard now climbs to a
2.52 m platform and returns. The other two exercise a wall and a door.
Preview with P and cycle observers with F4 using default bindings.

- 01–10. Kept the earlier binary for comparison. Profile, patrol and
  scheduler data use the same package compiler for stock and mods.
- 11–30. Layered collision samples feed Recast. The headless package step
  writes compressed spans per mission and profile anchor. The game checks
  ranges and prepares a bounded set of local meshes. Missing areas are
  generated on demand. No whole-world polygon bake or disk reads per tick.
- 31–50. Separate admission limits for cheap requests and expensive searches.
  Pending age and priority survive restore. Compatible same-group orders
  share regional directions in a tick. Regional nodes use the survey road
  index, elevation, midpoint checks and surface costs. Validate every local
  leg, including adjusted intermediate points. Keep the final goal exact.
- 51–70. Page components give approximate room markers and doors supply
  entrances. Optional author centres replace the automatic list. Support
  stacked floors and authored patrol heights. Recheck legs against physical
  changes. Regional edits resample affected soil cells. A changed span can
  still require rebuilding its local mesh.
- 71–90. Spatially index recent intentions. Same-group traffic yields and
  can try a clear sidestep. Expire portal claims. Commands use the normal
  movement and door paths. Expose topology and waiting state to authorised
  JS and keep inspection in local preview.
- 91–100. Extended the optional archive tail, keeping the old layout readable.
  Verified queued and active restoration through 2,200 ticks. Linux checks
  covered combat decisions, authority scripting, changed blockers, queue
  ageing, claim expiry, stairs and underpass, staged cache reuse and the
  release survey. Pinned GNS loopback passed with a navigation-enabled
  add-on, two clients, reconnect, handover and campaign restart.

**Measurements.** GCC -O1, Linux. Pass a Mods directory containing the
compiled Bothnia package to the navigation test. The old probe only
requested a regional direction. The extended test also walks 2 km using
World::tick. It finishes within 0.4 m with two repairs and two local
builds. The first regional search expanded 83 foot and 310 wheeled nodes
against 200 and 311 on the prior binary. The weighted estimate can trade
route cost for speed. In two final walks p95 navigation time was 32–42 µs.
The worst single update took 20.8–25.8 ms building a local mesh.

A sequential comparison during loopback used the same expanded Sandbox.
Wall detours in µs p50/p95/p99, 100 calls per case

| Case | Earlier | C11 |
|---|---|---|
| Cold | 2446/2504/2614 | 2230/3141/3906 |
| Cached | 38/45/59 | 37/54/116 |

Cold and cached tails increased in this run. Host timing varied between
runs. The complete test process peaked at 112,992 KiB versus 61,020 KiB
for the earlier, smaller test. The additional roster, synthetic workload
and survey walk prevent attributing this difference to navigation alone.

Synthetic simultaneous three-metre orders, 180 ticks, stationary inputs.
Includes admission, local steering and clearance. Excludes actor physics,
rendering, decisions, perception and combat. Times in ms.

| Agents | Tick p50 | Tick p95 | Tick p99 | First leg wait p95 |
|---:|---:|---:|---:|---:|
| 30 | .004 | .048 | .058 | 20 |
| 100 | .021 | .130 | .258 | 40 |
| 200 | .086 | .264 | .405 | 80 |
| 500 | .207 | .439 | 2.352 | 200 |
| 1000 | .511 | 1.508 | 3.077 | 400 |

The 100 and 200 agent p95 targets passed for this workload only. The
initial 8-request limit gave a 1,190 ms p95 wait at 1,000. Sandbox now
admits 24 initial checks and two separate searches per tick. Urgent
latency under sustained contention still needs measurement.

**Remaining qualification.** Admission bounds request counts. Individual
searches and cold polygon builds can still occupy an authority tick.
There is no background disk streamer. Cache keys invalidate at package
granularity. The spatial test uses synthetic orders, not 1,000 simulated
soldiers. The existing roster limit remains 256. Validate congested
two-way doorways, weather and destruction under load, sustained memory,
allocation counts and Windows frame tails before closing performance.
Vehicle navigation remains cost and clearance only.

**C11 · Walking pose follow-up.** See [movement profiles](PACKAGES.md#c07-movement-and-handling).
The stance used to centre the boots 28 cm ahead of the hips and pull each
thigh towards its boot. Both feet now constrain a common pelvis in upright
walking. Chest rotation, shoulder placement, the carbine stock pivot and
finger chains share the public rig and weapon data. Looping mission patrols
use low ready when enabled. Investigation and engagement can raise the rifle.
The manual readiness binding is unchanged.

Checked the gait and readiness paths through world, player_pose, rifle,
mission orders, AI execution, skinning and the existing two-link solver.
The [two-bone IK reference](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-two-bone-ik-in-unreal-engine)
supports retaining end targets and explicit bend directions. Reused the
existing solver. Grip matrices are prepared from the authored bind pivots.

Linux content, navigation, combat decisions, participant and range tests
passed during the change. The final content test measured less than 0.001 mm
of peak hip separation and planted-boot movement per tick over 170 steady
flat walking ticks. Captured 41 frames of Sandbox - Navigation in software
OpenGL at 25 fps. Check native Windows Vulkan, slopes and grip fit on other
weapons in the next grouped run. Finger curling assumes the documented bind
axes. Individual fingers have no contact simulation. Running, climbing and
crouching still need their own visual passes.

GCC -O1 character_cost with 100 armed walkers at 1.65 m/s, 61 blocks of 100
samples, one sequential comparison on this host, µs per update.

| Skin schedule | Previous median / p95 / p99 | Updated median / p95 / p99 |
|---|---:|---:|
| Every tick | 220 / 340 / 576 | 248 / 381 / 538 |
| 15 Hz | 186 / 248 / 297 | 179 / 290 / 398 |

Uploads stayed at 325632 and 48844 bytes per update respectively. The
extra pose work raised the full-rate median and reduced-rate tail times
varied. Recheck at scale before drawing whole-frame conclusions.

**C11 · Navigation, first playable pass.** [Creator guide](PACKAGES.md#c11-navigation).
Play → Sandbox - Navigation, or highlight it and press P then F4.

Windows build fix. The Windows SDK macro removed the local identifier
`near` in steering.hpp. Renamed it to `closestPoint`. The navigation test
compiled with GCC and `-Dnear=` and passed on core.island and the compiled
bothnia.explore survey. Native MSVC verification remains pending.

- 01–20. Checked the authority, perception and control paths. Recast and
  Detour 1.6.0 passed 804 upstream assertions in 43 cases. The pinned source
  and licence ship in third_party. Public profiles compile with package
  definitions. Local tiles currently bake on demand in the simulation.
- 21–40. Coarse bounded regional search selects the next direction. Try
  direct movement first, otherwise build a local heightfield from physical
  terrain and obstacles. Detour produces corners. Recheck each leg against
  actual clearance. Reject partial paths. Fixed tiles track nearby blockers.
  Dynamic terrain resamples before mesh reuse.
- 41–60. Foot controls turn, walk, yield, operate hinged doors, retry and
  time out. Changed obstacles can invalidate the current leg. Normal
  character collision and movement limits still apply.
- 61–80. Test nearby geometric cover and optional author points against an
  observed threat. Group members share short reservations. Vehicle profiles
  provide cost and clearance foundations only.
- 81–95. Investigation, protection and script routes use shared controls.
  Save route progress and claims. Rebuild derived meshes. Script queries
  require permission. Only local preview shows the diagnostic overlay.
- 96–100. Linux GCC tests passed for content, perception, decisions, range
  and navigation. The navigation test checks a locked portal, two patrols,
  an actual door opening, cover selection, script replan and matching routes
  through tick 2200 after a tick 150 checkpoint. The release survey compiled
  with tools/terrain/build_world.py. Passing its package parent to the
  navigation test exercised bothnia.explore over 2 km. The foot profile
  expanded 200 regional nodes and the wheel profile 311.

On this Linux host 100 Sandbox wall detours per case took 1204/1505/1714 µs
cold and 17/18/34 µs cached at p50/p95/p99 with GCC -O1. This is one static
query. Whole-frame and loaded server performance remain unmeasured.

**Original first-pass gaps, superseded by the update above.** Offline tile compilation and streaming, bounded
scheduling for concurrent searches, finer dynamic invalidation and road-aware
regional routing remain. Verify multi-floor interiors, stairs, changing
conditions, crowded crossings and full long-distance traversal. Current
tiles have a single support height per cell. Cover checks a physical screen
and a direct approach. Yielding uses group priority. Check Windows packaging,
multiplayer, long-session memory and frame tails in the next grouped run.

**C10 · Individual decisions.** [Creator guide](PACKAGES.md#c10-individual-combat-decisions).
Play → Sandbox - Combat, or highlight it and press P then F4 for inspection.
Training rounds restart together three seconds after incapacitation. Existing
missions keep their former controllers until they select provider.decisions.

- 01–20. Reviewed C09 estimates, authority input arbitration, script routes,
  roster identity and weapon state. Compiled profiles and assignments through
  the package loader. Private choices live alongside individual knowledge.
- 21–40. New evidence and changed recognition wake decisions. Stagger scheduled
  reviews and preserve eligible work with a switch margin. Route controls resume
  when interruptions end. Never replace human commands. Available modes are
  directed, strict, scripted, autonomous and passive.
- 41–60. Gate trigger requests on permission and recent visual identification.
  Rank contact estimates, wait for reactions, steer normal view controls and
  check remaining obstruction before requesting fire. An initial experiment
  fired zero shots because reviews came after evidence expiry. Review confirmed
  contacts within their freshness window. Compare sighting timestamps when
  testing reacquisition. The same fixture now produced three and two shots.
- 61–80. Use real ammunition, reload actions and physical limitations. Respond
  to danger cues with decaying stress. Support bounded investigation, crouching,
  short protection requests and movement blockage reporting.
- 81–95. Authority scripts can query decisions, adjust scores, request tasks,
  pause, resume, cancel or select profiles. Private state has an optional
  archive tail. Inspect one actor locally using the existing perception bind.
- 96–100. GCC Linux checks passed for decisions, perception, participants,
  package content, peer disclosure and range. tests/decisions.cpp includes
  a community override, human takeover, JS, checkpoint comparison, empty
  reload, live shots and replay through a training restart. Windows network
  client translation unit cross-compiled with Zig without Vulkan. Existing
  Placement role warning remains. Native Windows and live LAN remain unverified.

Decision microbenchmark on AMD EPYC 9V74, GCC C++20 -O1. Eight synthetic
visual contacts per observer, staggered combat reviews, 100 warmup then
500 measured ticks. These figures cover the choice loop only. They exclude
world queries, extraction, C09, execution, ballistics, scripts and rendering.

| Observers | Reviews | Median µs/tick | P95 | P99 |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 5,000 | 1.082 | 1.412 | 1.943 |
| 200 | 10,000 | 2.324 | 2.514 | 2.975 |
| 500 | 25,000 | 5.758 | 6.099 | 19.138 |
| 1,000 | 50,000 | 11.867 | 17.887 | 98.107 |

The existing 256-member package limit still applies. Larger tests exercise
isolated choices only. Do not infer full battle cost. Batch Windows, live LAN,
long-duration memory and real scenario measurements with the next hardware run.
The C09 Meridia travel regression remains open. Return fire uses a passing
round cue and does not identify the attacker. Autonomous and directed use
the same local scoring when no route is present. Full task queues, alternative
route planning, long-distance cover search, squad plans and independently
timed per-character respawns remain outside this training implementation.

**C09 · Perception.** [Configuration, API and local preview](PACKAGES.md#c09-perception).
The shared authority samples poses and gameplay events after motion and impacts.
The new records feed estimates to scripts. Existing patrol and guard behaviour
is unchanged. The next decision layer still needs to consume this knowledge.

- 01–25. Reviewed roster, controls, query, event, mission, archive and
  disclosure paths. Resolved the six records through the public catalog.
  Reuse a sorted cell list and stagger observers by simulation tick.
- 26–45. Reject out-of-cone candidates before limited visibility checks.
  Prioritise the closest candidates and rotate the remainder. Sample chest
  and head, then limbs if both are covered. Use current collision, smoke,
  foliage attenuation, weather, sunlight, moon, posture and equipment.
- 46–60. Authority events feed cue-specific searches for shots, steps,
  reloads, impacts, engines, doors, passing rounds, blasts and speech.
  Hearing uses distance, attenuation, mask and stable positional error.
- 61–80. Four recognition levels, bounded personal memory, estimate ageing,
  delayed group reports with delivery rechecks, health and crew viewpoints.
- 81–95. Authority JS reads stimuli and contacts and selects compiled profiles.
  Optional checkpoint tail preserves previous reads. No private replication.
  Local preview uses the shared action registry and meter canvas.
- 96–100. Linux GCC C++20 -O1 checks passed for perception, content, range,
  participants and disclosure. tests/perception.cpp covers a separate
  package, the actual Sandbox guard at spawn, physical cover, anonymous
  sound, radio loss, stale positions, JS, inspector and checkpoint replay.
  The broader campaign check still stops at the known Meridia Travel evidence
  assertion documented below. Recheck that separately before campaign signoff.

Diagnostic CPU sample on AMD EPYC 9V74, one isolated run, 100 warmup and 200
measured ticks, stationary 9 m grid in open air. Includes synthetic pose setup,
indexing, scanning, memory and reports. Excludes live body extraction, sound
traffic, rendering, networking and the rest of simulation. Times in ms per tick.

| Observers | Median | P95 | P99 | Deferred candidates/tick |
| ---: | ---: | ---: | ---: | ---: |
| 100 | 0.028 | 0.034 | 0.060 | 34 |
| 200 | 0.115 | 0.137 | 0.181 | 589 |
| 500 | 0.725 | 0.939 | 1.174 | 10,463 |
| 1,000 | 2.990 | 18.413 | 24.833 | 63,545 |

The designated 9 m contact reached detection on tick 16 for 10, 50, 100,
200, 500 and 1,000 observers. This does not bound delay for distant contacts.
The current package roster limit is 256. Larger runs exercise the kernel only.
Profile dense tails separately. Batch native Windows, live network and
full-scene performance checks with the next hardware run. Stage tables and
script queries support custom responses. General algorithm plug-ins, dedicated
thermal or NV sensors and detailed sound propagation remain open. Foliage is
an approximation based on the loaded forest. No target hardware signoff.

**C08 · Weapons and controls.** [Package and test guide](PACKAGES.md#c08-weapons-and-controls).
The regular Sandbox carries six placeholders in one loadout. Northern Sandbox
retains its wardrobe fixture. Both use the same registry, player commands,
inventory and flight simulation. Rebuild both LAN ends for protocol 16.
The permanent binding rule is in AGENTS.md. The controls editor is a native
Windows dialog. Existing packages retain their authored firing interval and
gravity-only ammunition unless they opt into additional parameters.

Checks covered Linux package validation, controls, cadence, swapping, feed
interruptions, physical prop impacts, save records, range replays, participant
state, GNS loopback and a software OpenGL draw. Windows still needs an interactive
pass on Vulkan including remaps, emergency release, menu focus, inspection and
the six weapon swaps. Check the real client and host together for sustained fire.
Keep open detailed weapon art, separate sound sets, remote accessory lights,
general solid thickness for static triangles and full ballistic calibration.
Single-step continuation resumes on the next tick. Treat the numbers as game
presets. No weapon reliability simulation.

**Owner direction after C06.** Retain the current kit as placeholder art.
Use minimal geometry for functional work and leave final models to artists.

**C07 · Movement, animation and handling.** Owner approved balanced movement,
manual readiness with automatic obstruction and a stabilised view. Use [the
public presets](PACKAGES.md#c07-movement-and-handling). Rebuild both ends
for protocol 15. Start fresh for the new package lock. Stock missions
keep their original character handover permissions.

- 01–10. Reviewed World, Actors, Rifle, inventory, pose, presentation,
  snapshot and campaign consumers. Baseline against 8d8048bc. Reused the
  100 Hz controller and public motion preset. Authored patrols can drive
  along their own endpoints with the same input and physical constraints.
- 11–20. C walks on foot, release to jog, Shift sprints. Tunable vector
  acceleration, braking, air control, reverse, strafe, crouch, gait blend
  and stationary turn. Preserved traversal, injury, loading and soil rules.
- 21–30. The live rig layers stance, actual stride, upper body, free look,
  reach and impairment corrections. Shared stride length, slope contact,
  pelvis adjustment and positional footfalls. View bob and landing dip
  stay out of shot and collision calculations.
- 31–40. B toggles low ready. Aim temporarily raises the weapon. Shared
  raised frame for muzzle clearance and shot direction. Grip, sight,
  stock, bore, ready and attachment offsets come from primary item data.
- 41–50. Remaining-time markers tie hand motion to inventory operations.
  Empty weapons can chamber separately. R resumes after interrupted
  insertion. Retained item reservations and injury restrictions.
- 51–60. Motion and readiness snapshots, optional campaign tail, shared
  OpenGL and Vulkan skin page scheduling, basis reuse and regression tests.
  Linux range, content, public package parity, participant, campaign resume,
  software OpenGL Sandbox draw and GNS loopback passed. Verified reciprocal
  swap with a private test copy allowing handover. No stock permission change.

**Evidence and limits.** Run [character_cost.cpp](../tests/character_cost.cpp)
from the repository root using the content test link inputs and -I.
Use TOP_C06_BASELINE against the previous headers. Linux GCC 14, C++20
-O1, 61 blocks of 100 samples, 15,696 triangles per armed subject. One
fixed position per character, staggered stride phases, full world pose,
kit selection, draw range enumeration and palette preparation. The upload
callback counts bytes. Times are median block means in microseconds.

| Subjects | C06 every tick | C07 every tick | C07 15 Hz skin |
| ---: | ---: | ---: | ---: |
| 1 | 2.89 | 1.67 | 1.52 |
| 10 | 31.59 | 18.26 | 16.34 |
| 50 | 151.61 | 90.29 | 81.62 |
| 100 | 293.93 | 180.82 | 159.57 |
| 200 | 620.93 | 370.56 | 314.29 |

At 200 the respective P95 values were 956, 413, 359 us. P99 (maximum
block here) was noisy at 995, 1167, 808 us and 1732, 553, 625 us on
repeat. No sustained tail conclusion. Repeat full-rate medians 573 and
348 us. At 100 ticks/s the all-distant group requested 76,320 bytes per
tick on average versus 508,800 at full rate. No mixed-page savings assumed.

- The skin schedule holds the most recent palette between samples. It does
  not interpolate every bone, eliminate hidden simulation work or lower
  collision accuracy. Cached pages can retain peak capacity after shrink.
  Verify distant cadence and hand/weapon alignment on Windows Vulkan in
  the next regular batch. Check C and B, sight clearance at a corner,
  low reload, stairs, reverse walking and wounded support.
- Live layers use the existing procedural solver. Standing preview clips
  remain separate. There is no general runtime clip graph or per-weapon
  script language. Contact uses stride phase and sampled soles, so turning
  on broken terrain still needs visual review. Placeholder meshes retain
  their original dimensions when a mod changes a functional anchor.
- No Windows GPU timing, full battle, long-session memory, driver waits
  or system-wide FPS result from this CPU microbenchmark.

**C06 · Northern infantry.** The owner approved the six recommendations
and B/B/C. See the [authoring notes](../assets/maps/sandbox/Equipment.md).
Koivu and Sandbox - Northern infantry use the public fit and wearable
records. Existing Sandbox remains the legacy baseline. Start a fresh mission
on the new content lock. No in-place migration of older saves.

- 01–15. Recorded the existing woodland counts. Added four inventory
  sockets, checked material references, shared pose and garment joint remap.
- 16–30. Four faces and four scalp choices, optional moustache, covered
  substitutes, independent slots, per-owner cached selection and shared
  geometry. The real inventory is the authority, including after handover.
- 31–45. Northern kit, two fitted masks, local and remote drawing, shadows,
  inventory pose and loose geometry. The static example shows initial issue.
  Individual pouch contents and every slung configuration are not modelled.
  The loose mesh uses a tint. Optional rigid items can provide separate art.
- 46–50. Close to distant counts for the dressed Sandbox subject with
  moustache are 15,696 / 7,864 / 3,472 / 2,390 / 1,205 and 1,205 shadow.
  Existing woodland is 9,806 / 5,428 / 4,188 / 4,176. The new full outfit
  uses four contiguous colour ranges versus one. The benchmark below is a
  Linux O2 CPU microbenchmark only. It warms shared bindings and runs 21
  blocks of 100 pose and section updates per count, changing all heads.
  No animation throttling or GPU timing. Existing asset loading still
  prepares all registered models. Profile texture residency before expanding.
- 51–60. Package tests include an independent garment from another model,
  a missing-section rejection, equip, removal, ground retrieval, mask
  concealment, save round trip and LOD budgets. Creator, range, content
  parity, LAN rebase, reconnect and handover passed. Koivu restored a worn
  mask in a separate campaign check. Captures used Linux Mesa OpenGL.
  Check real Windows Vulkan, movement, grip fit and clipping during the
  next scheduled hardware review. The broader campaign suite stopped at
  Travel evidence on Meridia after 14 ticks at z -165.996. The previous
  asset manifest with the same executable also stopped there. Investigate
  the vehicle and soil fixture separately. Leave hardware sign-off open.

| Characters | Woodland µs | Northern µs | Joint bytes in both |
|---:|---:|---:|---:|
| 1 | 0.23 | 0.26 | 2,544 |
| 10 | 2.47 | 2.69 | 40,704 |
| 50 | 13.24 | 13.80 | 162,816 |
| 100 | 26.86 | 28.24 | 325,632 |
| 200 | 54.85 | 56.97 | 508,800 |


**C05 · appearance review.** [Sandbox mod v2](../assets/studies/head_study/README.md)
adds three faces with different hair and two fitted balaclavas. Select
Sandbox - Faces and headwear. Each preset selects one complete head through
head_style. No independent hair swapping, equip action or playable override.
Linux checks covered both missions, visual and headless loading, PNG decode,
dressed draw ranges and animated 53-joint palettes. Four uncovered subjects
draw 11,152 triangles each and two masked subjects draw 10,842 each.
The single-subject Linux debug smoke test median increased from 231 to
349 ms across seven warm runs each. It loads both modes and decodes every
image, including unused variants. This is a load cost, not frame timing.
Review Windows lighting and fit before adopting the set for live characters.

**C05 · unmasked head review.** The owner prioritised one male head
before the rest of C04. [Optional Sandbox mod](../assets/studies/head_study/README.md)
uses the public model, character, material and standing clip contracts.
Six Blender views use the exported mesh. Linux headless and visual mod
loading, colour and roughness PNG decode, indexed mesh packing and
time-varying 53-joint clip sampling passed. The head including eyes uses
4,932 triangles out of 11,152 in fitted clothing. No in-game screenshot,
Windows GPU measurement, facial animation or live body substitution.
The owner approved the first likeness for the appearance review.

**C04 · reference comparison.** The owner accepted the first proportions
and approved trying a CC0 base. See [optional Sandbox study](../assets/studies/body_study/README.md)
for provenance and setup. Both previews load via the mod catalogue. Linux
headless and visual package checks, indexed mesh packing and standing
clip sampling passed. The fitted candidate has 6,924 visible triangles
versus 5,616 at full detail with equipment hidden. Both use 53 joints.
Review the Blender comparison before replacing the playable body or
continuing stages 31–60. Check live deformation and cost then.

**C04 · stages 1–30.** See [body proportions](PACKAGES.md#body-proportions-c04-stage-30).
The Blender review shows the shipped woodland GLB in its bind pose. In
Sandbox remove the uniform and carrier to see the fitted clothing on the
local body. The standing sample remains equipped.

- The shared two-link solver supports unequal segments and legacy profiles.
  The live pose, fracture and collapse paths use the same measurements.
  The base clothing was rebuilt and stray carrier straps moved off the body.
- Linux C++20 model and package tests, headless mod overrides, bind-joint
  measurements, live limb checks, Creator export and range regressions
  passed. A first run with a stale mission-script object crashed in replay.
  Rebuilding the object from matching sources and using the normal O2
  build passed. No Windows or GPU frame-time measurement this checkpoint.
- Same package test before and after, equipped triangles 9,806 / 5,406 /
  4,126 to 9,806 / 5,428 / 4,188 / 4,176. Check distant detail cost in
  stages 51–55. Source GLB grew from 777,792 to 812,072 bytes.
- The next pass should refine joint weighting, spine and shoulder movement,
  then integrate profile height, collision, camera, hit regions and equipment.
  Character selection remains session-wide and height fields are currently
  descriptive. Avoid treating the bind-pose review as gameplay validation.

**C03 · stages 41–80.** Play → Sandbox. The stationary reference at
the origin plays rest and observe. Look down, move, crouch, go prone and
reload to inspect the live body. F2 inspects the reference. No extra
actors or test controls ship in the mission. See [character authoring](PACKAGES.md#live-character-art).

- 41–55. Shared woodland GLB, named material partitions, two covered head
  variants and live build scale. Distance-based stride and blended clearance
  feed directional movement and stance transitions.
- 56–70. Heel and toe terrain samples tilt the boots. The common solved
  joints supply grips, local body, injury, casualty and seat frames. The
  local colour pass hides head gear and retains close handling gloves.
  Existing rigid item attachments, treatment meshes and model-free
  fallback remain. Check extreme crossings, seat and casualty clipping in
  play. Live movement is procedural. Independent finger and facial animation
  and a library of authored motion clips remain outside this pass.
- 71–75. Creator bind skeleton and playable export. Equipped geometry
  9,806 / 5,406 / 4,126 triangles before separate weapons. Joint data is
  53 × 48 bytes per actor before page padding. Changed pages upload up to
  64 poses, stationary repeats skip palette uploads. Vulkan instances
  consecutive compatible rows and reuses bindings across outfit changes.
  Multi-texture mods can still consume the existing descriptor budget.
- 76–80. Linux model, package, archive, Creator and OpenGL checks.
  Vulkan llvmpipe staged views and 132/264 bodies with a Creator-exported
  package. The initial Vulkan crowd exhausted descriptor slots. The same
  scenes rendered after batching. These are rendering fixtures without
  AI load. GPU cost and Windows gameplay remain for the next scheduled
  hardware review. No target FPS claim.

**C02 model import.** See [public model authoring](PACKAGES.md#models)
and [measurement and limits](results/c02.md). The single build includes cgltf
and meshoptimizer. Sandbox now uses 216 static triangles plus 12 indexed
triangles for the metre cube. The solid fixture still works without visuals.
Check the portable Windows build and WIC path at the next owner test.
C03 adds preview playback and GPU skinning. Converting the legacy
vehicle and equipment render paths to indexed draws remain outstanding.

**C01 Sandbox.** Play → Sandbox loads sandbox.test. The portable build copies
manifest-only packages from docs/authoring alongside baked survey packages.
Meridia remains the benchmark and Winter Convoy remains the live background.
The flat world uses two triangles per slab with local 2 m cells only on the
bank. Geometry, sight queries and support share the same surface diagonal.
The grid uses filtered world coordinates with no line meshes. The authored
floor and fixtures total 228 static triangles. See docs/PACKAGES.md for
overrides. No character replacement
or combat mission in C01.

C01 checks passed for distribution, mod overrides, headless geometry, movement,
collision and offscreen Vulkan. At 960×540 on llvmpipe the five redraws from
spawn measured 30–35 ms including readback. Windows hardware is unmeasured.
GR05 resolved the earlier "Trail lost on mesh" check by testing actual
wear independently of the regional material ID. The next failure in
tests/ground.cpp is the separate LAN baseline issue in TODO.

**Lunar lighting.** Both renderers and live missions use the same lunar
sample. The mission calendar and coordinates drive direction and phase.
Weather attenuates the light. See docs/MENU_SCENES.md for package fields.
The sun still follows the established seasonal gameplay schedule. Calendar-free
environments have no moon and lose the former blue night floor. Check old night
missions for deliberate light sources. Lunar shading uses the near cascade
only. While a dominant flare owns the maps it replaces direct lunar lighting
and the sky keeps its lunar contribution.

Linux llvmpipe, staged Meridia Winter Convoy, 480×270, frame four before the
flare. Prior unshadowed night at 55911cd used 167,157 triangles and 151 calls.
The initial two-cascade version used 463,539 and 409. Near-only uses 280,929
and 227. Flare-lit work at 2.49 s stayed at 509,554 and 446. No Windows
frame-rate qualification yet. With the final software renderer, frames 2–17
before the flare took median 80.5 ms (maximum 165.7) with the moon below
the horizon and 138.8 ms (maximum 183.0) under the partial moon. This short
CPU render measures the added work, not target GPU timing.
Controlled road probes measured red 0 in
darkness and 171 with headlights in both renderers.

**Winter Convoy rear view.** The default 13-second Meridia loop now runs two
BTR-80s under forward drive with no infantry. The background script selects
each vehicle by placement index. Four off-screen bursts use the shared
projectile system and a synthesised spatial machine-gun report. The live
convoy test checks 28 rounds, movement, audio and reset. A separate fixture
keeps the AI crew and braking checks. Verify the mix on Windows speakers.

**Winter Convoy default.** The package supplies assets/default-background.txt.
Home reports loading and disabled playback. The Windows shell reports the
failed step and original error once per attempt, then leaves the menu usable.
Check a native run with missing content and a retry. The owner now reports
that the game runs. The earlier still-only cause remains unconfirmed.

**Live mission startup.** The loader creates QuickJS on one thread and
the menu continues it on another. Refresh the stack top at dispatch as
required by the pinned QuickJS header. The 256 KiB limit is unchanged.
On Linux the cross-thread timer probe reproduced a stack overflow before
the fix and passed 20 consecutive runs afterwards. Content parity checks
both handover directions. Both backgrounds passed offscreen Vulkan checks
with a 1 MiB stack limit, including the convoy wrap. Confirm native Windows
startup separately. The reported process exit has no Windows crash trace yet.

**Live menu missions (original baseline).** The local host now runs the ordinary RangeState and
QuickJS mission at 100 Hz. The default render rate is 60 FPS. Saved settings
win. The Bothnia package supplies Winter Convoy alongside Winter Ambush.
Build the game normally to include the baked Meridia survey. Choose Winter
Convoy in Settings. See [creator notes](MENU_SCENES.md) for the script API.
No background networking, campaign, recording or replay cache.

**Coverage of the agreed 46 steps.** 1–5 cover baseline, permissions and
lifetime. 6–12 cover map loading, camera and streaming. 13–19 cover fleet,
crew and rendering. 20–27 cover infantry orders, drivers, braking and
spacing. 28–33 cover damage, flight, lights, atmosphere and audio. 34–39
cover live timing, pause, wrap, cancellation and handover. 40–46 cover the
packaged example, diagnostics, parity, performance and platform checks.
Windows hardware qualification remains open. Shared route orders follow
authored waypoints. No automatic detour planner or tactical combat AI.
The lead vehicle supplies the ambient engine bed and authored tail markers.
The fallback still is inherited from Winter Ambush. Use per-package preview
art to customise it.

**Local checks.** Baseline 5dac7e6a, Linux EPYC 9V74 shared host, GCC -O1.
Three runs of tests/live_convoy.cpp on staged Meridia advanced 2,100 ticks
in 4.288, 4.305 and 4.970 seconds. Median run averaged 2.05 ms per tick.
Peak process RSS 75.9 MiB for this simulation check, excluding the GPU.
Eleven live impacts. The lead moved from Z −171 to roughly −160 then
withdrew to −177. Checked seat occupancy, driver input priority, obstacle
braking, patrol movement and loop reset. Package parity, creator and archive
checks passed. Windows menu object cross-compiled with the existing Zig
charconv declaration workaround. Native MSVC, Windows frame pacing,
audio, long-running memory, pause and return from Play still need verification.

Offscreen Vulkan on Mesa llvmpipe at 640×360 passed Winter Ambush
cancellation, drive, flare, audio, motion, hover and repeat-image checks.
The seven moving opening frames had median waited times of 208.10 ms
before at 30 Hz simulation sampling and 208.22 ms live at 60 Hz sampling.
Both submitted 436,934 triangles and 28 calls. This short software sample
cannot establish an FPS gain or a hardware frame rate. The convoy at
10 seconds submitted 832,446 triangles and 472 calls including night shadows.
Check GPU cost under the flare on Windows in the next hardware batch.

**Windows menu.** The former fixed canvas is removed. All shell pages share the main menu layout. Play and Content keep a paused background. Check LAN address entry, campaign slots, scrolling through enabled and disabled packages, loading cancellation and return from play on Windows. Selection requests a label update directly while Vulkan is visible. During loading and still playback a single buffered copy presents the picture and controls. Check rapid mouse and keyboard selection with Live scene on and off, including Motion off. Native Windows confirmation pending.

**Background missions.** Winter Ambush uses the mission compiler, track world,
QuickJS mission callbacks, vehicle physics and projectile queries. See
[authoring and checks](MENU_SCENES.md) for the supported subset and migration.
Rebuild the player, server and shaders together. Check the track under the
headlamps and flare, menu loading and return from Play on Windows.

**Winter Ambush.** [Playback, mod authoring and cost](MENU_SCENES.md). Build normally to ship the new shader layout, scene, audio bindings and matching 1080p still together. The core scene ID is unchanged. The preparation worker records a 16 s drive on the rendered track using gameplay physics. The 20 s loop replays it with the solver released. Check the forward pass from behind the viewer, the stop under fire and the reverse past the viewer when changing the vehicle or physics. Re-export the still if the shot moves. Next Windows check should compare idle playback, moving vehicle and flare time separately and check focus, audio and the transition to Play.

**Raycast vehicles.** [Measurements, contact changes and remaining costs](results/vehicle-rays.md). Rebuild both LAN endpoints together. The fingerprint changed and the native builds now use unpatched Jolt. The first rebuild recompiles it. During the next Windows batch check the muddy launch, braking, wheel lift over short steps, stationary fleets and frame times with fixed graphics. Keep the previous build and a pre-change save for rollback.

**Vehicle and scenery work.** [Replay and limits](results/vehicle-sampling.md). Rebuild both endpoints normally. Existing packages and saves work unchanged. Check entry, idle and sustained driving frame times in the scheduled Windows batch, with one vehicle and the full Meridia scene. Compare collision preparation against total simulation, GPU and present waits. Track resident memory on long drives because edited collision fields retain exact borders until eviction.

**E05 and E06.** [Implementation, measurements and open checks](results/atmosphere.md). Rebuild shaders and both LAN endpoints for protocol 14. The optional NightSignals template exercises the same air sources available to community packages. Check graphics on Windows at the next combined Meridia run. Keep the earlier records below as historical results.

**Vehicle presentation V06–V10.** [Reference comparisons and limitations](results/vehicle-v10.md). Rebuild shaders and client with the current effects changes. Frames.csv now includes shadow_layers and rigid_upload_bytes. Compare a fixed view before entry, stationary driver, first drive and repeat on the next Windows run. Keep camera, optics and quality fixed within each comparison. Check GPU timings by gpuFrame. Vehicle presentation adds no LAN or save fields.

**Reverse to forward.** [Reproduction and checks](results/vehicle-direction.md). Rebuild the client and server together. The direction selector and actual gear can differ while coasting. Forward input brakes out of reverse without a second hold. No package, save or protocol changes. Check pedal feel and slopes in the next Windows batch.

**E03 and E04.** [Materials, checks and limits](results/material-impacts.md). Rebuild the shaders and both LAN endpoints together for protocol 13. On the next Meridia batch check oblique marks, detached panels, close fragments and overlapping sprays under magnification.

**Vehicle activation V01–V05.** [Measurements and limits](results/vehicle-v05.md). Rebuild client and server with the same bundled Jolt changes. The first build recompiles the library. No additional save, package or LAN version change. Keep the single-vehicle repro separate from the normal two-vehicle Meridia scene. Check entry, idle, driving and braking tails in the next Windows batch. Native frame rate and the large fleet target remain open.

**E01 and E02.** [Effects, tests and remaining work](results/effects.md). Rebuild shaders, client and server together for LAN 13. Use the optional NightSignals template with the packaged Meridia map. Leave normal missions unchanged. Check glow, spark density, wet reflections, tracer visibility and PiP on Windows with the next scheduled batch. Profile hardware cost before qualifying the targets.

**Terrain deformation seams.** [Reproduction and evidence](results/terrain-seams.md). Mixed 10 cm live and 25 cm authored road edges now agree, including the optional 12.5 cm near-road grid. Shared renderer format, package data, collision, save and network contracts are unchanged. Rebuild the client; retain existing campaign saves. Inspect walking and driving over the winter road and page boundaries in the next Windows check. Native Vulkan qualification remains open.

**GPU transfers.** [Measurements and limits](results/gpu-transfers.md). Rebuild all shaders with the client, including the packaged crown compute shader. The next scheduled Windows ZIP should include the new upload, page-hit and fence columns. Compare first and repeated crossings, PiP transitions and moving tyre edits. Keep diagnosis separate from total PCIe traffic.

**Terrain lighting.** [Reference tests and remaining checks](results/terrain-lighting.md). Rebuild the shaders and client together. Check beams across wet and snowy tracks, moving page boundaries and the magnified view in the next Windows batch.

**M08 vehicle service.** [Stage 18 checks and limits](results/m08-service.md). Use matching LAN 11 clients and server and a fresh M08.3 campaign. Keep existing saves with the build that wrote them. Meridia now includes a maintenance utility and a workshop area by the spawn. The release scene has one additional vehicle. Record the changed workload for later benchmark comparisons. Native verification stays in the scheduled batch.

**M08 vehicle damage.** [Implementation and limits](results/m08-damage.md). Rebuild server and clients together for LAN 10. Start a fresh M08.2 campaign and keep old slots with their old builds. The shared damage path now covers stock and mod assemblies. Recovery interactions, full aircraft behaviour and native visual checks remain open.

**Feature priority.** The owner paused optimisation. Keep M08 fleet timing open. See the stage 17 results above for local damage and separation. Launcher 37 appends PiP and two drives to [one Meridia ZIP](WINDOWS.md#automatic-benchmark). No new owner test requested. Software Vulkan exercised PiP separately. Linux headless trials use the staged release mission, original boarding inputs and the straight spawn road. The retired fixture steering curve left the road and stopped after 33 m. Retain driving-v1 as a separate series. The headless sequence completed 4,672 frames and 4,064 ticks with 52.43 m stock and 65.08 m assisted progress. Native Windows validation remains pending.

**Meridia only.** Both [Windows runs](results/meridia-windows.md) completed on de6573e. Launcher 36 stages the same release mission for preview and the single benchmark. Keep historical ZIP validation and headless fixture coverage. Packaging, content and staged foliage checks passed on Linux. Native Windows launch remains unverified. The next scheduled run needs one ZIP.

**Windows benchmark checks.** The test following Finland aborted at `loaded>empty` on Linux with the same final pass line as Windows. Compare loads before throttle or on matched unpowered runs. [Results and reproduction](results/vehicle-soil-checks.md). The launcher captures the failing range assertion and location on stderr. Both Windows retests subsequently completed. Game, maps, saves and network versions are unchanged.

**Winter ruts.** Build.bat stages Bothnia 14. Rebuild the game, shaders, map and server together. Use a fresh mission. Keep existing campaigns with the matching previous build. The shader uniform layout changed. See [comparison and pending native checks](results/winter-ruts.md). Include moving low views and repeated PiP on the next scheduled Windows run.

**Wheel-only snow.** Bothnia 13 introduced wheel-only snow. Use matching game, server, shaders and map with a fresh mission. Preserve older campaigns with their original builds. The road-wide treatment below has been superseded. See [checks](results/wheel-snow.md).

**Snow edges.** Bothnia 12 introduced the opt-in side treatment. Rebuild both endpoints and shaders together, then start a new mission. Retain previous campaigns with their original packages and builds. See [snow edge checks](results/snow-edges.md) for the camera loop, authoring controls and pending native checks. Include motion along both shoulders in the next scheduled Windows comparison.

**Wet track blending.** Bothnia 11 introduced the wet track settings. Rebuild the island, shaders, game and server together. Start a fresh mission and retain older campaigns with their matching builds. The new route records, weather profile and reflection uniform require matching consumers. See [track checks](results/track-blending.md) for visual and timing limitations. Keep the menu reference and batch the native comparison with the next scheduled hardware checks.

**Frame pacing and wet terrain.** Bothnia 10 introduced the wet profile. Rebuild shaders, island, client and server together and start a fresh mission. The weather and authored contact data changed. Preserve older saves with their matching build. See [measurements, capture comparison and pending acceptance](results/wet-surfaces.md). Keep the winter menu reference. At the next scheduled Windows benchmark, check frame spikes during streaming and repeated PiP transitions alongside wet tracks in motion.

**Winter optics and forest.** Bothnia 9 introduced the winter forest settings. Rebuild client, shaders, server and island together. Use a new mission for the regenerated alignments and tree positions. Keep old sessions with their original executable and assets. No migration is provided. See [review and outstanding checks](results/optics-and-forest.md). Keep the separate menu pending visual sign-off. Batch the moving-camera and hardware checks with the next scheduled Windows run.

**Meridia winter pass.** Bothnia 8 introduced the winter profile. Rebuild shaders, executables and map together. See [the winter field review](results/winter-island.md) for evidence and pending checks. Use a fresh mission. Keep the reference menu until the owner approves a playable replacement.

**Meridia and the World editor.** Bothnia 7 introduced the public authoring layers. See [the world authoring review](results/world-authoring.md) for the authoring workflow, performance, vehicle regression and pending work. The same compiler builds mod sources. Keep version 6 with its matching build for previous locked sessions. No migration is supplied. Rebuild the engine, shaders and package together. Keep the live menu reference while evaluating the playable track. Check the initial kilometre on foot, in the BTR, through optics and on return. The tile edge contact regression has a repeatable starting route. Investigate sustained reverse separately.

**Terrain and vegetation rendering.** See [the 40-stage review](results/world-rendering.md). Rebuild the player and shaders together. No content, save or network migration. Repeat the scheduled Windows comparison with identical settings and inspect moving treetops, the scope surround, traffic and shadow transitions. Separate shader compilation and streaming from steady rendering. The additional GPU queries run in the benchmark only.

**Regional terrain.** Bothnia package 6 uses the public [habitat settings](PACKAGES.md#regional-vegetation-and-terrain). See [terrain comparisons](results/terrain-detail.md) for test inputs, captures and pending qualification. Rebuild game and server together. Keep older campaign backups separate because older readers reject timestamped marks. Check ground motion, grass transitions and frame times on the next Windows run.

**Tree rendering.** See [forest tests and results](results/forest.md) for the menu and Bothnia comparison. Both backends now share five detail levels and independent sun views. Include movement through close trees, 4× scope changes, shadows and flight in the next scheduled hardware check. No simulation, package schema, campaign or protocol changes.

**Automatic Windows setup.** Build.bat runs tools/setup-windows.ps1 before the internal compiler script. Reuse installed tools, install missing system dependencies and keep standalone vcpkg local when bootstrapped. See [setup](WINDOWS.md). Pending native checks include a clean Windows build, reuse without downloads, existing SDK without VULKAN_SDK and recovery after an interrupted install.

**Windows startup.** Build.bat produces one Vulkan game with networking, Server.exe and a clean ZIP. The menu, loading and gameplay share one window. Keep diagnostic launches under tests. Native MSVC, Vulkan window transitions and two-machine checks remain open. See [Windows checks](WINDOWS.md). Home and Settings now support [live or still backgrounds](MENU_SCENES.md). Play and Content retain the existing browser. Verify native startup, audio, focus, cancellation, device reuse and return from gameplay on Windows. No change to M08 status.

The permanent [simulation rule](../AGENTS.md#permanent-design-rules) applies across systems. Full mechanical simulation is optional. Read the [hybrid follow-up](results/m08-hybrid-followup.md) and [vehicle authoring guide](PACKAGES.md#tracks-and-articulated-ground-vehicles). Keep stock in production. The owner approved conditional promotion once all gates pass. The stress gate remains open. Rebuild all native targets together and keep experimental v1 slots with the v1 binaries. Test v2 in separate slots.

**M08 in development.** All [24 stages](architecture/M08_REVIEW.md) approved. Read [checkpoint evidence](results/m08.md) before continuing. Resolve shared fleet tick misses and remaining A–C checks before progressing to structural damage. Use protocol 9 peers and fresh M08.1 campaign slots. Keep M07 builds, packages and saves together. No Windows benchmark request yet.

Read the [vehicle optimisation results](results/m08-vehicles.md) before resuming stage 16. Keep the serial solver. Large active fleets still miss repeated ticks. Hold stage 17 and the Windows pair.

**M07 in verification.** The owner approved the [campaign plan](architecture/M07_REVIEW.md). See [evidence and rollback](results/m07.md), [creator settings](PACKAGES.md#campaign-slots) and [outstanding work](TODO.md). Use protocol 8 only with the M07 build. Rebuild both native adapters. Keep routine Windows benchmarks after M08.

**M06 in verification.** The owner approved [all six recommendations and fourteen stages](architecture/M06_REVIEW.md). See [spatial measurements and rollback](results/m06.md) and [open checks](TODO.md). Rebuild peers and native adapters together. Protocol 7 and packages are unchanged. Run `python tests/build.py --m06` and `python tests/measure_m06.py`. M05 remains in verification. Batch routine Windows testing after M08.

The owner accepted the [Phase 14 recommendations](architecture/AUDIT.md). Phase 15 records the [final specification](MASTER_DESIGN.md), [eleven delivery milestones](ROADMAP.md) and [planned source layout](architecture/LAYOUT.md). M01 uses the existing runtime and integrates the first two planned files.

**M01 and M02 closed by owner on 26 December 2026.** Both launcher 35 archives passed on `304ac66`. See [measurement](results/m01.md), [memory](results/m02.md) and [outstanding validation and performance work](TODO.md). Protocol 5 was used for those tests. Repeat retention and network checks when changing lifetimes.

**M03 closed by owner on 26 December 2026** after both Windows runs on `f0df56a`. [Remaining work](TODO.md) includes qualification and lifecycle coverage.  The owner approved all six recommendations and three decisions. See the [stage record](results/m03.md) and [Windows instructions](WINDOWS.md#automatic-benchmark). Use `python tests/build.py --m03` for isolation, timers, identity and equivalent publication work. Rebuild both native adapters after header changes. Run the same-build LAN tests separately. Keep the old fixtures and the one-endpoint limit.

**M04 closed by owner on 26 December 2026** after both Windows runs on `d7f1943`. The owner chose A, B, A for disconnects, return from AI control and transfer consent. See [the decisions](architecture/M04_REVIEW.md#approved-gameplay-decisions) and Master §§3 and 10.5. The six recommendations and 20 stages are approved. See [M04 evidence](results/m04.md) and [carry-over](TODO.md). Build every peer and both native adapters from the same revision. Protocol 6 was used for M04. Keep LAN testing private. Use the [Windows benchmark instructions](WINDOWS.md#automatic-benchmark) and [mission fields](PACKAGES.md#trusted-lan-test).

**M05 in verification.** The owner approved the [six recommendations and fourteen stages](architecture/M05_REVIEW.md) with mission-selected visibility, examination and active feeds. See [results and gaps](results/m05.md). Protocol 7 requires rebuilding every participant and server, including native adapters. A folder or script installed on a guest is readable by that guest. Keep tests private. Run the disclosure checks and both LAN variants when changing grants or delivery. Apply the [permanent test schedule](../AGENTS.md#permanent-testing-cadence). Next routine Windows pair after M08, retaining M04 as the baseline.

[Master Design v2 §12](MASTER_DESIGN.md) records the seven creator decisions. Start blank, query maps directly and automatically include and execute editable mission helper source. See [acceptance checks](architecture/CREATOR_REVIEW.md). This is a design update only.

At `2b149f72` the rebuilt Linux content regression and existing package parity executable passed. The bundled Creator remains an offline browser page. The proposed integrated editor, generated API guide and multi-client test workflow have not been built or tested.

At `e25414a3`, ordinary exposure uses package and weather inputs. No camera brightness adaptation loop was found in the reviewed path. This was a source and documentation review only.

At `cf110e97` the Linux range regression passed. An isolated SmokeGrid test found that two one-metre-radius particles 200 metres apart produce zero nonempty cells. The study records the reproduction and proposed tests. This remains unfixed. GPU timings and Windows verification remain outstanding.

At `9c7b0d6a` the Linux range regression passed. The previous OpenGL executable rejected a Depot junction. Rebuilding tests/range_gl.cpp against the current source and existing dependencies resolved that mismatch. The full llvmpipe run passed lighting, ground turn, foliage, Koivu camera return, sunset, optics and repeated frames. The Vulkan probe could not initialise a compatible driver. Native Windows, target GPU performance, motion quality and listening tests remain unverified here.

At `eea5a70f` the rebuilt Linux participant test passed. The existing server and guest binaries passed the two-guest loopback and reconnect checks across three fixtures and rejected a mismatched mission. These are trusted LAN tests only. Check the transport version, admission and per-player disclosure before public trials. Cross-play, loss and capacity remain unverified.

At `2525d3ae` the existing Linux package parity and range regressions passed, including waypoint movement and group hold. Source, tests and assets were unchanged from `4482cd4f`. Current steering can skip unavailable characters without a task status. Detours, group completion, AI scale and Windows have not been verified by this review.

At `8c66957a` the existing Linux weather and ground probes against `build/Mods bothnia.explore` and the range regression passed. Source, tests and assets were unchanged from the prior review baseline. These cover existing soil, weather, object and vehicle behaviour. Sectional destruction, building collapse, Windows and minimum hardware remain unverified.

At `4482cd4f` the Linux package parity and mobility tests were rebuilt with the existing QuickJS and Jolt dependencies. Package parity passed for crew, drive, fuel and thermal state. Island mode 0 reached z=456.049 after 10,692 ticks without bogging. This check covers one route. Deep bogs, extended fleets, flight, Windows and minimum hardware remain unverified by this review.

At `078cfda3` the Linux range regression executable rebuilt from tests/range.cpp with the existing QuickJS and Jolt dependencies passed, including inventory, self-care, injury consequences, casualty transport and replay. This covers existing behaviour only. The Phase 6 suggestions, Windows behaviour and complete campaign recovery remain unverified.

At baseline `525e7b5c` the existing Linux weather and ground probes passed for `build/Mods bothnia.explore`. These exercise isolated state, terrain, restore and late join. Campaign recovery, long runs, Windows and minimum hardware remain unverified by this review. Earlier implementation notes and outstanding tests follow.

# Terrain collision performance

[Results and Windows follow-up](results/terrain-collision.md) cover the
shared Soil and Jolt changes, Frames.csv counters and terrain probes.
Depth changes now reach fixed and streamed fields via bounded uploads.
The active map and mod formats, physics frequency and save format are
unchanged. Rebuild clients and hosts together. The 15-second BTR
trajectory still differs from the full-upload baseline. Compare the
same Meridia drive at 1080p on Windows before accepting handling or FPS.

# Meridia · environmental integration

[Phase G results](results/meridia-phase-g.md) and the [100-stage plan](ISLAND-PLAN.md)
describe the current Bothnia 5 package. Run Build.bat and select
Play → Meridia / Free Roam. Start fresh and upgrade all peers. The
island uses its own fitted track and waterways. The old Koivu square
survives only in source fixtures. Review 1080p frame times and fast
flight on Windows before claiming hardware or visual sign-off.
Earlier handovers below describe historical builds.

# Meridia · regional detail

[Phase F](results/meridia-phase-f.md) covers the island streaming work.
Run Build.bat and choose Play → Meridia / Free Roam. The mission
uses [local F2 flight](PACKAGES.md#free-camera). Rebuild all peers together.
The regional survey changes the terrain save format. Keep old saves with
the previous build. The test launcher retains source-only fixtures.
Check hardware frame times, distant foliage transitions and shoreline
detail before signing off visual parity with Koivu.

# Meridia benchmark V1 · 25 December 2026

The owner approved the 20-stage first benchmark island. Use the
[results and limitations](MERIDIA.md), [public map format](PACKAGES.md#populating-a-benchmark-world)
and [Windows instructions](WINDOWS.md#meridia-v1-flight-benchmark).
Keep the test zone and Koivu mission. The latter now includes the rest
of the island. The 24 optimisation stages remain queued. Capture a native
Windows V1 baseline before changing performance behaviour.

# Local preview camera · 25 December 2026

Use Play → highlight Koivu → P → F2, or start the island diagnostic
and press F2. [Controls and scope](PACKAGES.md#free-camera). The Windows
input handler clears held commands on toggle. LocalClient advances the
ordinary simulation with neutral input during flight and substitutes
a detached view only for presentation. Lighting, terrain streaming and
F3 use the existing path. No network messages or package changes.

For Windows verification, fly through the terrain and across the sector
boundary, then return with F2. Check a seated view, Tab and focus changes,
and confirm F2 is inactive in normal play and LAN. Check that P opens
an unscripted preview while F10 remains specific to scripted missions.

# Streaming terrain · 25 December 2026

The [38-stage review](results/streaming.md) records implemented work,
measurements and outstanding checks. The [map format](PACKAGES.md#streaming-worlds)
includes a tested community package example. Start at Koivu through Play.
Map default is 10 km. Rebuild the player and server together. The LAN
compatibility check now includes the selected survey text and the new
stock records. Earlier saves still contain mission variables and objectives.

The old fixed boundary has moved to the survey edge. Keep the original
forestry sector as the detailed control. Most of the island still has
base elevation only. Finish the outstanding streaming checks before
claiming large-world performance or extending the population. Keep
[deferred multiplayer work](TODO.md#deferred-multiplayer-work--resume-after-map-priorities)
parked. The [Koivu terrain and weather plan](KOIVU.md) remains open.

# Priority update · 25 December 2026

Focus next on the map, visuals and performance. The [multiplayer backlog](TODO.md#deferred-multiplayer-work--resume-after-map-priorities)
is deferred. Use the [Koivu sequence](KOIVU.md) and [Meridia survey](results/meridia.md)
to distinguish playable coverage from the planned island. The offline
streaming test passed 256 cell reads and 32,766 edge comparisons. It
traverses two rows and does not exercise a moving gameplay window.

# LAN gameplay and prediction · 25 December 2026

[Package fields and controls](PACKAGES.md#trusted-lan-test) apply equally to
desktop and dedicated hosts. Rebuild both ends. The new protocol checks the
mission, compiled record values and selected script sources. The checksum
does not cover every external asset or establish identity.

1. Participant holds the rifle and projectile pool per claimed roster ID.
   RangeState handles contacts and scores. Incoming rounds ignore their
   shooter and trace the primary player. The authority forwards positional
   shot cues and contact records. The guest does not simulate projectile flight.
2. A synchronous action reuses the existing wearer-based API. During
   this call only, exchange the two root owner labels, primary motion,
   patient and query body. Restore them before sweeping shots or advancing
   another character. Item IDs, magazines and nested storage stay in one
   inventory. No movement or parallel work may run inside that exchange.
   The roster defines relations to the primary character. For a hostile
   viewer invert the two live factions on both sides of the connection.
   The dead and unconscious retain their own access rules.
3. Treat through the existing site, supply and timed-care rules. Rescue
   commands go to RescueStep using authority host IDs. Downed poses,
   medical state and care progress travel with snapshots.
4. Soil dirty rectangles merge across snapshot ticks. Boundary writes
   invalidate adjacent meshes using Soil::write. Late joins fetch current
   sparse tiles two per interval. Scratch tiles do not go into mission saves.
5. Prediction reuses World::tick without stamping footprints. The guest
   keeps up to 100 inputs. Apply the server acknowledgement before replaying
   remaining movement. The camera smooths small errors. Remote bodies and
   vehicles blend towards the latest sample. Keep Jolt on the authority.

Run the two Linux commands below. The networking runner needs the ordinary
build outputs and the development dependencies in the previous entry.

```sh
python tests/build.py --render --vulkan
python tests/build_network.py
```

The participant regression covers ownership, firing, a stale item transfer,
reload, self-care, primary-player hits, contact delivery, rescue role mapping,
soil patches and movement replay. The process test adds 35 ms of transport
delay each way. It exercises both shipped missions and a derived package
using different IDs, including a reconnect. The mismatched mission must
disconnect. A silent peer may occupy a slot for five seconds before timeout.

A Linux diagnostic compared the first slot on the first simulation tick
with the e017134 writer on identical data. Application bytes include
the message prefix. Stock is sent separately on change.

| Mission | Earlier snapshot | Current snapshot | Initial stock |
| --- | ---: | ---: | ---: |
| Test range | 1,180 | 3,304 | 1,884 |
| Koivu | 944 | 2,016 | 1,580 |

At 20 samples per second this implies 66,080 and 40,320 bytes per second
per guest for those sample sizes alone. This excludes other messages,
headers and resends. Measure live traffic before making a capacity claim.

Outstanding checks include native Windows packaging and two machines,
cross-platform play, extended inventory contention and a live casualty
handoff at a moving vehicle. Scale work includes bounded history, interest
filtering, per-client visibility, bandwidth and congestion tests, clock
synchronisation and vehicle prediction. The server currently sends complete
changed inventory revisions and full medical samples. Large missions can
exceed the message budget. All players share one inventory revision, so an
unrelated change can invalidate an in-progress transaction or treatment.
Full-world persistence remains outside the approved script-save scope.

# Mission progress, preview, orders, LAN and lights · 25 December 2026

See [Packages](PACKAGES.md#progress-and-local-preview) for fields, shortcuts,
guest capabilities and outstanding replication work. Keep the five stages
in that order. The owner limited persistence to explicit variables and
objectives. Full checkpoints and live multiplayer editing are out of scope.

Run `python tests/build.py --render --vulkan` on Linux. Both renderers test
two independently contributing light pairs. Content parity tests restore
an objective with a fresh score, reject a broken preview replacement and
exercise group orders. Export presets with tests/creator.cjs.

Run `python tests/build_network.py` after the ordinary native build. It
uses Git, CMake, OpenSSL development files, Protobuf development files and
protoc. The Linux transport pin is GameNetworkingSockets v1.4.1. Its
upstream quick and netloopback_throughput tests passed before integration.
The game test runs separate processes on loopback and needs UDP 27020 free.
Build.bat provisions vcpkg when needed and uses an isolated install tree.
Check Windows packaging and two-machine play on native hardware.

# Shared vehicles, equipment capabilities and JavaScript missions · 24 December 2026

Use [Packages](PACKAGES.md) and assets/templates/Outpost. The portable
build copies the example to Templates. The default play list stays at two
entries. With mods enabled, both discovery roots feed the same catalog,
dependency checks, definition compiler and mission selection. Scripts are
loaded from declared package resources. A script never opens a module path.

- VehiclePhysics owns a single Jolt PhysicsSystem. The Jolt 5.3.0
  PhysicsSystem and VehicleConstraint APIs permit multiple listeners
  around one update. Independent worlds would duplicate collision terrain
  and prevent chassis contact. CrewStep collects controls before the shared
  solve and attaches all occupants afterwards. The first placement retains
  the legacy truck handle. Additional placements use the same spec compiler.
  Do not persist runtime indices across reordered package definitions.
- InventoryCompiler reuses the definition table, sockets, transfer rules
  and treatment procedures. Optional roles supply old defaults. Medical
  masks, magazine fit and attachment modifiers live on the item definition.
  New simulation functions still require engine support.
- MissionScript embeds [QuickJS-NG v0.19.0](https://github.com/quickjs-ng/quickjs/tree/1be9d97be830a174ac53ff64fa3d819d264c62df).
  The archive contains the upstream headers, four core C translation units
  and MIT licence. The separate libc host module is omitted. Compare
  upstream CMakeLists.txt and quickjs.h when updating. A private VM gives
  each live or replay session separate globals. Rebuilding a session
  recompiles its source. Raw native extensions and downloaded bytecode
  are unnecessary for these callbacks. No browser, JDK or Node installation
  is required. Do not assume that an embedded interpreter provides an OS
  security boundary. Only use trusted packages.

Run tests/build.py with --render --vulkan on Linux. tests/content_parity.cpp
covers collision transfer, two drivers, reset, data-only supplies, a custom
attachment, score changes, script modules, profile exclusions, timers,
invalid imports and runaway callbacks. The Windows player still needs
native MSVC and hands-on testing. Verify both steering positions, the
inventory objective after scoring, and F9 reset. See the newer progress and LAN entry above.

# Authored character rosters · 24 December 2026

Start with core.team and the example in [Packages](PACKAGES.md).
CharacterProfile in src/range/content.hpp resolves each member and the loadout
compiler binds issues to that same ordered list. Actors uses this plan
for identity, movement, poses and patient state. Pose batches exceeding
worker capacity run inline. The legacy fixture stays available to the
standalone simulation tests. The accepted member limit is a validation
bound, with no performance guarantee for large groups.

# Two playable missions and public definitions · 24 December 2026

The base Play list is Test range and Koivu. The test launcher now uses
the same two package missions. Run the new benchmark before comparing
performance. Existing user mods stay on disk. Migrate references to
retired worlds and missions explicitly. No compatibility alias silently
opens a different scene.

See [the ledger](MIGRATION.md) for checks and the remaining fixed roles,
roster, vehicle, UI and scripting boundaries. See [the package guide](PACKAGES.md)
for new fields. Start tracing at src/content/catalog.hpp and
src/range/content.hpp. src/range/structure.hpp feeds geometry to scene.hpp.
The content and parity tests exercise a three-package chain, custom
magazine, data-authored gearbox, order replay and an equivalent Koivu drive.
Creator exports were exercised with Node. Native MSVC, physical GPU
timings and the offline editor's visual layout still need Windows checks.

A player-only mission with a helmet and no default rifle now runs. Next
separate actor identity from patrol, guard and casualty behaviour, then
test multiple actors with the same behaviour. Older entries below
describe prior builds, including scenes no longer offered to players.

# Shared package migration · 24 December 2026

Start with [stage status](MIGRATION.md) and [field examples](PACKAGES.md).
The rules now require every new configurable feature to ship with a public
example and every hand-written source to document callers and dependencies.
Check the Vehicle workshop and Test range at dusk in the native player.
Keep package identity separate from behaviour when replacing the remaining
slot, actor, map and chassis adapters. The portable player still starts
each mission in its own process. See tests/content.cpp for the standalone
namespace test and tests/content_parity.cpp for the repeatable Jolt drive.

# Portable player and component packages · 24 December 2026

Use [the guide](PACKAGES.md) and [stage ledger](CONTENT.md). The permanent
rules are in AGENTS.md. The base game, CLI player, modded sessions and creator
all use assets/package.json. The offline creator embeds the presets at
packaging time. No new runtime library. Keep the test fixtures until the
remaining hard-coded content has been migrated and compared.

Checks include tests/content.cpp, tests/content_parity.cpp, node tests/creator.cjs
and the normal OpenGL and Vulkan suites. Set TOP_COMPARE_CONTENT=1 before
running content_parity for five samples per source with alternating order.
Node can write all sample manifests to an empty directory passed as its
argument. The Win32 menu and native MSVC package still need a real Windows
run. Test Play, Esc, profile switching, exporting and reopening an edited
helmet, a vehicle with no model, cancelling loading and switching back
to Koivu. Check that a second build preserves local mods and settings.

Local verification on Linux used software OpenGL and Vulkan with validation.
Both graphics suites passed before the final wheel definitions and proxy
panel adjustments. Focused tests also produced nonempty proxy seats and
panels, accepted 42 creator exports plus a modified helicopter and matched
the stock and modded Finland vehicle state exactly in five paired runs.
Median time for 1,452 simulated ticks was 1,346 ms for stock and 1,311 ms
for the equivalent mod. Median scene construction was 396 and 412 ms
respectively. The shared environment adds timing noise. These results do
not establish an FPS advantage. The editor test uses a Node DOM stub and
the archive staging test used a stand-in executable.

Outstanding migration includes simultaneous independent item variants,
arbitrary cabin layouts, wearable artwork, broader character and world
definitions, persistent build caching and complete graphics parity tests.
The rotor graph is a bench only. Flight physics needs separate research
and discussion before implementation.

# Shared content requirements · 24 December 2026

[Content](CONTENT.md) records the owner requirement for a shared official
and mod pipeline, data-defined parts, optional models and presets.
The UI, fallback appearance, file syntax and migration remain proposals.
First proof after agreement is an official helmet and a model-free
community variant through the same registry. Documentation only.

# Koivu environment and game startup · 24 December 2026

The [integrated roadmap](KOIVU.md) preserves the original 40 items and
adds 18 stages for the [agreed environment](WEATHER.md). Both are linked
from [TODO](TODO.md). The current discussion is [menus, loading and
creator content](CONTENT.md). Confirm that direction before implementation.
First proposed check is a portable Windows build reaching a working menu
without a developer toolchain. No game behaviour changed in this pass.

# Koivu terrain and weather discussion · 24 December 2026

[Koivu](KOIVU.md) records the approved 40 stages, five decisions and prior
622 m diagnostic. [Weather](WEATHER.md) records new proposals for review.
Both are linked from [TODO](TODO.md). This update is documentation only.
The later approval above supersedes the original draft status. Begin terrain
work with the baseline matrix in stage 01. The existing diagnostic covers
one drive and cannot establish campaign memory requirements.

# Meridia 01 · Koivu · Launcher 32

The owner approved the island and terrain-detail programme. See the
[implementation and outstanding work](results/meridia.md) and
[Windows run](WINDOWS.md#koivu--meridia-island). Run the island from the
project root. Keep Finland 01 separate for historical comparison.

The playable area is the 1,024 m Koivu square. Its 16 cells are generated
off-thread and pinned before scene publication. The survey uses bounded
prefetch in tests. Live travel past the sector boundary needs coordinated
publication of physics, ray queries, saved soil, vegetation and display
data. Do not remove the sector limit until all consumers are ready.

The owner wants the first square kilometre to look good before expanding.
Check prone movement, ground stability, stream banks, tree placement, mud
and the cost of Vulkan near terrain on Windows. No additional dependency.
The OpenGL reference uses full resolution ground. Keep the normal range
and benchmark entry points available.

# Finland 01 · Launcher 31 · 24 December 2026

The owner approved the twenty-stage frame pacing and mobility pass.
Run [the Windows benchmark](WINDOWS.md#automatic-benchmark) and send the
timestamped ZIP. See [measurements and assumptions](results/mobility-pacing.md).
All eight local BTR configurations completed the mixed track. The deep
pit retained the 4×4. More wheel contacts increased measured simulation
cost. Check default driving, display cadence, GPU time and low percentiles
on Windows before treating the performance goals as achieved.

# Windows test results · Launcher 30

The owner approved a single timestamped local ZIP for each completed test.
Send the ZIP printed by the launcher. Benchmark runs include all five
diagnostics, regular runs include four. The launcher checks freshness and
keeps the originals. OpenGL without Python uses Windows PowerShell.
See [Windows instructions](WINDOWS.md#automatic-benchmark).

# Finland 01 · Launcher 30 · 24 December 2026

The approved performance pass keeps the 100 Hz simulation and mud tuning.
See [measurements and rejected experiments](results/finland-performance.md).
Run [the automatic Windows benchmark](WINDOWS.md#automatic-benchmark) on
the 3060 Ti before deciding whether more renderer work or traction changes
are justified. Preserve the benchmark logs before a manual bogging run.
The Linux drive matched Launcher 29 at tick 6,844 with identical saved soil.
Windows GPU timing and the original incident remain open.

# Finland 01 · Launcher 29 · 24 December 2026

The owner approved the 17-stage display, telemetry and BTR pass. Use
`.\tests\Windows-Test.bat finland` after updating the entire checkout.
[Windows steps](WINDOWS.md#display-and-telemetry) cover the physical entry,
controls and two local logs. [Results](results/crew.md) record the baseline,
simulation and presentation checks, asset assumptions and open limits.
The grid truck retains direct seat entry. Both controllers use CrewStep.
No mud retuning. Native Windows review and hardware numbers remain open.

# Finland 01 · Launcher 28 · 24 December 2026

The owner approved the foliage pass with one Norway spruce reviewed first.
Use `.\tests\Windows-Test.bat finland` with the complete [texture set](../assets/README.md#winter-trees).
See [tree checks](WINDOWS.md#checking-the-trees) and [results](results/foliage.md).
The new tree meshes and cutout shadows cost more in software rendering.
Check close foliage, distant transitions, frame times and shadows in motion
on Windows before drawing conclusions about GPU performance. The owner
flagged excessive bogging and the BTR model for separate follow-up.

# Finland 01 · Launcher 27 · 24 December 2026

The owner confirmed Windows Vulkan startup and approved the first winter drive.
Run `.\tests\Windows-Test.bat finland` for the scene. The default grid is unchanged.
See [controls](WINDOWS.md#finland-winter-drive) and [results](results/finland.md).
The Linux drive, crew, replay and rendering checks passed. Native Windows
performance, long-session ground stability and visual quality need owner
verification. Compare the first and last bends, watch the tyre marks after
returning and check the cab, chase view and headlights around sunset.

# Ridge · Launcher 26 · 24 December 2026

Owner confirmed lighting in 25 and chose Vulkan as primary. See the
[Windows prerequisites](WINDOWS.md) and [comparison](results/ridge-vulkan.md).
Check native Windows presentation, resize, optics, inventory, noon and dusk.
Compare the grey markings during slow turns and sidesteps with OpenGL.
Keep Finland on hold until the ground and lighting checks pass.
Hardware performance and device-loss recovery remain open.

# Ridge · Launcher 25 · 24 December 2026

Mesh shading reconstructs position from the active view and forward depth.
Check [the recording comparison and Linux reference](results/ridge-lighting.md#launcher-25)
against the [Windows drill](WINDOWS.md#lighting-and-motion). The simulated
fault matched the recording but the Windows cause is unconfirmed. Look for
the final Lighting comparison row and inspect the door, shadow and ground
in motion. Keep Finland deferred until the owner confirms the Windows view.

# Ridge · Launcher 24 · 24 December 2026

The range now uses a mipmapped survey mask and flat triangle normals.
The old review below is historical. Compare [Linux measurements](results/ridge-lighting.md#launcher-24)
with the [Windows test](WINDOWS.md#lighting-and-motion). Check the log and
actual motion beside the truck. Linux cannot close the Windows report.
Keep Finland deferred until the owner confirms the result.

# Ridge · Rendering review

Follow [Simple is best](../AGENTS.md#simple-is-best). The owner still sees ground movement
and inconsistent lighting beside the truck on Windows with launcher 23.
A stationary nine-angle Linux sweep over clear concrete showed a maximum
red-channel range of 5.90 codes near a grey stripe about 10 m away.
Disabling the stripe reduced it to 1.00. Flattening the concrete texture
or disabling shadow sampling alone left it near 6. The cause of the
Windows lighting discrepancy remains open.

The proposal for discussion is to compare a fixed truck view on both platforms
and test one world-anchored, mipmapped grid material in isolation. Check
the stripe during rotation and the truck in sunlight and shade before
changing exposure or moving on to Finland. No renderer changes in this review.

# Ridge · Lighting and ground · 24 December 2026

Launcher 23 keeps the default grid at noon. See the [Windows daylight and dusk drill](WINDOWS.md#lighting-and-motion)
and [measurements, research and limits](results/ridge-lighting.md).
The Windows GPU report remains open. Review motion, shadow detail and
native performance with the owner before Finland. The winter scene and
BTR-80 remain deferred. No gameplay or terrain simulation change.

# Ridge · Soft ground · 24 December 2026

Launcher 22 includes the [automatic driving course](WINDOWS.md#driving-the-44).
The Windows controls in this drill supersede launcher 21. Read the
[soil measurements and limitations](results/ridge-soil.md) before tuning.
Take the complete checkout including assets/terrain.rgb. Linux Mesa
cannot confirm the original Windows rendering report. Check survey lines,
rotating shadows and cab lighting on the affected GPU. No recovery aid
exists yet. F9 resets both terrain and crew. Research and discuss before
further development.

# Ridge · Grid and utility vehicle · 24 December 2026

Launcher 21 adds the [driving course](WINDOWS.md#driving-the-44).
See [measurements, adapter boundaries and remaining work](results/ridge-vehicle.md).
Check for ground movement and darkness on Windows. The native build and
actual Windows GPU are unverified. One four-seat truck is present on the
grid. Actor orders and player input share control checks and replay.
Current scale measurements use isolated worlds. Research and discuss the
next work before implementation. Assisted walking remains deferred.

# Ridge · Casualty transport · 24 December 2026

Launcher 20 includes the [casualty drill](WINDOWS.md#casualty-transport)
and the [implementation notes](results/ridge-rescue.md). Test the grid on
the affected Windows GPU. The earlier extreme darkness was not reproduced
on Mesa. Check the floor beneath the cases and the projection of the two
characters during a lift. The drill reuses the guard and his equipment.
AI transport is available through orders. Autonomous selection of patients
and evacuation routes remains open.

[Assisted walking](TODO.md#casualty-movement-and-treatment) is deferred.
The owner excluded two-person carrying and stretchers. Research and
discuss the next system before implementation.

# Ridge · Doors and cargo · 24 December 2026

The default grid now has three moving panels and physical cases. Read
[the backend checks and scope](results/ridge-objects.md). Launcher 19
runs the new regressions before opening Ridge. Next is the
[Windows drill](WINDOWS.md#doors-and-cargo). The guard test issues a real
movement order. The scripted patrol does not plan routes through doors.
The focused upright solver is provisional. No third-party build step was added.

# Ridge · Advanced movement · 24 December 2026

Stages 1–6 use a shared **CharacterMotion** controller. See the
[engineering notes](results/ridge-movement.md) and
[Windows playtest](WINDOWS.md#advanced-movement). Check the tap/hold
timing, Ctrl + wheel and the west obstacle lane on hardware. The
patrol remains scripted. The movement order interface accepts a live
handle and input. Casualty transport remains separate.

# Ridge · Physical consequences · 24 December 2026

See [open follow-up tasks](TODO.md) for range tests, incomplete systems
and deferred visuals. No new gameplay work has been selected.

The six approved stages now use **capabilities.hpp** for shared physical
rules. Read [results and scope](results/ridge-capabilities.md) and run the
[Windows drill](WINDOWS.md#physical-consequences). Check ledge support,
one-handed handling, patrol crawl and recovery on hardware. The current
roster is scripted. Future controllers need the same capability checks.
Discuss further scope with the owner first.

# Ridge · Inventory spacing · 24 December 2026

The approved [layout fix](results/ridge-layout.md) expands the sheet
and remaps picking. Check [native Windows layout](WINDOWS.md#inventory-layout)
next. Physical injury consequences are under discussion. The shared
patient still feeds separate player input and roster pose rules.

# Ridge · Inventory self-care · 24 December 2026

The grid now has an F8 injury drill. I opens the equipped model, the
wheel previews treatment and a single click starts it. Drag to rotate.
See [evidence and limitations](results/ridge-self-care.md) and the
[Windows playtest](WINDOWS.md#self-care). Start with **player_health.hpp**,
**simulation.hpp**, **self_view.hpp**, **inventory_menu.hpp** and
**presentation.hpp**. The simulation owns the injury, item and timer.
Incoming projectile paths must specify **RoundSource::incoming**.

Next, verify native Windows mouse behaviour and text at the player's
usual resolution. No hostile firing AI or advanced treatments were added.
Discuss further medical scope before implementation.

# Ridge · World interaction prompts · 24 December 2026

The shared Space prompt now follows posed body sections, the supply case
and dropped gear. See [range evidence](results/ridge-anchors.md) and
[Windows checks](WINDOWS.md#treatment-selection). Start in **session.hpp**
for the combined focus query, **interaction_view.hpp** for marker placement
and **shaders.hpp** for camera projection. The wheel previews use the
same ordered choices as Space. Native Windows input and font rendering
remain unverified. Discuss the next change with the owner first.

# Ridge · Direct care · 24 December 2026

Wheel selection, timed Space actions, right-click cancellation and medical
pouches are connected on the range. See [controls](WINDOWS.md#treatment-selection)
and [design and verification](results/ridge-care.md). Start in
**interaction.hpp**, **care.hpp** and **simulation.hpp**. Keep selection
local and validate requests against the posed body in simulation.

Native Windows input still needs a playtest. Player injuries, self-care,
advanced treatment, visible bleeding and hand animations remain pending.
Discuss the next scope with the owner before implementation.

# Ridge · Medical range pass · 24 December 2026

The patrol and guard now retain wounds, physically collapse, can wake or
die and expose their existing equipment under the approved permissions.
See [implementation, failures and measurements](results/ridge-medical.md)
and [Windows test](WINDOWS.md#injury-and-recovery).

Start with **anatomy.hpp**, **physiology.hpp**, **collapse.hpp** and
**actors.hpp**. The simulation supplies swept contacts and replay verifies
the medical state before reset and at the end. The full Linux suite,
offscreen GL and targeted sanitizers passed. Native Windows is untested.

# Ridge · Interaction and ammunition boxes · 24 December 2026

Space uses the bag prompt, V jumps, I manages inventory and R reloads.
The upper-right panel and repack mode are gone. Targeting an ammunition
row transfers rounds. Targeting storage moves the item. **AmmoStore**
holds the ordered cartridges of boxes and magazines. The simulation
validates both endpoints through timed work and replay. The default case
contains 60 ball rounds and 20 tracers in two boxes.

[Research, tests and timings](results/ridge-ammunition.md) include the
4.3% higher outdoor median. Linux, offscreen GL and targeted sanitizers
passed. [Windows input](WINDOWS.md#interaction-and-ammunition-boxes)
needs testing. The score cap and medical transitions remain separate
decisions. Follow the research and approval process before new work.

# Ridge · Soldier equipment · 23 December 2026

The approved range permissions, equipment and interaction hint are in place.
See [ownership and defaults](RIDGE.md#soldier-equipment),
[checks and costs](results/ridge-soldier-equipment.md) and the
[Windows walkthrough](WINDOWS.md#soldier-equipment-on-the-grid).
The grid casualty starts dead. The two scripted soldiers still recover.
Research and discuss medical state transitions with the owner before
connecting them to access. The score cap remains a separate open decision.
Native Windows input and graphics still need a run.

# Ridge · Equipment components · 23 December 2026

The approved inventory foundation is in place. **equipment.hpp** defines
hosts, item locations, magazines and weapon state. **range_stock.hpp** seeds
the fixture. **inventory.hpp** validates both endpoints and commits transfers.
The rifle, world access, menu, rendering and replay consume instance data.
The [research and tests](results/ridge-components.md) include the measured
outdoor slowdown and lower memory on unchanged-stock replay. Linux regression,
offscreen GL and targeted sanitizer runs passed. Windows remains unverified.

The roster still uses its existing scripted kit. Keep the prior soldier
experiment out of main. Research and discuss how physiology should grant
access to an existing loadout before implementing looting. The separate
posture and score issues remain open. Follow [AGENTS.md](../AGENTS.md)
for each affected system.

# Project review · 23 December 2026

[Research and owner discussion](../AGENTS.md) are required before implementation.
See the [review of bd3c9ad](results/project-review-2026-12-23.md) for regression
results, the prone inventory issue, limits on repeated gear, replay cost and
the proposed ownership model. The local soldier inventory experiment is paused
and excluded from main. Discuss the proposal with the owner before coding.

# Ridge · Crate pockets and equipment presentation · 23 December 2026

**inventory.hpp** and **simulation.hpp** validate access to stored
pockets through their parent crate, including timed fitting changes.
**inventory_menu.hpp** and **inventory_sheet.hpp** share Open and Back
navigation across ground and crate storage. **kit_art.hpp** shades
previews from model depth. The shared meshes, case, range markings
and cloth shading have also changed. See the [open vest](crate-storage.jpg)
and [evidence](results/ridge-crate-storage.md).

Linux automation, EGL and sanitizer checks passed. Warm panel redraws
cost more in the paired runs. The assets are still procedural low-poly
models. Next run the [Windows drill](WINDOWS.md#crate-storage) and
check native text, contrast and pointer input.

## Ridge · Access dropped gear · 23 December 2026

**inventory_menu.hpp** and **inventory_sheet.hpp** open a dropped
uniform, vest or backpack in the left column. **ground_items.hpp**
checks both endpoints and **inventory.hpp** validates access separately
from worn storage. Reloads, repacking and carried weight still exclude
items left on the floor. Garments inside the crate remain closed.

The Linux suite, EGL and sanitizer checks passed. See the [new panel](ground-storage.jpg)
and [measurements](results/ridge-ground-storage.md). Warm redraw and
outdoor tick times rose slightly in the paired runs. Next run the
[Windows ground storage drill](WINDOWS.md#ground-storage) for native
mouse and text verification.

## Ridge · Wearable storage and flat grid · 23 December 2026

**inventory.hpp** binds pocket contents to each wearable. **rifle.hpp**
rejects inaccessible ammunition. **inventory_menu.hpp** and
**inventory_sheet.hpp** handle square, draggable headers. Body, ground
and panel geometry use **gear_models.hpp** and **infantry.hpp**.
**scene.hpp** adds a flat grid as the Windows default, with the old
outdoor range available through `ridge` and the depot through `depot`.

[Linux checks and paired measurements](results/ridge-wearables.md)
passed with a small increase in warm redraw and outdoor tick time.
Next run the [Windows swap drill](WINDOWS.md#grid-and-equipment-swaps)
and check native text and pointer input. Swaps are immediate. Pocket
access requires wearing the garment. Storage and weights are provisional.

## Ridge · Mixed loads and ground equipment · 23 December 2026

**inventory.hpp**, **simulation.hpp**, **ground_items.hpp** and
**rifle.hpp** track ordered ammunition, selected reloads, Shift+R drops,
placement and retrieval. **gear_models.hpp** supplies **kit_art.hpp**
and **loose_view.hpp** with the same geometry. **presentation.hpp**
updates ground models and visible tracer flight independently of frozen
soldiers. See the [capture](ridge-inventory.jpg) and [test evidence,
including higher headless tick time](results/ridge-gear.md).

The Linux suite, EGL and sanitizer checks passed. Next run the
[Windows drill](WINDOWS.md#mixed-loads-and-pickups) with
`.\tests\Windows-Test.bat` and check the native input and display. The
fixture has fixed storage garments, a single compatible ammunition family
and stationary ground items. Ball and tracer share trajectory settings.

## Ridge · Rifle attachments and magazine repacking · 23 December 2026

**inventory.hpp** owns timed fitting changes and repacking. **rifle.hpp**
uses the chamber token and mounted parts. The first-person model, hand
placement, dot, muzzle flash and shot origin follow the rifle state.
**inventory_menu.hpp** and **inventory_sheet.hpp** provide the new
controls. **panel_canvas.hpp** and **kit_art.hpp** draw native text and
original equipment profiles. See [results](results/ridge-fittings.md)
and [capture](ridge-inventory.jpg).

The Linux suite, EGL and sanitizer checks passed. The new panel costs
more to repaint. Windows input and text still need verification. Run
the [attachment and repack drill](WINDOWS.md#attachments-and-repacking)
with `.\tests\Windows-Test.bat`. The range currently has one cartridge type,
one rifle and three compatible mounts. Mixed ammunition, discarding,
magnified rifle optics and general equipment definitions remain open.

## Ridge · Equipment and inventory · 23 December 2026

The range now has a physical crate left of spawn. **inventory.hpp**
replaces the rifle-owned magazine array. RangeState validates transfers
and replay checks the result. The weapon reads reachable ammunition.
The world uses carried mass for jumps. **inventory_menu.hpp** handles
selection and **inventory_sheet.hpp** draws the equipment screen.
See [capture](ridge-inventory.jpg) and [checks](results/ridge-inventory.md).
Linux tests passed. The headless timing sample rose 4.3%.

Next run the [Windows equipment check](WINDOWS.md#equipment-check)
with `.\tests\Windows-Test.bat`. Native input and performance are unverified.
The scope is a single local fixture. Weapon and carrier changes, item
use, armour effects, load noise, repacking, world drops, multiplayer
and persistence remain open. Visual effects work remains deferred.

## Ridge · Individual magazines and chamber · 23 December 2026

Prioritise functional features. The owner disliked the explosion and
deferred visual work. The existing effect stays in place for now.

**magazines.hpp** keeps the four slot counts. **rifle.hpp** owns
the chamber and interrupted transfers. The weapon view, first-person
body and audio follow those transfers. See [Ridge](RIDGE.md) for
controls and limits. Repacking, dropping and mixed ammunition remain
unimplemented. The new state participates in in-memory replay.

The Linux suite including EGL passed. The headless range also passed
address and undefined behaviour sanitizers with leak detection disabled.
Tests cover interruption around both transfers, single chamber discharge,
reset, replay and recovering a partial magazine to fire all 80 rounds.

A temporary isolated rifle test used GCC 14.2 -O2 on the Debian EPYC
9V74 guest. Each run cycled 2,000 fresh rifles with clear muzzles,
four full strings at 12 ticks per shot and three 151-tick reload inputs.
All produced 160,000 shots. Times in order were 27.65 ms (8703baf),
26.44 and 28.61 ms (individual magazines), then 28.92 ms (8703baf).
The timings overlap. This excludes flight, rendering and audio.

Windows remains untested. Run `.\tests\Windows-Test.bat`, fire five rounds,
press R and switch to 2 after the release sound. Return with 1, fire
the chambered round, press R and check for 20 ready and 54 stowed.

## Ridge · Particle-driven volumetric smoke · 23 December 2026

The owner found flat blast smoke unconvincing. **effects.hpp** and
**frame.hpp** pass wind drift to presentation. **smoke.hpp** builds
one density grid per active frame. **renderer.hpp**, **shaders.hpp**
and **smoke_shader.hpp** integrate the plume for each view. The existing
particles still drive the effect. Gameplay and controls are unchanged.
See the [range capture](range-blast.gif) and [measurements](results/ridge-volume.md).

Linux regression and sanitizer checks passed. Only live blast frames
changed. The software-rendered median cost rose 46% for the blast workload.
Native GPU cost remains open. In PowerShell run `.\tests\Windows-Test.bat`,
shoot the yellow X several times, then switch to the rangefinder and
check for stutter or visible layers as you move sideways. Exit with Esc
and keep Windows-Test.log.

## Ridge · Stateful contact particles · 23 December 2026

The owner requested live particles for the effects. **particles.hpp**
now emits and integrates individual particles for blasts, steel and dirt.
**effects.hpp** owns their lifetime. **renderer.hpp** uploads a shared
instance buffer and **shaders.hpp** handles projection and shading.
Simulation, controls, audio and the separate muzzle flash remain unchanged.

Linux tests and sanitizers passed. Only five impact-related frames
changed. See [results](results/ridge-particles.md). Native GPU cost
is open. Run `.\tests\Windows-Test.bat` in PowerShell, shoot the yellow X
several times, check steel and dirt impacts, switch to the rangefinder
and reset while particles are live. Exit with Esc and retain the log.

## Ridge · Dry-ground explosion pass · 23 December 2026

The yellow X still triggers a cosmetic demonstration. The contact
record now includes incident velocity. **effects.hpp** prepares
independent seeded instances, **renderer.hpp** owns the depth copy,
noise texture and four light slots, and **shaders.hpp** animates and
shades each group. Controls, scoring, shots and audio stay unchanged.
See [results and limitations](results/ridge-blast.md) and the
[range preview](range-blast.gif).

Linux automated tests passed. All 27 unaffected captures matched.
The final software-rendered comparison cost about 7% more on average.
Next, run `.\tests\Windows-Test.bat` in Windows PowerShell. Shoot the yellow X
once and then repeatedly. Inspect the first flash, overlapping smoke
and PiP through the rangefinder. Reset with F9 while smoke is visible.
Exit with Esc and check the log for stalls, lighting reductions or
dropped voices. Native performance and visual acceptance are open.

## Ridge · Prototype restructuring verified · 23 December 2026

The existing prototype migration has passed its automated and native
replay checks on `5a16d14`. Both Windows layouts built without reported
warnings. The depot log stops during the shared suite after replay.
The range log confirms that suite passed on the same revision.
See [Windows results and limitations](results/ridge-replay.md).

This closed the prototype restructuring. The wider engine design remains
a proposal. The owner then authorised the effects work above.

## Ridge · Replay and client isolation · 23 December 2026

Feature work remains paused. Against `bd4148e`, the simulation now
publishes read-only contacts. Each session and reset starts a fresh
stream. **replay.hpp** verifies earlier hits even after a reset.
**weapon_view.hpp** supplies visual and audio values separately.
The OpenGL adapter owns numeric shader choices. See the
[negative controls and measurements](results/ridge-replay.md).

The Linux suite, address and undefined behaviour checks, two isolated
builds, 4,800-tick trace with eight audio clips and 31 offscreen image
comparisons passed. Timing remains inconclusive. The diagnostic tape
retains retired impacts until exit.

## Ridge · Windows range verification · 23 December 2026

Launcher 18 passed the native range run on `aa21a1f`, including the
3,308-tick replay and the additional tests. See the [run record](results/ridge-actors.md).
The mismatch at tick 3001 is the deliberate omitted-work check in
`tests/check.py`. Keep that negative control.

This follow-up addresses MSVC warnings in `src/range/scene.hpp`,
`src/range/player_pose.hpp` and `tests/spatial.cpp`. No gameplay changes.
The native depot run and MSVC warning check after cleanup remain open.
Run `Windows-Test.bat depot`, check movement, audio, lean, optics and reset,
then exit with Esc and retain the log. Feature work remains paused.

## Ridge · Actor and host migration · 23 December 2026

Feature work remains paused. Baseline `e584e09`. Both existing layouts,
controls, shader source, scoring and weapon settings remain in place.

In `src/range`, **actors.hpp** owns the entity store and pose publication.
**ridge_motion.hpp** and **player_pose.hpp** provide targets for common
limb solvers. **scene.hpp** supplies terrain to **world.hpp**. **client.hpp**
coordinates local frames. **renderer.hpp** and **windows.cpp** release
resources on startup failure and normal exit. See [ownership](RIDGE.md)
and [paired results](results/ridge-actors.md).

Linux passed `python3 tests/build.py --render` and the headless range
test under address and undefined behaviour sanitizers with leak detection
disabled. The selected trace across 4,800 ticks, eight audio clips and
31 offscreen images matched. Timing remains inconclusive. The live
fixture still uses two scripted soldiers with inline pose evaluation.
The broader engine acceptance gates remain open.

## Ridge · First architecture migration · 23 December 2026

The owner authorised restructuring and paused new features until the
migration is done. Baseline `deb724f`. No changes to the launcher, input
bindings, shader source, score rules or rifle tuning. See the current
[ownership notes](RIDGE.md) and [paired results](results/ridge-refactor.md).

In `src/range`, session and tick state are separate from the rifle.
Projectile queries use physical tags and can run without a render mesh.
Contact history feeds independent audio and effects readers. The client
prepares one borrowed frame for the renderer. Reset clears pending mix
voices and live effects. Integer deadlines fix a one-tick expiry edge.
The shader still uses one transient light. Mixer saturation and reduced
lighting are counted in the Windows log.

Linux passed `python3 tests/build.py --render`, all 30 frame comparisons,
the 4,800-tick trace with generated audio and a range run with address and
undefined behaviour sanitizers (leak detection disabled). Windows remains
unverified. Use launcher 18 for the range and `Windows-Test.bat depot` for
the old scene. Check controls, sound, reset, PiP and exit verification.

## Engine architecture R001 · 23 December 2026

The owner requested a whole-engine design before further features.
[Start here](architecture/README.md). The nine documents in
`docs/architecture/` cover contracts, decisions, unresolved scope,
migration and tests. The root README links to the design. Source review
used `3d73662`, master v0.3 including §§17–20, the development rules
and the handbook decision, risk, lesson and experiment records.

Design only. No runtime, launcher, content or control changes. The
budgets and algorithms are proposals. Dependency selection, wider
reuse review, platform evidence, final benchmarks and owner decisions
remain open. The range still requires native Windows verification.

Document checks passed. Parsed nine design pages and 18 tables, checked
103 local link occurrences across the design, README and handover, matched
all 20 sections and each of the 36 correction and 35 decision IDs, and
checked both memory sums. Coverage checks establish traceability only.
Runtime tests were outside this documentation change.

Next action after design review and implementation authorisation is
the [session extraction and parity check](architecture/VALIDATION.md).
Keep the existing inputs, layouts and outputs. Do not expand the
effects demo or add other features as part of that change.

## Ridge 01 · Open range and effects · 23 December 2026

Launcher 18 follows 41481cf. The open range is the Windows default.
Use `Windows-Test.bat depot` for the original fixture. Removed the F8
test ping and the rifle’s single impact slot. Contacts now have separate
lifetimes and sound cues. The solver uses hit location and incoming
velocity to adjust the current pose. Repeated hits on the same soldier
replace its active response. There is no injury or ragdoll model.

The yellow X tests a procedural blast with illumination, flying dirt,
dust, smoke and sound. It does no damage. The README includes captures
from the renderer. Linux tests passed with offscreen OpenGL, replay,
concurrent impacts, pose checks, and a separate address and undefined
behaviour sanitizer run of the range test.

Next check is launcher 18 on Windows. Follow the open range section of
docs/WINDOWS.md. Verify the timing, appearance and stereo sound on native
hardware, especially with successive blasts. Windows is unverified.

## Ridge 01 · Scope correction · 23 December 2026

The owner rejected the unrequested soldier inspection feature from
28bce2c. Removed the F binding, overlay, unused display data, screenshot
and instructions from the Windows client, renderer, card, shaders, soldier
state and docs. The physical simulation and T scorecard remain in place.

Linux range and offscreen OpenGL tests passed, including collision,
contacts, replay and nine panel hits for 63 points. Windows is unverified.
Next check on Windows is that F leaves the view unchanged near a soldier.
Keep subsequent work within the authorised task. Roadmap entries alone
do not authorise new controls, UI or the next gameplay system.

## Ridge 01 · Physical infantry · 23 December 2026

Launcher 17 follows 0cb715f. Two simulated soldiers now block the player
and interact with range queries and shots. Hold F to inspect within 3 m.

- soldier.hpp, animation.hpp and world.hpp cover identity, kit, scripted
  movement, collision, waiting, pose contacts and reactions. rifle.hpp
  resolves scenery and soldier contacts in order and replays both soldiers.
- windows.cpp, renderer.hpp, card.hpp, shaders.hpp and sound.hpp add live
  inspection, range readings and spatial steps. F6 freezes, F7 suspends
  both bodies and F9 resets. The README links an offscreen inspection.
- Linux passed python3 tests/build.py --render plus the range test under
  ASan and UBSan with leak detection disabled. Tests cover blocked patrol
  recovery, safe restoration, lean limits, stance, gaps, cover, impact
  records, inspection, audio contacts and replay. The panel trial still
  scored nine hits and 63 points from ten shots.
- Limits include scripted routes, fixed equipment, approximate collision
  volumes and no injury simulation. Next, run the launcher 17 Windows
  checks in docs/WINDOWS.md before expanding the impact records into
  persistent medical state.

## Ridge 01 · Low reload and infantry refinement · 23 December 2026

Launcher 16 follows 81eb5d3. The tester preferred a clear sightline
during reloads. The rifle now dips slightly and stays low near cover.
Most of the magazine exchange happens below the screen.

- first_person.hpp also samples the ground under each boot. renderer.hpp
  now takes the scene so it can read collision boxes without changing
  movement. Camera, ammo transfer and reload duration are unchanged.
- animation.hpp leads turns with the head, eases boot lift and pauses
  scans. infantry.hpp and shaders.hpp share the fabric pattern with
  both depot models and add helmet, headset and knee strap details.
- Linux passed python3 tests/build.py --render and the range test under
  ASan and UBSan with leak detection disabled. New checks cover muzzle
  height, screen clearance below the HUD, sole contact, head continuity
  and a split-height ledge. Updated captures include a live reload.
- Next, verify launcher 16 on Windows near cover and on the shed stairs.
  Boots can still float over larger drops. The two soldiers remain
  scripted previews without collision or damage.

## Ridge 01 · First-person body · 23 December 2026

Launcher 15 follows c89edf2. Look down and walk, then equip with 1,
fire and reload with R. The README includes a captured animation.

- world.hpp records stride and local motion in the replayed player.
  first_person.hpp poses the body and hands. viewmodel.hpp separates
  the magazine. renderer.hpp and shaders.hpp draw the moving rig and
  fabric. Movement, camera, ammunition and shot rules remain unchanged.
- Linux passed python3 tests/build.py --render plus tests/range.cpp
  under ASan and UBSan with leak detection disabled. Tests cover a
  blocked stride, stance changes, grip continuity, magazine travel and
  sight alignment. The flat shadow fixture uses a body-free camera.
  Inspected offscreen captures of movement, crouch, prone, aim and reload.
- Limits include fixed finger poses, shared ground height under both
  boots and potential clipping near cover. No external player model yet.
- Next, check the player body section of docs/WINDOWS.md on Windows.
  Verify sight return, the grip at low ready and boot placement on stairs.

## Ridge 01 · Infantry animation · 23 December 2026

Launcher 14 follows 770a82b. Two original low-poly infantry rigs now
demonstrate walking, turning, scanning, raising a rifle and crouching.

- src/range/animation.hpp solves planted feet, weapon grips and joint
  angles. infantry.hpp builds and poses the equipment and body meshes.
  renderer.hpp and shaders.hpp draw both characters and project their
  shadows onto the road. windows.cpp handles F6 freeze and F7 visibility.
- Linux passed python3 tests/build.py --render and the range test under
  ASan and UBSan with leak detection disabled. tests/range.cpp checks
  both rigs across 1,600 ticks. tests/range_gl.cpp checks changing poses,
  repeated frames, loop closure and restoration when hidden. Rechecked
  offscreen rendering after correcting shadow lighting.
- The models are scripted visual previews. No player body, character AI,
  collision or damage yet. The shadow projection assumes level ground.
- Next, check launcher 14 on Windows using docs/WINDOWS.md and inspect
  boot contact through the turns and rifle alignment in the crouch.

## Ridge 01 · Range card · 23 December 2026

The tester reported improved lean and sound on parent d094af9. Launcher
13 adds live review on held T and clears groups with F9.

- src/range/score.hpp and rifle.hpp count face hits on contact and replay
  them. scene.hpp shortens posts that protruded through the target faces.
  The same ten-shot input went from seven to nine hits, with one planned
  road miss. The resulting score is 63 points.
- card.hpp, renderer.hpp and shaders.hpp draw the sheet and persistent
  marks. windows.cpp handles review input and logs the final totals.
- tests/range.cpp and tests/range_gl.cpp cover scoring radii, both faces,
  post clearance, capacity, equipment changes, replay, reset and
  rendering. The Linux suite including Mesa passed. The simulation passed
  address and undefined behaviour checks with leak detection off.
- README.md, Windows-Test.bat, docs/RIDGE.md, docs/WINDOWS.md and
  docs/ridge-card.jpg cover use and verification. Next check the new
  shaders and review control on Windows. Scores last until reset or exit.

## Ridge 01 · Lean and spatial stereo · 23 December 2026

Parent a3b4756 shifted the eye horizontally and played mono clips with
distance gain. The tester reported no visible tilt or direction.

- src/range/world.hpp sweeps the dipping eye against low cover. The first
  attempt oscillated at a sill. Intersecting the horizontal and vertical
  intervals now holds a stable position for 100 ticks. renderer.hpp and
  rifle.hpp share the tilted basis with the camera and listener.
- sound.hpp mixes stereo blocks, travel delay, filtering and reflections.
  audio_windows.hpp streams them through XAudio2. windows.cpp adds F8.
- tests/range.cpp covers both lean directions, low cover, channel energy,
  onset delays, rotation and reflections. The Linux suite and Mesa render
  passed. The final mixer interpolation and reflection test passed in
  the rebuilt range test and under address and undefined behaviour
  sanitizers with leak detection off.
- Windows-Test.bat launcher 12, README.md, docs/WINDOWS.md, docs/RIDGE.md
  and the peek and raised screenshots document the changes. Next check
  stereo output and frame stalls on Windows. No native playback test here.

## Ridge 01 · Sound and impact effects · 23 December 2026

Parent e20c1b1. Launcher 11 adds synthesised weapon audio and M to mute.

- src/range/sound.hpp generates PCM and maps state changes to sounds.
  audio_windows.hpp and windows.cpp handle optional XAudio2 playback.
  Windows-Test.bat and tests/build.py link XAudio2 and Ole32.
- rifle.hpp and sight.hpp retain the hit material and dry trigger count.
  renderer.hpp and shaders.hpp render flash, sparks and dust.
- tests/range.cpp and tests/range_gl.cpp check PCM peaks, distinct clips,
  cues, blocked fire, hit classification, rendering and expiry. The Linux
  suite with Mesa passed. The simulation passed address and undefined
  behaviour checks with leak detection disabled.
- README.md, docs/RIDGE.md, docs/WINDOWS.md and docs/ridge-flash.jpg
  cover controls and limits. Next verify native compilation, overlapping
  sounds, volume, pause and no-device behaviour on Windows. Only the
  latest impact per display frame receives a cue and particles.

## Ridge 01 · Rifle clearance · 23 December 2026

Parent 2bb04ab. Launcher 10 adds automatic lowering and prevents shots
while obstructed, sprinting or returning to ready. R still reloads.

- src/range/rifle.hpp checks barrel clearance. world.hpp adjusts sight
  alignment, renderer.hpp and shaders.hpp rotate the model and show
  readiness, and windows.cpp logs obstruction state.
- tests/range.cpp and tests/range_gl.cpp cover thin surfaces, edge
  contact, sprint, recovery, input replay, blocked ammunition use and
  sight alignment around the red container. The Linux automated suite
  with Mesa passed. Address and undefined behaviour checks passed on
  the simulation with leak detection disabled.
- README.md, Windows-Test.bat, docs/WINDOWS.md, docs/RIDGE.md and the
  lowered and raised JPEGs cover controls, limits and the test route.
  Next verify the transition on Windows. Clearance is approximate and
  does not provide full rigid-body contact.

## Ridge 01 · Reload binding · 23 December 2026

Launcher 9 moves reload to R and range reset to F9. F is unbound.
Updated src/range/windows.cpp, Windows-Test.bat, README.md and the Ridge
and Windows guides. Verify on Windows that R preserves position and F9
restores the starting equipment. Earlier entries describe older builds.

## Ridge 01 · Rifle prototype · 23 December 2026

Parent 3319573. Launcher 8 keeps the rangefinder selected on spawn.
Press 1 for the rifle, 2 for optics, F to reload and R for a full reset.

- src/range/rifle.hpp owns the simulation loop moved from world.hpp,
  weapon state, round integration and replay. sight.hpp supplies segment
  tests against the static mesh. scene.hpp adds four practice panels.
- viewmodel.hpp, renderer.hpp and shaders.hpp draw the carbine, raised
  sight, recoil, ammunition and last impact. windows.cpp handles input
  and logs shots and impacts. Controls and current limits are in README.md,
  Windows-Test.bat, docs/WINDOWS.md and docs/RIDGE.md. Updated JPEGs
  show spawn, leaning, hip and sight views from the graphics test.
- tests/range.cpp covers thin cover, muzzle obstruction, gravity, panel
  contact, reload timing, empty fire, partial refill, switching, reset
  and replay. tests/range_gl.cpp checks the sight, firing and replay.
  Linux automated suite with Mesa passed, including the existing checks.
  Address and undefined behaviour checks passed with leak checks off.
- Next verify launcher 8 on Windows. The rifle is a camera-space model.
  No hands, physical weapon contact, sound, scoring or damage yet.

## Ridge 01 · Lean and prone · 23 December 2026

The tester liked the previous build (3d4e73a). Ground textures remain
temporary. Launcher 7 adds Q/E leaning and held Z for prone movement.

- src/range/world.hpp handles stance clearance and sweeps the camera
  towards cover. sight.hpp shares its ray and box test. renderer.hpp
  shares the player's lateral axis. windows.cpp adds keys and logging.
  scene.hpp adds a loading bench near the stacked containers.
- tests/range.cpp covers a thin wall, a turn, conflicting inputs, the
  rangefinder, replay and the bench crawl. tests/range_gl.cpp checks
  the view clears the container and returns to identical pixels. Linux
  tests/build.py --render passed with Mesa. The range test also passed
  address and undefined behaviour checks with leak detection disabled.
- Windows-Test.bat, README.md, docs/RIDGE.md, docs/WINDOWS.md and the
  peek and bench images cover the route. Next verify Windows input and
  camera comfort. Prone still uses a short cylinder. Decorative meshes
  outside collision boxes do not block the camera.

## Ridge 01 · Picture-in-picture and sheds · 23 December 2026

The Windows tester reported that the rangefinder looked good on parent
6fec774. Launcher 6 now defaults to PiP. Press P for the previous view.

- src/range/renderer.hpp and shaders.hpp render a second masked projection
  and add approximate shed lighting. windows.cpp handles the display toggle
  and logs its state. The second draw can affect frame time.
- src/range/scene.hpp opens both sheds. world.hpp supports walking on
  raised surfaces, stairs, overhead clearance and falling off ledges.
- tests/range.cpp checks both stair routes, clearance, drops and rail
  collision. tests/range_gl.cpp compares PiP centre samples to the 4×
  view and the exterior to the normal frame. The full Linux suite passed
  with Mesa, as did the range simulation under address and undefined
  behaviour sanitizers with leak checks off.
- Windows-Test.bat, README.md, docs/WINDOWS.md, docs/RIDGE.md and the
  spawn, PiP and shed JPEGs document the controls and test. Next check
  Windows frame pacing in both modes and camera comfort on stairs.
  The rangefinder still has no physical equipment model.

## Ridge 01 · Observation · 23 December 2026

The Windows tester reported improved movement and ground appearance on
parent 1e31022. The next build adds a 4× rangefinder on held right mouse.

- src/range/world.hpp and windows.cpp record the held state and slow
  mouse rotation. sight.hpp tests static triangles. renderer.hpp and
  shaders.hpp project the scene and draw the lens, reticle and readout.
- tests/range.cpp and tests/range_gl.cpp cover angle wrap, near clipping,
  occlusion, sky, terrain distance, replay, the display and portrait mode.
  The Linux automated suite with Mesa offscreen rendering passed. The
  normal spawn frame matched the parent byte for byte. Address and
  undefined behaviour checks passed on range.cpp with leak checks off.
- README.md, docs/RIDGE.md, docs/ridge-optics.jpg and docs/WINDOWS.md
  document the feature and limits. Windows-Test.bat is launcher 5.
  Next check native input, focus changes, shader compilation and frame
  times while zoomed on Windows. Dynamic objects are outside this test.

## Ridge 01 · Straight walking and ground shading · 23 December 2026

Parent 4746ee1 passed the Windows launcher 4 build, input replay and
additional tests. The log samples positions too sparsely to measure sway.

- At 0.35 radians from spawn heading on open level ground, 35 forward
  ticks produced 42.8 mm of sideways movement. Braking cancelled it.
  src/range/world.hpp now limits horizontal acceleration as one vector.
  tests/range.cpp checks each tick across 37 headings and five input
  phases, including braking. Lateral displacement stays below 0.1 mm.
- src/range/shaders.hpp adjusts shadow depth per sample and fades fine
  surface noise at distance. tests/range_gl.cpp checks a level surface
  with a separate shadow caster. On Mesa the lit red channel range
  narrowed from 151–167 to 161–167. The shadow minimum stayed at 84.
  Both new checks failed on the previous implementation and passed
  after the fixes. docs/ridge-01.jpg shows the updated spawn view.
- Linux automated suite including offscreen rendering passed. The range
  simulation passed address and undefined behaviour checks with leak
  detection disabled.
- Next, repeat the walk and inspect the ground on Windows as described
  in docs/WINDOWS.md. Driver-specific shimmer is still unverified.
  Stage 02 editor triggers, networking and scripting remain open.

## Ridge 01 · 4746ee1

Parent fc12f98, main. First playable 3D engine experiment. The new default
Windows-Test.bat builds Ridge 01 and its simulation test. Yard remains a
regression. [Windows instructions](WINDOWS.md) and [engine notes](RIDGE.md)
describe controls, scope, files and limits.

- src/range/world.hpp integrates the existing fixed-step clock with a
  first-person controller, terrain and collision. scene.hpp generates the
  test world. renderer.hpp and shaders.hpp handle GL. windows.cpp owns WGL,
  relative mouse input, focus, timing and replay reporting.
- tests/range.cpp covers movement and geometry without a display.
  tests/range_gl.cpp provides an optional Linux graphics test through
  tests/build.py --render. docs/ridge-01.jpg is an actual starting frame.
- Linux GCC 14.2, Mesa 25.0.7 llvmpipe OpenGL 4.5 compatibility, 1280 by
  720, 113,458 triangles. The release suite and offscreen render passed,
  including camera movement, replay and exact repeated-frame comparison.
  Address and undefined behaviour checks on the simulation passed with
  leak detection disabled. No native Windows result for Ridge yet.

## Windows launcher 3 · fc12f98

The Windows log for 08473be ended immediately after the marker before
VsDevCmd. No exit code, compilation or scene result was recorded. The
previous test established that an x64 MSVC compiler was present. Neither
log establishes why output stopped.

Windows-Test.bat now skips the developer setup batch entirely. It uses a
configured x64 prompt or locates the installed VC toolset and Windows SDK,
setting PATH, INCLUDE and LIB inside setlocal. Compiler discovery, header
checks and SDK setup have separate log markers. No engine changes.
See [Windows steps](WINDOWS.md).

The owner’s Windows log confirmed MSVC x64, the SDK, Yard compilation
and replay. Additional tests had just started at the end of that log.
The 3D launcher retains the working compiler discovery.

## Windows launcher 2 · 08473be

The Windows log for 6a9cea8 ended at the MSVC 19.52 x64 compiler
usage banner. That came from the launcher's no-argument compiler probe.
There was no recorded Python result, source build, error or window test.
The precise cause of the missing output is unknown. A developer shell
changing the working directory could have split the relative log.

Windows-Test.bat now keeps an absolute log, restores the project folder
after developer setup and compiles the yard directly. Numbered markers
precede the actual build and launch steps. tests/build.py supports
--regressions-only for additional checks after the native replay.
See [Windows steps](WINDOWS.md). No scene behaviour changed.

The full and additional Linux suites passed. Native Windows checks remain open.

## Yard 01 · 6a9cea8

Parent bfd3986 on main. Early interactive experiment for movement and
presentation. The test scene is disposable. Checkpoint geometry and rules
are local to the yard fixture. No shipping mission API, editor, network
participant or production renderer was selected.

- src/yard/world.hpp uses the existing 10 ms fixed-step clock, fixed-point
  motion, axis-by-axis collision and three ordered checkpoint triggers.
  Session replays input runs against a fresh state when it closes.
- src/yard/view.hpp draws a read-only state into a 960 by 600 software
  framebuffer. src/yard/windows.cpp presents it with Win32 and GDI.
  Inactive windows pause and clear held controls. This is a top-down test.
- tests/yard.cpp drives the route directly and with grouped clock advances
  and offscreen drawing. It checks collisions, invalid input, reset and
  replay divergence. The first scripted route hit C07. The corrected path
  takes the open road below it, with the collision geometry unchanged.
- Windows-Test.bat, tests/build.py and [Windows instructions](WINDOWS.md)
  provide the build, manual test and log. Renamed potential Windows macro
  conflicts in src/spatial.hpp and tests/spatial.cpp.

Linux GCC 14.2 release checks use python3 tests/build.py. The scene test
also runs under address and undefined behaviour sanitizers with leak
detection disabled. The Win32 host and batch launcher require a real
Windows check. No Windows compilation or frame-rate claim yet.

## Sustained movement checkpoint · bfd3986

Stage 01, main from 113ee58 via instrumented baseline 9624885. See
[movement measurements](MOVEMENT.md) for evidence and reproduction.
Every hit and dependent total matched. The new policy trades higher mean
live list memory for fewer allocation calls. Tail timing remains uncertain.

- src/spatial.hpp accepts custom allocators and scales retention by row count.
  tests/spatial.cpp checks both moderate changes and severe drops.
- tests/movement.cpp and tests/build.py add the two-cycle regression.
  tests/measure_movement.py records longer alternating trials.
- Linux release suite passed. Movement passed separate thread and address
  sanitizer runs with -O1 -g -pthread -fno-sanitize-recover=all and
  -fsanitize=thread or -fsanitize=address,undefined. Leak detection was
  disabled. Windows, minimum hardware and managed E001 remain unverified.

## Dense query checkpoint · 113ee58

Stage 01, main based on 48880f4. The clustered output and memory experiment
passed. See [spatial measurements](SPATIAL.md) for reproduction, results and
the additional time spent releasing buffers after dispersal.

- src/spatial.hpp caches ID order for crowded cells and trims oversized hits.
- tests/spatial.cpp exercises exact order and repeated snapshots.
  tests/measure_reuse.py compares revisions. tests/build.py includes the
  capacity regression. Both measurement tables are under docs/results.
- Linux release suite passed. Both spatial modes passed ThreadSanitizer and
  AddressSanitizer with undefined behaviour checks using the prior flags.
  Leak detection was disabled. Windows and the managed comparison remain open.

## Spatial checkpoint · 48880f4

Stage 01 on main, parent 61249b0. The heavier E004 fixture now exercises
two dependent stages. See [spatial results](SPATIAL.md) for the commands,
measured costs and open risks.

- src/spatial.hpp snapshots point entities and answers exact radius queries.
- src/stages.hpp runs ordered batches and stops on rejection or failure.
- tests/spatial.cpp checks the grid against a separate scan. tests/build.py
  includes it. tests/measure_spatial.py validates repeated measurements.
- Linux release suite and spatial thread, address and undefined behaviour
  checks passed. Leak detection was disabled in the address run. Windows,
  managed E001 and long-running worker fairness remain unverified.

## Entity checkpoint · 61249b0

Stage 01 on main, parent 173bf0e. E003 passed for synthetic derived values.
E004 remains partial. The fixed-step entity fixture is separate from the
original timing control, whose workload and checks are unchanged. See
[entity measurements](ENTITIES.md) for evidence and limits.

- src/entities.hpp owns identity, packed rows and changed handles.
- src/batch.hpp runs one bounded batch with persistent workers.
- src/changes.hpp computes into scratch and publishes after success.
- tests/entities.cpp exercises these together through the fixed-step clock.
  tests/build.py builds all three programs. The full Linux suite passed.
- Windows, leak detection and the separate managed E001 comparison remain open.

## Runtime checkpoint · 173bf0e

Stage 01, main based on 05ee9a8. The native fixed-step experiment covers
parts of E002, E004 and E012. The managed E001 host still needs .NET 10.
See [build and measurement commands](../README.md) and the
[foundation review](FOUNDATION.md).

The probe owns the world. The clock in src/fixed_step.hpp owns elapsed
time and issues sequential tick indices. A tick commits only after success.
A rejected or throwing callback permanently faults the clock. Discard that
world because mutations may already have happened. Negative and overflowing
elapsed inputs are rejected without changing the backlog. Persistent overload
can accumulate debt. No time is removed to hide overload.

## Linux run 001

[Raw observations](runtime-linux-001.csv) include UTC and executable hash.
GCC 14.2, C++20 -O2 -Wall -Wextra -Wpedantic -Werror, Debian 13 x86-64,
virtualised AMD EPYC 9V74. No GPU or external assets. One discarded pair,
then five pairs in alternating order, fresh process per invocation. Each
process measures near first, far second. Only the far run receives the
simulated stall. Timings exclude startup and memory sampling.

| Mode | Near median µs (range) | Far median µs (range) | Median peak bytes |
| --- | ---: | ---: | ---: |
| Steady | 8476 (6514–10595) | 9695 (6944–12088) | 1703936 |
| Stalled | 7545 (6432–8771) | 7704 (6544–10911) | 1703936 |

Correctness passed. All 20 worlds completed 6,000 ticks and 1,584,000
updates each with expected visibility and positions. Timing differences
are inconclusive on this shared machine. These measurements cover a small
synthetic workload. No hardware target, AI capacity or FPS claim follows.

tests/runtime.cpp and tests/check.py passed in release and with
-O1 -g -fsanitize=undefined -fno-sanitize-recover=all. Coverage includes
re-entry, fractional carry, backlog draining, invalid input, failed ticks,
skipped work and invalid telemetry. A preliminary getrusage measurement
varied with the launcher. src/peak_memory.hpp now reads Linux VmHWM.
A 64 MB Python parent produced 1,703,936 bytes versus 1,708,032 directly.

## Previous checkpoint · 05ee9a8

Initial main branch, from an empty repository. The foundation review and
native experiment are partial. See [the comparison](FOUNDATION.md) and the
[build instructions](../README.md). The probe and test runner are isolated in
src/probe.cpp and tests/check.py. There is no playable build yet.

### Linux evidence

GCC 14.2.0, Linux x86-64, virtualised AMD EPYC 9V74, single-threaded,
-O2, source Git blob 032c3eade22508a5ca79201fdc462914e8ad060c.
The README suite passed, including rejection of an omitted update at tick
3001 and two invalid command lines. Repeated with -O1 -g -fsanitize=undefined
-fno-sanitize-recover=all and the same C++ standard. No sanitizer finding.
The dynamic dependency listing showed standard runtime libraries only.

Five further pairs, microseconds for 6,000 ticks including observation and
verification, always near first. These are raw samples on a shared host.

| Run | Near | Far |
| --- | ---: | ---: |
| 1 | 7617 | 5845 |
| 2 | 9910 | 17666 |
| 3 | 8105 | 8082 |
| 4 | 6571 | 5591 |
| 5 | 8094 | 6455 |

Every run completed 1,584,000 slot updates. Near and far visibility totals
were 16,755 and 0 respectively. Each world occupied 2,112 bytes of state.
Process memory, minimum hardware, hosting, frame times, Windows and managed
execution remain unverified. No prior baseline exists.
