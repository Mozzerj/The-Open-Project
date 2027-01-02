# Migration and validation

[Design index](README.md) · Baseline `3d73662` · Design checks only · §§1, 17–20

## Implementation checkpoint

Graphics checks now compare fixed scenes on the [Vulkan renderer](../../src/range/vulkan_renderer.hpp). Use the [range regressions](../../tests/range_vk.cpp) for camera return and optics and [scenic](../../tests/scenic.cpp) for a repeatable mission view. The archived renderer and shader links below point to their last shared revision at `ed806ed`.

The first Ridge refactor separated the session, simulation tick,
projectile flight, contact readers, physical geometry, presentation and
audio adapters. See [current ownership](../RIDGE.md) and the
[comparison record](../results/ridge-refactor.md). The [second comparison](../results/ridge-actors.md)
covers shared entity storage, pose publication, common limb solvers,
terrain sampling, local frame coordination and graphics lifetime.
The [third comparison](../results/ridge-replay.md) covers reset history,
read-only contact delivery, weapon views and isolated builds. Both Windows
layouts passed native replay on `5a16d14`. The range run also completed
the shared suite. See the third comparison for scope and limitations.
The table below describes the original baseline. The two authored roles,
fixed capacities, shader and mixer limits remain fixture choices.
The wider engine acceptance gates below remain separate.

## Original baseline

The prototype has a GPU-free simulation path and a working visual range. It does not yet exercise the complete proposed engine. The following findings come from source inspection. Each row describes a reversible change boundary for a future authorised task. Keep original inputs, compare outputs, and remove a temporary adapter only after its replacement passes. Avoid a second live authority.

| Observed code | Proposed boundary | Required comparison and rollback |
| --- | --- | --- |
| [FixedStep](../../src/fixed_step.hpp) retains debt and faults on failed callbacks | Reuse the clock in a session host. Preserve failure semantics | Compare tick counts, backlog and teardown. Keep current pump if any edge action repeats |
| [Entities](../../src/entities.hpp), [changes](../../src/changes.hpp), [batch](../../src/batch.hpp), [stages](../../src/stages.hpp) and [spatial](../../src/spatial.hpp) are separate experiments | Reuse tested handle and publication semantics. Add world membership, deletion and volume queries behind the owner | Differential tests with full scans, stale handles and worker partitions. Revert each optimised path independently |
| [Rifle](../../src/range/rifle.hpp) contains Simulation, Run, scoring, collision dispatch and weapon state | Move session coordination and diagnostic recording out first. Keep the existing tick order during extraction | Match input tape, accepted shots, player and soldier state, contact ordering and score. Restore original call site on drift |
| [Scene](../../src/range/scene.hpp) builds triangles and boxes. [Sight](../../src/range/sight.hpp) consumes scene vertices | Expose a headless physical query interface. Feed the same triangles first, then separate compiled proxies | Compare nearest surface, clearance, edge cases, ranging and muzzle blocking. Keep reference triangle query in tests |
| [Effects](../../src/range/effects.hpp) has 80 entries and silently returns when full. Plate materials select blast behaviour inside the rifle | Emit typed facts and move the plate rule to range content. Keep both existing layouts | Compare all existing contacts. Test over 80 synthetic events without adding ammunition or changing gameplay. Fail on missing required facts |
| [Renderer](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/renderer.hpp) reads the weapon, depot and impact history. The latest qualifying blast overwrites the light. [Shaders](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/shaders.hpp) embed individual emitter recipes | Introduce a client effects owner and draw packets. Preserve the current shader as the visual reference | Match single-contact frames, allow documented lighting corrections for simultaneous blasts. Use [fixed Vulkan captures](../results/vulkan-only.md) from the baseline revision during transition |
| [Sound](../../src/range/sound.hpp) imports the rifle. Its mixer has 32 voices and silently skips a full bank | Consume dated sound requests. Retain the current mixer behind an adapter with explicit saturation | Count onsets for simultaneous impacts, delayed sound and mute. Restore prior mixer if positional behaviour regresses |
| [Soldier](../../src/range/soldier.hpp) has two scripted units, a replaceable reaction and pose-derived hit boxes. [First person](../../src/range/first_person.hpp) has a separate body path | Extract shared gameplay anchors and a pose interface before unifying views | Compare standing, crouching, stepping, opposite limb hits, arm reach, lean, low reload and camera stability. Keep the old pose fixtures |
| [Windows host](../../src/range/windows.cpp) handles input, simulation, drawing, sound and diagnostics | Restrict it to host assembly and device adapters. Retain [Windows-Test.bat](../../tests/Windows-Test.bat) | Launch range and depot, compare controls, audio and exit diagnostics. Preserve the old launcher route until parity |

**Original extraction procedure.** Capture the baseline, then extract the range session owner from the weapon header with identical tick order, inputs and outputs. Leave visual appearance, weapon tuning, controls, test layouts and score unchanged. Move the contact contract next only after comparison. No new weapon, particle type, editor screen, inspector or gameplay mode is needed to prove the split.

**Boundary test for effects.** Use the same two timestamped contacts from a rifle and a synthetic non-weapon source. Add a burst longer than the old array, a moving listener, an epoch reset and two blast positions in one frame. Require independent instance keys, correctly timed audio and distinct light contributions with available capacity. With a reduced budget, require explicit reduction counts and equal committed world results. With no devices, require the same authoritative events and state. A late join restores active occlusion without stale flashes. A projectile striking an ordinary plate cannot request an explosion.

## Performance model

**Requirements.** At least 60 FPS on Ryzen 7 2700X, GTX 1660 6 GB, 8 GB installed RAM and SSD while hosting and playing. Target 100 FPS on an average PC. Target 64 humans plus roughly 100–200 active AI. These are performance targets with no artificial population ceiling. Whether the minimum applies to the maximum battle is open. Windows and Linux are both required. No performance measurement is claimed in this design.

**Proposed comparison fixture.** Freeze a content manifest, seed, map size, route, weather, input trace, scripted actions, quality preset, platform, driver, build flags, server hardware, connection profile and capture duration before comparing changes. Use native 1920 × 1080 as the working resolution. A Ryzen 5 5600, RTX 3060 and 16 GB remain a suggested reference. Measure a minimum local host with the client active separately from a dedicated server plus remote clients.

| Proposed investigation envelope | Minimum | Reference | Accounting |
| --- | ---: | ---: | --- |
| Frame interval | 16.67 ms | 10.00 ms | Rounded from target FPS. Record actual present intervals and missed deadlines |
| CPU path to submit | 13 ms | 8 ms | Includes required waits and host contention on the path |
| GPU frame | 14 ms | 8.5 ms | All views including PiP, shadows, fog, lighting, particles and UI |
| Of GPU frame, effects and transparency | 2 ms | 1 ms | Included above. Track projected coverage and overdraw |
| Authority at trial 100 Hz | 8 ms | 8 ms | Per tick critical path, leaving 2 ms for jitter. Measure debt independently |

Only the frame-rate goals are product targets. CPU, GPU and simulation intervals overlap. Never add worker time to observed wall time as if serial. A 100 Hz host may run two ticks in one rendered frame. Test queue growth over time and shared-core contention. Treat missed envelopes as investigation triggers. Report p50, p95, p99, worst frame, sustained FPS, consecutive misses, tick backlog and stalls. Do not declare the minimum met from an average or select an acceptance percentile after seeing results.

**Trial memory ledger, MiB.** On the minimum machine start with a 4,608 MiB combined host and client resident planning envelope. Attribute shared pages once. Trial 1,024 world and AI, 896 collision and navigation, 1,024 streamed CPU asset data, 512 rendering and audio staging, 384 replication and histories, 384 jobs and scripts, 384 transient save and load pages. These sum to 4,608. Remaining installed memory must accommodate the OS, drivers, other workloads and margin. Reduce the envelope when measured headroom is smaller. No guaranteed OS reserve is assumed.

For the 6 GB GPU start with 4,608 MiB of tracked resource allocations, split into 2,304 textures, 768 geometry, 896 targets and shadows, 256 effects and 384 transient uploads. Measure actual residency, driver use, fragmentation and evictions separately. These trial partitions are adjustable hypotheses, never allocation entitlements. Track shared memory, commit, process peak, system available memory, paging, I/O latency and allocation failures. Warn before a mission or mod exceeds available headroom, identify the responsible pools and shed disposable caches first. Evaluate warning thresholds under sustained and transient pressure. Never delete required gameplay state to stay under a graph line.

## Evidence gates

All integration checks below are proposed and **NOT RUN** as part of this document. Existing [foundation](../FOUNDATION.md), [entity](../ENTITIES.md), [spatial](../SPATIAL.md), [movement](../MOVEMENT.md) and [Ridge](../RIDGE.md) results apply only to their stated fixtures.

| Check | Workload and falsifier |
| --- | --- |
| E001–E002 · hosting and reuse | Compare the same startup, shutdown, failure and fixed workload across candidate hosts. Inspect both operating systems for device dependencies. Reject any control that skips work |
| E003–E004 · storage and scheduling | Full reference scan versus sparse changes and parallel stages. Vary dirty density, ownership conflicts, deletion, cancellation and overload. Compare committed state and counts |
| E005 · equivalent simulation | Repeat accepted inputs with observer near, distant, absent, zoomed and low graphics. Compare tick-aligned physical state, AI knowledge, supplies, wounds and action results. Vary only observer or presentation |
| E006 · replication | Use 1, 16, 64 and above-target peers with both 100 and 200 active AI. Separate synthetic traffic from human sessions. Inject delay, jitter, loss, duplication, reorder, disconnection and late join. Verify convergence, denied disclosure and bounded queues |
| E007–E008 · world | Repeat aircraft and passenger crossings, on foot interior and tunnel traversal, cold and warm loads, terrain edits, teleports and origin changes. Check collision, continuity, memory and visible coverage |
| E009 · consequences | Collapse a structure during movement, change wake conditions, save active and settled debris, compare obstruction after restore. Repeat with physical and visual craters independently enabled |
| E010 · content and continuity | Interrupt each save publication step. Change definitions, remove a mod, reconnect during transfer and recover the latest valid state. Check duplicates, reference integrity and explicit refusal on incompatibility |
| E011 · minimum hardware | Combine local hosting, populated terrain, AI, vehicles, interiors, optics, weather, repeated effects, voice and checkpoints on actual minimum hardware. Publish typical and maximum-load observations separately |
| E012 · validity | Deliberately omit terrain, an actor, an input and a dependency result in independent negative controls. The harness must reject each defective workload |
| Creator workflow | Two editors modify a mission, run a scripted trigger in preview, join a second participant and save an authorised GM edit. Deny a forbidden script request. Repeat with a custom package and both setting states |
| Player experience | Compare first and third person, equipment-dependent maps, controlled stance, low reload, audio localisation, smoke visibility and sensor limits with identical authoritative state. Group unavoidable human checks into one short test |

For paired tests freeze the workload first, alternate baseline and candidate order, keep warm-up separate, repeat cold and warm runs and retain raw results including failures. Record revision, hardware, operating system, timing distributions, allocations, network totals, role counts, actual completed work, visible terrain samples, errors and all changed settings. Separate correctness and performance verdicts. Use PASS, FAIL, INVALID, INCONCLUSIVE or NOT RUN. A missing-work run is INVALID. An unchanged fixture that violates a contract is FAIL. Reproduce regressions with unchanged inputs, isolate the change and restore the previous implementation when necessary.

Run `python3 tests/build.py` for the standard suite. On Linux, `python3 tests/build.py --vulkan` adds the [offscreen graphics checks](../RIDGE.md#evidence-and-limits). The older `--render` spelling selects that same suite. Use the [Windows launcher](../WINDOWS.md#developer-diagnostics) to test native presentation and measure the target hardware. The session, network, save, cross-platform, hardware and creator gates require additional fixtures before any acceptance claim.
