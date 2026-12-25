# Meridia completion and performance

25 December 2026. This is the project roadmap for world authors and renderer
developers. It connects the [survey](results/meridia.md), [streaming results](results/streaming.md)
and [Koivu detail plan](KOIVU.md). The owner wants a complete playable island.
The following sequence is proposed for discussion. No implementation is implied.

## What is live

The 32.768 km square streams base relief. The original survey estimated
539.97 km² above sea level before inland water. Detailed forestry, the live
road and editable soil remain concentrated in the 1,024 m square. The former
510 m travel limit is gone. Travelling over the seabed is still possible.
A named location or a change in ground height does not establish a playable site.

On a1536d4 the World 2 plan has 22 named sites and 31 unique undirected
road links. Rivage–Vale also occurs in reverse. Sampling the centre lines
every 10 m from each authored start, rounding to metre coordinates and
checking survey waterDistance below zero flagged six unique links.
Review Bay–Faro, Ayuna–Arbor, Westhaven–Glen, Cairn–Central, Rivage–Vale
and Linden–Rio. This screening cannot certify road width, gradients,
seasonal flooding, bridge clearance or passability.

## Proposed map milestones

1. Validate the whole survey. Check slopes, shorelines, drainage, port access,
   settlement footprints, runway grades and crossings before placing buildings.
2. Establish water levels, coast, rivers, lakes and continuous regional ground
   materials across the island. Share physical surface and depth queries with
   all characters and vehicles. Test shores and submerged terrain.
3. Connect all 22 destinations with graded roads, junctions, bridges or
   deliberate fords. Test the coastal circuit and both inland routes by vehicle.
4. Populate all 13 land regions with appropriate ground cover, woodland,
   clearings, rocks and wetlands. Verify collision and concealment at boundaries.
5. Finish Koivu town and the northern airfield approach as a quality check.
   Use authored layouts and reusable public prefabs for all 12 towns, three
   cities, four ports and three airfields. Verify access, furnished interiors,
   entrances and usable routes through each site.
6. Verify the entire island on foot, by vehicle and from the air. Revisit cells
   to check persistent mission edits, damage and objects. Check a community
   package through the same loader. Inspect every region and benchmark the
   busiest routes before declaring completion.

Keep layouts, assets and editable placements in public package data. The
engine supplies generic capabilities. Automated settlement generation remains
undecided. Preserve the test range and avoid introducing another demo map.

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
22. Check Vulkan, OpenGL and equivalent official and mod packages.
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
