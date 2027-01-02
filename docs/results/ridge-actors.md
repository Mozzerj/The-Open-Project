# Ridge actor and host migration

23 December 2026. Baseline `e584e09` and the source accompanying this record.
Debian 13 guest reporting AMD EPYC 9V74, GCC 14.2, C++20, -O2. The
two existing layouts, 10 ms step, rifle settings and inputs were held fixed.

## Correctness

The temporary comparison driver repeated the [previous workload](ridge-refactor.md)
against both trees, reading the new actor snapshot in placement order.
Both layouts completed 2,400 live ticks apiece and verified their replays.
The trace of selected fields and eight generated PCM clips was identical
across all 4,535,379 bytes. This comparison covers sample data before
device playback. It cannot establish speaker localisation on Windows.

All 31 images from the [offscreen test](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/tests/range_gl.cpp) matched
byte for byte at 1280 × 720 on Mesa 25.0.7 llvmpipe. Image 31 covers
the final cleared view after the demonstration effect. The score fixture
still returned nine hits and 63 points from ten shots. The test forces an
incomplete shadow framebuffer, checks program release and reuses the
context. It also runs the same local frame path as Windows with a silent
output and compares the result with a direct draw.

The [simulation regression](../../tests/range.cpp) compares 200 ticks of
inline and two-worker pose production, including a frozen guard hit,
suspension, restoration and reset. It checks the published joints against
fresh solves, rejects stale and foreign handles and rejects an undersized
worker batch. Two actors remain cheap enough to keep the default inline.
No worker scaling claim follows from this test.

## Timing sample

Same alternating order and driver as the prior comparison. Each row
includes 24,000 live steps plus verification per layout without trace
printing or scene construction in the timer. Peak resident size covers
the entire process. The GPU and audio devices are outside the timer.

| Build | Depot ms | Range ms | Peak resident KiB |
| --- | ---: | ---: | ---: |
| Baseline | 3342.32 | 2954.66 | 15848 |
| Migration | 3490.11 | 3210.70 | 15856 |
| Migration | 3387.15 | 3115.81 | 15868 |
| Baseline | 3401.04 | 3288.68 | 15848 |

The candidate averaged slightly longer on both layouts. The intervals
overlap with only two samples each. Performance is inconclusive. The
new path computes joint frames for changed bodies even when no ray
is cast. This makes the same poses available to all consumers and
adds work on idle headless ticks. Check that cost before extrapolating
beyond two actors. Minimum hardware and isolated GPU frame time remain unverified.

## Windows range run on aa21a1f

Launcher 18 built with x64 MSVC 19.52.37032. The 103,754-triangle
range ran at 1280 × 720 on a GeForce RTX 3060 Ti with stereo XAudio2
initialised. The log records 2,133 frames and 3,308 ticks. Median, p95
and p99 frame intervals were 15.48, 16.49 and 17.26 ms. No reduced
light frames or dropped voices were reported. A late sample shows
40 shots and 40 impacts. The score counts panel hits separately.

The input replay and additional tests passed. The log covers one
interactive run. It cannot establish perceived sound direction, camera
quality or a performance change. The depot needs its own native run.
The follow-up uses a float rail coordinate, names the crawl hand target
separately from leg reach and checks spatial fixture creation explicitly.
The Linux suite passed after cleanup and all 31 offscreen frames matched aa21a1f.
MSVC warning clearance requires a fresh build.
