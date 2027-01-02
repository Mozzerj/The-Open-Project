# Open Project follow-ups

## GR07 · Citadel Lake

- [ ] Include Citadel in the next Windows Meridia batch. Check sustained
  1080p CPU and GPU P95/P99, pacing, residency, transfers and memory
  with a moving camera, primary and picture-in-picture views and a
  switch from shelter into stronger wind. Verify low eye, 4× and pause.
- [ ] Check manual height filtering on hardware without filtered R16.
  Inspect thin reflections near grazing angles and the dark apron on
  the shadowed bank. Test puddles and ice in motion outside Citadel.
- [ ] Verify a fresh matching Citadel 2 LAN session and rejection of old
  package locks on a copy. Never rewrite a version 1 campaign in place.

## GR06 · Vegetation

- [ ] Check the four-view change when orbiting bare branches and the
  stipple during lateral motion, especially on thin twigs through optics.
  See the [GR06 results](results/gr06.md).
- [ ] In the normal Windows batch, check Meridia driving, rescue flight
  and Winter Convoy at 1080p. Include native GPU cost, motion and memory.
  Repeat live loopback with AI in streamed stands and verify saves on a
  copy with the corresponding package versions.
- [ ] Investigate the occasional unstable page selection at unlimited
  view range in the headless landscape test. Retain the regression check.

## GR05 · Ground follow-up

- [ ] In the next Windows Meridia driving and rescue batch check 1080p
  slow pans at 1× and 4×, the inside of the barn bend, 20 m and 46 m
  snow fades, contact across both drives and streamed page changes.
  Record workloads, CPU/GPU P95/P99, stalls, transfers and peak memory.
  Check the small 4× drift regression on real hardware.
- [ ] Resolve the separate `tests/ground.cpp` failure at `Remote baseline`.
  A local terrain packet round trip took `SoilNode.lastPass` from 42 to
  zero. Check vegetation recovery and save/restore against authority.
  Review compatibility before changing any wire format.
- [ ] Keep the full Vulkan range check on assembled content. The raw
  source index lacks the compiled aircraft study. Check staging before
  interpreting a missing `a10study` as a renderer failure.

## GR04 · Shadow follow-up

- [ ] During the next Windows Meridia driving and rescue batch compare
  matched native 1080p captures, shadow CPU and GPU percentiles, uploads,
  memory peaks and consecutive frame misses. Check a slow turn, a
  low sun, a scoped view, fog and flare overlap in motion. Check the
  shorter reach for flare shadows during moonlight.
- [ ] Profile terrain draws first. Verify that reducing the unused
  distant tree work on moon-only frames repays the extra state.
- [ ] Keep artificial contacts disabled unless a bounded method can
  identify the visible receiver and pass the thin wall test. Review
  partial roofs and angled mesh shelter separately.
- [x] [Consolidate on Vulkan](results/vulkan-only.md) under §11.
  Transfer scene captures and failure recovery to the offscreen suite.
- [ ] In the next Windows batch, verify the native MSVC player and
  launcher 39, Creator preview, fullscreen changes and diagnostic logs.
  Compare matching Vulkan views and frame times against GR04. Check
  the higher median seen during software readback.

## GR03 · Lighting follow-up

- [x] Preserve the calendar with simulated weather disabled and copy
  explicit weather and volume choices into Creator previews. See the
  [lighting results](results/gr03.md).
- [ ] Review seasonal daylight and local cover for AI visibility separately
  from player exposure. Decide whether rescue site weights intentionally
  use fixed hours. Keep gameplay changes out of the visual comparison.
- [ ] Check a dense night scene with overlapping lamps and debris on
  Windows at the next scheduled hardware run. See the [GR04 overlap
  checks](results/gr04.md).

## GR02 · Material follow-up

- Collect the next scheduled native 1080p Meridia pair on Windows.
  Measure frame percentiles, maximum contiguous misses, uploads, memory,
  driver stalls and the first-load cost of image levels. Keep the
  1.8× terrain footprint unless matched hardware captures justify a change.
- Retain both material 26 boundary probes. GR05 measured 199 changed
  pixels at 1080p against the original limit of 540 and one at 640×360.
- Check the brighter close snow and softer exposed rock on the atlas
  fallback against the scanned material. Keep the shared distant fade.
- Review North's collapsed boot, carrier and helmet UVs with the artist.
  Check the workshop finishes again as part of GR07 building art.
- Check the opaque model import contract before adding transparent
  materials. WIC and Cairo can decode non-opaque pixels differently.
  Keep scalar textures separate from sRGB colour throughout that work.

## Flight Test

- [x] [FW01 ground check](results/fw01.md) · Load the F-16C on Fjell, taxi, brake, settle and present measured results.
- [x] [FW02](results/fw02.md) · Continue from FW01 to takeoff, retract the gear and measure a stable climb.
- [x] Review the departure footage and check approach, landing and go-around on a separate strip.
- [x] [FW03](results/fw03.md) · Run the two-valley circuit, ridge camera and blocked-route check.
- [x] Review the circuit and complete [FW04](results/fw04.md), the intact touch-and-go.
- [ ] Profile the FW04 taxi and circuit timing regression on Windows Vulkan and check minimum PC performance.
- [ ] Check the western lake seam on descent and profile script deadlines on unoptimised builds. Keep the sandbox limits.
- [x] [FW05](results/fw05.md) · Compare the intact sortie with recovery after staged loss of a flaperon and the opposite horizontal tail.
- [ ] Review the paired flight. A safe approach and landing after damage remain unproven. Recheck the 10 ms script deadline under CPU contention.
- [ ] **Deferred by owner · Stream collision for loose components independently.** On Fjell the [first release](results/fw05.md#cost-and-open-work) took about 9 ms. The terrain follower drops its altitude shortcut and still tracks the parent. Verify a fragment landing beyond the parent's loaded cells, compare the same intact and damaged runs, and test wheel and cargo debris before considering a shared change. Keep the current flight unchanged for comparison.
- [x] [FW06](results/fw06.md) · Compare unarmed A-10 and C-130H placeholders with the F-16C on the Fjell course.
- [ ] Fix source-only mission browser fixture discovery. The unbuilt checkout loads Flight Test without the map and study packages. The released collection passes. An isolated source move to `assets/studies/flighttest` passed the fixture and produced an identical release. Confirm the source move with the owner first.
- [ ] Check the wide-aircraft taxi, approach and terrain query timings in the next Windows batch. Independent engines, propeller dynamics and damage flights for the new aircraft remain outside this comparison.

## 30 December review

[Source evidence and acceptance tests](architecture/REVIEW_2026_12_30.md) · [Content migration](results/content-layout.md)

- Keep pinned versions available for rollback. Check M08.4 save messages and restoring a slot after installing an unrelated mod on Windows.
- Test resting smoke exposure and recovery, motion-based exertion, and grounded online placement for every controller.
- Verify fog and cloud disclosure for projectiles, expired slot fallback and hosted play while the owner opens menus.
- [GR01](results/gr01.md) · Qualify v2 on Windows. Check cold and repeat forest turns, menu scale at 60 FPS, VSync and limiter behaviour, binding capacity, scope memory and actual display feedback. Confirm test ZIP creation and collect comparable hardware baselines.
- Verify the new Windows archive on the next scheduled run. Check [Play navigation](WINDOWS.md) with mouse and keyboard and confirm long package lists remain readable.

## Meridia performance · 27 December 2026

- [ ] [Investigate cold tree placement, moving vehicle cost, recording stalls and peak memory](results/meridia-windows.md). Optimisation paused by owner. Verify driving and PiP on the next scheduled Meridia Windows run.

## M08 development · 26 December 2026

- [ ] Close the [hybrid follow-up gates](results/m08-hybrid-followup.md). Verify split grip, hard landings, cross-slope steering, longer trains, repeated parked save and wake, real multiplayer vehicle ownership changes, separate server plus client memory and Windows performance. Repeat simultaneous restart and mixed traffic on reserved hardware. Keep the production reference until all gates pass.

- [ ] Reproduce the [150-vehicle tail](results/m08-vehicles.md) on a quiet host with reserved cores. Separate suspension constraint work from other Jolt update costs. Require sustained headroom and unchanged outcomes before lifting the stage 16 stop.

- [ ] Resolve repeated shared fleet tick misses. Compare serial and budgeted solves under isolated and concurrent loads. Recheck wake, live terrain, network and save behaviour. [Evidence and remaining checks](results/m08.md).
- [ ] Complete the [ordered checkpoints](architecture/M08_REVIEW.md) including safe migration on independent copies, tracked and articulated fixtures, damage, service, destruction and world effects. Keep the M05–M08 Windows pair for the end.

## M07 verification · 26 December 2026

- [ ] Check [campaign recovery](results/m07.md) on Windows including host launch, manual save, a returning guest, a full drive and a forced exit. Batch routine performance runs after M08.
- [ ] Exercise prolonged turn, braking, collision, passenger, casualty and cargo scenarios with moving streamed patches. Test loaded travel, disconnect, crash, recovery and fork together under loss.
- [ ] Bound retained history on very long routes. Measure changed-cell thaw, cold travel, wake costs, tick debt, process peaks, page readback and physical writes on slow media. Protect live references during compaction.
- [ ] Give future vegetation removal, authored construction and destruction the same authoritative edit path with mission lifetime policies. Verify collision, navigation and rendering for each. Keep cosmetic effects transient.
- [ ] Qualify migrations on copies when a second schema exists. Test independent backup recovery after loss of a shared page. Revisit SQLite only after the pinned cross-platform build passes.

## M06 verification · 26 December 2026

- [ ] Repeat [spatial tests](results/m06.md) with combined hosting, rendering and sustained terrain edits. Measure individual frame tails, tick debt, allocation peaks, large moving rosters, vehicle fleets and simultaneous sensors. Separate observer movement from gameplay cost. Include the scheduled M08 Windows pair.
- [ ] Check the hierarchy on future streamed triangle regions when those exist. The current survey callback cannot use a scene triangle tree. Revisit multi-cell indexing and worker dispatch only with consistent total savings on live loads.
- [ ] Check GCC 14's optimised LAN warning on peer reset in `lan.hpp` with a minimal reproduction. Preserve strict warnings in the repository.

## M05 verification · 26 December 2026

See the [M05 measurements](results/m05.md). Keep the trusted-private-LAN limit. No routine Windows pair before M08.

- [ ] Compare visibility CPU and allocation tails for moving observers, changing doors, obscurants, multiple live sensors, large crowds and Meridia terrain callbacks. Recheck low-memory retention, tile scanning on a region crossing and repeated handovers. Use M06 for the common scene index.
- [ ] Verify combined host load, real traffic, sustained queue sizes, control latency, duplicate and expired grants, slot reacquisition after lost shutdown, burst loss and recovery under throttled terrain traffic. Compare one and three lanes. Exercise Windows/Linux interoperation when appropriate.
- [ ] Expand action receipts into final typed task outcomes. Test historical pose and obstruction handling against current-authority fallback without rewinding projectile travel. Validate predicted driving beyond steering and look. No speculative damage or item ownership.
- [ ] Separate private server packages, authored spawns and script source. Validate mod-defined recipient fields and remote feed providers, audit diagnostics and observer roles, and remove remaining pool and index exposure before broader hosting. Retain the transport release and authentication review.

## M04 carry-over after owner closure · 26 December 2026

Both [Windows routes](results/m04.md) passed on d7f1943. Retain M01–M03 follow-ups. Use the next scheduled Windows pair after M08 unless an earlier check is warranted.

- [ ] Isolate reference peak RSS +81.17 MiB and 296 → 549 frames over 16.67 ms. Compare terrain residency, upload timing, pacing, Harrow and return_north. Reference streaming work varied. Investigate Meridia crossing_repeat 43 → 110 misses with identical tile and upload counts. Recheck repeated runs and long-session retention.
- [ ] Profile the constant-input slowdown in [Linux measurement](results/m04.md), including idle dispatch and active order lookup. Record allocations and retained bytes.
- [ ] Measure combined host and client CPU, frame pacing, tick debt, command and handover percentiles across all four live scales. Stress periodic ties, delayed and lost commands, restart, death, pause and disconnect at each action boundary.
- [ ] Verify safe return during AI actions, failed credential writes, host recovery and administrative audit. Cover broader control groups and expose consent to players and mission authors. Keep M05 recipient filtering and reliable outcomes separate.

## M03 carry-over · 26 December 2026

The owner closed M03 on `f0df56a`. See [the paired Windows results](results/m03.md). Retain all M01/M02 tasks below.

- [ ] Alternate at least five matched Windows pairs against `304ac66`. Separate GPU variation from simulation costs. Investigate stock track simulation mean 4.909 → 5.103 ms and Meridia live tick p99 0.1361 → 0.1534 ms. Repeat native M01 recorder tests. Collect display timing where available.
- [ ] Profile Meridia frames 1, 721, 1681 and 2641. Separate recording, visibility, uploads and presentation. Check the 142.77 ms start, 120 ms recording on repeat crossing and 113.75 ms live transition. Separate catalogue 3.63 s from setup 3.74 s.
- [ ] Recheck optics (119/120 frames over budget), stock boarding peak 137.86 ms and forest transition 212.13 ms. Compare secondary views with fixed quality.
- [ ] Explain Meridia peak RSS +5.67 MiB and final sample +18.77 MiB over repeated restarts. Check private commit, local graphics heap, terrain pins, worker contention and late callbacks with concurrent host, preview and streaming.
- [ ] Audit legacy scoped bindings and fixture defaults before removal. Retain the single endpoint restriction. Recheck package lock coverage and compatibility before public joins. Track provider expansion with creator work and recipient filtering with M05.

- [ ] Profile the [paired loop slowdowns](results/m03.md) against 11516b5 with matched release builds. Record time in bindings, commands and publication before choosing any optimisation.
- [ ] Compare solo, hosted, dedicated and preview load, p50/p95/p99 ticks and frames, allocation counts, waits, peak overlap and post-teardown retention under sustained graphics and streaming load.
- [ ] Test dynamic owner insertion and removal before extending roster and equipment bindings. Remove scoped compatibility paths only after all consumers have explicit ownership.

## M01 and M02 carry-over · 26 December 2026

Owner closed both engineering milestones on `304ac66`. These tasks remain open. Follow [§2 and §13](MASTER_DESIGN.md) and record matched settings, completed work, tail times and peak memory. [Windows measurements](results/m01.md) identify starting points. Investigate causes before changing behaviour.

### M01 measurement and frame costs

- [ ] Run the native recorder comparison with `python tests/build.py --m01` in an x64 VS shell. Isolate F3 cost, display timing when supported and genuine cold disk versus warm starts. Separate catalogue (3.725 s) and scene (3.703 s) loading.
- [ ] Alternate at least five matched pairs against `29026b4`. Recheck higher means in forest (11.37 → 15.78 ms), optics (22.81 → 25.69), track (10.44 → 12.01), stock (10.46 → 11.48) and ruts (12.01 → 13.56). Establish repeatability and isolate causes.
- [ ] Profile optics and secondary views. Mean GPU cost reached 25.73 ms with 20.14 ms in world work. 118 of 120 frames exceeded 16.67 ms. Preserve visibility and fixed quality.
- [ ] Trace both BTR boarding frame 102 spikes (156.07 and 115.37 ms, recording scopes 153.26 and 114.02 ms, simulation 0.18 and 0.15 ms). Check camera turn at tick 205. Separate the first forest frame after offscreen work (255.38 ms including 248.57 ms present).
- [ ] Trace Meridia crossing starts around 109 ms and p99 of 22.20 and 23.93 ms. Compare visibility preparation and roughly 15 Vulkan resource allocations per frame against GPU means of 5.42 and 5.36 ms. Check allocation lifetime before proposing reuse.

### M02 memory and scale

- [ ] Qualify Standard on 8 GiB, Ryzen 7 2700X and GTX 1660 6 GB at 1080p60. Measure combined authority and player against the provisional 4 GiB resident budget through full battles, restarts and prolonged OS pressure. Repeat Large on Ryzen 5 5600, RTX 3060 and 16 GiB at 100 FPS target, then Stress with heavy mods.
- [ ] Attribute resident, committed, allocation rate and GPU memory to packages and systems. Include overlapping terrain replacement, nested diagnostic buffers, active workers and pinned resources. Track peaks between samples.
- [ ] Test sustained slow readers, disconnects and resynchronisation under WAN, CPU and storage pressure. Verify accepted commands and ownership survive. Zero sampled queue bytes cannot establish a worst case.
- [ ] Plan regional paging of durable edits, revision indices and seam data. Test eviction, clears, recovery from interrupted checkpoints and revisit equivalence on copies before changing persistence.

## Ridge follow-up tasks

Historical backlog. Follow the [current design review sequence](MASTER_DESIGN.md) and [handover](HANDOVER.md) before scheduling these tasks.

Open work after the [lighting trial](results/ridge-lighting.md).
These tasks record gaps and ideas for discussion. Research and agree each
change with the owner before implementation.

## Current priority · Meridia, visuals and performance

Review the [Bothnian Sea proposal](results/meridia-phase-a.md) at stage 10 of the [60 stages](ISLAND-PLAN.md) before Phase B.

25 December 2026. The owner has put the multiplayer backlog on hold.
Prioritise [finishing Meridia and retaining the 24 performance stages](MERIDIA.md).
The island streams beyond the 16 detailed cells. Benchmark coverage is in place. Detailed water, roads, vegetation
and settlements remain open. Compare identical routes as content is added.

## Terrain and rendering

See the [integrated 58-stage Koivu plan](KOIVU.md), [weather design](WEATHER.md) and [menu and content proposal](CONTENT.md).

- [x] Owner confirmed the launcher 25 lighting fix.
- [ ] Verify Vulkan presentation, resize, ground stability and lighting on Windows against matched Vulkan captures. Record native CPU and GPU times and memory on target hardware.
- [x] Owner confirmed Vulkan starts on Windows and approved the first Finland scene.
- [ ] Compare the [Finland drive](WINDOWS.md#finland-winter-drive) with the range
  [noon and dusk checks](WINDOWS.md#lighting-and-motion) on Windows at native resolution.
  Profile edited soil uploads and check tree detail transitions over the full drive.
- [ ] Tune soil response against reference loads and cross-slope tests. Measure repeated
  tile edits and long sessions before extending the trial to streamed maps.
- [ ] Integrate soil with future world saves and verify replicated edits across streamed cells. Review
  water, freeze/thaw and terrain editing separately.

## Finland follow-up

- [ ] Check the launcher 28 tree transitions and shadow stability on Windows.
- [ ] Review bogging and recovery with the owner. The BTR currently gets stuck too easily.
- [x] Replace the placeholder BTR and add physical access and ten stations.
- [ ] Review the new proportions, interior clearance, climbing poses and port views on Windows.
- [ ] Collect native 1080p performance logs on the minimum and reference systems.
- [x] Validate two independent clients and reconnect on Linux loopback. Native two-machine tests remain open.
- [ ] Review detailed instruments, intercom, mounted weapons, damage and casualty extraction separately.

## Ground vehicles

- [ ] Run the [Windows course](WINDOWS.md#driving-the-44), including the
  ground check on the affected GPU, and compare timing with Linux.
- [ ] Profile multiple vehicles in one shared world, sleeping and waking,
  collision feedback to pedestrians and cargo, and long replays.
- [ ] Validate differential locking, tyre pressure curves, crash loads and
  safe extraction of an unconscious occupant. Review cabin visibility,
  physical controls, device bindings and sound.
- [ ] Discuss autonomous route choice, tracks, winches, terrain weathering
  and amphibious operation before extending the fixture.

## Verify the current build

- [ ] Check [movement on Windows](WINDOWS.md#advanced-movement), especially
  Ctrl + wheel, free look, grip reach and landing feel.
- [ ] Refine close-up hand and boot contacts and test additional collision
  shapes and moving anchors when those shapes and vehicles are available.
- [ ] Run [doors and cargo](WINDOWS.md#doors-and-cargo) on Windows.
- [ ] Before extending physics beyond the range, compare supported Jolt
  builds with angular sweep protection, test piles and measure longer
  replay sessions. Check moving supports, independent hand contacts and
  reachable handle selection around tight corners.

- [ ] Run the [Windows drill](WINDOWS.md#physical-consequences). Check ledge
  support, interrupted reloads, both arms, crawling, recovery and replay.
  Check [inventory spacing](WINDOWS.md#inventory-layout) at native resolution.

## Casualty movement and treatment

- [ ] Run the [Windows transport drill](WINDOWS.md#casualty-transport).
  Check grid brightness, contact shadows, tight doorways, pose alignment,
  interrupted lifts and waking up during movement.
- [ ] Deferred — research and discuss assisted walking for a conscious
  casualty who can bear some weight. Use one helper and the same rules for
  players and AI in either role. Agree how either character can disengage
  and what happens if the casualty loses consciousness.
- [ ] Revisit one-handed dragging when sidearms are available.
- [ ] Improve crawl direction and hand contact. The patrol can currently
  pull backwards along its fixed route. Verify turns and tight spaces.
- [ ] Improve fracture bending at the actual wound and first-person
  collapse and recovery. Keep visible joints and hit volumes aligned.
- [ ] Connect blast exposure to internal injuries and hearing effects.
  Keep simulation independent of particle count and graphics settings.
- [ ] Define medic permissions, optional facilities and advanced treatment.
  Agree the in-game drug list and effects before adding supplies.

## Equipment, movement and characters

- [ ] Add a sidearm and holster. Test one-handed use, switching, carried
  magazines and retention with either arm unavailable.
- [ ] Extend the current stationary rifle support check to deliberate
  bracing on edges and moving surfaces. Recheck support as either moves.
- [ ] Separate general exertion and long-term fatigue from injury strain.
  Account for load distribution and fitness while preserving chosen
  walking speed. Check breathing feedback and recovery.
- [ ] Replace scripted movement with perception, navigation and decisions
  for combatants and civilians. Test the same wounds on every controller,
  including movement, weapon handling, equipment and treatment permissions.
- [ ] Verify treatment, equipment ownership and recovery from a second
  client when hosted play is available, including joining mid-treatment.

## Visual work deferred by the owner

- [ ] Revisit explosion smoke, debris and terrain materials after gameplay
  work. Keep the particle approach and compare against real reference footage.
- [ ] Add visible wound and bleeding feedback with independent graphic
  detail settings. Confirm identical outcomes with effects disabled.


## Deferred multiplayer work · resume after map priorities

Keep the [LAN handover](HANDOVER.md#lan-gameplay-and-prediction--25-december-2026)
as the implementation baseline. Rebuild both ends for native Windows tests.
The following order preserves the outstanding work for later review.

1. [ ] Reduce bandwidth with relevance filtering, visibility rules and delta updates. Test packet loss, jitter, congestion, time synchronisation and bounded history.
2. [ ] Isolate inventory revisions so unrelated changes cannot interrupt transfers or treatment. Verify contested items and casualty handoffs.
3. [ ] Predict vehicle controls and reconcile with authoritative physics.
4. [ ] Evaluate and implement server-side lag compensation for combat.
5. [ ] Add identity, permissions and reconnect reservations.
6. [ ] Add session management, server browser, lobby, roles and configuration.
7. [ ] Resolve mod dependencies and distribute compatible packages with explicit consent.
8. [ ] Test native Windows, cross-platform and large sessions with up to 64 players and 100–200 AI.
9. [ ] Revisit full-world persistence separately. Current save approval covers only script variables and objectives.
