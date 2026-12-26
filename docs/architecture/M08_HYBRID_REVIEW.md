# M08 · Hybrid ground vehicle review

26 December 2026 · The owner approved all six recommendations and three experimental decisions. See the [implementation and evidence](../results/m08-hybrid.md). Production replacement requires review. Keep stage 17 on hold under the [M08 stop rule](M08_REVIEW.md). The [master](../MASTER_DESIGN.md) §§1–2, 5, 7–8, 10 and 13 govern this review.

## Where the work goes

The [adapter](../../src/range/vehicle.cpp) already mounts one rigid chassis with virtual wheels. In the pinned Jolt 5.3 source, VehicleCollisionTester.cpp selects contact geometry, VehicleConstraint.cpp solves suspension and WheeledVehicleController.cpp handles drive and tyre impulses. The engine translates suspension impulse into load for Soil, then publishes contact, slip, chassis and wheel state. [Persistence](../../src/engine/persistence/state.hpp) includes opaque Jolt constraint state. A different solver can change both handling and save layout.

The [Linux evidence](../results/m08-vehicles.md) includes a 150-vehicle diagnostic with 2,400 casts per tick, 4.56 ms in wheel casts and 4.67 ms elsewhere in the Jolt update. The latter includes shared queries and other work. We have no independent suspension cost yet. Even free casts leave more than the earlier provisional 4.5 ms allowance. The later 1.5 ms idea needs approximately 84% less time than the 9.295 ms median. Neither is demonstrated. The fixture is flat, headless and above the public placement limit.

## Evidence and alternatives

- [Jolt collision testers](https://jrouwe.github.io/JoltPhysics/class_vehicle_collision_tester.html) and the bundled source give us a replaceable contact query. A ray is a useful cost control. A sphere improves edge coverage but cannot represent actual wheel width and radius independently.
- [PhysX Vehicles](https://nvidia-omniverse.github.io/PhysX/physx/5.3.1/docs/Vehicles.html) separates road queries, suspension, tyres, drivetrain and rigid body integration. It describes low-speed oscillation and selective substeps. Use these design lessons with Jolt. Do not add another engine.
- [Project Chrono tyre models](https://api.projectchrono.org/9.0.0/wheeled_tire.html) distinguish flat-road point contacts from techniques for obstacle crossing. Test edges, ditches and uneven tracks explicitly. None of these sources predicts performance in this project.

## Six recommendations in test order

1. Freeze the current serial reference, controls and fixtures. Separate contact collection, suspension and tyre solving, chassis collision, integration, soil and readback. Measure the chassis-only cost in an isolated diagnostic with prescribed comparable motion. Never count a stripped-down run as a gameplay result.
2. Compare current cylinders, Jolt rays and spheres, then a direct support calculation on locally planar ground. Prove the full swept tyre footprint lies on one continuous, eligible surface using current collision geometry. Account for tyre width, orientation, travel and ground slope. Include classification costs. A single mesh ID cannot prove flatness.
3. Keep full Jolt cylinder sweeps for uncertain support, rough ruts, sharp edges, overlapping surfaces, obstacles and movable objects. Query the actual supporting deck on bridges. Test transitions for force spikes. Invalidate on edits, streaming, changed supports or rig changes. Keep 100 Hz and four substeps for the first comparison.
4. If measured constraint cost warrants it, separately prototype spring and damper forces with travel stops, anti-roll, wheel spin, combined braking and cornering grip and low-speed holding limited by available traction. Apply forces at their actual positions, with opposite reactions on dynamic supports. Keep Jolt chassis, impacts, inertia and rollovers. Apply each force once. Derive normal load directly for soil rather than reading a removed constraint. Preserve torque distribution, automatic shifting, fuel, damage and cargo effects. Do not maintain two live solvers.
5. Reuse public vehicle definitions and the existing soil path. Ground geometry, material, wheel load and slip must agree for grip, sinkage and persistent ruts. Use supported samples per side for a later tracked fixture. Share rules across AI, players, local and dedicated authority, stock and modded vehicles. No distance, camera or frame-rate switch. Lock the selected implementation per session. Keep test selection internal. Version any incompatible physics state and reject unsupported loads explicitly while preserving originals.
6. Compare completed work at 1, 5, 20, 50 and 150 vehicles, including parked, waking, towing where supported, mixed surfaces and crowded traffic. Report median, p95, p99, consecutive misses, thread and total CPU, scratch and peak memory. Repeat under contention. Require repeatable gains including tail behaviour. Retain the current solver if handling, authority or stability fails. Return for review before production replacement.

## Proposed acceptance

Keep exact same-build replay, save and restore, ownership, damage rules and package parity. Check multiplayer join, handover and recovery. For a changed contact model, compare gameplay outcomes across implementations. Start with a 5% tolerance on nonzero dry-road acceleration times, braking distances and steady turning radii. Use absolute checks near rest. Require no new creep on a holdable slope, false support, tunnelling, unexpected rollover or passable-to-stuck reversal on agreed fixtures. Check loaded and damaged 4×4 and 8×8 vehicles, three and six wheel mod assemblies, split grip, kerbs, bridge edges, landings, moving platforms, soil edits under parked wheels, snow, mud and bogs. Record missing fixtures separately. Do not change the reference tests to hide divergences.

## Approved decisions

1. Permit cheaper contact on proven smooth support with exact complex-contact fallback, superseding the full-cylinder requirement only in the experiment.
2. Keep the current tick and substeps. Gate the force-based prototype on measured need and review its evidence before replacing production physics.
3. Accept the proposed handling tolerances for cross-model comparison while retaining strict gameplay, persistence and authority checks. Treat timings as measurements until a viable budget is demonstrated.
