# Winter optics and forest review · 27 December 2026

The previous [winter run](winter-island.md) separated renderer improvements
from more expensive scenery. Repeat the comparison on the same island before
judging a different road, habitat or weather profile. Keep genuine PiP,
native sample density, the complete simulation and both projections every
frame. No adaptive quality, resolution or refresh changes.

## Renderer work in approval order

| Stages | Work |
| --- | --- |
| A 1–8 | Pin the revision, map, climate, camera path, field of view, range, resolution and worker count. Collect timing and separate diagnostic captures. |
| B 9–16 | Skip road searches for unoccupied pages. Reuse frustum axes and slopes through the terrain traversal. Keep full collision, sparse wear and near shadow coverage. |
| C 17–24 | Share four vertices per tree quad on Vulkan. Keep separate normals on the two provoking vertices. Reuse one index pattern per renderer. Preserve arbitrary ground clumps. Order small branch batches by depth. Check both projections and shadow casters. |
| D 25–32 | Exclude ground logic from the plant shader. Use one canopy snow value only if every packed weather sample agrees after saturation. Fall back to spatial interpolation on mixed cover. Keep the existing two shared shadow maps. |
| E 33–40 | Keep the normal parent where only the optic needs refinement. Wait for complete children. Send each unique page once. The main view selects its parent, the lens and shadows select finer leaves. Preserve skirts on mixed boundaries. Bound submissions by the real lens square. |
| F 41–48 | Mask hidden primary pixels using conservative horizontal strips in reversed depth. Clear only the padded optic rectangle when safe. Keep a full reset for local character geometry. Clip ordinary sprites with the projection. Test leaving the optic, damage to the scene, and independent page ownership. |

## Measurement method

Use the existing tests/forest.cpp developer probe in `published` mode.
Use `published-diagnostic` separately for Vulkan invocation counters.
Nine poses, five completed draws each, one warm draw per pose and an
explicit completion wait. Linux, GCC C++20 -O1 NDEBUG, Vulkan llvmpipe,
four raster threads on six logical CPUs, 1280 × 720, 10 km terrain.
These times include software rasterisation. They exclude the mission tick,
cold terrain generation, player body, weapons and UI. PiP has five samples
per run. Report the range of outcomes without inferring native GPU FPS.

### Checkpoint before changing scenery

The original run used c9d40c9 and the published Bothnia 8 mission. At the
end of D, median draw time was 365.8 ms, essentially level with 364.9 ms
before changes. PiP fell from 803.0 to 603.6 ms. Across the nine main
captures the largest mean absolute channel difference at D was less than
0.001 on an 8-bit scale. Individual high-contrast edge pixels did change.

Before moving to G, we compared a depth-only foliage prepass on and off
in an isolated build on version 8. With the prepass off, the PiP median
was 514.2 ms, with 467,186 submitted triangles. With it enabled the median
was 542.2 ms with 714,368 triangles. The overall median improved, but
p95 went from 514.2 to 616.7 ms, the worst draw increased from 719.5 to
761.6 ms and the mean increased from 349.4 to 352.5 ms. Leave it out.
The best checkpoint is not a prediction of the final result.

A separate diagnostic PiP draw counted 245,747 primary ground vertex
invocations instead of 487,801 and 205,728 lens ground invocations instead
of 305,642. Primary plant fragment invocations fell from 966,440 to
762,485. Lens plant fragments changed very little, from 220,884 to 219,734.
Page storage grew because a wide parent can coexist with its children.
A seam comparison prompted a further change to select skirts per projection.

## Playable winter terrain

| Stages | Work |
| --- | --- |
| G 49–56 | Use the public route fitter for variable station spacing, lateral samples, fixed destinations, grade costs, automatic obstacle avoidance, guide smoothing, worn cross sections and optional long banks. |
| H 57–64 | Apply continuous stand openings to mature trees, infill and roadside growth. Match shade scale. Tune stone and tree abundance. Add an asymmetric meadow. Inspect both directions and refine close grass and grit without increasing their triangle count. |
| I 65–72 | Break the snow and gravel edge with a shared filtered texture. Tint wet wheel paths. Retain seasonal pooling and exposed rock. Set the mission sun and exposure. Sample moving fronts at the eye. Use height-dependent extinction in both projections. Keep the 10 km terrain setting. |
| J 73–80 | Bake the package, exercise the editor, sweep the map, test weather and contacts, check multiplayer, compare mod captures, repeat draw timings and record pending acceptance. |

[Public parameters](../PACKAGES.md#winter-forests-and-road-margins) ·
[Route presets](../../assets/maps/bothnia/routes.json) ·
[Survey](../../assets/maps/bothnia/layers.json) ·
[Environment](../../assets/maps/bothnia/package.json)

The same writer produced 111.29 km of main road, 64.41 km of local road,
44.18 km of automatically fitted tracks, 7.36 km of guided forestry access,
20.42 km of maintained track and 5.07 km of paths. The forestry access
retains its endpoints and peaks at 11.5% fitted grade. The editor loaded
40 features, added a test route, undid and redid it and exported 41.
Seven authoring tests and the package staging test passed. Tests include
spacing bounds, pinned endpoints and old and extended wear records.

## Final measurements

![Menu and old road above, new road and live PiP below](optics-and-forest.jpg)

Top left is the existing live menu reference, top right the previous
playable road. Bottom left is the new playable road from the same ground
position, bottom right the magnified view after the contact test. The
menu has a different camera, scene and weather. Its still image is not
used as a terrain texture. The new bend, meadow, bank shadows and aerial
depth help. The road is still more regular and less reflective than the
menu. Ground clumps remain angular at very short range.

First completed runs with each final package on the shared Linux host
(AMD EPYC 9V74, LLVM 19.1.7). Each row covers 45 draws. The PiP column
uses the median of five. RSS includes the software Vulkan driver.

| Build and content | Triangles | Median ms | p95 ms | Worst ms | PiP ms | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| c9d40c9, Bothnia 8 | 11,184,150 | 364.9 | 803.0 | 908.9 | 803.0 | 595.3 |
| Current, Bothnia 8 | 10,325,850 | 330.6 | 530.6 | 608.5 | 515.9 | 525.3 |
| Current, Bothnia 9 | 9,661,755 | 300.4 | 687.9 | 788.7 | 523.5 | 523.0 |

At fixed version 8 content the median decreased 9.4% and PiP decreased
35.7%. The simple difference between PiP and returning to the same pose
fell from 401.0 to 203.2 ms. This includes the effect of changing views
and is not isolated lens GPU time. Ordinary zoom rose from 454.3 to
468.9 ms on this run. PiP terrain fell from 347,308 to 176,056 triangles.
The corresponding terrain buffer counter grew from 36.88 to 40.47 MB.
The two projections share resources, but retaining parents is not free.

The new scenery and renderer together reduced the first-run median 17.7%
and PiP 34.8% against the original winter build. PiP now submitted 461,472
triangles including 175,528 terrain triangles. The new island had worse
tail latency than the same renderer on version 8. An earlier scenery
iteration measured 334.1 ms median and 669.0 ms PiP. Do not treat a
single set of five samples as a guarantee.

## Checks and limits

![Reverse view, meadow, distant track and vehicle viewpoint](optics-survey.jpg)

* The same authoring inputs work in the World editor and the package
  build. A separate local mod inherited the mission, world, forest and
  taiga preset, repeating the clump, relief, clutter range, recovery time
  and mud depth values. The standard comparison found zero differing pixels
  in all nine mission and three fixture captures. This checks inheritance
  and rendering, not the cost or quality of arbitrary mod content.
* The PiP test on version 9 observed 43 surround parents and 208 lens
  descendants, each with a single owner. The split cleared on return.
  Stationary draws did not re-upload vegetation. The comparison with
  version 8 keeps package inputs fixed. The final code also changes
  grass geometry and road shading, so only the earlier renderer
  checkpoint isolates projection and foliage submission changes.
* The BTR reversed, shifted forward 63 ticks after the change in input
  and finished at 10.38 m/s. Across 12,000 wheel contacts, the largest
  vertical clearance proxy was 0.072 m. The sampled wheel bed and drawn
  road agreed at the test seam. This is one route, not every obstacle.
* The 144-cell climate test passed moving fronts, canopy interception,
  freeze, thaw, checkpoint restoration, LAN state and seasonal transition.
  Relative water balance error was below 0.000001. The camera samples
  front strength on the weather clock. This is height fog, without a
  separate mist simulation or any change to AI perception.
* Both Vulkan and reference OpenGL Windows translation units passed
  cross-target syntax checks. Both reported an existing potentially
  uninitialised role in actors.hpp. Only Vulkan was rendered here.
* All 262,144 cells regenerated in 38.1 seconds, with 11,570,270 stems
  including saplings, 851,233 rocks and 178,641 pieces of timber. Version
  8 had 14,796,059 stems. The reduction reflects the new openings and
  lower infill and changes physical cover. No camera-dependent removal
  was applied to simulation. The sweep passed 34,816 edge comparisons,
  eviction and return, 16,384 noclip samples and four saved deformation tiles.
* Two guests obtained separate slots, moved and fired on the dedicated
  loopback host. Repeated with 35 ms simulated delay per direction,
  4% outgoing guest loss and 3% receive reordering. This is a functional
  check, without sustained server load or long-run memory qualification.

## Repeat and remaining work

A second pair overlapped other regression tasks on this host. The old
and new medians were 394.0 and 305.7 ms. PiP measured 848.9 and 613.9 ms,
p95 measured 848.9 and 668.5 ms. The worst draw regressed from 872.2 to
1,118.1 ms in PiP. Travel also spiked to 876.5 ms. The new captures
repeated exactly. The effect on maximum latency remains unresolved.

Keep the live menu and defer visual approval. At the next hardware check
use fixed 1080p settings and record moving-camera frame times, pass timings,
upload peaks, memory, cold loads and repeated scope entry with local arms
and smoke visible. Check aliasing, occlusion along the lens rim, tree
transitions, ruts and visibility in weather. A 60 FPS target on the 8 GB
minimum system, maximum latency, and visual parity across the island remain
open. Keep older sessions on the matching previous package and engine.
