# Skarv terrain and rendering review · 29 December 2026

**Research only.** The first experiment should put existing terrain detail
where it will change the skyline. A global change from 2 px to 1 px left
all three test views with exactly the same triangle counts. Shape, distant
tree silhouettes and aerial perspective also need separate attention.

## What the current build selects

On revision `200e927c`, Linux AMD EPYC 9V74, C++20 with -O2, load the
staged `skarv.explore` package, prepare the scene and initialise soil. Use
a fresh [Landscape](../../src/range/landscape.hpp) for each view and
setting, looking along −Z, right +X, 16:9, 1080/1.24 px focal length,
1× zoom. Call update with a 3 ms pause between calls until 30 consecutive
updates report zero pending. Three process runs matched on all counts.

Each cell shows **selected ground triangles / pages still meeting the
initial split test**. Ground includes water and skirts before final render
culling. These counts exclude separate layers, vegetation, shadows and
picture-in-picture. They cannot predict GPU frame time.

| Range and target | Spawn (5, ground + 1.7, −100) | Lake (0, 240, −430) | High (0, 520, −430) |
|---|---:|---:|---:|
| 10 km, 3 px | 522,684 / 5 | 488,528 / 0 | 453,094 / 0 |
| 5 km, 3 px | 485,290 / 0 | 453,328 / 0 | 420,454 / 0 |
| 5 km, 2 px | 498,094 / 98 | 490,580 / 84 | 483,698 / 55 |
| 5 km, 1 px | 498,094 / 309 | 490,580 / 298 | 483,698 / 235 |

Skarv defaults to 10 km, 3 px and a 128 MiB terrain setting. At the lake,
halving range saved 7.2% of selected triangles. Tightening to 2 px then
added 8.2%. The diagnostic counts selected pages wider than 32 m whose
near distance is below their width or whose projected error exceeds the
target. It uses the unmeasured page sphere and the initial threshold,
excluding hysteresis. Some requests are outside the final visible area.
The ground cache caps at 1,200 entries. A full cache stops submission
before incrementing the pending count. Track capacity refusals separately
from work in flight and measure which refused pages affect visible pixels.

**Follow-up with the new diagnostic counter.** Using the same lake pose
at 5 km on one landscape, switching targets through 3, 2, 1 and 50 px
gave 0, 336, 1,192 and 0 requests deferred for capacity after settling.
At 1 px the 298 parents each needed four children. The first three totals
matched the table. The final deliberately coarse control selected 55,788
triangles. The counter reset as demand fell. The selection rule is unchanged.

The isolated probe checked all 1,024 survey pages. The broader
[regions test](../../tests/regions.cpp) passed on Meridia and stopped on
Skarv at “Missing streamed habitats”. Skarv has all 1,050,625 habitat
entries. The assertion also requires the optional environment grid, which
is absent. Resolve that coverage gap before claiming Skarv acceptance.

## Visible detail per byte

At the centre of the main view, a perpendicular feature of size *s* at
depth *d* covers approximately **871 × s / d pixels**. An 8 m interval
spans 6.97 px at 1 km, 2.32 px at 3 km and 1.39 px at 5 km. At 3 km a
3 px error permits 10.33 m of height deviation. A 20 cm feature falls
below 1 px beyond 174 m. Use the actual lens projection and viewport for
optics. A 4× lens only multiplies coverage by four at equal viewport size.

A separate equal-distance test places all 1,024 pages at 3 km. Take the
8 m Skarv bed survey, build 16 m cells in 256 m pages and compare the
midpoint test with [measure](../../tools/terrain/terrain_error.py) at
stride 2. The latter checks every survey sample against the two actual
triangles. Apply a 1 m minimum error and project the page maximum.

- At 3 px, midpoint testing flagged 283 pages. Full testing flagged 298.
  The 15 missed pages reached 3.97 px. At 1 px, full testing flagged 681.
  This count is independent of the live camera experiment above.
- Four levels of 256–2,048 m pages need 1,360 records. Three 32-bit values
  per page for error and height bounds cost 15.94 KiB before indexing.
  Include road cuts and local edits or invalidate affected bounds.
- A uniform 8,192 m square costs 2.10 million triangles at 8 m spacing or
  13.42 billion at 10 cm. One uncompressed RGBA8 map including mip levels
  costs about 21.3 MiB at 4 m per texel, 341.3 MiB at 1 m and 33.3 GiB at
  10 cm. Use coarse coverage plus reusable close material detail.

## Trees, shape and depth

Four fresh processes exercised [SurfaceData::place](../../src/range/surface_data.hpp)
on the CPU fallback. At spawn the first call took 52.52–54.89 ms. The
first 4× picture-in-picture call after 25 normal calls took 74.07–79.34 ms.
The median of the four warm estimates was 0.918 ms and 2.062 ms respectively
using the upper middle of 24 repeats per process. Main-view instances grew
from 6,702 to 15,911, plus 2,108 in the lens. These isolated placement costs
exclude Vulkan indirect culling, reuse and rendering.

A 1,920 × 1,080 output at 60 Hz is 124.4 million display pixels per
second. The padded 866 × 866 optic rectangle adds up to 749,956 pixels
per frame, or 36.2% of that viewport area. This is a coverage estimate
before masking and overdraw. Shadows and other passes add separate work.

In the unzoomed lake view 2,424 of 2,768 tree cards (87.6%) use width
multipliers from 16/6 to 64/6. Stretching individual crowns this far can
turn forests into horizontal strips. Check the real indirect path at the
same poses. In clear weather, the [aerial shader](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/shaders.hpp)
gives a horizontal 3 km ray transmission of
`exp(−3.912 × 3000 / 7200 × exp(−y / 55))`. At local elevations 0, 240
and 520 m this retains roughly 20%, 98% and 99.99% of surface contrast.
This helps explain why high ridges can look equally close.

Skarv uses the World 2 path with habitats. It lacks the extra compiled
rock and snow detail used in the Fjell study. The existing strata tool
rejects refinement combined with habitats and the relief tool assumes a
16 m source. Make the editor, compiler and loader support the combination
at 8 m before adopting those details. Preserve habitat data through every
step and test a renamed mod with the same inputs.

## Proposed order and verification

1. Count denied detail and rank complete child groups by visible error
   removed per byte. Reuse the full survey test for 8 m maps with habitats.
   Keep parent coverage and hysteresis. Compare seams, turns and lens entry
   against [Far Cry 5 terrain selection](https://gdcvault.com/browse/gdc-18/play/1025261/Terrain-Rendering-in-Far-Cry).
2. Prepare nearby stands during loading, bound subsequent work and restrict
   extra placement to the lens footprint. Fit distant clusters to canopy
   coverage. Test against [Horizon’s placement approach](https://www.gdcvault.com/play/1024700/contactUs).
3. Rework one valley offline. At 32 m resolution [Skarv](g105.md) has
   39.6% of samples above 45° versus 24.9% in the high Alps comparison.
   Vary shoulder widths, connected ribs and glacial troughs using
   [glacial erosion research](https://www.cs.purdue.edu/cgvlab/www/resources/papers/Cordonnier-ToG-2023-forming.pdf).
   Recheck all [eight cases](mountain-references.md), especially F, and
   the previous elevation windows. No new geometry was rated here.
4. Bake broad rock, drainage and snow retention masks. Blend fine detail
   by slope and exposure following [Frostbite’s terrain work](https://media.contentapi.ea.com/content/dam/eacom/frostbite/files/chapter5-andersson-terrain-rendering-in-frostbite.pdf).
   Keep close relief on suitable surfaces. Test a weak background haze
   independent of valley fog. Preserve visibility rules and collision.
5. Use the same public tools for stock and renamed community packages.
   Keep fixed graphics settings and camera-independent simulation. Compare
   matching stills and motion at spawn, over water, along ridges and in optics.

**Minimum hardware remains unverified.** Use [Standard](../MASTER_DESIGN.md)
at native 1920 × 1080, 5 km, Ryzen 7 2700X, GTX 1660 6 GB, SSD and 8 GB
installed RAM. Host and play with 32 players, 100 active AI, 20 ground
vehicles, 6 aircraft and 10,000 persistent objects. At 60 Hz each frame
has 16.67 ms. Try 14 ms each on the overlapping CPU critical path and GPU,
leaving 2.67 ms headroom. Start by testing a 1.5 ms CPU and 4 ms GPU share
for terrain and vegetation. These are provisional budgets. Verify actual
frame intervals, p50/p95/p99, consecutive misses, startup and warm
traversal, uploads, waits, VRAM and the provisional 4 GiB joint resident
target. Match delayed GPU timestamps to submission IDs. The older
[Windows measurements](meridia-windows.md) used another map and GPU.
