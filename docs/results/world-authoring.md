# Meridia world authoring · 27 December 2026

Bothnia 7 preserves the island outline, focus, named places and runways.
Its 35 editable road guides produce 252.75 km of fitted routes. A forest
track near the starting vehicle is the first close-up review area. The menu
remains a separate visual reference until the playable environment passes
review from every direction. [Authoring guide](../PACKAGES.md#world-editor-and-shared-map-build)

## Work in approval order

| Stages | Delivered and remaining review |
| --- | --- |
| 1–10 | Compare fixed gameplay poses on the same survey footprint with the menu atmosphere. Keep physical weather and measure completed views. The menu art and camera still differ. |
| 11–20 | Public source layers, version, seed, bounds, named features, shared route presets and individual overrides. Legacy guides still load. |
| 21–30 | Creator opens a survey, draws control points and areas, edits and removes features, zooms, undoes, redoes and exports. The canvas previews guides. Fitted 3D preview still requires rebuilding. |
| 31–40 | Retain the catchment solve and seed, apply local offsets and regional erosion strength, use overlapping 2 m erosion tiles and protect airfields and water. The finer pass is selected by area. |
| 41–50 | Route around slopes, share junctions, smooth grades or pin a manual alignment. Shape and drain shoulders and ditches. Apply historic wheel wear to the physical surface. |
| 51–60 | Combine the soil survey, moisture, deposits, shoreline rules and local material overrides. Suppress extra road subdivisions where the profile is flat. |
| 61–70 | Reuse habitat and stand rules with canopy shade, verge stocking, median growth and exclusion areas. Keep authoring independent of renderer instance counts. |
| 71–80 | Connect hollows to pooled water, snow and grip. Preserve weather progression, compacted tracks, sparse changes and vegetation recovery. Seasonal appearance across the whole island needs visual review. |
| 81–90 | Cache the watershed and finished map separately. Store selected residuals in centimetres. Stream close geometry through existing page caches. The compiled survey is still loaded as one resource. Road edits rebuild the material and route pass as a whole. |
| 91–100 | Rebuild the official island and compare a mod inheriting its presets. Check the physical bed, traversal, weather, saving, vehicle handling and rendering. Owner review and target hardware remain open. |

## Before and after

Version 6 above and version 7 below. Both are gameplay captures with matched
lighting, without the menu overlay. These show one location in the test scene.

![Forest access track at the same camera position](meridia-track.jpg)

## Correctness

- The Creator browser check opened all 39 features, added a road, reversed
  and reapplied the change and exported 40 features. The source migration
  preserved the compiled map byte for byte. A second bake reused the watershed
  and the next unchanged bake reused the map. Six terrain tests and the
  portable package test passed.
- The island probe visited 262,144 cells and 16,384 camera blocks. It counted
  7,768,155 tree placements, 488,548 rocks and 178,710 pieces of timber.
  It verified 34,816 edge pairs and restored four edited tiles from 1,232
  additional bytes. Peak resident memory in this probe was 77 MiB. The
  51,574,481-byte map includes 188 non-empty fine erosion tiles.
- Sampled starting-track mesh vertices matched terrain queries, including
  8.26 cm of authored wear. Vertical skirts and water are excluded. This
  checks vertex positions, not interpolation between vertices.
- The standalone handling test exercised four and eight wheels,
  moving save/replay, idle and supports. Use tests/acceptance/track.cpp
  with the staged Packages directory and bothnia.explore for the dedicated
  starting-track check. It holds reverse for 200 ticks then forward for 1,300,
  committing soil each tick. Its clearance threshold assumes the unobstructed
  starting road and is inappropriate for a map with solid obstacles there.

### Vehicle finding

An instrumented drive found 54 wheel contact points over 10 cm above the
surface. The worst was 48 cm high. A tile ending at x = 0 reported contacts
near x = 0.4 m. Even full updates reproduced this. With a complete 32 by 32
block hierarchy and non-colliding padding the same drive had no such hits.
The tile remains 8 m square, with 81 usable samples per axis. The corrected
drive recorded 12,000 wheel contacts and 6.8 cm maximum vertical tyre
clearance. Clearance measures the tyre centre minus radius against the bed,
a different quantity from the contact point itself.

The BTR switched forward after 59 ticks. Continuous reverse was not reproduced.
The direction gate still requires 32 consecutive ticks below 0.25 m/s in
total velocity. On a slope or rough ground the gate can reset. Test an
incline with lateral slip before changing pedal behaviour. No transmission
tuning is included.

## Render cost

Baseline 81e5e61 with the matched capture option and Bothnia 6. Candidate
Bothnia 7. Linux AMD EPYC 9V74, six logical CPUs available to the renderer,
four llvmpipe threads, LLVM 19.1.7 software Vulkan, 1280 × 720, fixed 10 km
range. tests/forest.cpp completed five draws per settled view across flight,
standing, scope, prone, vehicle, traffic, verge, picture-in-picture and return.
The scene probe excludes mission ticks. Times include software rendering and
host contention. They cannot predict Windows GPU frame rates.

The inherited mod selected the same habitat values and mission through its
own definitions. The final nine views and three tree captures matched the
official captures pixel for pixel. A separate Creator round trip rejected a
guide crossing a lake and compiled a revised forty-feature export with
111.69 km of primary roads, reusing the same watershed.

Summed triangles rose from 12,204,405 to 13,921,440 before simplifying
the road mesh. Reusing cuts and removing flat subdivisions reduced that
to 13,540,500, still 10.9% above version 6. Comparing the two version 7
meshes, 0–114 pixels per image changed. The peak channel difference was
103. Inspect silhouette edges in motion. The vegetation budget, 10 km
distance and optics settings were unchanged.

| Build | Median ms | p95 ms | Worst ms | Peak process MiB |
| --- | ---: | ---: | ---: | ---: |
| 6 initial | 271.4 | 502.8 | 616.7 | 566.3 |
| 7 before flat road simplification | 277.8 | 629.9 | 789.4 | 601.3 |
| 7 simplified initial | 379.4 | 635.1 | 720.7 | 595.7 |
| 6 repeat | 310.6 | 559.6 | 953.8 | 557.9 |
| 7 simplified repeat | 341.9 | 654.2 | 768.6 | 596.2 |

The repeat cost increased 10.1% at the median and 16.9% at p95. Peak memory
increased 38.3 MiB. Short software runs were noisy and some overlapped
compilation. Treat this as an open regression. Profile the road page rebuild,
contact sampling and scope and PiP work before increasing density. Check
native Windows Vulkan and the 8 GB profile in the next benchmark batch.
The Windows player passed cross-target syntax checking only. OpenGL, network
replay, long-running campaigns, native GPU captures and an all-directions
visual review of the first kilometre remain unverified. Preserve the previous
package and executable for existing saves. No menu replacement yet.
