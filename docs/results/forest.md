# Tree rendering · 26 December 2026

The renderer uses the same tree batches for the game, local previews and menu
scenes. The shared placement code reads size and species from the loaded
package. A simplified render mesh never changes tree locations, physical
trunks, sight queries, saved state or AI. No package rebuild or new setting is
required. The four existing species families include mod definitions using
those families. Unrelated props supplied as ordinary meshes are outside this
path.

## What changed

The baseline is f75e9f2. The 12 steps covered repeatable capture, species and
detail counts, texture coverage, trunk rings, branch wood, card segments,
an intermediate model, projected size, distant cards, shadow detail, all
species and verification. At the 256 to 16 pixel mip levels, the original
spruce cutout covers 30.0–30.3% and pine covers 26.6–27.0% at the shader's
alpha threshold. The existing textures keep their coverage well. Retain the
atlas and reduce geometry. Fewer triangles alone cannot address alpha overdraw.

The renderers keep the same random draws as branches are simplified. Spruce
uses 3,616 / 1,308 / 604 / 156 / 2 triangles and pine uses
3,606 / 1,548 / 332 / 116 / 2. The closest model retains curved sprays.
A first pass made pine and birch crowns thin at mid distances. Extra planes
and twigs were restored after side-by-side capture. The snag slot previously
referenced a birch prototype. It now renders its own short dead trunk.

Detail uses a projected height estimate based on the camera's distance to the
central trunk segment, species height, instance scale, vertical field of view
and magnification. Ratios are independent of render resolution. Distant
two-triangle cards face the viewer, retain the selected atlas view and lean
away as elevation increases to keep a footprint from above. The OpenGL
instance format now supplies the same third attribute as Vulkan. Sun maps
use separate detail and orientation. Off-camera casters still contribute.
The near and far lists share one upload per active mesh group.

## Submitted tree triangles

Tests used the same 16:9 camera poses, stock package and baked Bothnia survey.
The two shadow columns include both cascades. Totals are for a full update
with both maps refreshed. Cached shadow maps skip this work. These are
instance submissions before pixel occlusion, not a count of all map trees.

| View | Visible instances, both versions | Camera before | Camera after | Shadows before | Shadows after | Combined reduction |
|---|---:|---:|---:|---:|---:|---:|
| Winter menu | 722 | 1,124,094 | 200,978 | 2,271,916 | 140,876 | 89.9% |
| Bothnia ground | 13,993 | 189,054 | 75,864 | 705,050 | 72,986 | 83.4% |
| Reverse heading | 19,931 | 220,708 | 95,932 | 705,044 | 72,986 | 81.8% |
| Reverse heading, 4× | 23,396 | 2,724,872 | 800,990 | 4,445,500 | 72,986 | 87.8% |
| 350 m above ground | 4,081 | 451,028 | 8,162 | 1,620 | 1,450 | 97.9% |

The 80% target applies to combined geometry. Ground-level camera geometry
alone fell by 56.5–59.9%. The first menu frame includes the BTR and terrain.
Subsequent fixed-view updates already reuse the opaque image and depth.

## Repeating the comparison

Build the normal package, or use the same staging helper on Linux in an
empty scratch folder. Generate current shaders and build tests/forest.cpp
with the same Vulkan flags and support objects as tests/menu_vulkan.cpp.
Pass the staged assets/package.json path relative to the repository root.
The optional second argument is a capture filename prefix in an existing
directory. The benchmark uses the installed bothnia.explore mission.
It leaves the campaign and game settings alone.

Each detail row ends with camera, near-shadow and far-shadow triangle counts.
TOTAL includes visible instance count and placement milliseconds. Those
times include cold survey caching. Use the counts for geometry comparison.
With a capture prefix the test settles a 10 km view, captures three map
images and three species fixtures, then reports DRAW rows for warmed map
views. Each row gives total scene triangles and milliseconds including
the wait for the GPU. Ground captures use the reverse heading. Scope means
4×. The test never advances gameplay. Run the same harness on f75e9f2
using its original four-level species indexing and shader build.

The combined Linux suite runs the benchmark with
`python tests/build.py --vulkan --island` after the survey check. That route
stages a temporary release manifest with the normal map bake and writes
the captures to build. The test exercises cached views, so shadow geometry
is included in the initial capture and omitted from the timed repeats.

## Rendered comparisons

Each pair shows the same 1280×720 engine view with unchanged scene inputs.
Images are JPEG exports of the actual Vulkan framebuffer.

| Bothnia | Before | After |
|---|---|---|
| Ground | ![Ground before](forest/ground-before.jpg) | ![Ground after](forest/ground-after.jpg) |
| Scope | ![Scope before](forest/scope-before.jpg) | ![Scope after](forest/scope-after.jpg) |
| Flight | ![Flight before](forest/flight-before.jpg) | ![Flight after](forest/flight-after.jpg) |

The captures retain the main silhouettes, openings and sight lines.
Branch curves, distant crown outlines and shadow shapes differ. The old
fourth specimen looked like a second birch. Its actual snag is shorter.
The airborne cards retain a footprint but are still flat representations.
These stills cannot verify popping and shimmer in motion.

## Timing and limitations

GCC C++20 -O1, Linux, Mesa llvmpipe LLVM 19.1.7 software Vulkan, 10 km,
five warmed draws per pose, driver wait included, no presentation, no
gameplay tick. Each pair below is median / worst in milliseconds.
Read the comparatively small ground improvement cautiously. The samples
overlap and include scheduling noise.

| Camera | Before | After | Total scene triangles before → after |
|---|---:|---:|---:|
| Ground | 213.2 / 241.1 | 195.4 / 232.2 | 391,550 → 266,556 |
| 4× | 764.0 / 1,074.3 | 455.5 / 586.2 | 3,016,559 → 1,084,783 |
| Flight | 234.9 / 491.1 | 153.0 / 268.3 | 522,990 → 80,124 |

Peak process RSS including driver and captures was 584,504 → 499,836 KiB.
Cold ground placement took 66.4 → 71.8 ms in this pair, including survey
cache generation. An earlier changed run during compilation took 68.7 ms
for placement and 311.3 ms per ground draw at the median. Measure warmed
placement and driver costs separately on target hardware before drawing
conclusions about CPU savings. The new lists keep reusable scratch storage
for two shadow batches. Alpha-tested pixel costs and texture bandwidth
remain. No claim of equivalent FPS improvement or measured VRAM savings.

The stock 1080p menu went from 4,142,374 to 1,088,218 initial triangles
including non-tree geometry. Initial draw calls rose from 69 to 71.
The fixed camera still took 929 triangles in two calls for ambient updates.
Cached pixels matched the new full redraw exactly. A fresh first-frame
capture supplies the static fallback. For rollback, restore the baseline
renderer and matching shaders and still together, then rebuild. No save
migration is involved.

## Verification

The separate OpenGL and Vulkan range regressions passed. The Vulkan run
took 81.55 seconds with 990,900 KiB peak RSS. The staged Bothnia benchmark
reproduced all six raw images byte for byte on a second run. Menu cache,
package and benchmark helper tests passed. The Windows player passed a
Zig Clang syntax check with the existing local floating-point from_chars
declaration shim. Native MSVC, GPU timings, motion and visual transitions on
Windows remain for the normal hardware check. No additional benchmark pair
is requested.
