# Ridge volumetric smoke · 23 December 2026

The owner found the flat smoke unconvincing and requested volumetric
smoke driven by particles. Compare the range at `1d2c95b` with the
revision introducing **smoke.hpp** and **smoke_shader.hpp**.
The [recording](../range-blast.gif) samples the actual range every
five ticks. It is cropped and scaled for review. Gameplay loads no clips
for the visual effect.

## Checks

The Linux automated suite passed with EGL rendering. The headless range
passed AddressSanitizer and UndefinedBehaviorSanitizer with leak checks
disabled. Only live blast captures 27–30 changed across 31 comparisons.

The headless test checks separation of 112 volume carriers from 172
other particles at ignition, density addition, empty borders, removal
and late arrival. The EGL test checks visible smoke at 3.5 seconds
from the side and inside the PiP lens, repeatability and complete
occlusion behind a wall. No projectile, replay or audio rules changed.

## Cost

Both builds ran the [same range workload](ridge-blast.md) with GCC
14.2 at -O2 on the Debian 13 EPYC 9V74 guest, Mesa 25.0.7 llvmpipe,
1280 × 720. Each process drew the initial view, then timed 600 ticks
and 23 readbacks after one hit. All eight runs verified replay.

| Execution order | Elapsed ms | Peak RSS KiB |
| --- | ---: | ---: |
| Particle sprites | 1600.51 | 140020 |
| Volume, first run | 6204.80 | 166468 |
| Volume | 2003.22 | 149168 |
| Particle sprites | 1493.52 | 140068 |
| Particle sprites | 1567.32 | 140156 |
| Volume | 2374.35 | 159264 |
| Volume | 2191.09 | 150400 |
| Particle sprites | 1555.72 | 140084 |

The median rose from 1562 to 2283 ms (+46%). The first volume run
was unusually slow. The measurement does not isolate shader compilation.
During a blast each frame uploads 1,327,104 bytes of density data once.
Each view takes up to 40 steps per ray inside the grid and stops early
at solid geometry or under 1.2% transmission. The single grid fits the
one blast site. Widely separated sources would lose spatial resolution.
Lighting approximates self-shadowing with two samples towards the sun.
This remains a visual effect with no AI visibility or damage model.

Measure first use and sustained overlapping bursts through the optic
on Windows before drawing conclusions about native GPU performance.
