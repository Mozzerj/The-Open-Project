# Terrain lighting · 27 December 2026

## What changed

1. Reproduced the faceted snow on the Meridia spawn road. Each pair of triangles used separate constant normals, including in drainage masks. Kept flat normals for hard surfaces, skirts and foliage. Compute edge slopes on the terrain worker from the shared height lattice, including one neighbour beyond the page.
2. Average axis slopes at the actual corners during upload, including live cuts and authored ruts. A reusable sparse table handles the mixed 10, 12.5, 25 and 50 cm samples on refined pages. The shader interpolates and normalises the result. Nearby edits invalidate the adjacent page as well. No smoothing of collision heights or extra full-screen pass.
3. Read the [lamp profile](../PACKAGES.md#vehicle-headlights) from the vehicle definition. Keep the three existing Vulkan uniform slots per pair. The reference renderer uploads four components per slot. Fade from a defined core into a softer fringe, limit near-field intensity and let overlapping lights add in linear space.
4. Use the continuous slope for pooling. Keep the existing material roughness and grain for snow, mud, ice and water. Replace exponential highlight compression with a rational curve above 0.55 linear exposure. This affects all bright highlights. Midtones and exposure stay fixed.
5. Compare like-for-like night and noon views. Exercise mod overrides, invalid angles, independent lamps, indexed and unindexed folds, shared edges, cameras and optics.

## Evidence and limits

Baseline e26f2ef and revised software OpenGL, Mesa 25.0.7 llvmpipe, 1280 × 720. The isolated view uses bothnia.explore, four 32 m pages at x = -32 and 0, z = -192 and -160, 30 m fine radius, player feet offset (0.7, 0.6, 4) from the initial vehicle, yaw π + 0.14 and pitch −0.52. One running vehicle pair at midnight, then noon without lamps. No other scenery or vehicle geometry. All three channels at least 250 occurred in 54,367 of 921,600 pixels before and zero after at night. Both noon frames had zero. This measures washed-out area in one controlled view.

Six interleaved runs per build including startup, loading, both draws, readback and disk writes gave median 2.613 s before and 2.477 s after, ranges 2.319–2.773 and 2.344–2.523 s. Software timings overlap. These runs preceded the final live seam invalidation check. No hardware speedup claimed.

The lighting probe read red 5 unlit and 172 lit at night, noon 117 and half exposure 84. The reference graphics suite passed including camera return, shadows, two pairs and optics. Package tests passed. Regional checks passed including the new boundary gradient and adjacent wheel test, 34,816 edge pairs and four edited tiles. Both final renders matched the revised captures byte for byte. Compiled Vulkan shader sources to SPIR-V via libshaderc. No native Vulkan client, Windows GPU timing, long drive or mixed-resolution seam qualification here. Check moving beams and wet glints during the next scheduled Meridia run. Different terrain resolutions still have different sampling intervals. Legacy static meshes retain face shading.
