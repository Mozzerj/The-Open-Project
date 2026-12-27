# Vehicle activation V01–V05 · 27 December 2026

Historical benchmark. Use revision `1559307` to reproduce the retired cylinder and hybrid tools. See the [raycast comparison](vehicle-rays.md) for the current model.

The [original investigation](vehicle-activation.md) identified repeated cylinder sweeps and a burst of collision preparation. The approved work keeps 100 Hz, four substeps, full tyres and the same vehicle and terrain definitions for stock and mod packages. It adds no content switch or new save or network field.

## Meridia CPU measurements

Milliseconds per headless simulation tick, median of each run's percentile. The seat row measures a single activation tick per run. Six runs per build with only the primary vehicle, two per build with both packaged vehicles. See [per-run results](vehicle-v05.csv).

| One vehicle | Original p50 | V05 p50 | Original p95 | V05 p95 | Original p99 | V05 p99 |
|---|---:|---:|---:|---:|---:|---:|
| Parked before entry | 0.029 | 0.029 | 0.049 | 0.073 | 0.106 | 1.668 |
| Seat and start | 29.048 | 9.053 | — | — | — | — |
| Engine idle in gear | 2.145 | 1.557 | 2.495 | 1.943 | 3.674 | 5.765 |
| Drive | 2.500 | 1.586 | 2.875 | 2.252 | 5.202 | 5.488 |
| Coast | 2.669 | 1.735 | 3.479 | 2.230 | 15.504 | 6.325 |
| Brake | 2.311 | 1.404 | 2.716 | 1.933 | 4.035 | 3.138 |
| Reverse | 2.456 | 1.588 | 3.013 | 2.170 | 3.894 | 5.982 |

The normal two-vehicle scene changed from 42.16 to 12.60 ms on activation and from 3.38 to 2.23 ms at driving p50. Activation can still exceed the 10 ms simulation budget. Some cost moved to earlier parked ticks. One-vehicle idle, driving and reverse p99 increased despite better p95. Host contention varied across runs and the cause of these tails remains unresolved. Do not infer Windows frame rate.

## Implementation order

1. **V01** identifies an unambiguous field per wheel when the chassis spans several bodies. Ambiguous contacts keep the normal Jolt query. This alone only resolved 4,993 of 16,000 driving casts directly.
2. **V02** rejects triangles outside a conservative swept cylinder before the exact Jolt test. The remaining triangles retain traversal order, closest-hit handling and contact generation. Unsupported scales and degenerate directions keep the original path. Both builds prepare the same extracted Jolt 5.3.0 source. The pinned archive stays unchanged. Recheck the guarded insertion points and differential test on dependency upgrades.
3. **V03** cooks at most one pending regional field per cold tick. The one-vehicle run moved 78,732 samples out of activation. Body insertion waits until needed. A cold start, restore or intervening edit still completes required work synchronously before use.
4. **V04** allows a settled, parked neutral vehicle at idle to sleep while fuel, charge and temperature advance. Driving controls, moving support and changed ground still matter. View input cannot wake a chassis. Sleeping hits require matching geometry and support with no competing bodies. Ground writes and removals invalidate cached hits.
5. **V05** shares route and column samples within soil evaluation and reuses pressure and snow inputs. Region membership uses bounds without querying full material data.

## Verification and limits

Use the [same staged reproduction](vehicle-activation.md) on 03e784b and ebaf790. Build tests/acceptance/activation.cpp against each revision's vehicle adapter, Jolt and mission script libraries. Run from the staged directory with arguments `assets/package.json bothnia.explore`. Alternate builds on one CPU. Exclude signature generation from timing. All phase signatures over suspension data and saved soil, plus distances, matched. Timings precede the separate effects merge and camera-only wake guard. The integrated two-vehicle run also completed and the camera guard preserved its signatures.

Compile tests/wheel_casts.cpp standalone with the Jolt headers, C++20, NDEBUG and pthread. Link the same object separately against clean and prepared Jolt. Compare stdout byte for byte on the same toolchain. All 12,000 seeded casts matched, including 2,352 misses. The test emits hit fraction, subshape, contact point and penetration axis.

Heightfield preparation with edits, neutral sleep and wake, ground disturbance, stock and copied package handling, damage, service, towing, campaign restore, range and LAN loopback passed. The fleet comparison matched all 38 state and motion rows. The 150-vehicle all-active p50 changed from 6.68 to 6.79 ms and p99 from 15.78 to 11.99 ms in a single pair. Fleet qualification remains open.

Rebuild the client and server together. The first build recompiles Jolt. For rollback restore the previous source and rebuild with a clean Jolt output directory. Recheck the staged Windows benchmark at unchanged settings for frame times, backlog, rendering waits and activation spikes. Memory peaks, long sessions, profiling overhead and combined host/client cost remain unqualified for this change.
