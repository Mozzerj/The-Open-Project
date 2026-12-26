# M08 stage 16 · Active vehicle physics

26 December 2026 · **Hold stage 17.** Large fleets still miss consecutive 10 ms deadlines. No new gameplay or content format. Keep matching builds and restore the previous executable and packages at `b111b61` together for rollback. M08 remains open.

## Approved sequence and findings

1. Preserve the original serial [adapter](https://github.com/Mozzerj/The-Open-Project/blob/b111b61/src/range/vehicle.cpp) as reference. Use the same pinned Jolt 5.3 library, controls and test harness.
2. Compile the adapter with `-DTOP_FLEET_PROFILE` for collision preparation, control input, wheel casts, remaining physics update and readback. Leave those probes out of production.
3. Record thread CPU per tick alongside wall percentiles. The CPU mean includes input construction. Worker CPU is excluded from this clock. A difference between mean CPU and median elapsed time cannot quantify scheduling delay.
4. Run [fleet](../../tests/acceptance/fleet.cpp) over flat ground, uneven mesh, deforming mud and a moving box. Hash suspension every tenth tick on the three short routes and include the final saved bed in mud.
5. Derive load from the 10 ms tick divided by four collision steps. Keep forces, timings and substep count fixed.
6. Resolve firm-ground coefficients once per world sync using the installed materials. No content ID checks.
7. Share one soil sample within a pressure evaluation. Resample after each call so weather, soil and load remain live.
8. Reuse force, footprint and direction within a wheel readback. Keep scratch storage outside the wheel loop.
9. Bound all authored mounts in chassis space. Expand by full travel, radius, half width and 5 cm rounding allowance, then transform into world space.
10. Gather nearby bodies once per chassis per substep, excluding self. A second candidate ends the search.
11. Retain each wheel's transform, full travel, closest hit, penetration normal and contact point. No decimated casts. The earlier reduced-frequency trial changed suspension results.
12. Check the moving box and the mud boundary. Of 6,720 casts per fixture, 4,752 took the direct path around the box, zero in the multi-surface mud fixture and all on the uneven mesh.
13. Call Jolt's transformed shape cast directly for a unique static mesh or heightfield. Match the pinned cylinder convex radius, shrunken shape and deepest-point options. Review these assumptions on Jolt upgrades.
14. Fall back to the stock cylinder tester on mixed candidates, sensors, moving objects, unsupported shapes, absent targets or staggered wheel tests. A miss on the sole eligible shape is a real miss.
15. Reuse the embedded cylinder and local bounds per rig. Current wheel dimensions are shared across the rig. Rebuild on spec replacement. Per-wheel dimensions would require separate geometry.
16. Refresh candidate IDs on wheel zero each substep in Jolt's ordered traversal. Resolve bodies inside the callback. Only the immutable sector can reuse a sleeping hit with identical origin, direction and rotation and a clear sweep. Exercise a parked rig over an externally edited bed in [components](../../tests/acceptance/components.cpp).
17. At 20 driving, the diagnostic measured 320 wheel casts and 80 shared searches per tick. Timed casts averaged 598 µs, other update work 575 µs, input 3.3 µs and readback 19.7 µs. The earlier instrumented cast mean was 739 µs. Shared searches and sleeping checks sit in other update work. That bucket includes suspension and solver work and cannot isolate either.
18. Retest a temporary three-worker Jolt pool above 49 active bodies under the existing process budget. At 150 driving, medians were 4.99 and 6.05 ms and p95 was 14.79 and 12.79 ms. Both runs missed eight consecutive ticks while driving. The second wake missed 24 in a row. Keep serial execution. The trial code is excluded.
19. Check state signatures, handling, terrain persistence, damage, saves, package parity and LAN as detailed below.
20. Publish the comparison, preserve the reference and keep the gameplay stop in place. Qualify sustained deadlines before proceeding.

## Linux measurements

[All ten serial sweeps](m08-contacts.csv) on a shared EPYC host. GCC 14.2, C++20, harness and Jolt at -O1, adapters at -O2, probes off. Each pair used the same logical core. Order was reference then candidate on core 2, ABBA on core 2 during concurrent work, candidate then reference on core 6 and reference then candidate on core 5. A is the reference. The harness runs the [seven workload phases](m08.md#linux-comparisons) in order. Each all-driving interval covers 200 ticks, first tick included. These are solver fixtures, including counts above the current public placement limit.

Each value below is the median of five per-run statistics in milliseconds for all driving. Lower is better. CPU is the mean thread CPU time within that phase, aggregated in the same way. Raw CSV times use microseconds.

| Vehicles | Reference p50 | Revised p50 | Time saved | Revised p95 | Revised p99 | Revised CPU | Provisional p50 |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0.063 | 0.059 | 6.2% | 0.084 | 0.105 | 0.067 | — |
| 5 | 0.309 | 0.264 | 14.5% | 0.296 | 0.339 | 0.276 | 0.15 |
| 20 | 1.227 | 1.060 | 13.6% | 1.209 | 3.481 | 1.075 | 0.60 |
| 50 | 3.208 | 2.704 | 15.7% | 3.142 | 5.455 | 2.834 | 1.50 |
| 150 | 9.884 | 9.295 | 6.0% | 18.362 | 74.616 | 12.095 | 4.50 |

**Regression and stop.** At 150 driving, p95 improved from 23.46 ms but p99 increased from 48.81 ms. Thread CPU rose from 11.61 ms. The longest consecutive driving miss streak fell from 123 to 48, while wake worsened from 55 to 79. Median rest fell from 2.47 to 1.84 ms and restart from 10.42 to 8.57 ms. The provisional targets remain unmet. No extrapolation to FPS, sustained battle sizes or Windows.

In the final two paired whole sweeps, process CPU including the harness fell from 22.12 to 19.02 s and 22.22 to 18.23 s. Peak RSS was 8,064 KiB in all four. A separate instrumented sweep took 18.24 CPU seconds. The difference from 18.23 s is within run variation. At 150 driving this probe recorded 600 searches, 2,400 direct sweeps, 4.56 ms in casts and 4.67 ms in remaining update per tick. Making contacts free would still leave comparable work to the entire provisional budget. Profile constraint solving and scheduling separately before considering further changes.

A separate 150-vehicle diagnostic sampled thread CPU around each step and recorded only wall times over 10 ms. In the 200-tick driving phase 73 reference and 29 revised ticks exceeded the limit. All of those ticks also consumed at least 10 ms of thread CPU. The slowest revised driving tick used 30.88 ms CPU in 45.08 ms elapsed. Scheduling alone does not explain the misses. This single diagnostic pair is excluded from the timing table.

## Verification and reproduction

Run `python tests/build.py --m08` for normal acceptance. For a comparison, build the reference adapter from a separate checkout at `b111b61` with its original headers. Link each adapter separately against the same current fleet harness and pinned Jolt library. From the project root capture each complete fleet execution to a separate log. The optional vehicle count argument is for investigation only. Run `python tests/compare_fleet.py reference.log candidate.log > comparison.csv`. Concatenated complete runs are supported. Compare within a toolchain. A missing phase or changed signature fails the check. Compile only the adapter with `-DTOP_FLEET_PROFILE` for detailed counters and keep those runs separate from normal timing.

All 38 checks per serial sweep matched, including saved mud and suspension signatures. Both worker trials matched all ten applicable checks. A deliberately changed signature failed comparison. [Mobility](../../tests/mobility.cpp) matched all four recorded route summaries including tick counts 5,822, 5,825, 5,761 and 10,692, wheel contact fractions, speed, drag and no bogging. Component checks covered three and six wheels, loss and recovery of engine power and a parked chassis settling after an external soil edit. Range checks covered 4×4 and 8×8 vehicles, replay, mixed contacts and soil persistence.

Campaign restore, recovery, timers and fork passed. Official and inherited Koivu packages produced identical vehicle trajectories and a modified engine changed fuel and temperature. The first LAN run failed the island movement threshold under concurrent load (0.236 m against a required >0.4 m). The exact cause remains unresolved. An unchanged rerun passed normal and impaired two-client suites, including island reconnect, modded handover, baseline repair and dedicated campaign restart. Use the pinned GameNetworkingSockets transport with loss unset and with `TOP_TEST_LOSS=1`. These checks used individually compiled Linux regression executables at -O0 and the optimised physics adapter.

The tests do not qualify sustained mixed terrain fleets, every wake source, long-term memory, public placement over 64 vehicles, hardware frame pacing or live hosted play. Retain the scheduled Windows pair after M08. No owner benchmark requested for this checkpoint.
