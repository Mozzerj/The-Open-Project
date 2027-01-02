# Ridge dry-ground blast · 23 December 2026

The baseline is `2012e05`. The candidate is the source accompanying this
record. [In-engine sequence](../range-blast.gif) recorded at 20 samples
per second from a fixed observer nearer the plate. The shot used the
ordinary input and collision path. The observer omitted the player model
and other actors to show the plume. The GIF is cropped and downscaled.

## Correctness

The Linux suite passed with `python3 tests/build.py --render`. The
[headless tests](../../tests/range.cpp) exercise opposite incident
directions, independent same-tick seeds, late delivery, overlap, reset
and expiry. The [graphics tests](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/tests/range_gl.cpp) exercise
repeated rendering, PiP and full-view projection changes, resizing,
two simultaneous lights and five requests against four slots.
Both views consume one set of particles. The fifth light increments
the reduced-frame count without removing the underlying contacts.

The [paired trace](ridge-refactor.md) matched the previous 4,535,379
bytes across 4,800 ticks and eight PCM clips. The new velocity field
was checked separately using a real plate hit. Of 31 reference frames
at 1280 × 720, only 27–30 changed, covering ignition, 220 ms, 960 ms and
3.5 seconds. The cleared frame matched. Inspection of early renders
showed a flash hidden inside the plate and two overly regular streams
of soil. The final version biases the flash towards the incoming side
and adds a slower, denser base to the uneven sprays.

## Rendering cost

Debian 13 guest, AMD EPYC 9V74 as reported by the guest, GCC 14.2,
C++20 -O2, Mesa 25.0.7 llvmpipe. This is software rendering. A temporary
driver built the 103,754-triangle range, aimed with mouse deltas 155 and
−14 for the opening tick, held aim for 20 ticks and fired once. It
advanced 600 more ticks from the first impact, verified replay and
rendered 23 frames including readback. The measured interval included
rendering at ages 0, 5, 10 and every 30 ticks through 600, excluding
the initial empty view and exit verification. The observer stood at
(2.47, 0, 11) with yaw 0.342 and pitch 0.042. Peak RSS covers the process.

| Trial in execution order | Elapsed ms | Peak RSS KiB |
| --- | ---: | ---: |
| Baseline | 1247.14 | 136232 |
| Procedural noise, first run | 2161.87 | 164564 |
| Procedural noise | 1240.28 | 145328 |
| Baseline | 1127.24 | 136308 |
| Baseline | 1254.63 | 136244 |
| Procedural noise | 1330.34 | 156304 |
| Procedural noise | 1442.25 | 146480 |
| Baseline | 1128.46 | 136060 |
| Shared noise texture, warm-up | 2521.18 | Unmeasured |
| Baseline | 1259.14 | 136172 |
| Shared noise texture | 1447.52 | 145344 |
| Shared noise texture | 1339.04 | 155468 |
| Baseline | 1337.35 | 136276 |

The final paired sample took about 7% longer on average than the
baseline. It includes a depth copy per projection while a blast is live.
The 32 KiB noise texture replaces repeated procedural hashing. Its speed
advantage alone is inconclusive. Watch first-use stalls, sustained
overlapping smoke and zoomed fill cost on Windows. No native GPU or
minimum-hardware performance verdict follows from these samples.
