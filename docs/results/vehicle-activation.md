# Vehicle activation cost · 27 December 2026

The owner subsequently approved [V01–V05](vehicle-v05.md). The following is the original investigation.

Research only, baseline `03e784b`. No shipping code, content, solver settings
or gameplay changes. Owner reported severe FPS loss with one active vehicle.
Reproduce the CPU contribution without graphics before choosing an optimisation.
The Windows frame-rate symptom itself remains unqualified.

## Reproduction and evidence

Isolated source export from HEAD, staging copied from build/damage19 (Bothnia 14,
Meridia / Free Roam). In the one-vehicle diagnostic copy only, remove the three
`vehicle.01.*` fields in bothnia.world; the primary BTR, route, terrain,
weather, driver and content loader are unchanged. The production release
contains two vehicles since the service milestone.

AMD EPYC 9V74 shared Linux host, GCC 14.2 C++20, harness -O1, stock Jolt
adapter -O2 with the existing Jolt 5.3.0 and QuickJS libraries, headless.
Use the real package Library, Mission::prepare, Benchmark::board and
Benchmark::drive. Run 300 neutral ticks, board 0..349, board 350 to select
driver, 300 neutral ticks seated, 500 stock drive ticks on the mission spawn
line, 300 neutral ticks. Reset FrameWork and vehicleStepMs each tick.
No camera/render/audio, no replay. Measurements are elapsed CPU-side wall
times, not thread CPU time or FPS. One run per fixture; the one-vehicle run
was repeated with fresh instrumented HEAD adapter and the same inputs.

| Phase | Ticks | Total mean ms (1 BTR) | Total p95 ms | Vehicle mean ms | Collision preparation ms | Solve scope ms |
|---|---:|---:|---:|---:|---:|---:|
| Cold parked | 300 | 0.047 | 0.066 | 0 | 0 | 0 |
| Boarding before seat | 350 | 0.013 | 0.037 | 0 | 0 | 0 |
| Select driver's seat | 1 | 27.862 | — | 27.617 | 26.084 | 1.490 |
| Idle seated | 300 | 2.251 | 2.437 | 2.102 | 0.130 | 1.971 |
| Driving | 500 | 2.650 | 2.898 | 2.473 | 0.434 | 2.038 |
| Released throttle (coasting) | 300 | 2.648 | 2.854 | 2.466 | 0.479 | 1.986 |

The release two-vehicle fixture measured 34.661 ms at activation, 3.684 ms
mean at idle and 3.759 ms during the same 500-tick drive (12.0114 m in both).
The one-vehicle first activation prepared 78,732 terrain heights; two rigs
prepared 131,220. Idle moved 0.0511 m; coasting moved 11.1613 m. The latter
is not a parked or sleep measurement.

Repeat with `TOP_FLEET_PROFILE` and an extra scoped timer around
SetCombineFriction in the isolated adapter only. All phase distances,
samples and patch counts matched the one-vehicle measurement. Timers nest;
do not add update, cast and friction timers. Numbers in ms per tick.

| Phase | Total mean | Update | Wheel casts (inside update) | Friction (inside update) | Input | Readback | Full casts / direct casts per tick |
|---|---:|---:|---:|---:|---:|---:|---:|
| Activation | 28.533 | 1.461 | 1.153 | 0.123 | 0.006 | 0.066 | 32 / 0 |
| Idle | 2.261 | 1.891 | 1.661 | 0.131 | 0.034 | 0.042 | 32 / 0 |
| Drive | 2.623 | 1.923 | 1.673 | 0.133 | 0.033 | 0.041 | 32 / 0 |
| Coast | 2.631 | 1.929 | 1.726 | 0.123 | 0.031 | 0.040 | 32 / 0 |

Idle maximum 8.456 ms; driving maximum 15.374 ms in the instrumented run.
Wheel casts account for 74% of the whole idle tick and 64% driving.
The prior isolated flat-ground single-vehicle fleet fixture measured
0.059 ms median; it is not comparable to the regional mission.
The previous native drive capture in meridia-windows.md also showed
5.15 ms median vehicle cost per two-tick assisted frame on an earlier build.

## Source findings and recommended order

- crew.hpp selects the driver, starts engine and clears parking. VehiclePhysics
  advance then mounts every rig, optimises the broad phase, streams fine terrain,
  syncs dirty heights and performs a four-substep update. Once rigs exist the
  world stays in the update path. Rig::input activates the chassis whenever
  the engine is running. No throttle does not necessarily mean safely asleep.
- WheelContacts uses a full chassis footprint and accepts only one static
  collision candidate for its direct cast. Meridia has 8 m fine heightfields;
  a chassis can span several. The measured direct path was never taken.
  Investigate exact per-wheel conservative bounds (existing hybrid contact
  code is a reference), reuse candidate lookup safely and fall back to the
  stock cast for seams/obstacles/moving bodies. Preserve the cylinder geometry,
  closest contact and normal, substep count and all pressure/deformation.
  Use the bundled Jolt 5.3 VehicleCollisionTester.cpp and VehicleConstraint.cpp
  as the reference. Prior reduced frequency altered suspension results;
  the existing hybrid model has a known fleet stress gate, so do not promote it.
- Stream collision preparation incrementally before eligible activation, with
  a bounded cache and exact readiness/wake guarantees. No requirement to
  precreate every world collider. Do not disable terrain or collisions.
- Investigate safe per-rig sleep independent of view/driver, with wake on
  controls, contact, loaded mass changes, edits, towing, moving support,
  damage and impulses. Fuel/heat/electrical state remains live.
- Separate visual revisions from full Truck equality in presentation.hpp.
  Changes to unrelated fuel, temperature or service state should not force
  actor geometry publication and shadow invalidation. vulkan_renderer.hpp
  currently republishes actors/rigid transforms and regenerates both shadow
  cascades when actor revision changes. Camera/landscape/light changes can
  independently invalidate shadows; no GPU slowdown is quantified here.
  Headlamps are added for running vehicles and execute per-fragment distance
  and cone checks; isolate lamp-only GPU cost, maintain visual result.
- Profile remaining repeated material, tyre footprint and soil work after
  fixing casts. No speculative threading, lower render settings, simplified
  damage rules or reduced simulation frequency.

Acceptance: repeat the same route, idle, brake, reverse and restart; compare
wheel contacts, loads, positions, terrain edits and completion, then include
uneven surfaces, seams, moving support, detached parts, mod-equivalent
definitions, saves, LAN and dedicated. Repeat at 1, 5, 20 and 50 vehicles;
keep the 150 stress gate separate. Capture Windows Meridia frame/tick p50,
p95 and p99, backlog, shadow/terrain/physics timings, GPU fences and uploads
on the same settings. Target hardware FPS is not verified by headless Linux.
Discussion and owner approval required before implementation.
