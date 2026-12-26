# M06 · Spatial queries and collision

26 December 2026 · Reviewed at 1190e7c. The owner approved all six recommendations and fourteen stages. See [implementation and evidence](../results/m06.md). [M05](../results/m05.md) remains in verification. [Master §§2, 8, 10, 13](../MASTER_DESIGN.md), [roadmap](../ROADMAP.md), [decisions](DECISIONS.md) and [layout](LAYOUT.md) govern the work.

## Evidence

Rebuilt [the point fixture](../../tests/spatial.cpp) on Linux x86-64, GCC 14.2, C++20 -O2. Nine processes each used 4,096 points, 4,096 radius queries and a dependent scoring stage. Radius 120 and cell width 96 are fixture units. Entries are medians in ms. Indexed times include the measured index build per run. Full runs always precede indexed runs in this fixture. All ordered results and scores matched.

| Layout | Results | Scan | Inline index | Four workers |
|---|---:|---:|---:|---:|
| Dispersed | 26,940 | 45.385 | 5.784 | 3.412 |
| Every third point moved | 25,226 | 41.683 | 5.416 | 4.643 |
| 1,024 points replaced in a cluster | 1,074,590 | 77.539 | 12.171 | 13.523 |

The separate reuse check grew list capacity from 286,080 to 8,675,712 bytes, had zero resizes on the repeated dense frame and returned to 268,808 bytes on dispersal. Avoid storing all pairs when the caller needs only the first blocker. These measurements establish a point-query opportunity. They do not predict battle FPS, moving shape performance or a universal worker threshold.

### Moving observer diagnostic

Temporary CPU-only probe using the same trial rosters as [the M05 runner](../../tests/measure_m05.py), GCC 14.2 -O2 pinned to CPU 3. Use the first network slot with other actors stationary. Alternate ten pairs. In each block discard one warm-up and average 50 samples. Hold the observer fixed or move from the original pose by 0.002 m times the sample number on X before candidate preparation. Leave the contact tick fixed. Time preparation, gathering with the current static-ray cache, snapshot encoding and delta construction against a fixed baseline. Exclude relocation, transport, gameplay and rendering. Values are medians of block means in microseconds. Stage medians need not sum to total medians.

| Roster | Stationary total | Moving total | Stationary gather | Moving gather |
|---|---:|---:|---:|---:|
| 3 | 58.52 | 87.40 | 49.91 | 64.02 |
| 32 | 124.78 | 389.61 | 94.62 | 352.81 |
| 100 | 365.05 | 1170.40 | 226.70 | 1070.66 |
| 200 | 424.86 | 1866.66 | 298.65 | 1700.23 |

Movement invalidates exact eye reuse. Gathering includes more than triangle traversal. Isolate costs before selecting an index. Never round the eye to retain a previous visibility permission. This run describes one synthetic scene and one audience.

## Six recommendations

1. **Keep exact queries authoritative.** Preserve [Queries](../../src/range/queries.hpp) and [projectile segments](../../src/range/projectiles.hpp) as references. Return a boolean, closest hit or ordered set according to caller needs. Preserve endpoint inclusion, origin inside a shape, ignored self, contact normals, parts, materials and current tie order. Early exit only for boolean queries. Keep stable IDs and validate generations after removal or streaming.
2. **Start with static sight.** [Sight](../../src/range/sight.hpp) checks every 32-triangle batch bound per ray. Trial a compact bounding volume hierarchy over existing batches per resident region. A missed parent can reject its descendants as described by [PBRT](https://www.pbr-book.org/4ed/Primitives_and_Intersection_Acceleration/Bounding_Volume_Hierarchies). Preserve exact triangle and outer terrain tests. Compare build time, bytes, first use, moving eyes and long empty rays with the flat scan. Keep the direct path for small scenes. Use the same loader and immutable collision data for official and modded geometry, including data-only assets.
3. **Use conservative moving bounds.** [Spatial](../../src/spatial.hpp) indexes points in X/Z and tests 3D distance. Reuse its ordering, overflow handling and direct fallback. Compare flat bounds with multi-cell registration for people, carried pairs, [doors and objects](../../src/range/object_physics.hpp) and [vehicles](../../src/range/crew.hpp). Cover the whole swept extent, including rotating corners, deduplicate before exact tests and account for stacked floors. [NVIDIA](https://developer.nvidia.com/gpugems/gpugems3/part-v-physics-simulation/chapter-32-broad-phase-collision-detection-cuda) describes grid size disparities. Compare a short oversized list first. Only trial a [dynamic tree](https://box2d.org/documentation/md_collision.html) if maintenance and long sweeps justify it. No new dependency.
4. **Keep Jolt and terrain ownership.** Use the existing [adapter](../../src/range/vehicle.cpp) for physical response. Compare Jolt [broad](https://jrouwe.github.io/JoltPhysicsDocs/5.3.0/class_broad_phase_query.html) and [precise](https://jrouwe.github.io/JoltPhysicsDocs/5.3.0/class_narrow_phase_query.html) queries for bodies it owns. Preserve the current dirty block border, [height updates](https://jrouwe.github.io/JoltPhysicsDocs/5.3.0/class_height_field_shape.html), notification and full refresh after skipped edits or restored regions. Test seam crossings against [heightfield](../../tests/heightfield.cpp). Never depend on rendered terrain or assume an unloaded region is empty.
5. **Share work across users at the same revision.** Reuse conservative bounds across collision, interactions, projectiles, AI and [network observations](../../src/range/observations.hpp). Keep viewer permissions separate. Publish after relevant movement, injury, destruction and door changes. [Actors](../../src/range/actors.hpp) can change between two shots in the same tick. Invalidate before the next dependent query. Maintain the independent reference for comparison and fall back on absent or stale acceleration data when authoritative shapes are available.
6. **Budget from measured total work.** Reuse scratch buffers. Compare rebuild and incremental update. Keep small work inline. Batch independent reads only after measured gains including worker waits, stable merge, queueing, contention and host frame pacing. No reduced simulation accuracy, range cuts, hidden-information shortcuts or new population caps.

## Proposed order

1. Freeze M05 permitted outputs, contacts and benchmark inputs. Record CPU, allocations, scratch capacity and waits.
2. Build the [crowds acceptance fixture](../../tests/acceptance/crowds.cpp) with ordinary, crowded, large and cross-cell cases. Exercise equivalent official and mod profiles.
3. Specify hit ordering, filters, revisions and the independent exhaustive oracle. Test equal-distance ties and stale handles.
4. Measure static query rejection, candidate counts and preparation separately for short interactions, moving sight lines and long rays.
5. Trial the static hierarchy. Include region load and release costs. Verify against direct triangles.
6. Reuse shared body envelopes. Test dense doors, posture, casualty motion and immediate injury changes.
7. Trial dynamic cell queries with full extent, negative coordinates, vertical overlap and oversized bodies.
8. Integrate movement, clearance, object handling, crew and door operations with exact rechecks.
9. Verify projectile sweeps, hit order, support and material equivalence at speed.
10. Compare Jolt-owned queries and verify terrain edits, region seams and restore behaviour.
11. Integrate observation and AI readers. Repeat hidden-state, camera and revocation tests.
12. Compare inline and bounded worker batches. Keep only improvements that preserve all results.
13. Recheck streaming, memory recovery, replay, latency, loss and regression fixtures. Report real and synthetic scales separately.
14. Publish matched results, limitations and rollback. Retain the old revision and compatible content. No protocol change proposed.

Use at least five alternating matched pairs and record p50/p95/p99, worst frames and tick debt. Include construction, updates, sorting, allocations and retained bytes. Reject missed contacts, excess disclosure and changed gameplay. Agree numeric tolerances before physical comparisons. Follow the [testing cadence](../../AGENTS.md#permanent-testing-cadence). The next routine Windows pair remains after M08.
