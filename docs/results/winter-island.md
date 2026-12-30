# Meridia winter field review · 27 December 2026

Bothnia 8 runs through the public map build and playable Free Roam mission.
Its first winter starts on 23 January 2028 at 14:27 local mission time.
The starting loose snow depth is 240 mm before the local profile. The
forest retains roughly 173 mm, an open field 259 mm and the centre of a
neglected track 25 mm. These are contact depths. No blanket of rigid
collision geometry sits above the road.

[Creator settings](../PACKAGES.md#winter-forests-and-road-margins) ·
[Survey](../../assets/maps/bothnia/layers.json) ·
[Previous measurements](world-authoring.md)

![Same camera before and after, then forest and a second track view](winter-island.jpg)

Top left is the version 7 matched-sky reference. Top right is the version 8
mission at the same viewpoint. Below are a side view and a second stretch
of the track. These are Vulkan captures, resized for comparison. The survey
also covered the reverse view, the opposite verge, the start and a point
450 m down the track. The long straight guide, uniform verge and distant
crown transitions still merit review against the menu.

## Approved sequence

| Stages | Change and evidence |
| --- | --- |
| 1–8 | Reuse the version 6 and 7 reference runs. Separate instrumented draws, identical-content comparisons and the published winter mission. Include flight, walking, prone, driving viewpoint, marks, verge, scope, PiP and return. |
| 9–16 | Cache the authored quarter-metre road samples while nearby. Reuse them on traffic edits. Evaluate additional 10 cm contact samples where required. Account for the cache and discard it on eviction or restore. Use terrain box visibility in both backends. |
| 17–24 | Bound tree models by measured extent, reject invisible stands, use simpler sun casters, keep separate lens instances and restrict magnified work to the area that can reach the optic. The simulation never reads these choices. |
| 25–32 | Keep the mature grid. Add a separately seeded secondary cohort and local saplings. Reject impossible candidates before expensive survey samples. Use terrain, habitat, clustering, clearance, species and dry-root tests. |
| 33–40 | Generate verge regrowth with different tree setbacks per route. Allow branch overhang. Keep centres, runway clearings and drainage ditches clear of new stems. Four route guides now use the maintained preset. |
| 41–48 | Apply local retention to the shared pressure and traction path. Interpolate habitat depth on nearby terrain. Resolve road retention across coarse triangles using signed lateral distance. Pack the weather display field in the existing uniform allocation. |
| 49–56 | Break up encroaching grass, vary verge size, keep the independent deadwood and stone stream, and give litter, logs and rocks a seasonal receiving surface. Live contact marks still use the sparse save. |
| 57–64 | Use winter daylight, an overcast sky, cold precipitation sprites, canopy snow and distant directional crown cards. Keep the long view range. Shade opaque snow without sampling every underlying material. |
| 65–72 | Bake all 35 road guides and nine habitats through the shared tools. Keep the island outline, waterways and surveyed locations. Traverse the entire 32.768 km square and exercise the editor. |
| 73–80 | Compare renders, guest package, weather and terrain persistence, vehicle contacts and streaming. Keep the live menu as a reference until visual and hardware acceptance. |

## Authoring and checks

The route solver produced 111.29 km of main road, 64.41 km of local road,
51.53 km of forestry track, 20.46 km of maintained track and 5.07 km of paths.
The editor loaded 39 features, added a route, undid and redid it and exported
40 features. Seven terrain tests and the package test passed. The package
version changed. Use matching game and package versions for saved sessions.

The stand sweep visits all 262,144 cells, including water. It counts stems
by regenerating them, without loading the whole forest simultaneously.
The final sweep took 41.2 seconds and reproduced the initial count of 14,796,059 trees including saplings, up from
7,768,155. It also found 488,779 rocks and 178,851 pieces of timber.
The existing grouping of far crowns samples mature stands. Infill and
verge stems use the near stand path. Check transitions while moving.

The regional test covered 34,816 edge pairs, distant camera eviction and
return, road height, root ownership, dry ground, route setbacks, four
edited tiles and 1,232 bytes of edits. The driving probe recorded a
maximum 0.0762 m of wheel clearance across 12,000 contacts, a change
from reverse to forward in 59 simulation ticks and a final 10.38 m/s.
This covers the starting track. It does not qualify every vehicle or road.

Both the older spring fixture and January mission passed tests/weather.cpp.
The winter test checks for a frozen first day and follows the calendar to
warm rain and melt. It retains the spring fixture's original 20-hour test.
The winter annual water balance error was 3.87 × 10⁻⁷ relative to input.
The 144-cell baseline used 3,472 bytes. These checks include mid-storm
restore, sparse prints, elapsed-time catch-up and replicated weather.

Two independent guests joined a dedicated Bothnia 8 host on loopback,
took separate slots, moved and fired. Both passed again with 4% simulated
outgoing loss and 3% receive reordering. The guest harness adds 35 ms in
each direction. These are functional checks. The combined Linux test
harness used -O0 after GCC 14 flagged a possible uninitialised standard
library map during Peer reset at -O1. The warning remains to be investigated
in the optimised network build. The separate rendering probe used -O1.

## Reproduction

Build the normal game, then compile tests/forest.cpp with TOP_VULKAN and
the same dependencies and shaders. Pass the staged assets/package.json,
an output prefix and one of these test harness modes.

- `matched` matches the menu sky on the selected map. Use version 7 content for comparison with the old engine.
- `published` uses the actual mission lighting, weather and precipitation. It omits the live simulation, player weapon and UI.
- `survey` captures four directions and three other positions along the starting kilometre.
- `published-diagnostic` enables counters. Keep query timings out of the normal runs.

For the mod control, add the following file to a clean Mods directory and
append that directory and verification.explore to the published command.
Compare both prefixes using tests/compare_world.py.

```json
{"id":"verification","version":"1","requires":{"core":"1","bothnia":"8"},"definitions":{
"habitat":{"preset":"bothnia.taiga","clumps":3.9,"micro_relief_m":0.057},
"woods":{"preset":"bothnia.woods","habitat.a":"verification.habitat","clutter_m":24,"recovery_hours":36,"mud_depth_m":0.032},
"world":{"preset":"bothnia.world","forest":"verification.woods"},
"explore":{"preset":"bothnia.explore","world":"verification.world"}}}
```

All twelve images matched exactly between the published package and the
separate inherited mission, including both optics and three species fixtures.

## Performance

Linux x86-64, CPU Vulkan via llvmpipe LLVM 19.1.7. Four raster threads
on six logical CPUs, 1280 × 720 and 10 km terrain range. Each view waits
for terrain to settle and draws once before five completed draws. The
45 timed draws include a GPU completion wait. They exclude cold streaming,
interactive movement and mission ticks. RSS includes the software renderer.
Timings vary with shared host load. Compare the same content first.

| Code and map | Triangles across 45 draws | Median ms | p95 ms | Worst ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| 6 reference repeat | 12,204,405 | 310.6 | 559.6 | 953.8 | 557.9 |
| 7 reference repeat | 13,540,500 | 341.9 | 654.2 | 768.6 | 596.2 |
| First optimisation on 7 | 9,988,390 | 294.0 | 570.7 | 676.2 | 562.2 |
| Final code on 7 | 8,604,075 | 297.2 | 537.4 | 635.5 | 566.6 |
| First winter candidate | 14,629,095 | 499.3 | 832.4 | 1,010.4 | 615.2 |
| Final winter mission | 11,184,150 | 411.5 | 883.3 | 1,311.4 | 613.4 |

On version 7 content with the same menu sky, the new code reduced submitted
triangles by 36.5%, median time by 13.1% and p95 by 17.9%. On the published
winter mission, median time improved by 17.6% from the first winter candidate.
The tail worsened. Compared with version 7, median time remained 20.4% higher
and p95 35.0% higher, despite 17.4% fewer triangles. The content and weather
changed together. These figures do not isolate a single cause.

The initial winter diagnostic captured 1.32 million vegetation fragment
invocations in the scope versus 0.53 million on the earlier island.
The final magnified tree submission fell from 427,420 to 160,844 colour
triangles in the placement probe. The ordinary scope took 451.9 ms at the
median. PiP still took 883.3 ms. Next isolate alpha overlap, canopy shading
and shadow costs with GPU timestamps and check moving-camera streaming.
No automatic changes to visibility, density or resolution are used.

## Remaining acceptance

Keep the menu reference. Inspect driving, snow transitions and the scope
while moving. Verify native Windows Vulkan, the 8 GB minimum profile and
the OpenGL fallback. The Windows player passed a cross-target syntax check.
Cold-weather particles are local presentation and do not yet test roofs.
Distant road lanes approximate the gauge without creating collision.
Use the previous executable, shaders and matching package together for
rollback. Do not substitute an older package in an active campaign.
