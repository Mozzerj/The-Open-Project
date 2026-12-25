# First island · 100 stages

World authors and engine developers use this sequence to plan and review
the first production island. The master design and subsequent owner
decisions govern it. This is a work plan, not a list of shipped features.

25 December 2026. The owner approved [Phase A](results/meridia-phase-a.md) and the
[Phase B heightmap](results/meridia-phase-b.md). [Phase C](results/meridia-phase-c.md)
covers stages 21–30. [Phase D](results/meridia-phase-d.md) covers stages 31–40 on the same island. [Phase E](results/meridia-phase-e.md) covers stages 41–50.
Keep [Meridia V1](MERIDIA.md) as a developer-only control. Preserve the more
detailed requirements in [Koivu](KOIVU.md) and [Weather](WEATHER.md),
including the 256 MiB active deformation trial and sparse saved changes.
The [performance work](MERIDIA.md#retained-24-stage-performance-plan)
remains separate. Measure identical workloads before and after changes.

## A · World design

1. Preserve Koivu and record its quality baseline.
2. Define map scale and coordinate conventions.
3. Design a new island silhouette.
4. Establish geological regions.
5. Design mountain ranges and passes.
6. Define watersheds and drainage basins.
7. Establish climate regions.
8. Identify settlement and infrastructure locations.
9. Produce a detailed 2D geographical proposal.
10. Review the geography with the owner before terrain generation.

## B · Terrain authoring

11. Establish the public terrain authoring format.
12. Support real-world elevation imports.
13. Create the base heightmap.
14. Apply hydraulic erosion.
15. Apply thermal erosion.
16. Model sediment deposition.
17. Create glacial terrain features.
18. Shape coastlines and seabeds.
19. Create physically coherent rivers and lakes.
20. Validate drainage and review a revised heightmap.

## C · Physical materials

21. Generalise the existing surface system.
22. Establish editable material presets.
23. Implement layered terrain.
24. Define underlying rock and soil depth.
25. Implement soil moisture.
26. Implement bearing strength.
27. Implement compaction and disturbance.
28. Implement surface friction and resistance.
29. Connect physical properties to visual materials.
30. Verify consistent handling across the island.

## D · Weather and environmental changes

31. Implement the shared calendar.
32. Implement regional temperature.
33. Implement moving weather systems.
34. Implement rainfall and interception.
35. Implement infiltration and drainage.
36. Implement puddles and shallow water.
37. Implement snow accumulation.
38. Implement snow compression and displacement.
39. Implement freezing, melting and thawing.
40. Implement seasonal ground changes.

## E · Roads and physical interactions

41. Implement terrain-following road authoring. The owner clarified that
    the Phase B polylines are route sketches only. Choose corridors along
    contours and through saddles to reduce sustained gradients. Join straights
    with smooth bends of suitable radius. Keep tight turns where terrain or
    junctions justify them. Check grades again after fitting the curves.
42. Implement road foundations and shoulders.
43. Implement ditches and drainage.
44. Implement dirt tracks and footpaths.
45. Generalise physical deformation.
46. Integrate wheeled vehicle contacts.
47. Establish tracked vehicle contact support.
48. Integrate character and equipment loads.
49. Implement emerging trails from repeated traffic.
50. Verify persistent terrain consequences.

## F · Koivu-quality streaming

[Implementation and measurements](results/meridia-phase-f.md)

51. Remove coordinate-dependent terrain quality.
52. Generalise Koivu's detailed vegetation system.
53. Implement regional vegetation definitions.
54. Stream ground cover and small environmental assets.
55. Implement regional rock and debris placement.
56. Stream detailed terrain around physical activity.
57. Implement sparse persistent terrain storage.
58. Verify continuity across tile boundaries.
59. Benchmark representative environments and weather.
60. Review the complete island in noclip.

## G · Environmental integration and detail

[Implementation and test results](results/meridia-phase-g.md)

61. Record Koivu appearance and resource use.
62. Audit fixed terrain and vegetation allocations.
63. Bake the starting region from the island survey.
64. Use surveyed routes and waterways at spawn.
65. Replace fixed rock, timber and vegetation lists with stand placements.
66. Remove the pinned square and transition zone from regional maps.
67. Give streamable terrain one visual residency policy.
68. Keep physical activity independent of the camera.
69. Verify sparse edit persistence across unloading.
70. Repeat outbound and return flights.
71. Blend habitat influences.
72. Calculate bank distance and water depth.
73. Calculate drainage and moisture suitability.
74. Calculate exposure to open water.
75. Expose editable environment presets.
76. Compile the layers with the public terrain tools.
77. Shape coastal terrain.
78. Place exposed rock.
79. Separate sand and shingle.
80. Identify sheltered bays.
81. Blend the shallow bed with deeper water.
82. Distribute shoreline plants and debris.
83. Render ripples, foam and wet surfaces.
84. Generate clustered vegetation.
85. Vary forest edges and openings.
86. Place saplings near parent stands.
87. Add shrubs and understory.
88. Add habitat-dependent litter.
89. Vary boulders and fallen wood.
90. Stagger changes in vegetation detail.
91. Shape physical hummocks and hollows.
92. Bind peat and saturated ground profiles.
93. Cut drainage channels and fill hollows.
94. Populate reeds and sedge clumps.
95. Apply weather and seasonal ground conditions.
96. Test walking and vehicle movement.
97. Check terrain, water and collision continuity.
98. Compare bundled and mod package results.
99. Measure CPU, rendering, memory and streaming.
100. Review island coverage and representative views.

## Rules across phases

Use the same public definitions, authoring tools and runtime for official and
community maps. Author the geography once and prepare static data offline.
Keep Jolt and the existing soil contacts. Simulation owns the state shared by
all characters and vehicles. Weather changes surface conditions over time on
one map. Changing view distance, unloading graphics or revisiting a cell
must never reset that state. Keep physical and visual terrain effects distinct.
