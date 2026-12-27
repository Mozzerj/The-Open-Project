# Snow along road edges · 27 December 2026

![Comparison of snow margins and road classes](snow-edges.jpg)

The first two rows compare Bothnia 11 on the left with 12 on the right.
The last row shows a forestry track looking back and a local road
under the same mission weather. All images are offscreen game captures.

## Public workflow

Use the [route settings](../PACKAGES.md#winter-forests-and-road-margins)
and rebuild the survey through the usual package compiler. The same road
section drives loose snow under boots and wheels and the broad shape in
the terrain shader. Two scales of survey-space variation sample each
side at its actual position. No side identifier changes at a span boundary.
The two banks can converge, diverge and expose the existing gravel and
vegetation. The shader blends fine grains and wet dirt around that profile.

Road width, alignment, physical bed and wheel grooves stay fixed.
Changes in snow retention affect the existing contact calculations and
the compression that gets saved. There is no separate persistent bank
mesh or new weather field. Partial snow coverage and slush are visual
approximations. The underlying snow depth remains authoritative.

The page upload packs the offset and slush value into an existing
terrain attribute. The vertex shader unpacks them for interpolation.
This adds work on page preparation and two interpolated floats, with
no extra render pass, texture or terrain triangles. The shader reuses
existing filtered material samples. Mod authors can omit the new trio
for the old profile. Keep older saves with their matching builds.

## Verification

- The compiler checks the extended margin and rejects invalid bounds
  and incomplete field groups. Seven terrain tests and the package test passed.
- On a straight synthetic 4 m track, 75 of 119 opposing sample pairs
  differed by more than 0.4 in snow retention. At 25 stations snow
  retention exceeded 0.5 one metre inside the edge. On the other side,
  41 samples were below 0.3 at 40 cm outside the edge.
- The weather test passed the annual budget, thaw, frost, prints, saves
  and LAN baseline. The BTR recorded 12,000 contacts and resumed forward
  motion after 64 ticks. The island sweep checked 34,816 edge pairs with
  zero sampled bed discrepancy.
- A temporary two-guest loopback run on the published mission reached
  both movement and firing checks. The standard 600-iteration guest
  stopped before the weather tick. With only the test wait extended
  to 1,800 iterations both slots passed at tick 1,000.
- The edges mode of [forest.cpp](../../tests/forest.cpp) steps five
  metres, turns, visits a narrower margin and returns. The first and
  last frames matched byte for byte. That establishes repeatability at
  the same pose. Continuous motion still needs a visual check.
- The official terrain and the [mod fixture](../../tests/terrain_mod.py)
  with its own packed relief matched in all 12 comparison images.
  The OpenGL shader pair also passed offline linking.

## Timing

Compared 5028b95 and the revised build with GCC C++20, O1, assertions
disabled, offscreen Vulkan on llvmpipe with four workers, six logical
CPUs, 1280 × 720 and 10 km view distance. Each pass recorded five
completed draws after warming each of nine views. The two reference
passes bracket the official and packed mod passes.

| Combined samples | Median | P95 | Worst | Ground median | PiP median |
| --- | ---: | ---: | ---: | ---: | ---: |
| Bothnia 11 · 90 | 221.21 ms | 413.47 ms | 461.79 ms | 229.07 ms | 410.34 ms |
| Bothnia 12 · 90 | 204.41 ms | 396.70 ms | 482.35 ms | 208.05 ms | 393.93 ms |

The median fell but the worst frame rose. Shared host variability
and software rendering preclude a native performance claim. Terrain
uploads stayed at 12,599,600 bytes for ground and 18,149,872 for PiP.
These draws exclude page preparation, simulation and presentation.
Check streaming, motion and actual GPU timings at the next scheduled
Windows comparison. Interactive OpenGL is also unverified.
