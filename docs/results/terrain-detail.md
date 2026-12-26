# Regional ground and cover · 26 December 2026

The baseline is 292b419 with Bothnia 5. Bothnia 6 exercises the same
[package settings](../PACKAGES.md#regional-vegetation-and-terrain) available
to a community world. The still menu track has its own authored spacing.
It shares the relief shader and keeps its existing authored props.

## The 50 steps

| Steps | Work and retained design |
| --- | --- |
| 1–4 | Capture the same poses, record repeat draws, split page categories and measure buffer capacity and upload bytes. |
| 5–6 | Share 16-bit quad indices across regional pages. Keep separate face normals via the first provoking vertex on Vulkan and last on GL. Unstructured meshes and pages above 16,384 quads use the ordinary draw. |
| 7–10 | Retain projected error, lens refinement and split hysteresis. Refine half-metre blocks to 10 cm around edits. Keep the base diagonal and shared border samples. Skip all skirts only when four neighbours match. Hysteresis reduces oscillation but does not morph vertices. |
| 11–16 | Add short, world-anchored ridges to the existing broad relief. Blend through habitat weights. Preserve surveyed road crown, shoulder, ditch, drainage, wet peat hollows and hummocks. Road influence suppresses off-road relief. |
| 17–20 | A contact marks both owners at a block edge. Dirty revisions rebuild affected 32 m pages. Check restored height against the physical sampler on all four corners. Keep visual caches disposable. |
| 21–23 | Retain eight photo layers and three derived relief layers. Accept larger author atlases, use mipmaps and keep derivatives fixed through the search. The stock photos remain 128 square. |
| 24–27 | Apply bounded regional parallax with material depths, one search across blends and extra close grain. Fade the search by 15 m, normal detail by 24 m. Skip smooth surfaces and avoid sampling the base colour twice at four-way transitions. |
| 28–30 | Respect wetness, pooling, ice and snow compression. Test camera return, lighting and static viewpoints. Material relief cannot change collision. |
| 31–35 | Derive clusters from habitat, world seed and stable 8 m cells. Draw opaque clumps using the existing tree instance path. One instance covers a tuft, frond, root or stone. Near grass has eleven blades and distant grass four. |
| 36–40 | Mix litter, roots, rock and vegetation with moisture, clear strips, route type and season. Compress close tufts and fronds on clocked deformable soil using shared foot and wheel contacts. Sample actual rut depth at the root. |
| 41–45 | Reject out-of-view pages per lens and cascade. Use opaque faces to avoid cutout overdraw. Nearby plants cast into the first cascade out to 8 m. Keep existing stand cover and far crowns. Cosmetic clutter never modifies AI, collision or visibility queries. |
| 46–50 | Bound the close cache, reuse instance storage, test an inherited mod, apply traffic, compare seven poses and run renderer and package regressions. |

## Comparison

Each image shows the baseline on the left. Terrain includes water and edge
skirts. The baseline submitted every resident page to the main view. The
new DRAWN counters measure the actual colour submissions. PAGES records
resident geometry after redundant skirt removal. Clumps are additional
colour triangles, included in the all-geometry totals. The scope test uses
one magnified view. Timings below are isolated median milliseconds per
completed software draw, baseline / candidate.

| View | Terrain before | Terrain after | Saved | Clumps | All before | All after | Software ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| [flight](terrain/flight.jpg) | 22,236 | 21,724 | 2.3% | 0 | 80,124 | 75,092 | 220 / 252 |
| [ground](terrain/ground.jpg) | 120,750 | 77,492 | 35.8% | 2,845 | 266,556 | 197,672 | 217 / 328 |
| [scope](terrain/scope.jpg) | 230,580 | 118,084 | 48.8% | 2,845 | 1,084,783 | 939,533 | 401 / 464 |
| [prone](terrain/prone.jpg) | 123,984 | 80,342 | 35.2% | 2,732 | 266,872 | 197,331 | 215 / 269 |
| [vehicle](terrain/vehicle.jpg) | 123,344 | 77,782 | 36.9% | 2,786 | 258,068 | 185,657 | 185 / 255 |
| [travel](terrain/travel.jpg) | 132,920 | 83,902 | 36.9% | 2,786 | 267,644 | 191,777 | 186 / 295 |
| [verge](terrain/verge.jpg) | 133,560 | 83,236 | 37.7% | 5,492 | 271,275 | 192,201 | 221 / 269 |

Resident Vulkan page buffers at standing height went from 27,262,976 to
21,254,144 bytes. In the scope they went from 44,691,456 to 33,050,624.
The seven initial page transfers totalled 57,707,676 and 41,214,364 bytes.
These figures include the shared index buffer and exclude instance streams,
textures, trees, staging memory and the rest of the application.

With the camera held at vehicle height, two tyre strips and alternating
contact intervals added 9,576 terrain triangles before and 6,120 after.
The travel edit uploaded 1,893,216 and 902,720 bytes respectively.
Both soil snapshots were 30,712 bytes across six tiles. This test injects
contacts directly. It does not measure a vehicle physics tick.

## Verification and limits

Run the island Vulkan path in tests/build.py with the packaged map. The
tests/forest.cpp capture prefix writes seven world views and three tree
fixtures. For the old checkout use the same poses and contacts without
the new frame fields and counters. Use matching compiler settings, shaders
and vehicle object for each revision. The test uses 1280 × 720, a 10 km
view, a three-pixel error setting, a settled cache, five completed repeat
draws per view and no advancing gameplay. Linux used GCC C++20 at O1 with
NDEBUG and Vulkan llvmpipe, four raster workers and affinity to CPUs 0–5.

Geometry savings repeated across all runs. Software time regressed in the
isolated run. Across 35 draws median rose from 217 to 281 ms, p95 from
472 to 474 ms and max from 481 to 507 ms. Process high water went from
539,872 to 547,748 KiB including llvmpipe. Earlier runs overlapping other
checks gave 471 to 287 ms, then 257 to 310 ms in reverse order. Neither
is a hardware speed claim. Replacing the height search with one offset
gave 306 ms median and worse close detail, so the bounded search stays.
Disabling relief depths in the package gave 263 ms median. This single
comparison suggests shading matters but leaves substantial cost unexplained.
Measure fragment time and instance bandwidth on Windows before claiming
a net speedup. Peak page bytes are only one part of total memory.

Vulkan and GL regression suites passed, as did the 1080p cached/live menu
comparison. The regional probe covered 34,816 edge pairs, 16,384 flight blocks, four
edited tiles, deterministic clump placement, restored ruts and plant
recovery. A separate Mods package inherited the shipped habitat, forest,
world and mission and passed the same checks. Distribution and content
parity tests passed. The Windows player passed a cross-target syntax
check. This does not qualify native Windows, hardware frame time, online
persistence or long-session memory behaviour.

Time is stored as a one-based whole weather hour in the spare 19 bits of
the snow word. Zero reads old records. This costs one additional unsigned
field per live soil node in memory. Previous binaries cannot read stamped
records. Time saturates after 524,287 hours. Without a weather clock there
is no timed regrowth. Older broad grass and reed meshes remain static.
Recovery applies to the close vegetation layer and leaves compaction and
physical ruts in place. A new map profile can change base heights, so use
a fresh mission. For rollback restore 292b419 and its matching campaign
backup together.
