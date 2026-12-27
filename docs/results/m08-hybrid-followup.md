# M08 · Hybrid vehicle follow-up

Historical benchmark. Use revision `1559307` to reproduce the retired cylinder and hybrid tools. See the [raycast comparison](vehicle-rays.md) for the current model.

26 December 2026 · Based on `63e2698` and the [first experiment](m08-hybrid.md).
**Keep stock as the default.** The owner approved conditional promotion after
all gates pass. The fleet still misses deadlines. M08 stage 17 stays on hold.

## Ordered work and findings

1. Kept the serial, contact-only and force builds isolated. The prior revision is the rollback for all three. Same 100 Hz authority, four collision steps, single-thread Jolt 5.3.0.
2. Added diagnostic support-query and force timers alongside update, input, collision and readback. Nested times overlap. Compile the adapter with `TOP_FLEET_PROFILE` for the [fleet probe](../../tests/acceptance/fleet.cpp). Keep those counters out of comparison builds.
3. Recorded selection changes, force steps, first wheel load, slip and drive impulse. Replayed the obstacle with the same controls and with the obstacle removed to isolate acceleration drift.
4. Included angular response around the loaded centre of mass in longitudinal effective mass. Sequential impulses alone worsened the obstacle endpoint from 32.5 cm to 41.4 cm away from stock.
5. Evaluated all tyre impulses against the same chassis state, then applied total linear and angular impulse. The gap fell to 24.5 cm.
6. Left launch through 3 m/s, braking, compression stops and uncertain contacts with Jolt. The gap fell to 5.7 cm. Waiting to 5 m/s reached 4.4 cm but gave up more of the steady driving path. The no-obstacle gap fell from about 62 cm to 6.9 cm. Residual error remains.
7. Added explicit start and end poses for continuous moving supports. The handling suite checks riding and entering a moving deck and stability near crossing proxies. Anonymous collision snapshots still have no inferred velocity. A real moving platform must supply its motion.
8. [Handling](../../tests/acceptance/handling.cpp) passed acceleration, braking and turn-radius comparisons for four and eight wheels, unladen, with 500 kg and with a damaged wheel. Worst hybrid deviation was 1.71% (loaded four-wheel turning). Tested moving restore for 100 further ticks and rejected changed experimental model tags.
9. Added per-tick vehicle cost percentiles to [mobility](../../tests/mobility.cpp). Meridia reached 456.049 m after 10,692 drive ticks. One pre-cache run measured 3.47 ms median and 13.13 ms p99.
10. Cached only geometry from resident cooked Jolt heightfields. Friction, pressure, slip, weather and load still come from live state.
11. One 1 m trial measured 3.36 ms median and 12.45 ms p99. One 2 m trial measured 3.37 and 11.07 ms. Identical reported route metrics. Chose 2 m for 16 cells instead of 64 per 8 m patch (256 vs 1,024 bytes of cell data). The timing difference alone is inconclusive.
12. Accept planar contact only after checking every cooked sample against the plane, full swept coverage, normal and a confirming shape hit. Keep the cylinder fallback on holes, edges, sharp changes and competing bodies.
13. A swept wheel crossing a patch boundary uses detailed contact. Regional soil lookup checks the owning cell first and retains seam fallback.
14. Height uploads invalidate intersecting cells plus a quantisation halo. Recreated fields start uncached. Restore uses authoritative soil and the existing edit history.
15. Ordinary, mixed, mode 7 and island drives finished in 5,822, 5,825, 5,761 and 10,692 drive ticks. The repeated island trial measured 3.51 ms median and 16.23 ms p99 under concurrent work. No proven island speedup. Range checks covered seams, uneven ground and soil persistence. The separate deep-soil fixture below deliberately bogs.
16. Classify driving, settling, stationary powered and sleeping rigs in the authority. No camera, ownership or distance selection.
17. Wake sleeping bodies near uploaded terrain using bounds derived from hulls, suspension mounts, travel, radius and width. Tested an external edit across an 8 m seam under a parked rig.
18. The force build skips inactive callbacks only after checking the suspension envelope for the same immutable sector. Keep collision and contact work for mutable soil and uncertain support. A diagnostic rest tick still had one active vehicle and 149 sleeping.
19. A parked idling engine in neutral can sleep physically. Fuel, heat and charge continue. Tested idle followed by drive. Engaged power retains the solver.
20. A separate Linux link-wrapper probe counted calls to malloc, realloc and ordinary scalar and array new. In 200 driving ticks with 150 vehicles both builds requested 32,280,000 bytes over 480,400 calls. Over 150 rest ticks stock made 360,296 calls and hybrid made 2,400. Peak process RSS was 5,676 and 5,812 KiB respectively. These are partial allocation counts and short process peaks. Involuntary context switches varied from 89 to 2 during driving. They cannot explain every tail.
21. Repeated all fleet sizes, including single-driver and simultaneous restart. Retained serial execution. The driving allocations and variable scheduling warrant isolation before adding workers.
22. Sized contact state, geometry, damage, presentation and diagnostics from the actual definition. Retained padding for old stock saves. Force lookup uses the wheel index directly.
23. Validated paired track stations, placement order, unique hitches, anchor alignment and the existing package and fleet budgets through the [public package path](../PACKAGES.md#tracks-and-articulated-ground-vehicles).
24. Each roller supports its own belt footprint with local load, slip, resistance and deformation. Track links are not separate rigid bodies.
25. Jolt handles differential belt speeds and braking. Zero longitudinal grip on a broken belt preserves support. The ten-contact fixture reached 9.89, 6.16 and approximately 0 m/s after 180 ticks with zero, one and two failed belts.
26. Connected independent chassis with limited swing and twist. Each follower references an earlier placement, permitting chains without cycles. Attach requires stationary, aligned anchors. Release parks the detached follower.
27. Propagated brakes in one forward pass. The solver transfers forces through the joints, which are reanchored on centre-of-mass changes. A tractor pulled two followers with 500 kg on the last, reaching 4.47 m/s. Verified braking, reverse and release.
28. The [component suite](../../tests/acceptance/components.cpp) checked the same train in ordinary mud (2.21 m/s) and deep mud (0.04 m/s), with less than 10 cm joint separation. All three adapters passed. These fixtures establish behaviour, not a calibrated handling model for every mod.
29. Rebuilt links before checking snapshot size and restored joint impulses. Moving train replay agreed step by step during braking. Linux range, campaign recovery and package parity passed. The [dedicated loopback](../../tests/build_network.py) exercised a modded tracked tractor and trailer in the session, reconnect, handover, recovery and restart with simulated latency, then loss and reordering. A separate stock client was rejected by the hybrid host and a matching client joined. No live human multicrew drive was measured.
30. Compare the runs below. Keep the hybrid opt-in. Rebuild native adapters and peers together. Use fresh campaign slots. Keep previous experimental saves with their original executables. Roll back using the previous revision, packages and untouched matching saves.

## Fleet comparison

Shared Linux AMD EPYC 9V74, GCC 14.2, C++20, adapter -O2, harness and bundled Jolt -O1, headless, CPU 5. Run `python tests/measure_hybrid.py` after building Jolt. The script tests handling before running stock, contact, hybrid, hybrid, contact, stock. Each log contains three contact checks and seven workloads at five sizes. Compare signatures within each model. Different models can legitimately differ. The 150-vehicle stress test exceeds the public 64-placement budget.

The [initial sweep](m08-followup-loaded.csv) overlapped other tests. The
[repeat](m08-followup-repeat.csv) used the same executables after those
tasks stopped. The machine remained shared. All 228 rows agreed on state
and movement between sweeps. This table uses the repeat. Times in ms
are arithmetic means of the two per-run percentiles or mean CPU costs.
Miss streaks are the worst observed in either run.

| Workload | Stock p50 | Contact p50 | Hybrid p50 | Hybrid p95 | Hybrid p99 | Hybrid thread CPU | Hybrid consecutive misses |
|---|---:|---:|---:|---:|---:|---:|---:|
| 1 driving | 0.044 | 0.027 | 0.019 | 0.081 | 0.328 | 0.033 | 0 |
| 5 driving | 0.228 | 0.110 | 0.095 | 0.384 | 0.804 | 0.139 | 0 |
| 20 driving | 1.199 | 0.461 | 0.440 | 1.180 | 2.864 | 0.535 | 0 |
| 50 driving | 2.453 | 1.220 | 1.341 | 3.627 | 6.143 | 1.613 | 0 |
| 150 driving | 8.163 | 4.632 | 4.172 | 9.503 | 13.430 | 4.720 | 6 |
| 1 driving among 150 | 2.965 | 1.752 | 0.189 | 0.953 | 1.826 | 0.331 | 0 |
| 150 resting | 1.414 | 1.763 | 0.181 | 0.704 | 1.814 | 0.265 | 0 |
| 150 restarting | 8.819 | 4.972 | 4.710 | 9.321 | 12.575 | 5.042 | 3 |

The repeat saved 49% of median driving time and 87% of resting time at
150 against stock. Contact-only beat the force build at 50 driving and
on the 150-driving tail. The initial sweep gave 2.995 ms hybrid versus
8.288 ms stock at 150 driving, but hybrid p99 was worse (27.891 versus
21.211 ms). The initial restart missed 18 consecutive deadlines. The
[previous hybrid](m08-hybrid.md) reported 3.035 ms driving and 1.742 ms
resting. The resting gain is clear. There is no consistent active-fleet
speedup over the earlier hybrid on this host.

The repeat only met the one-vehicle median goal. The provisional targets
for 1, 5, 20, 50 and 150 driving are 0.020, 0.075, 0.300, 0.750 and
2.500 ms, plus under 0.100 ms resting. These are vehicle-only costs.
Isolate recurring allocations in the active drivetrain and profile
on reserved hardware before considering more workers. See [open
checks](../TODO.md) for handling, multiplayer, persistence and platform
qualification. The Windows benchmark pair remains scheduled after M08.
