# Vehicle and scenery work · 27 December 2026

## What changed

The previous replay checked vehicle and ground state. It missed the cost of rebuilding the unchanged border around every rut. Jolt recompresses neighbouring blocks during SetHeights, so dropping that border would accumulate rounding error. Keep the exact source samples on edited regional fields and resample just the changed rectangle. First edits, restore and missed revisions still refresh the full field. Pristine fields share a scratch buffer. Each retained 96 × 96 float array costs 36 KiB until eviction, including non-colliding padding. This is additional memory for a CPU saving. Large moving fleets and long-session memory still need measurement.

The one-vehicle drive now samples 203,820 heights across 500 ticks, down from 614,025 for the same 1,196 field updates. The vehicle world skips building discarded road triangles, shares the cell list scratch space between two sequential queries and remembers empty scenery cells until eviction. A 64 m aligned landmark query asks for one cell instead of four.

A repeat-call scan of 298 source files and review of hot paths also found work outside physics. Landscape walks square perimeters in the original order. With the Meridia 24 m clutter and 300 m rock settings, a complete traversal uses 81 + 169 iterations instead of 165 + 455, preserving page budgets. Rendering copies the inventory snapshot only when ground items change. Camera position, cable orientation, interaction hits and observed item positions are reused within a single call. These changes share the existing package and mod paths. No content, simulation rate, graphics setting, save or network format changed.

## Measurements

[Run data](vehicle-sampling.csv) compare 154e28f with this change. Linux AMD EPYC 9V74 shared host, one pinned logical CPU, GCC C++20, O1 activation driver and O2 release Jolt adapter. Use tests/acceptance/activation.cpp with bothnia.explore, first with the support vehicle removed from the staged package and then with both packaged vehicles. Each build ran four times per scene in ABBA order twice. Columns below are medians of per-run statistics in ms per simulation tick. Collision is the mean collision preparation time within each drive. Seat and start is a single tick per run. Builds and other tests ran concurrently, so scheduling noise affects wall times, especially the tails. These runs exclude rendering, GPU waits and presentation.

| Scene and build | Seat | Idle p50 | Drive p50 | Drive p95 | Drive p99 | Collision |
|---|---:|---:|---:|---:|---:|---:|
| One before | 11.008 | 1.640 | 1.751 | 2.532 | 11.143 | 0.506 |
| One after | 9.670 | 1.671 | 1.600 | 4.028 | 11.116 | 0.272 |
| Two before | 25.383 | 2.332 | 2.510 | 6.890 | 15.249 | 0.519 |
| Two after | 12.984 | 2.324 | 2.273 | 4.105 | 15.115 | 0.279 |

The first batch showed lower median driving cost and worse single-vehicle p95. Idle and coasting tails also varied. The two-vehicle start still exceeded the 10 ms budget. Treat the work counts as repeatable. These wall times alone cannot establish a Windows FPS improvement.

A [one-vehicle repeat](vehicle-sampling-repeat.csv) after most compilation finished used the same order. Other checks were still running. Drive p50 fell from 1.769 to 1.536 ms, mean collision preparation from 0.486 to 0.246 ms and drive p99 from 7.219 to 7.125 ms. Drive p95 rose again from 2.627 to 3.554 ms. Seat time rose from 8.868 to 10.644 ms in this batch. Idle p50 stayed within 0.003 ms. Entry and tail latency remain open.

A separate diagnostic replay timed the simulation thread with CLOCK_THREAD_CPUTIME_ID alongside wall time in before, after, after, before order. It included per-tick tracing overhead. Drive CPU p95 was 2.054, 1.674, 1.975 and 2.098 ms respectively. Wall p95 was 2.033, 1.661, 1.956 and 2.068 ms. This smaller run did not reproduce the p95 regression. The largest updated tick in both runs was the 322nd drive tick with 26,516 samples and 6.40 or 7.83 ms spent on collision preparation. The thread consumed CPU during those spikes. Reusing unchanged borders does not remove full field creation or first deformation. The earlier runs lack per-tick thread clocks, so their slower tails remain unexplained.

## Regression checks

All eight phases matched suspension and saved soil signatures, distances and field update counts. The 38 fleet workloads matched state and travel or moving counts through 150 vehicles. The heightfield test retained sub-millimetre precision over 1,000 edits (0.260 mm peak), covered restore, streaming and seams and counted empty scenery visits. The packaged terrain seam test found zero gaps. Handling, components, disclosure and LAN loopback passed, including modded handover and simulated packet loss. Ten fixed Meridia Vulkan captures at 480 × 270 matched byte for byte on llvmpipe. Vulkan with validation and OpenGL both passed the graphics suite.
