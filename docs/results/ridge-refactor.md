# Ridge ownership extraction · Linux comparison

23 December 2026. Baseline `deb724f` against the source changes accompanying this record. Debian 13 container, AMD EPYC 9V74 as reported by the guest, GCC 14.2, C++20 at -O2. The original Windows launcher, controls, both scenes, fixed step, weapon tuning and shaders were retained.

## Correctness

The comparison used a temporary driver compiled against both trees. It advanced 2,400 steps in the depot and 2,400 on the range, verifying each session by replay. Within each 600-tick block, select the rifle on tick 0 with horizontal mouse deltas 155, 221, −140 and 0 across the four blocks. Use vertical delta −14 for the first block and 15 for the others. Hold aim through tick 349. Request fire at ticks congruent to 6 modulo 14, reload at 290, toggle freeze at 50 and 180 and toggle infantry at 234 and 342. Move forward on ticks 351–544 with left lean through 395, crouch through 455 and sprint thereafter. Reset at 599.

Compared per-tick player position, yaw, pitch, lean, aim, kick and lowering, rifle ammunition, shots, cooldown, reload and obstruction, total score, both actor phases, contact counts, reaction timers and head heights, and ordered impact positions, soldier IDs and birth ticks. The trace with all eight synthesised PCM clips appended matched byte for byte (4,535,379 bytes). This is a same-machine comparison of selected fields. The renderer check compared all 30 PPM files from the [offscreen test](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/tests/range_gl.cpp) at 1280 × 720 using Mesa llvmpipe. The ordinary score fixture produced nine hits from ten shots for 63 points.

Permanent [range tests](../../tests/range.cpp) also check headless equivalence, ordinary collision with demonstration paint, two impacts in one step, 96 simultaneous events, repeat reads, independent audio and effect reset, voice saturation and light requests. The expiry test exposed a rounding error at 120 ticks. Integer deadlines now control retirement. The renderer retains the last qualifying light as in the baseline and reports reduction when more are submitted.

## Timing sample

Each row ran ten repeats of the same input sequence per layout with diagnostic verification enabled and trace printing disabled. Times cover simulation and replay after scene construction. Peak resident size covers the process, including scene construction. Alternating order reduces bias. Two samples per build are insufficient for a speed claim.

| Build | Depot ms | Range ms | Peak resident KiB |
| --- | ---: | ---: | ---: |
| Baseline | 3272.68 | 2908.82 | 15848 |
| Refactor | 3351.63 | 2875.87 | 15848 |
| Refactor | 3136.08 | 2834.83 | 15756 |
| Baseline | 3153.15 | 2836.29 | 15844 |

The timing samples overlap. Performance change is inconclusive. These are small single-session fixtures with no networking. They provide no minimum-PC, Windows, native audio or GPU frame-rate verdict.
