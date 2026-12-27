# Raycast vehicle comparison · 27 December 2026

The owner requested raycast wheels and spring suspension. The existing package already defines mount points, travel, wheel mass, dry mass, static sag and damping. Use one Jolt VehicleCollisionTesterRay per chassis with the existing independent springs, dampers, anti-roll bars, tyre friction and drivetrain. The stock and mod paths share the same solver for wheeled and tracked rigs. Retain rigid chassis collisions and physical detached wheels. The native builds now extract unmodified Jolt 5.3.0. The former cylinder patch, candidate caches and experimental hybrid solver are retired.

A ray measures support under the hub. Thin ledges and rocks can contact later than with a full tyre. A bare ray covered only 1.34 m on the 12.01 m Meridia drive because a single rut face can be steep. On deformable heightfields retain the hit depth and use the existing terrain gradient over a fifth of the radius each side, with a minimum interval of one 10 cm grid cell. Smaller intervals reversed the load response on the bog fixture. Mesh, bridge and moving-body hits retain their actual normals. A sharp drop beyond the nominal spring rebound distance releases the wheel for that tick. This approximates extension speed using spring energy at dry sag and wheel mass without another solver.

## Headless results

[Per-run data](vehicle-rays.csv) compare revision `1559307` with this change on a shared Linux AMD EPYC 9V74. GCC 14.2, C++20, O2 release adapter, O1 Jolt and harnesses, logical CPU 5. Run tests/acceptance/activation.cpp with the staged package manifest and bothnia.explore. The single case omits the support vehicle in the staged copy. Run tests/acceptance/fleet.cpp on the flat fixture. Use ABBA then AB for Meridia and ABBA for fleets. Entries are medians of per-run statistics in ms per tick. Start is a single tick in each run. Other builds and tests shared this host. Tail times include scheduling noise.

| Scenario | Cylinder p50 | Ray p50 | Cylinder p95 | Ray p95 | Cylinder p99 | Ray p99 |
|---|---:|---:|---:|---:|---:|---:|
| One, seat and start | 9.243 | 7.405 | — | — | — | — |
| One, idle in gear | 1.427 | 0.493 | 2.221 | 0.786 | 6.362 | 2.379 |
| One, driving | 1.475 | 0.777 | 2.115 | 1.014 | 17.315 | 4.503 |
| One, coasting | 1.477 | 0.872 | 1.716 | 1.091 | 3.294 | 4.688 |
| Two, driving | 2.174 | 0.791 | 3.071 | 1.507 | 7.575 | 6.037 |
| 50 driving | 2.403 | 1.506 | 2.729 | 2.081 | 6.429 | 3.700 |
| 150 driving | 7.612 | 4.311 | 12.909 | 5.908 | 42.035 | 8.443 |
| 150 resting | 1.451 | 1.578 | 1.766 | 1.728 | 1.818 | 2.104 |

Active driving improved. One-vehicle coasting p99 and the 150-resting median and p99 regressed. Sleeping suspension uses Jolt's staggered checks once per wheel per tick. The 150-resting mean thread CPU averaged 1.54 ms before and 1.52 ms after. The provisional 2.5 ms driving and 0.1 ms resting fleet targets remain open. The 150-vehicle diagnostic exceeds the public placement limit. These are simulation measurements. Windows FPS, GPU waits, memory over long sessions and human steering feel remain unverified.

## Behaviour checks

- Keep the 100 Hz clock and four collision substeps. One substep changed 4×4 acceleration from 156 to 174 ticks, beyond 5%. Two substeps changed the obstacle endpoint by 0.595 m. Four held it within 0.010 m. A separate instrumented drive counted 16,000 rays over 500 ticks for eight active wheels, one per wheel per substep.
- Across the six dry-road handling rows for standard, loaded and damaged 4×4 and 8×8 vehicles, maximum changes were 0.53% acceleration time, 1.08% braking distance and 1.58% turning radius. The packaged reverse-to-forward test took 41 ticks in both builds and ended at 10.28 versus 10.39 m/s. Moving platforms, road edges, slope hold, wheel lift, camera-only input and same-build replay passed.
- The Meridia drive travelled 12.01 versus 12.24 m. Coasting travelled 11.16 versus 12.16 m and the following braking phase 0.16 versus 0.27 m. Deep bogs still stopped the truck. The soil drive test's unloaded bog rut grew from 519 to 727 mm. A point contact can settle farther into soft ground. The unpowered 550 kg cargo case sank deeper than the empty truck. Inflation, wheel spin and persistent terrain checks passed.
- Fleet signatures repeated within each model for all 38 workloads. Cross-model trajectories differ. Three and six wheel mod assemblies, broken tracks, detached parts, repair, trailers and winching passed. A moving 8×8 truck and its opaque suspension record saved by the cylinder build loaded on both builds. Immediately reserialised suspension bytes agreed between the two readers. Both continued driving for another 100 ticks. Changes in future motion are expected.
- Dedicated loopback passed with and without simulated packet loss, including modded handover, reconnect and recovery. The LAN compatibility fingerprint identifies ray suspension. Rebuild clients and server together. No package or save layout change. For rollback keep the earlier build and an untouched save copy.

## Other systems reviewed

ObjectPhysics::sweep tests every 8 mm of travel and scans solids and other objects each time. Collapse::tick performs six passes over six points with solid and dynamic object checks. Rescue::fits repeats collision scans for up to eleven body points per candidate. Measure nearby candidates against those loops before changing contact tests. Retain thin obstacle blocking, stable contact order and safe placement. The sediment passes in koivu.hpp run during terrain generation. None of these observations establishes a live vehicle bottleneck.
