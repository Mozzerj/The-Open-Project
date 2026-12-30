# Skarv vegetation · 30 December 2026

Baseline d42b0ad. The shared renderer uses the existing trees, atlas,
habitat selection, seasonal lattice and soil history. See the
[public controls](../PACKAGES.md#surface-settings) and
[Skarv example](../../assets/maps/skarv/package.json). No imported artwork,
new texture, renderer switch, map-specific code or persistent state.

## Decisions and limits

- A 35 m trial against 25 m pushed meadow cover from 10,370 to 17,332
  triangles and resident pieces from 7,204 to 14,693 at 960 × 540.
  Wider straight blades exposed the same repetition. Keep 25 m, use
  bent leaves and spend the detail nearest the viewer. The tested field
  still thins visibly into the sparse layer in the middle distance.
- [GPU Gems, chapter 7](https://developer.nvidia.com/gpugems/gpugems/part-i-natural-effects/chapter-7-rendering-countless-blades-waving-grass)
  describes grouping blades and applying wind in the vertex stage.
  Use the project's existing opaque meshes to avoid adding a texture
  lookup and an alpha test to close grass. Keep tiny contact shadows
  at rest so the shadow cache does not jump between gusts.
- Reuse the existing tree images. The grouped cards vary their orientation,
  internal spacing, height, tone and atlas view. Individual trunks, near
  meshes and species selection stay as authored. Some stands still read
  as clusters, especially from above. Grouping cannot reproduce the depth
  of independent trees. Terrain generation and mountain geometry did not
  change. The eight mountain studies were outside this vegetation test.

## Geometry and motion

A close tuft has six arched blades of three triangles each plus eight
single triangles. Six simpler blades retain the first six root centres
and tips. The reduction is 1 − 6/26 = 76.92%. Base widths sum to
14 × 18 = 6 × 42 = 252 mm before scaling. This preserves a width budget,
without guaranteeing equal coverage at every angle. At distance 7s for
scale s, a blade of prototype height h subtends approximately
1080h / (1.24 × 7) pixels at the centre of an unzoomed view.
The scale cancels. A 0.30 m example spans about 37 pixels at the
changeover. The switch can still show in magnified views.

Size uses the existing habitat and a continuous patch value p in [0,1].
The off-road multiplier is tuft_scale × (0.67 + 0.57p). It changes
neither the random stream nor acceptance. A blade at height y has wind
weight clamp(3y,0,1)². Weight and its derivative vanish at the root.
Gust ranges from 0.12 to 1. The displacement bound for a unit prototype
is min(0.017 × grass_sway × wind speed, 0.075) m. Flattening, distance
fade and winter shortening only reduce it. The culling radius therefore
uses the maximum vertex length of both grass levels plus 0.075 m,
multiplied by instance size. At full cover, grass retains 62% of its
upright height before the raised snow bed hides the lower portion.

For a grouped crown, each interior lane endpoint moves by at most 0.2
of a lane. Endpoints at the two outside edges stay fixed. A segment's
slope is 1 + d₂ − d₁, bounded by 0.6 and 1.4. Positive slopes and shared
endpoints give a continuous, strictly increasing mapping. Turning the
card uses the unit horizontal vector (√(1−t²), t) for |t| ≤ 0.66,
preserving its width about the centre before the existing view tilt.
The largest turn reduces projected frontal width to about 75%.
Height scales about the foot by 1/(1+0.34u) with u in [0,1).
The horizontal atlas inset of 0.07 exceeds half a texel in an eight-texel
sector at mip 3. An isolated GL probe ran the shader's lane calculations
for 4,096 seeds × 32 positions × (3+5+11) lanes. All 2,490,368 probes
stayed in bounds. Slopes ranged from 0.60344 to 1.39590. Spacing
coefficients of variation were 6.15%, 7.11% and 7.85%, previously zero.
This tests coordinates. The matched lake render tests appearance.

## World integrity

The public compiler reused the terrain bake. Both 30,976,327-byte maps
had SHA-256 `3da7d21c328087c188f7583714b9517e22303c8e40c9a5dcb4d39f0a036469ed`.
The surveyed rectangle was x [−512,512), z [−1216,64) m. Its
320 × 64² = 1,310,720 m² contained 20,480 tiles of 8 × 8 m.
Each considered 256 positions, giving four candidates/m².

- Exact ordered comparison of 26,646 tree transforms and variants and
  29,246 solid boxes matched. The 2,162,483 accepted pieces included
  1,148,102 grass tufts, 287,817 fronds, 534,676 twigs and 191,888
  small stones. Seven accepted roots needed a boundary correction.
  Repeating each tile gave identical results. No sampled root failed
  the dry check or entered a wheel cut deeper than 8 mm. Maximum difference
  against the independent stand height query was 0.107 mm.
- A separate exhaustive scan over the 8,192 m square checked
  1,024² × 256 = 268,435,456 candidate pairs before rejection. Twelve
  offsets rounded to 8 m locally. World addition placed 6,174 at an
  upper edge including those twelve. Limiting both coordinates to the
  previous representable value on overflow repaired exactly those 6,174.
  Maximum displacement was 0.4883 mm. For 0 ≤ u < 8, floor(u/2) ≤ 3,
  so both indices into the five-node interpolation row are valid.
  Bounds sanitisation reproduced index 5 on the old tile (−3936,552)
  and passed the corrected cases.
- GCC C++20 with warnings as errors and bounds sanitisation passed
  [landscape.cpp](../../tests/landscape.cpp), including eight routes and
  five view distances. Creator and world editor tests passed. The loader
  accepted both new range endpoints and the old package with omitted keys.
  It rejected sway −0.01 and 2.01 and tuft scales 0.24 and 1.76.
  No save format or simulation logic changed. Multiplayer and a historical
  save round trip were not run.

## Matched renders

Use skarv.explore and its summer override skarv.summer. Visit the poses
in the order below. Coordinates are local metres, yaw and pitch radians.
Ground views use 1.7 m eye height. Wait for 30 consecutive updates with
zero pending pages. Compare the first draw including shadow updates at
1920 × 1080. Both builds matched camera, terrain triangles, tree instance
counts and resident understory size for all 12 pairs.

| View | X, Y, Z | Yaw, pitch | Winter triangles | Summer triangles | Draw change |
|---|---|---|---|---|---|
| Lake | 0, 240, −430 | 0, 0 | 369,913 → 369,913 | 369,066 → 369,066 | 0 |
| Approach | 0, 24, −430 | 0, 0.10 | 570,166 → 570,166 | 568,662 → 568,662 | 0 |
| Road | 5, ground, −100 | 0, 0.08 | 615,487 → 629,235 | 610,217 → 623,965 | 0 |
| Meadow | −20, ground, −148 | 0.15, −0.21 | 560,470 → 576,092 | 557,502 → 573,124 | 0 |
| Edge | 92, ground, −164 | −0.70, −0.13 | 570,949 → 587,305 | 561,988 → 578,344 | +1 |
| Grove | −36, ground, −244 | −0.40, −0.12 | 649,231 → 652,072 | 649,276 → 652,117 | 0 |

The sum rose 6,652,927 → 6,750,061 (+1.46%). The worst view was the
summer edge (+2.91%). The meadow colour pass used
270 × 26 + 1,691 × 6 + 13 × 18 + 4 × 15 = 17,460 cover triangles
versus 10,370. The grove used 9,621 versus 8,138. The winter meadow
optic check at 960 × 540 retained 331 warm calls with 240,035 → 246,926
triangles and zero repeat plant uploads. This is a still test only.

For a visibility check, repeat the exact summer route on each build
with its habitat clumps set to zero. Keep clutter_m fixed because it
also influences road refinement. Count pixels in the lower 1,036,800
where any 8-bit channel differs by more than the threshold. These figures
include contact shadows and debris. They measure visual influence.

| Location | Threshold 3 | Threshold 8 | Threshold 16 |
|---|---|---|---|
| Meadow | 27.60 → 77.97% | 11.61 → 53.05% | 7.76 → 23.72% |
| Edge | 23.08 → 65.15% | 12.75 → 47.59% | 8.88 → 23.10% |
| Grove | 10.18 → 11.40% | 8.39 → 7.74% | 7.38 → 5.35% |

Thinner twigs give less high-contrast coverage in the grove. The forest
floor still has open patches. The meadow became visibly fuller without
extending the near radius.

## Frame cost and remaining checks

Linux EPYC 9V74, Mesa 25.0.7 llvmpipe, four worker threads on five
logical CPUs. Six interleaved pairs used winter lake, meadow and grove
at 960 × 540. Discard two warm-ups at each pose. Four pairs kept six
frames each, two pairs kept ten each. Pool 44 warm samples per cell.
Each timing includes draw, synchronisation and readback. Each revision
gave one unique image hash per pose over all six processes.

| Pose | Median ms | P95 ms | Nearest-rank P99 ms | Peak process MiB |
|---|---|---|---|---|
| Lake | 180.29 → 192.36 | 281.86 → 313.11 | 378.67 → 349.35 | 425 → 442 |
| Meadow | 245.49 → 278.58 | 335.92 → 394.17 | 438.78 → 428.34 | 434 → 448 |
| Grove | 287.51 → 327.60 | 342.81 → 443.53 | 510.16 → 446.84 | 441 → 455 |

P99 is the maximum at this sample size. Median software costs increased
6.7%, 13.5% and 13.9%. A two-pair control disabling close clumps still
showed 251.15 → 277.37 ms and 304.27 → 397.64 ms with equal triangle
counts in meadow and grove. Same-build calibration varied by up to 51%.
The observed slowdown needs hardware investigation. These samples cannot
attribute it to one shader or predict graphics card performance.

An isolated CPU cache test forced placement 100 times per view after
three warm-ups in each of two runs per build. Mean of meadow cover
medians was 89 → 102 µs, P95 141 → 141 µs. The grove was 58 → 69 µs,
P95 104 → 400 µs. A subsequent unchanged view uploaded zero instance
bytes in every case. Instances remain 36 bytes. The wind adds one
16-byte Vulkan view parameter slot. A 1280 × 720 motion check advanced
only grass time by four ticks per frame at a fixed 1.08 m eye height.
All 100 intervening updates reused transforms. There were 100 unique
frames and frame 100 matched frame zero exactly.

All four Vulkan 1.3 modules passed SPIR-V validation, with nine varying
locations and 57 parameter offsets matched. No Vulkan driver was available
to draw a frame. Check Windows Vulkan GPU time, frame tails, motion
through the transition and scope, live memory and sustained play in
the next combined hardware run. The 60 FPS minimum remains unverified.
For rollback, restore the matching d42b0ad renderer, shaders and package
together. The survey bytes match. **Correction, 30 December.** The changed
manifest affects the global campaign lock. The [compatibility probe](../architecture/REVIEW_2026_12_30.md)
confirmed that older saves can refuse to load. Keep the matching build and active packages
with those saves. No conversion was verified.
