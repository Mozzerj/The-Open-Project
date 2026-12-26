# M08 · Shared gameplay

26 December 2026 · Proposal against a8bc8f2. Research only. [Master §§2, 4–8, 10, 13](../MASTER_DESIGN.md), [roadmap](../ROADMAP.md), [decisions](DECISIONS.md) and the [audit](AUDIT.md) govern scope. Keep M05–M07 under verification. No gameplay, save format or protocol changes in this review.

## A route worth testing

A soldier fits a grenade pouch and a magazine pouch, stows both items, then moves the loaded vest to another character. An injured driver needs assistance. Another crew member takes control and drives the loaded carrier over wet ground. The carrier loses an external rack, breaks a fence and damages one bay of a shed. Smoke crosses the opening. Another player joins. Reload the checkpoint, clear the rubble and repair damage in place. Count every item, operator, obstacle and working connection at each transition. Repeat with a renamed, model-free community package.

## Findings and alternatives

1. **Compile definitions once.** [Assembly](../../src/content/assembly.hpp) already resolves names and orders sources before consumers. [Content](../../src/range/content.hpp) then flattens important relationships into one vehicle specification. Keep the public package pipeline and the [session bindings](../../src/range/bindings.hpp). Compile each reusable definition to shared arrays of typed parts, ports, local anchors, sections and dependencies. Resolve names and units at load, keep persistent identifiers separate from runtime indices. Reject ambiguous defaults, missing inputs and unsupported feedback with the exact part path. Allow several consumers of one source without duplicating its output. Keep only changing values per instance. [Unity's immutable blob data](https://docs.unity.cn/Packages/com.unity.entities%401.0/manual/blob-assets-concept.html) illustrates this separation. A general scripting loop over every part would add dispatch and lookup costs to continuous work. No ECS rewrite or new dependency proposed.

2. **One physical owner per item.** [Equipment](../../src/range/equipment.hpp) scans all items for used volume and wearer load. Its medical pouch has special mass accounting. The general wearer check only follows one parent. [Inventory](../../src/range/inventory.hpp) already validates moves and ammunition. Keep that authority. Give each fitted pouch a real contents location and typed limits. Display the union in its host. Prefer an accessible matching dedicated location, then ordinary storage if allowed. Allow explicit selection. A full vest with a free magazine pouch must still refuse a grenade. Move detached pouches with contents intact. Validate destination, cycles, both sides of swaps and mount permissions before committing. Count actual rounds, chamber, wet mass and attachments once. Separate carrying effort from physical mass. Compare a direct walk against cached child totals invalidated up both owner paths. Avoid maintaining a second inventory. [Lyra](https://dev.epicgames.com/documentation/unreal-engine/lyra-inventory-and-equipment-in-unreal-engine) separates definition, possession and equipped behaviour. Our physical instance survives unequipping and transfer.

3. **One action decision for every controller.** Keep [M04 reservations](../../src/game/characters/actions.hpp), [care](../../src/range/care.hpp), [rescue](../../src/range/rescue.hpp) and [physical handling](../../src/range/object_control.hpp). Replace the five-entry treatment table with validated entries bound to supported effects. Offer, reserve, validate again, commit a physical step and release. Use stable IDs for targets and supplies. Keep reasons for slower or blocked actions visible within observation permissions. Derive ability from injury, available hands, load, posture and exposure. Schedule inactive or predictable work at its next threshold only after equivalence tests. Respond immediately to changed conditions. Keep Space, wheel selection, self-care click, R and X. Preserve consent. No assisted walking, two-person carrying, stretchers or weapon maintenance in this change. [Epic's action lifecycle](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-gameplay-abilities-in-unreal-engine), [ACE medical](https://ace3.acemod.org/wiki/framework/medical-framework) and [ACE carrying](https://ace3.acemod.org/wiki/framework/dragging-framework) offer useful patterns. Reuse our existing actions and capability checks.

4. **Make ground vehicles pay for active work.** [Crew](../../src/range/crew.hpp) scans the roster for each vehicle, including a second pass for cabin mass. Both seated and walking occupants use 79 kg even though [walking](../../src/range/world.hpp) reads the character profile. Resolve orders once and maintain occupied station and cabin membership. Update mass moments on changes, including moving passengers and consumed fuel. Compare to full recomputation. [VehiclePhysics](../../src/range/vehicle.cpp) enters the whole fleet path once rigs exist. Separate parked, starting, moving and settling measurements. Keep contacts and suspension live when necessary. Wake on support loss, terrain revision, fluid, force, boarding, cargo or damage. Compare to always-awake results. [Simulation islands](https://box2d.org/posts/2023/10/simulation-islands/) explain why sleeping bodies need coherent wake-up. Jolt stays the solver.

   The adapter requires paired 4/6/8 wheels. [VehicleSpec](../../src/range/vehicle.hpp) reserves eight wheels, ten seats and 24 collision modules. Placement caps the fleet at 64 and the roster at 256. The bundled Jolt 5.3.0 VehicleDifferential.h accepts a missing wheel on either side. That removes one obstacle to an odd layout. It proves neither steering nor load distribution. Test a six-wheel paired vehicle, an asymmetric three-wheel vehicle and a tracked test rig using Jolt's TrackedVehicleController. Use authored contact spans for track pressure. Avoid simulating individual links. Check each fixed array in physics, controls, queries, network, save and presentation before lifting the corresponding restriction. Retain explicit memory and validation safeguards. [Chaos Modular Vehicles](https://dev.epicgames.com/documentation/unreal-engine/chaos-modular-vehicles-overview) illustrates runtime assemblies. Keep functional links separate from physical parentage so a surviving section may still lose power.

5. **Separate failure, breakage and repair.** Use shared authored sections for vehicles, doors, trees, fences, bridges and buildings. Intact sections share a body. Re-evaluate changed supports and spans locally before deciding which islands detach. Connectivity alone cannot establish load capacity. [Blast](https://docs.omniverse.nvidia.com/kit/docs/blast-sdk/latest/docs/api/introduction.html) describes splitting disconnected groups. [Chaos](https://dev.epicgames.com/documentation/unreal-engine/destruction-overview) demonstrates authored fracture. Use these ideas with Jolt. Compare rebuilding a compound on rare breaks with MutableCompoundShape edits using RemoveShape, AdjustCenterOfMass and NotifyShapeChanged. Never mutate a shape shared by another instance. Prepare replacement geometry and references first. Commit ownership, centres, inertia, velocities, severed connections, control releases, collision and cargo once. Preserve the intact state if preparation fails. Permit a damaged part to remain attached. Repair in place. Major reconstruction requires mission permission and must leave recovered pieces and cargo accounted for. Keep settled rubble physical. Combine shapes only when gaps, supports and later removal survive.

6. **Share physical effects and publish once.** [Projectiles](../../src/range/projectiles.hpp) has seven slots per collection and throws on reuse of a live slot. Test reusable active storage against fixed storage, with stable first-contact order. Keep gameplay fragments independent of cosmetic particles. [Smoke](../../src/range/smoke.hpp) currently prepares a renderer field for one range site. Start with bounded local smoke and dust volumes, wind and material-dependent attenuation along the same M06 queries used by sensors. Compare integrated density through openings to a fine reference. Switch to local cells where a simple volume leaks through walls. [GPU Gems](https://developer.nvidia.com/gpugems/gpugems3/part-v-physics-simulation/chapter-30-real-time-simulation-and-rendering-3d-fluids) shows the additional grid and boundary work of a full fluid solution. A headless server must not need it. Schedule burning cells locally, reacting to moisture, wind and rain. Keep wider spread mission-controlled. Check water entry and buoyancy with [Jolt 5.3](https://jrouwe.github.io/JoltPhysicsDocs/5.3.0/class_body.html). Publish changed geometry, hazards and affected route bounds together. Recheck sleep and interest independently. M05 controls permitted views, M06 exact queries and M07 durable identities. No damage, blockage or visibility decision depends on the camera.

## Proposed implementation order

Use four internal checkpoints. Keep the existing game playable at each checkpoint. Every new state change includes authority, filtered disclosure, save, restore and failure tests in its own stage. Run focused Linux comparisons throughout. Reserve the owner benchmark pair for the end of M08.

### A · Contracts and cost

1. Freeze the baseline, existing M04–M07 fixtures and representative saves. Reproduce current wearer, seating and component limits with test packages.
2. Turn [components.cpp](../../tests/acceptance/components.cpp) into a working original, renamed and model-free comparison. Add per-character, per-vehicle and per-change work counters to diagnostics only.
3. Extend the existing compiler with typed links, distinct physical ownership, stable section IDs, bounds, units and actionable validation.
4. Bind shared immutable definitions to compact live state. Compare direct scans and changed-state updates. Keep the simpler winner for each workload.
5. Define versioned state records, compatibility checks, authorised observations and migration on copies before changing live layouts. Reject missing providers or ambiguous conversions.
6. Establish deterministic action phases, conflict resolution and refusal reasons for local, AI and remote input. Reuse M04 control generations.

### B · People and equipment

7. Resolve one owner per item. Check nested moves, mass, access cost, volume and cycles against a simple reference.
8. Add typed equipment mounts and pouch capacities. Prove loaded removal, swapping, looting and failed transfers conserve ownership.
9. Migrate reload, attachment and repacking steps. Preserve chamber state and cartridge order through interruption. Measure active projectiles and replace the seven-slot assumption with checked reusable storage.
10. Share character mass, exertion, exposure, posture, functional injury and hand availability across movement, doors, handling and vehicle access. Check optional systems disabled.
11. Move medical procedures and recovery policies into validated profiles. Exercise examination, treatment cancellation, evacuation, unconsciousness, death and authority handover.
12. Exercise rescue, emergency release, carried objects, doors and blocked paths. Verify identity and access after a save, transfer or disconnect.

### C · Ground vehicles and service

13. Resolve memberships once, including moving cabin loads. Migrate fixed seat, station and portal assumptions. Compare alternate control, mixed crews, blocked exits and a cabin above ten seats.
14. Compile fuel, power, heat, charging and transmission paths. Check no double-counting, loss of a source, isolation and restored supply.
15. Generalise paired and alternate wheel layouts through Jolt. Test tracked contact and one articulated connection. Keep automatic shifting. Repeat mud, slope, braking and steering routes.
16. Measure a shared fleet before and after active-set changes. Compare parked, one active, many active and settling. Exercise wake causes and active crossings under terrain edits.
17. Resolve local damage, covered areas, leaks and disabled controls. Atomically separate authored parts, attachments and stores. Test a loaded rack, wheel, door and nested wing-section fixture without requiring a flight model.
18. Add mission-defined in-place repair, servicing, towing and recovery checks. Validate workshop configuration changes and rollback with occupied seats or loaded mounts.

### D · World consequences and release checks

19. Reuse section changes for doors, fences, trees, floors and spans. Verify openings and local support loss. Publish changed bounds to collision, queries, path consumers and persistence.
20. Settle and move meaningful rubble. Check physical cover, identity, reactivation and retention after streaming and late join.
21. Separate blast pressure, gameplay fragments and local fire from visuals. Verify obstruction, fuel, wind, rain, spread permissions and disabled providers.
22. Share smoke and dust attenuation between authorised sensors and play. Exercise two sources, interiors and quality extremes. Test fluid entry, displacement and drag. Leave final graphics to M10.
23. Run the continuous route and fault injection with renamed assets, multiplayer loss, handover, save, fork and restore. Test beyond old fixture boundaries, including 65 vehicles and 257 characters. Remove only verified restrictions and redundant paths.
24. Compare equivalent completed work, publish regressions, outstanding cases and rollback. Run the two Windows benchmark routes covering M05–M08 before requesting closure.

## Questions for the owner

1. Approve four internal checkpoints and one combined M08 qualification. Keep the full Creator interface for M09, final rendering for M10 and aircraft flight dynamics separate from this ground milestone.
2. Prefer a compatible fitted pouch before ordinary storage. If removal has no legal destination, reject it and offer an explicit drop of the loaded pouch. Never spill or delete the contents automatically.
3. Reserve structural reconstruction for an authorised workshop by default. Basic and field repairs restore permitted function to attached parts. Let missions explicitly permit a mobile workshop or different reconstruction rules.

## Measurement and stop conditions

Use Standard first (32 players, 100 active AI, 20 ground vehicles), then Large and Stress as workloads permit. Report unsupported combinations and missing aircraft separately. Retain 100 Hz, a provisional 4 GiB combined resident target and fixed 1080p settings on the 8 GiB minimum. Record per-stage p50/p95/p99, worst consecutive misses, tick debt, allocations, peak memory, wake counts, active contacts, bytes, joins and save waits. Separate host plus player, headless and client. Include quiet, dense, high-change and mod-heavy cases. Compare shared fleets of 1, 5, 20, 50 and 150 against equivalent work. Keep direct reference checks for mass, support and exact hits.

Stop on duplicate identities, changed outcomes through sleep or camera movement, leaked information, dropped commands, recurring stalls or unsafe migration. Keep the previous tested package, executable and untouched checkpoint. Roll back matching peers together. Resolve material trade-offs with the owner before replacing the reference.

## Pre-change Linux probes

Rebuilt [mobility.cpp](../../tests/mobility.cpp) and [vehicle_cost.cpp](../../tests/vehicle_cost.cpp) against the existing native adapters at a8bc8f2. Single runs on shared AMD EPYC 9V74, GCC 14.2 C++20 -O1, Jolt adapter -O2, no renderer. Mobility pinned to CPU 3, cost to CPU 2. Runs overlap. These are reference observations, with no Windows FPS projection.

| Mobility fixture | Drive ticks | Finish z (m) | Minimum m/s after tick 400 | Bogged |
|---|---:|---:|---:|---|
| Ordinary, default | 5,822 | 170.012 | 5.98 | No |
| Mixed, default | 5,825 | 170.005 | 5.92 | No |
| Mixed, low range, reduced pressure, lock | 5,761 | 170.035 | 5.91 | No |
| Island, default | 10,692 | 456.049 | 5.92 | No |

The scripted crew and throttle completed each route. This cannot establish how every off-road path behaves.

| Independent worlds | Parked µs per batch tick | First active ms per world | Driving ms per batch tick |
|---:|---:|---:|---:|
| 1 | 0.033 | 7.54 | 0.104 |
| 10 | 0.730 | 10.27 | 1.006 |
| 50 | 2.178 | 14.47 | 5.354 |
| 100 | 4.369 | 12.58 | 13.193 |
| 250 | 12.653 | 12.18 | 32.853 |

Each vehicle has an independent grid and collision world. Parked covers 1,000 ticks before initialisation. First activation includes one-time scene preparation. Driving covers 300 ticks. All vehicles matched their reference and ended at z=40.2548 m. The cost of one live shared fleet, steady-state parking after motion and character workloads remains unmeasured here. Measure cold preparation separately before moving any work into the loading screen.
