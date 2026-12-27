# Vehicle presentation V06–V10 · 27 December 2026

The [first pass](vehicle-v05.md) addressed collision and simulation. This pass changes how the client prepares and draws vehicles. The same vehicle definition and mesh paths serve default and mod packages. No simulation frequency, contact geometry, quality setting, save or network changes.

## Changes

- **V06** Cache visual inputs per vehicle. Ignore fuel, heat, wheel slip and hidden service state. Keep body and wheel poses, panels, turret, visible instruments, cargo seating, detached parts, dents and cable geometry live. Lights, fire and impact effects read current state independently.
- **V07** Refresh sun maps individually. A change in a shadow caster or sun can still require both. Check plant caster spans against the existing upload mirror and account for terrain cutoffs between snapped camera positions. Preserve pass timestamps on skipped layers. OpenGL stays conservative for forest and streamed scenery.
- **V08** Retain Vulkan draw lists per vehicle. A rigid change no longer forces a soldier upload. Reuse mesh batches in order and transfer the range between the first and last changed transform. Rebuild on part, count or model changes. Dynamic dents and cables still use the actor path.
- **V09** Reuse the view direction and reject fragments behind both emitters before beam evaluation. Keep lens glow and authored beam profiles. Compute ranking distances once per candidate on crowded frames. Disabled lamps no longer compete for the existing 32 light slots. The existing 64 candidate limit remains.
- **V10** Compare presentation separately from simulation. The M08 test runner now includes visual invalidation and ordered draw equivalence. Frames.csv appends shadow_layers and rigid_upload_bytes. The latter measures submitted transform payload, not all device traffic.

## Evidence

Linux, shared EPYC 9V74, GCC 14.2, software Vulkan and OpenGL. [Draw fixture](vehicle-v10-draw.csv) compares the old full Truck snapshot and rebuild with the cache in the same process. Each row uses 100 measured iterations after warm-up. Check every ordered mesh and pose. CPU times cover preparation only. Bytes are the expected range per frame without device padding. The Vulkan suite separately checks actual writes.

| Vehicles | Fuel only, old → new µs | One wheel, old → new µs | One wheel, old → new bytes | All wheels, old → new µs |
|---:|---:|---:|---:|---:|
| 1 | 1.10 → 0.07 | 1.03 → 1.08 | 1,920 → 60 | 1.03 → 1.06 |
| 5 | 5.17 → 0.32 | 5.12 → 1.47 | 9,600 → 60 | 5.09 → 5.28 |
| 20 | 20.69 → 1.31 | 20.38 → 3.02 | 38,400 → 60 | 20.83 → 21.46 |
| 50 | 52.06 → 3.33 | 52.19 → 6.22 | 96,000 → 60 | 81.93 → 86.21 |
| 150 | 243.46 → 18.88 | 156.46 → 20.77 | 288,000 → 60 | 155.74 → 161.03 |

Full motion costs slightly more preparation and still touches most of the transform buffer. At 150 vehicles the one-wheel savings are substantial. For a lone moving vehicle the added CPU work was 0.05 microseconds in the one-wheel fixture. The cache retains per-vehicle draws and a transform mirror. Long-session memory and discrete GPU cost remain open.

[Physics runs](vehicle-v10.csv) use tests/acceptance/fleet.cpp and tests/compare_fleet.py. Two reference runs at d6957da, two vehicle branch runs and a final run with E03/E04 integrated matched all 38 signatures and motion results. The final flat fixture with all vehicles active took 0.055, 0.246, 0.998, 2.405 and 7.608 ms per median tick respectively. Earlier 150-vehicle runs exceeded 10 ms at p99. Keep fleet qualification open.

The [Meridia reproduction](vehicle-activation.md) is a different workload. A final headless run with one vehicle measured 8.00 ms for activation, 1.62 ms median idle and 1.67 ms median driving. Driving p99 reached 8.27 ms and idle p99 reached 21.00 ms. With both vehicles the median drive tick took 2.36 ms. One vehicle traversed 12.01 m in 500 driving ticks with 614,025 height samples. Treat these as wall times on a shared host. They do not measure displayed FPS.

Ten front-facing 480×270 Meridia captures matched byte for byte against the original build before merging effects. The sequence included lights, fuel, heat, turret, wheel, camera movement and optics. The wheel edit wrote 60 of 2,100 transform bytes. Cold streaming still refreshed both shadow maps in that sequence. A fixed scene verified zero, one and two layer updates and instance removal. Independent lamp captures matched at 0, 1, 5, 20 and 32 pairs. In a pinned software-rendering comparison the two-run mean of 32-pair medians fell from 127.7 to 113.6 ms, while one pair rose from 59.7 to 62.9 ms. Even the unlit control varied by more than this difference. No single-lamp hardware speedup established.

Both graphics suites passed. Repeated Vulkan with the merged effects and validation enabled. The headless CSV check completed 12,000 frames with 82 fields. In the next Windows batch match GPU samples by gpuFrame, compare identical views at idle and in motion, and split physics, terrain, vegetation, shadow layers, uploads and waits. Revert the presentation change and rebuild both shaders and client for rollback.
