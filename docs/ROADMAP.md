# The Open Project · Final specification and development roadmap

**30 December · Creator foundation.** [Shared source folders and exports](results/content-layout.md)
cover part of M09. Keep milestone acceptance separate. [Current review](architecture/REVIEW_2026_12_30.md)
and [follow-ups](TODO.md) track outstanding campaign, gameplay and timing checks.

Phase 15 · 26 December 2026 · Planning complete. M01–M04 closed by the owner. [M05](results/m05.md), [M06](results/m06.md) and [M07](results/m07.md) in verification. [M08](results/m08.md) in development. Batch the next Windows comparison after M08 under the [testing rule](../AGENTS.md#permanent-testing-cadence).

[Master Design](MASTER_DESIGN.md) · [Source layout](architecture/LAYOUT.md) · [Engine and game audit](architecture/AUDIT.md) · [Current handover](HANDOVER.md)

The [master](MASTER_DESIGN.md) defines the intended game. This document sets the order of delivery and the evidence required to move on. The owner accepted the Phase 14 recommendations. The audited implementation is the starting point. No milestone earns a pass from an empty file, a design decision or a historical benchmark.

## Graphics

Work towards M10 under [§§2 and 11](MASTER_DESIGN.md). Retain Meridia
as the Windows comparison and Kuusela as the first close-range art check.
Use additional scenes to expose particular defects. The audit records
the baseline. Each change still needs discussion before implementation.

| Order | Focus |
| --- | --- |
| [GR01](architecture/GR01.md) | Audit the full rendering path and establish trustworthy measurements. [Corrections implemented](results/gr01.md). Windows pacing and hardware qualification remain open. |
| [GR02](architecture/GR02.md) | Shared materials and texture filtering. [Implementation and checks](results/gr02.md). Hardware qualification remains open. |
| [GR03](architecture/GR03.md) | Lighting, exposure and colour. [Implementation and Kuusela checks](results/gr03.md). Hardware qualification and the separate AI visibility review remain open. |
| [GR04](architecture/GR04.md) | Stable shadows, contact shading and indirect light. [Implementation and checks](results/gr04.md). Moving contact trial rejected. Hardware qualification remains open. |
| [Vulkan consolidation](results/vulkan-only.md) | Use the player renderer for diagnostics, capture and regression checks. Native Windows qualification remains open. |
| [GR05](architecture/GR05.md) | Terrain materials and transitions. [Kuusela results](results/gr05.md). Windows qualification and network recovery checks remain open. |
| [GR06](architecture/GR06.md) | [Vegetation and foliage results](results/gr06.md). Kuusela transitions, seasonal leaves, streamed sight and shadow work. Windows qualification pending. |
| GR07 | [Citadel Lake](results/gr07.md) · natural banks, water motion and reflections. Target hardware checks pending. |
| GR08 | Other natural water and wet ground. Discuss scope first. |
| Deferred | Buildings and settlement surfaces. The current focus is natural terrain. |
| GR09 | Atmosphere, clouds and weather |
| GR10 | Characters, vehicles and equipment |
| GR11 | Edge smoothing and final image processing |
| GR12 | Visual and performance qualification on target hardware |

## Flight Test

The [fixed-wing series](architecture/FW01.md) sits under M08. The
[brake test](results/fw01.md) and [departure](results/fw02.md) were accepted.
[FW03](results/fw03.md) added the valleys. [FW04](results/fw04.md) returns
to the strip and performs a touch-and-go. [FW05](results/fw05.md) compares
intact and damaged flight after the second climb. [FW06](results/fw06.md) runs
the intact circuit and touch-and-go with the A-10 and C-130H through
the same flight system. M08 remains in development.

## What constitutes the finished game

| Requirement | Release demonstration | Master |
| --- | --- | --- |
| A persistent, source-available military sandbox | Play locally, host while playing and run a dedicated world without a GPU. Complete training and a territorial warfare session on Meridia. | §§1–3 |
| One public route for creators | Export a renamed official mission, replace a selected system, disable another, add a model-free vehicle and join offline with the required packages. No engine edit or privileged content path. | §§4, 12 |
| A world that changes | Drive across a wet regional boundary with passengers and cargo. After snow, thaw, save and late join, verify the same ruts, crossing, occupants and objects. Fork without altering the map. | §§5, 8 |
| Shared physical rules | Possess a character, transfer equipment, treat an injury, access a crew station, damage a connected section and restore it. Repeat under AI and guest control. | §§3, 6–8 |
| Replaceable behaviour and fair multiplayer | Replace one AI decision stage. Explain an obstructed order. Verify that unauthorised peers never receive private fields, including after a seat change. | §§9–10 |
| Readable, stable presentation | Compare fixed lighting, smoke, vegetation, terrain, remote optics, body motion, directional sound and communications across viewpoints. Gameplay and disclosure stay consistent. | §11 |
| Predictable costs | Reproduce the performance targets below with the same completed work, bounded working memory and explicit limitations for unsupported configurations. | §§2, 13 |

All detailed master requirements still apply. These demonstrations join them across systems. Existing library choices remain subject to the evidence requirements in the master. A new dependency, runtime or tuning threshold needs a measured reason.

## Delivery order

Work down the table. Each milestone builds on the verified result above it. A file's first milestone identifies its primary responsibility. Later capabilities extend that same owner. Keep functioning systems available until their replacement passes. Do not build a second game to populate this tree.

| Milestone | Deliver in order | Evidence required to close |
| --- | --- | --- |
| **M01 · Measurement · Closed** | Preserve the current revision and paired scenarios. Establish cold and warm timings. Separate recording, profiling and ordinary play. | [Baseline](../tests/acceptance/baseline.cpp) rejects missing work. Repeat 12,000 constant and alternating inputs with recording on and off. Match committed results, verify explicit replay and measure instrumentation cost. |
| **M02 · Memory · Closed** | Bound frame history, impact readers, pending work, scratch storage and pinned data. Preserve durable changes. | [Retention](../tests/acceptance/retention.cpp) repeats impacts, resets, delayed readers and region visits. Transient retention settles under a fixed workload. Account separately for persistent changes. Resynchronise slow readers without losing ownership events. |
| [**M03 · Sessions and entities**](architecture/M03_REVIEW.md) · [Verification](results/m03.md) | Move process-wide state into scoped ownership. Resolve packages, typed components and providers. Reuse handles, dense storage, the fixed clock and serial verification. | [Isolation](../tests/acceptance/isolation.cpp) alternates two maps and rejects stale handles, callbacks and incomplete providers. Inject stalled workers. Compare committed state with serial execution and measure waits. |
| [**M04 · Character authority**](architecture/M04_REVIEW.md) · [Verification](results/m04.md) | Replace player-state swapping with shared actor commands. Unify session timing, controller leases, reservations and interruptible actions. | [Authority](../tests/acceptance/authority.cpp) races two claims on one item, disconnects during treatment and tests vehicle entry. One valid owner and an explicit outcome per request across solo, host, AI and dedicated. Compare command latency and tick debt. |
| [**M05 · Multiplayer disclosure**](architecture/M05_REVIEW.md) | Filter authorised fields before encoding. Deliver acknowledged changes, bounded history, ordered transactions, prediction and recoverable joins. | [Disclosure](../tests/acceptance/disclosure.cpp) checks hidden patients, enemy positions, bags, optics and revoked seats under loss. Compare the audit snapshot sweep, actual wire bytes, CPU per peer and correction delay. A smaller packet containing forbidden data fails. |
| [**M06 · Spatial work**](architecture/M06_REVIEW.md) | Measure direct scans against indexed candidates. Reuse shared queries, precise contacts and Jolt. Schedule only profitable independent batches. | [Crowds](../tests/acceptance/crowds.cpp) with [moving extents](../tests/acceptance/extents.cpp) compares clustered and dispersed moving groups, moving doors and cross-cell contacts. Include index updates, sorting, allocations and waits. Match the reference contacts and event order. |
| [**M07 · Persistent world**](architecture/M07_REVIEW.md) | Stream simulation and presentation independently. Connect weather, terrain edits, regional history and consistent checkpoints. Add recovery and validated forks. | [Campaign](../tests/acceptance/campaign.cpp) crosses the wet boundary while a camera flies away. Interrupt a save, restore, rejoin and compare with uninterrupted play. Measure cold travel, pinned bytes, catch-up and disk writes. |
| [**M08 · Shared gameplay**](architecture/M08_REVIEW.md) | Migrate equipment, physical actions, medicine, ground vehicles, connected damage, structural changes and environmental effects through the public contracts. Retire verified fixture limits. | [Components](../tests/acceptance/components.cpp) compares original and renamed model-free packages, specialised pouches, rescue, mixed crews, paired and alternate configurations, detachment, repair and rubble. Repeat mobility routes and measure work per active vehicle and character. |
| **M09 · Creator and scripts** | Expose queries, subscriptions, custom APIs and UI. Connect the six workspaces, versioned profiles, packaging and distribution. Use the public pipeline for our content. | [Creator](../tests/acceptance/creator.cpp) starts blank, edits a helper and area, replaces weather, tests a local preview, exports offline and restores a join profile. Measure load, rebuild, idle dispatch and deferred native costs. Invalid packages give specific errors. |
| **M10 · Presentation** | Optimise Vulkan, preserve matched regression captures, then verify lighting, terrain, vegetation, smoke, shared views, motion, audio and voice. | [Presentation](../tests/acceptance/presentation.cpp) checks camera return, two smoke sources 200 m apart, thermal and vehicle views, cover and audio priority. Compare fixed settings, GPU passes, frame pacing, VRAM peaks and input latency. No automatic exposure or quality changes. |
| **M11 · Integrated game** | Complete replaceable AI, command and civilians. Finish flight, remote operation and specialised vehicles. Build the training and territorial warfare examples through Creator. Validate release builds. | [Combined arms](../tests/acceptance/combined_arms.cpp) reproduces a mission on fresh profiles, inspects AI failures, tests interrupted orders and damaged aircraft, and repeats the campaign under load. Publish results for every supported role and workload with remaining gaps. |

### Decisions within a milestone

1. Read the relevant master sections and [audit](architecture/AUDIT.md). Reproduce the smallest case in the current path and record its baseline. Research and discuss the implementation before editing behaviour under [the project rules](../AGENTS.md).
2. Move one responsibility at a time. Preserve public IDs, saved data and existing tools. Keep the old path available for comparisons until equivalent outcomes and recovery are verified. Migrate on copies and retain rollback.
3. Eliminate wasted work before tuning loops or adding threads. Compare simple and optimised paths on the same accepted inputs. Reject speedups that hide work, weaken permissions or change outcomes. Record a reason for any retained regression.
4. Run focused checks, then the shared Meridia scenario and the applicable scale tests. Update the handover with the revision, evidence, unresolved failures and next owner. Keep verification pending where the target machine is unavailable.

## SAR03 Helicopter interiors and instruments

[Approved scope](MASTER_DESIGN.md#76-aircraft) · [Evidence and open work](HANDOVER.md).
Use Meridia / Rescue Flight for the baseline and repeat the checks with a
renamed mod variant. The rows describe the implementation and acceptance order.
See the handover for measured results and the remaining platform checks.

| Stages | Work and verification |
| --- | --- |
| 01–05 | Audit cameras, geometry and sight lines at all six seats. |
| 06–10 | Capture comparable cockpit, external and distant fleet costs. |
| 11–15 | Define shared public interior records and validate references. |
| 16–20 | Correct cabin collision, door travel and rear access. |
| 21–25 | Check seat entry, exit, eye positions and head clearance. |
| 26–30 | Fit replaceable interior geometry and verify model-free anchors. |
| 31–35 | Animate cyclic, collective and pedals under each control method. |
| 36–40 | Expose authorised readings with units, validity and source identity. |
| 41–45 | Validate instrument definitions, limits and failure dependencies. |
| 46–50 | Exercise reusable analogue needles, scales and lamps. |
| 51–55 | Batch digital instruments and measure cached updates. |
| 56–60 | Check attitude, heading, speed, altitude and climb indications. |
| 61–65 | Display actual rotor, power, fuel, engine and assist state. |
| 66–70 | Verify map position, zoom, orientation and information permissions. |
| 71–75 | Verify drift, surface clearance and hover target cues over uneven ground. |
| 76–80 | Test supply loss, restoration, night lighting and dimming. |
| 81–85 | Check switches, cursor, bindings and return to flight input. |
| 86–90 | Exercise sensor and display failures, warnings and acknowledgement. |
| 91–95 | Export Creator presets and compare stock and mod behaviour. |
| 96–100 | Profile, optimise, run regressions and document manual checks and limits. |

Proposed incremental targets for one active cockpit are below 0.10 ms CPU,
0.30 ms GPU, 16 MiB display memory and 15 additional draw calls. Aim for
zero steady-state allocations and no dedicated-server rendering. Report
measured costs separately and check equal simulation outcomes with panels
visible, hidden and disabled by presentation settings.

## SAR04–10 Meridia rescue shift

1. SAR04 – Establish the base, service pad and receiving hospital.
2. SAR05 – Dispatch to the pilot through moving-map guidance.
3. SAR06 – Select a seeded incident from authored landing sites.
4. SAR07 – Assign the AI medic and create an injured walking patient.
5. SAR08 – Walk from the pilot’s chosen landing spot, dress the wound, escort and board.
6. SAR09 – Confirm the patient has disembarked before counting a handover.
7. SAR10 – Dispatch again with time and weather affecting call weights.

See the [flight guide](PACKAGES.md#meridia--rescue-flight) for operation
and package fields. The first shift is local and uses one aircraft.

## Performance contract

Use the workload counts in [§2](MASTER_DESIGN.md#2-performance-and-scale) without imposing population caps. Freeze the profile, view distance, seed, commands, package lock and test duration for each comparison. Include cold start, steady motion, bursts, late join and sustained travel. Compare solo, host plus player, remote client and dedicated roles where applicable.

| Target | Workload | Native display | Frame time available |
| --- | --- | --- | ---: |
| Ryzen 7 2700X, GTX 1660 6 GB, 8 GB installed RAM, SSD | Standard | 1080p at 60 FPS | 16.67 ms |
| Ryzen 5 5600, RTX 3060, 16 GB installed RAM, SSD | Large | 1080p at 100 FPS | 10 ms |

Large on minimum is a stretch goal. Stress characterises failure and recovery. Neither defines a hard gameplay limit. The 100 Hz reference step is 10 ms of simulated time. Display, simulation and network publication have independent deadlines. Never add their budgets together. Keep fixed player-selected graphics settings and measure actual OS pressure on the 8 GB machine.

Report revision, compiler, hardware, drivers, profile, run count, completed work and variation. Include frame and tick p50/p95/p99, worst consecutive misses, backlog, input latency, CPU and GPU waits, allocations, peak and retained RAM/VRAM, storage, traffic and costs by package. Compare exact discrete outcomes and declare numeric tolerances before running physical comparisons. Measure tracing overhead. Agree any additional thresholds from real baselines before marking a performance milestone complete.

**M01 and M02** have [diagnostic evidence](results/m01.md) and [bounded memory checks](results/m02.md). Both Windows archives passed on `304ac66`. Track outstanding hardware qualification and performance work in the [active backlog](TODO.md). Use the [audit replay case](architecture/AUDIT.md) and the existing Windows benchmark as separate starting measurements. Keep diagnostic recording available for verification. No engine rewrite, new game content or target-hardware pass is implied by this plan.
