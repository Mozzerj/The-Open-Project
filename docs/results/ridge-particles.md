# Ridge contact particles · 23 December 2026

Baseline `f22d6f0` derived sprite positions in GLSL from a seed and an
impact age. The candidate stores and integrates each particle on the
client. The [preview](../range-blast.gif) is a recording of the engine.
The game never loads this file.

## Checks

The headless regression compares all submitted particle values after
both delayed and incremental updates. It also checks independent
same-tick bursts, updates with no elapsed time, a wind change after
emission, a terrain bounce, expiry, reset, 96 ordinary impacts and
unchanged gameplay with a second headless simulation. The offscreen
test changes the projection and viewport without advancing time.
The range uses constant wind. Catch-up assumes the supplied wind
applied throughout the elapsed steps.

The Linux suite passed with `python3 tests/build.py --render`.
The headless range passed address and undefined behaviour sanitizers
with leak detection disabled. Compared with the baseline, only the
steel spark capture (12) and the live blast captures (27–30) changed.
The other 26 files matched byte for byte, including the cleared scene.

## Cost

The [previous workload](ridge-blast.md) uses a single plate hit, 600
subsequent ticks and 23 timed readbacks on Mesa llvmpipe at 1280 × 720.
The temporary driver used GCC 14.2 with -O2 in the same Debian 13 guest.
Both revisions verified replay. Peak resident size covers each process.

| Build in execution order | Elapsed ms | Peak RSS KiB |
| --- | ---: | ---: |
| Baseline | 2077.88 | 146548 |
| Particles | 1560.83 | 156748 |
| Particles | 1526.90 | 146508 |
| Baseline | 1232.22 | 139972 |
| Baseline | 1303.10 | 139976 |
| Particles | 1588.09 | 146612 |
| Particles | 1730.97 | 146408 |
| Baseline | 1898.95 | 140080 |

The samples overlap and vary substantially. Performance is inconclusive.
The six-second maximum bounds catch-up per burst. Each fresh explosion
submits 284 instances of 60 bytes each, or 17,040 bytes before retirement.
The two views reuse the upload. Native Windows GPU cost, sustained fire
and minimum-hardware performance still need measurement.
