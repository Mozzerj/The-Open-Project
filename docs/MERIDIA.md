# Meridia benchmark V1

**Historical benchmark.** Play now uses [Bothnia](../assets/maps/bothnia) for Meridia.
Use the [current build guide](WINDOWS.md) and [map standard](CONTENT_STANDARD.md).
The small legacy survey below is a development fixture.

25 December 2026. The first island benchmark uses the same
[World 2 survey](../assets/maps/meridia.map) and [package loader](PACKAGES.md#populating-a-benchmark-world)
as community worlds. Launch Koivu for the populated map. The existing
test zone remains the small control. See [Windows checks](WINDOWS.md#meridia-v1-flight-benchmark).

## What the 20 stages delivered

| Stages | V1 scope |
| --- | --- |
| 1–3 | Measured the original terrain sweep. Kept the existing 32.768 km square and 13 land regions. Applied atlas surfaces and agricultural patterns outside the detailed sector. |
| 4–6 | Sea surface, simple river and lake surfaces, graded roads, streets and solid causeway crossings. Added access to auxiliary sites and removed a duplicate road. |
| 7–10 | Seeded conifers, broadleaf stands, shrubs with near grass, rocks, alternating fields, hedges and farmhouses. Static placements are indexed at load. Geometry streams in terrain patches. |
| 11–15 | Exterior house, shed, container, tower, hangar and barracks presets. Districts at the 3 cities, 12 towns, 4 ports and 3 airfields, plus two industrial and two military sites. |
| 16–17 | Reduced distant crowns and building silhouettes. Shared bounds for character movement, sight rays and vehicle collision. Jolt adds solids to its existing 64 m pages. |
| 18–20 | Eight automatic survey flights, headless coverage and road checks, renderer captures and software Vulkan memory measurements. Native Windows performance and interactive F2 review are pending. |

The [original survey](results/meridia.md) measured approximately 540 km²
above sea level before inland water. The detailed 1,024 m Koivu square
remains pinned. The V1 catalogue around it contains 111,912 conifers,
185,984 broadleaf trees, 74,401 shrubs, 13,892 rocks, 2,900 houses,
131 sheds, 75 hangars, 7 towers, 390 containers, 63 barracks and 675 hedges.
These are placements across the world, not simultaneous draw counts.

## Verification

Compared with the [earlier sweep](results/streaming.md), using the same
1080p view at 850 m altitude on Linux software Vulkan. The figures include
the streamed patch meshes only. Patch counts may change near the cache
ceiling as asynchronous jobs finish.

| Range | Original triangles | V1 triangles | V1 buffer bytes, one renderer |
| --- | ---: | ---: | ---: |
| 5 km | 28,160 | 34,434 | 5,459,968 |
| 10 km | 33,280 | 100,904 | 16,003,072 |
| 15 km | 39,680 | 126,904 | 20,123,648 |
| 25 km | 503,040 | 527,562 | 84,045,824 |
| Unlimited | 560,640 | 574,090 | 91,508,736 |

The software Vulkan process peaked at 656,977,920 bytes during the
headless route selection checks with the scene and renderer loaded.
This excludes the later rendering sweep and cannot predict native FPS.
The repeated static draws matched with no further landscape uploads.
The road screen sampled every 4 m along 36 links, found no solid placement
inside the 3 m corridor and measured a maximum grade of 14.01% after rounding
up. This does not certify end-to-end driving or all junction clearances.

## Limits for further work

* The benchmark uses exterior proxies and simple bounds. Interiors,
  detailed collision, destructible scenery and persistent changes across
  the island remain future work. The original Koivu soil corridor still
  owns deformation.
* Water is visual. Inland surfaces follow the carved bed. Swimming,
  buoyancy, submersion and actual under-bridge passages are absent.
* Roads and fields can show steps at patch boundaries. Distant vegetation
  can visibly change density. The catalogue remains resident and the
  original CPU mesh count budget estimates fixed terrain only.
* Verify native flight pacing, high-speed tile churn and crowded views
  before tuning. Review the [Koivu plan](KOIVU.md) for later detail work.

## Retained 24-stage performance plan

Use stages 1–6 to capture the current baseline, then repeat measurements as
the map fills out. Address measured stalls before multiplying expensive detail.
Keep 10 km by default and the optional unlimited setting. Do not trade away
collision, gameplay visibility or simulation state for rendering speed.

1. Audit resource ownership and synchronisation.
2. Time buffer allocation, destruction and retirement directly.
3. Separate terrain, vegetation and shadow GPU times.
4. Record camera pose, view distance, cache state and streaming demand.
5. Create repeatable, data-driven camera routes.
6. Establish cold and warm baselines.
7. Pool fixed-size terrain slots in larger GPU buffers.
8. Reuse slots only after the owning frame has finished.
9. Compare mapped storage with staged transfers to device-local memory.
10. Separate visible and resident terrain sets.
11. Bound recently viewed terrain by memory and evict eligible old pages.
12. Prioritise coverage, near terrain, optics, travel and distant refinement.
13. Budget upload bytes and CPU time per frame without starving requests.
14. Keep coarse coverage until replacements are ready.
15. Improve geometric error estimates for screen-space selection.
16. Blend between parent and child heights during refinement.
17. Verify seams, transitions and alignment with physical ground.
18. Improve camera and optic culling with conservative bounds.
19. Restrict shadow invalidation to affected casters and regions.
20. Group compatible geometry and bindings by pass and material.
21. Benchmark Vulkan indirect drawing and keep it only if beneficial.
22. Compare matching Vulkan views from equivalent official and mod packages.
23. Run memory, visual and performance regressions.
24. Compare identical routes and document remaining bottlenecks.

The a1536d4 Windows island capture on an RTX 3060 Ti at 1080p averaged
91.6 FPS over 6,460 intervals. P99 was 24.10 ms and the worst interval
was 153.61 ms. All 16 estimated retirements above 200 buffers coincided
with intervals above 33 ms. Direct attribution remains unverified.
The capture did not record the selected range or camera path.

Trial values only — 128 MiB CPU mesh cache, 256 MiB GPU terrain storage
across frames, 16 MiB staging, 2 MiB normal and 4 MiB maximum uploads
per frame with a 1 ms CPU target. Keep CPU visibility initially. Compare
turns, forest flight, rapid ascent, island crossings, panoramas, optics,
return visits and repeated loops. Report frame percentiles, stalls, memory
and visual differences. Repeat on minimum hardware before claiming 60 FPS.
