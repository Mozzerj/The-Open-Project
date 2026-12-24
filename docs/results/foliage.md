# Finland 01 · Winter foliage · Launcher 28

Run [the Windows tree check](../WINDOWS.md#checking-the-trees). Keep the
[texture assets](../../assets/README.md#winter-trees) with the project.
No new runtime dependencies or asset downloads are required.

## Decisions

Start from a [Norway spruce](https://www.woodlandtrust.org.uk/trees-woods-and-wildlife/british-trees/a-z-of-british-trees/norway-spruce).
The original isolated test showed a regular upward sweep, exposed rods at
the tips and a dense underside. The revised model shortens the solid wood,
varies whorl height and angles, and hangs secondary sprays below curved
branches. Inspect against bright sky, in shadow, from below and at sunset.

The existing instancing path draws thin masked meshes along the branch
instead of drawing individual needles. See [curved fronds](https://docs.unity.com/en-us/speedtree-modeler/10/frond-generator)
and [alpha mipmaps](https://www.ludicon.com/castano/blog/articles/computing-alpha-mipmaps/).
Both renderers use the same cutout threshold for colour and sun shadows.
Vulkan runs a depth-only fragment shader for the tree batches. Opaque
terrain and vehicles retain the cheaper depth-only pipeline.

The colour pass uses the texture normal, roughness, a small backlighting
term and a snow mask. The textures are an approximation. There is no
simulation of snowfall, wind or breakage. The winter birch is leafless.
Standing dead trunks, fallen timber and saplings are static scenery. Trunk
and fallen timber bounds live in the scene. Viewing distance changes
render geometry only. The BTR model and soil parameters are unchanged.

## Geometry and visibility

| Prototype | Under 20 m | 20–60 m | 60–150 m | 150–400 m |
| --- | ---: | ---: | ---: | ---: |
| Norway spruce | 6,844 | 2,278 | 472 | 2 |
| Scots pine | 5,444 | 1,114 | 334 | 2 |
| Birch | 3,450 | 634 | 322 | 2 |
| Dead trunk | 174 | 166 | 166 | 2 |

Five spruce, five pine and three birch variants use fixed seeds. The same
branch origins survive detail changes. The final level selects the closest
of four baked directions per species, viewed from either side. There is
no crossfade. A change of silhouette may be visible through magnified
optics. Beyond 400 m, the current map relies on haze.

A conservative cone around the view covers both lenses. Each cascade
selects its own casters using bounds in sun space, including off-camera
trees. An approximate spawn view at 16.5 solar hours submitted 1,974 of
3,563 placements for the camera. The two shadow passes together fell
from 1,298,840 tree triangles to 958,370 after cascade filtering.

## Checks

The Linux simulation, OpenGL and Vulkan graphics tests cover the Finland
drive, terrain persistence, opacity at reduced texture sizes, distance
changes, off-screen casters and repeatable two-time lighting. Vulkan was
also exercised with Khronos validation and synchronisation checks.
See [the original route](finland.md#verification) for the input method.

| Software Vulkan draw and readback | Spawn | Tick 6,500 |
| --- | ---: | ---: |
| Launcher 27, first trial | 303 ms | 289 ms |
| New foliage before cascade filtering | 471 ms | 442 ms |
| Launcher 27, repeat | 319 ms | 345 ms |
| Launcher 28, repeat with filtering | 549 ms | 485 ms |

Both versions finished in 6,632 simulation ticks. The test used Mesa
software Vulkan, four worker threads, GCC -O1 and 640 × 360 with one
warmup followed by four timed frames per sample. Some of the baseline
run overlapped other compilation or testing. The new detail costs more.
The reduced triangle submission did not yield a demonstrated timing
improvement. The foliage bounds and texture coverage checks passed again
on both backends after filtering. The Windows translation unit compiled
with MinGW. Native MSVC, 1080p hardware timing, shimmer during movement
and magnified distance transitions remain unverified.
