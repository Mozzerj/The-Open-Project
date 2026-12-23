# Ridge contact delivery and replay

23 December 2026. Baseline `bd4148e` and the accompanying changes.
Debian 13 guest reporting AMD EPYC 9V74, GCC 14.2, C++20, -O2.

## Negative controls

Two temporary programs reproduced gaps in the baseline. A reader given
two independent one-impact histories delivered one event then zero.
Both histories started at epoch zero. A shorter replacement could also
leave the cursor past the end. Each stream now has a unique runtime ID.
The [consumer test](../../tests/range.cpp) checks equal and shorter
replacements, muted playback, pending voices and expiry.

A shot struck a triangle four metres ahead. After reset we changed
only the surface tag from ordinary to steel before replay. The original
verifier accepted the altered run because the impact count matched
and reset had discarded the payload. The new test repeats two runs,
accepts the unchanged case and rejects the altered one. Diagnostic
memory now grows by one saved Impact per retired hit until exit.
This is an in-process verification tape for the prototype.

## Isolation

Two temporary source copies exercised opposite directions. With scene,
mesh, drawing, effects, audio and Windows adapters absent, a flat world
ran eight movement ticks and verified replay. With the session, replay,
simulation, actor store, rifle, projectiles, scene and writable contacts
absent, the presentation and audio headers compiled together. A synthetic
steel contact produced one particle batch and one ring request.
These small builds test header dependencies. They do not exercise a
dedicated multiplayer server.

## Comparison

The [original workload and fields](ridge-refactor.md) were unchanged.
Both layouts ran 2,400 ticks each and verified at exit. The selected
trace and eight PCM clips matched byte for byte across 4,535,379 bytes.

The Linux suite passed with `python3 tests/build.py --render`.
All 31 offscreen images matched the baseline at 1280 × 720 on Mesa
25.0.7 llvmpipe. The headless range passed with address and undefined
behaviour sanitizers at -O1 with leak detection disabled. The native follow-up is below.

Each timing row covers ten repetitions per layout including replay and
excluding scene setup and trace printing. Peak resident size includes
scene setup. Two samples per revision are insufficient for a speed claim.

| Build | Depot ms | Range ms | Peak resident KiB |
| --- | ---: | ---: | ---: |
| Baseline | 3465.14 | 2966.66 | 15856 |
| Candidate | 3280.48 | 2738.29 | 15852 |
| Candidate | 3108.91 | 2591.53 | 15848 |
| Baseline | 3011.66 | 2746.65 | 15856 |

## Windows verification of 5a16d14

Launcher 18 built both layouts without reported compiler warnings.
Both ran at 1280 × 720 on a GeForce RTX 3060 Ti, initialised XAudio2
stereo, and passed the headless replay on exit.

| Layout | Triangles | Ticks | Frames | Median ms | P95 ms | P99 ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Depot | 115422 | 881 | 565 | 15.50 | 16.62 | 17.27 |
| Range | 103754 | 7496 | 4822 | 15.51 | 16.30 | 16.89 |

Both runs recorded 20 shots, zero dropped voices and zero frames with
reduced lighting. The depot sampled 12 patrol and five guard hits.
Only target panels count towards the score. The range recorded 13
scoring hits for 94 points.

The depot log ends during compilation of the shared runtime test, after
the scene replay passed. The range log includes the full shared suite
and normal completion. Launcher 18 runs the same regressions-only
command for either layout. The mismatch at tick 3001 is an expected
negative control in `tests/check.py`.

These runs verify both scene paths and the shared automated checks.
They cannot establish perceived stereo direction, visual quality after
reset or performance on minimum hardware.
