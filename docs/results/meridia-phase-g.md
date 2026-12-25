# Meridia · environmental integration and detail

25 December 2026 · Bothnia 5 · [Stages 61–100](../ISLAND-PLAN.md#g--environmental-integration-and-detail)

Build-Game.bat bakes the map into the portable game. Choose Play →
Meridia / Free Roam and start fresh on this revision. Keep earlier terrain
saves with the previous build. Everyone in a session needs matching data.
See [public settings](../PACKAGES.md#shore-and-wetland-settings).

## 61–70 · Resolving the fixed square

The old camera already released visible terrain pages. At 14 km the scene
still held 508,928 fixed terrain triangles, 105,030 fixed vertices, 569 trees,
1,171 solids and 480 dedicated soil sections. Some were culled. Counting all
of them as drawn every frame would overstate the rendering cost.

The original square overrode real drainage and a survey track already
passing through the vehicle spawn. With the owner's approval the island
now uses its own bed, water and fitted track. It no longer stamps the
demonstration height patch or its separate stream. Legacy developer
fixtures retain their original authoring path. Regional surveys use the
same terrain sampler for the centre and the rest of the island, including
sight queries. The root mesh is deliberately coarse and resident. The
camera requests detail while Jolt follows vehicles. F2 leaves the avatar,
vehicles and simulation state in place.

Three 14 km round trips returned 12, 0, 12 origin detail pages at the
first update of each leg. The regional mission had no fixed foreground
mesh, local triangle array, fixed trees or dedicated lane soil sections.
Visual caches can retain recently visited cells until eviction. Returning
does not recreate mutable terrain from a visual cache.

## 71–83 · Coast

The existing SciPy bake measures bank distance, elevation above nearby
water, slope and open sea fraction at two scales. Exposure approximates
shelter without a wave solver. The initial classification found just
eight exposed rock samples because most of the coast sat near 45 cm
above sea level. Carrying the island's rock ridges into exposed areas
before drainage and road fitting produced 23,028 exposed rock, 7,007
shingle and 2,865 sheltered bay samples. Sand and wetland rules remain
editable. The shared shader uses depth, atlas bed colour, ripples and
foam. Shallow transmission estimates the bottom colour. It does not
refract arbitrary submerged objects. The water surface follows the
survey at close range. Distant inland water and small bank silhouettes
can simplify during refinement.

## 84–96 · Habitats and contact

Bilinear weights select stable habitat parents for individual candidates.
Runway exclusion cells stay clear. A continuous density field groups trees,
young trees share the solid placement path and changes of detail are
staggered. Litter, shrubs, reeds and short sedges are visual. Large rocks
and fallen timber use simple solid bounds. The first visual review showed
isolated reed tufts and parallel ripples. The second pass grouped sedge
leaves, blended moss into wet soil and varied wave fronts.

The 2 m bed has physical peat hummocks and shallow drainage grooves.
A surface overlay fills depressions using the existing weather state.
Local wetness influences support through the shared soil profile. Pools
approximate standing water without solving connected flows or ice failure.
Vehicle sinking follows wheel loading and soil support.

| Linux contact probe | Firm site | Peat site |
| --- | ---: | ---: |
| Local X, Z in metres | 800, 0 | 3760, 944 |
| Walking displacement over 120 ticks | 3.44 m | 0.87 m |
| Vehicle displacement over 420 ticks | 14.72 m | 0.78 m |
| Peak rut | 45 mm | 537 mm |

The vehicle test starts with 120 settling ticks. Displacements include
vertical travel. These two sites demonstrate differing response under
equal commands. They do not predict every vehicle or prove a universal
bogging threshold.

## 97–100 · Reproduction and limits

Run tools/terrain/test_terrain.py. Compile tests/ground.cpp, tests/weather.cpp
and tests/regions.cpp with the same libraries as tests/range.cpp. From
the extracted game directory pass `"" bothnia.explore`. From the checkout
pass `out/Mods bothnia.explore` after the public standalone export.

* The survey and manifest matched byte for byte between the staged archive
  and independent mod export. Both modes reported 6,351,685 trees, 492,494
  boulders and 180,132 fallen logs in 262,144 stands. These are inventory
  counts across the whole survey, independent of simultaneous visibility.
* All 4,198,401 material samples passed. Tests compared 34,816 terrain
  edge pairs, 158,148 water vertices and identified 58,788 pool vertices.
  Four edited tiles added 1,232 bytes to the save. Restore, late join,
  regional weather, snow, freeze and thaw checks passed.
* One GCC -O2 packaged run used 73 MiB peak process RSS without a GPU.
  Enumerating all stands took 10.30 s compared with 5.07 s in the earlier
  Phase F run. The CPU flight sampled all 16,384 blocks in 2.13 s versus
  1.21 s previously. These are heavier workloads on a shared host, not
  controlled frame-rate comparisons. Detailed generation costs increased.
* Ten 800 × 450 Vulkan views using Mesa llvmpipe settled in 6–15 updates
  with 22–48 MiB of visible landscape buffers. The process peaked at
  669 MiB including the software renderer. Final timestamp samples ranged
  from 156 to 401 ms on software Vulkan. No native GPU rate can be inferred.
  Linux probes used the staged data. The Windows translation unit passed
  a MinGW syntax check. Native MSVC launch and 1080p hardware timing remain
  unverified.

For a Windows review use F2, wheel, WASD and Space/Ctrl. Visit the spawn
track, exposed west coast (−13936, 11792), east bay (11856, 6064), lake
margin (−928, 11808) and inland fen (−944, 11968). Fly back to spawn,
slow down and press F2 again. Check road contact, treelines and ground
refinement. The 5000× sweep checks coverage. Only representative locations
were rendered. Aerial detail, sparse shore stretches and fast-flight pop-in
still warrant review.

## Research used in the design

* [Epic streaming and HLOD](https://dev.epicgames.com/documentation/fortnite/streaming-and-hlods-in-unreal-editor-for-fortnite) informed the comparison of coarse cover and independent foreground residency.
* [SideFX density masks](https://www.sidefx.com/docs/houdini/nodes/sop/heightfield_scatter.html) informed weighted placement. The game retains its own seeded stands.
* [Epic water bodies](https://dev.epicgames.com/documentation/unreal-engine/water-body-actors-in-unreal-engine) informed the shared bed and water profile.
* [Finnish mire terrain](https://www.luontoon.fi/en/destinations/kurjenrahka-national-park/nature) and [Baltic shallow water plants](https://itameri.fi/en/nature-and-how-it-changes/habitats/river-deltas/habitats-characterized-by-nymphaeids/) informed the landscape references. Numeric settings are game parameters.
