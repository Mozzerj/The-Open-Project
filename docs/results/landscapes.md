# Four Free Roam landscapes · 31 December 2026

Run Build.bat, launch build/Game/TheOpenProject.exe and choose **Play → Free
Roam**. Each map has a single survey mission with the existing F2 free
camera. Start on dry ground at the south end. The estuary and Amber
reference views are elevated. Fly up while looking north. The original
photos remain private and are never drawn into the landscape.

## Map sources and review cameras

Each package has a 4,096 m square survey at 4 m spacing. Coordinates in the
table are metres in the local game frame (east, up, south). The last two
numbers are yaw and pitch in radians. Zoom is 1 except at Emerald Estuary
where it is 1.04. The positions are for
repeatable captures. They do not move the player or give a script control.

| Public source | Reference | Review camera |
|---|---|---|
| [Emerald Estuary](../../assets/maps/estuary) | Meandering water, green canopy and steep isolated limestone-like hills | 0 150 0 0 −0.18 |
| [Citadel Lake](../../assets/maps/citadel) | Fractured summit, gravel apron, pine cove and mirrored ridge | 0 6 −19 0 0.012 |
| [Amber Narrows](../../assets/maps/amber) | An autumn river corridor between tall wooded slopes | 24 41 0 −0.055 −0.125 |
| [High Meadow](../../assets/maps/meadow) | Fence and grass opening onto misty foothills at low sun | 0 3.5 0 0 −0.05 |

Edit the [water guides](../PACKAGES.md#inland-channels-and-lake-basins),
habitat coverage and ridges in Creator. The vegetation preset selects a
fixed leaf stage. The environment and volume profile own light, wind and
mist. Rock and gravel use the same public strata and soil compiler as
Skarv. Citadel uses the existing [CC0 rock derivative](../../assets/maps/citadel/README.md).
Rebuild source definitions with the package tool. The normal build selects
these maps in assets/collection.json. No separate map installer is needed.

## Design and cost

- Editing water as a centreline with a cross-section lets artists retain control
  after erosion. [Water body curves](https://dev.epicgames.com/documentation/unreal-engine/water-body-actors-in-unreal-engine)
  are a comparable approach. Here the authoritative bed and surface are static
  grid samples. Rendering and physical queries consume the same survey.
- [Planar reflections](https://dev.epicgames.com/documentation/unreal-engine/planar-reflections-in-unreal-engine)
  can render off-screen scenery at the cost of another view. A 960 × 540 pass
  still visits 518,400 pixels before overdraw, culling or geometry. Screen-space
  reflections alone lose objects outside the frame. These maps reuse a static
  512² RGBA8 survey in the existing water pass. Each qualifying fragment
  performs at most 32 height probes, four refinements and two slope reads.
  A separate ripple sample supplies distortion. The proxy costs 1 MiB on an
  enabled world, independent of map size. No extra camera, draw call, per-frame
  survey upload or GPU readback. Ground deformation, moving actors and clouds
  are absent from the proxy. Reflections can miss thin ridges and approximate
  tree colour and height. Set water_reflection to zero to disable this work.
- Existing [height fog](https://dev.epicgames.com/documentation/en-us/unreal-engine/exponential-height-fog-in-unreal-engine)
  principles and VOL01 handle depth cues. Mist affects world visibility.
  Foliage shading is cosmetic. Seasonal birch replaces the existing crown
  atlas at load and uses 1,740 / 744 / 200 / 14 / 2 triangles by detail level.
  Bare uses 2,046 / 1,572 / 632 / 116 / 2. Alpha coverage and overdraw can
  increase even when triangle counts decrease.
- Four surveys use 4 × 1,025² = 4,202,500 height samples on disk. Only the
  selected mission activates its survey. Triangle counts in a capture depend
  on projection, occlusion, residents, detail and shadow passes.

## Checks against 6cbdfec

For the original [eight cases](mountain-references.md), baked the G10.5
morphology fixtures with seed 74431 against both compilers. Compared Bed.npy,
Water.npy, Rock.npy and survey.map byte by byte. A channelled summit, B
pyramidal peak, C glacial basin, D shelf, E foothills, F spire, G broken crest
and H panorama each matched. No older case includes an authored channel.
This preserves the G10.5 weaknesses including F's thin shoulder. Additional
seeds and visual rerenders of A–H remain untested. No older map was replaced.

All four new surveys matched after rebuilding as separately named mod
packages. Repeated unchanged builds reused the cache. Editor checks cover
point widths, undo, redo, deletion and lake export. Rebuild the same profile
on servers and clients. Keep the previous build for prior locked campaigns.

The normal collection built successfully. All four package manifests and
surveys matched the single-package exports byte for byte. Citadel Lake
rendered identical RGB pixels after renaming the package and references.
Amber Narrows also matched between the public export and full collection.
The automated checks included 75 terrain tests, 9 package tests, the game
package test, Creator and world editor tests, the landscape probe and
Vulkan 1.3 shader compilation. The Skarv valley test checked 1,024 survey
pages and 2,407 dry bank vertices. It recovered from deliberate 1 px cache
pressure at 3 px with no deferred work. A Vulkan software render of the earlier
lake camera also showed the reflected summit.

## Native 1920 × 1080 captures

These are first draws after streaming settled, including the renderer's
initial shadow work. The counts describe the four cameras above in Mesa
25.0.7 llvmpipe, OpenGL 4.5. Visible mesh bytes are one residency counter.
The counter excludes textures and other graphics and system memory.

| Map | Draws | Triangles | Trees | Visible mesh bytes | Pending / deferred |
|---|---:|---:|---:|---:|---:|
| Emerald Estuary | 279 | 254,750 | 17,720 | 21,539,840 | 0 / 0 |
| Citadel Lake | 780 | 612,147 | 5,470 | 41,119,680 | 0 / 0 |
| Amber Narrows | 305 | 322,880 | 16,162 | 17,851,904 | 0 / 0 |
| High Meadow | 272 | 334,765 | 9,891 | 14,498,176 | 0 / 0 |

At Citadel the 3 px terrain error setting produced 1,048 draws, 780,569
triangles and 92 deferred refinements. At 4.25 px the ridge and reflected
summit remained visible with 25.6% fewer draws and 21.6% fewer triangles.
This changes only the map's visual detail threshold. The survey and
cache capacity are unchanged. The largest remaining visual gaps against
the photographs are the regular treetop spacing at distance, angular
shorelines, steep rock texturing and the sparse foreground meadow.

### Reflection check

The first height encoding missed graded roads on Skarv by up to 5.22 m.
The terrain and reflection now use the same spatial grid and route grades.
With canopy disabled for the check, the largest absolute errors at the
262,144 sample centres were 14.1 mm on Skarv, 3.2 mm on Emerald Estuary,
5.1 mm on Amber Narrows, 7.2 mm on Citadel Lake and 4.0 mm on High Meadow
(rounded up). This checks height encoding at sample centres. Between them
small features can be lost. The four new maps have an 8 m reflection grid.

For the fixed lake view, changing only `water_reflection` between 0 and 1
gave 596 draws, 409,884 triangles, 5,470 trees and 41,119,680 visible mesh
bytes in both warm frames at 1080p. The difference from the capture table
is the recurring work after the first draw. The shader still has a cost
even though geometry counts match.

Both checks used three software renderer threads and six samples per run
after dropping the first timed draw. Timings include a blocking completion
wait. Concurrent builds and other renders produced very high variance.

| Camera | Run order | Median off | Median on |
|---|---|---:|---:|
| 640 × 360 at 3 px | off, on, on, off | 639.2 ms | 632.7 ms |
| 1920 × 1080 at 4.25 px | on, off, off, on | 2,327.6 ms | 1,374.3 ms |

At 1080p individual samples ranged from 1,149 to 5,022 ms. These timings
cannot resolve the incremental GPU cost or establish a speedup. The two
repeats for each setting produced identical RGB pixels. Enabling water
reflection changed 524,804 of 2,073,600 pixels (25.3%), all at row 572
or lower with the origin at the top. This measures image coverage only.

Before extending this setting to other maps, repeat the same route and
camera with reflections off and on in Windows Vulkan on Standard. Check
GPU timings, frame percentiles and memory during flight and at the shore.
The target is 16.67 ms per frame at 1080p on a Ryzen 7 2700X, GTX 1660
6 GB and 8 GB of system RAM. That test remains open. The three new water
maps opt in for evaluation. High Meadow and all pre-existing maps leave
this feature off.

## Capture procedure

After building the ordinary Linux test objects and libraries, link
tests/scenic.cpp like tests/range_gl.cpp with EGL and Cairo. Set
EGL_PLATFORM=surfaceless. For example, with the full collection installed,

```sh
build/scenic build/collection/package.json "" citadel.explore lake.ppm 1920 0 6 -19 0 .012 1
```

The test settles streaming before drawing through the game renderer. Set
SCENIC_TIMING=1 to time seven additional draws including a blocking GL wait.
The diagnostic isolates a stationary camera at mission start without a HUD.
It cannot measure traversal spikes or predict playable FPS. No waits are
added to gameplay.
