# Phase 11 study · Affordable lighting, volumetrics and secondary views

Historical baseline. The shared box described here preceded the local
parcel renderer. See [VOL01](../results/vol01.md) for the current paths,
measurements and outstanding checks.

26 December 2026 · Research against `cf110e97`. [Product requirements](../MASTER_DESIGN.md) and [earlier review](PRESENTATION_REVIEW.md). Proposed experiments only.

## Findings from the current renderer

- [SmokeGrid](../../src/range/smoke.hpp) deposits every volumetric particle into one 48³ box. Its dimensions grow with particle separation. [The shader](../../src/range/smoke_shader.hpp) already clips against opaque depth, skips empty samples, stops when nearly opaque and takes at most 40 steps. These are useful. The box is the first problem.
- [Vulkan](../../src/range/vulkan_renderer.hpp) converts the active grid into four 32-bit floats per cell and uploads it. At 48³ this is 1.69 MiB per upload, or 101.25 MiB/s at 60 complete uploads per second. This is calculated payload, excluding staging and CPU work. Four 16-bit channels would halve it if precision and device support pass. Multiplying the existing allocation per emitter would scale poorly.
- [Shadow placement](../../src/range/surface_data.hpp) already snaps two 1536² light maps to whole texels. Their radii are 24 and 160 metres. [The shader](../../src/range/shaders.hpp) blends two filtered regions. The Vulkan sunlight pass can skip both, but a change can redraw both. Measure invalidations and cost separately before adding caches.
- The PiP path calls the world pass again with magnification and a lens mask. It shares the main eye. This is insufficient for a camera mounted on a vehicle or a remote building. The smoke shader already discards outside the lens. Measure geometry, shading and depth copies separately.

### Reproduced density loss

An isolated Linux C++ probe called the existing SmokeGrid::build. A single particle at the origin used smoke type, soft flag 1, half width and height 1 m, opacity 1. The second was identical, displaced only along X. Count cells with positive smoke and sum their densities multiplied by cell volume, divided by particle count. This last value checks conservation of the sampled field, not actual mass or screen opacity.

| Centre separation | Cell width X | Nonempty cells | Integrated density per particle |
| --- | ---: | ---: | ---: |
| Single particle | 0.043 m | 51,104 | 0.674 |
| 5 m | 0.152 m | 29,248 | 0.674 |
| 50 m | 1.130 m | 4,440 | 0.559 |
| 100 m | 2.217 m | 3,296 | 1.578 |
| 200 m | 4.391 m | 0 | 0 |
| 500 m | 10.913 m | 0 | 0 |

At 200 m the cell centres miss both particles. This is a rendering input defect. It does not establish how often actual gameplay triggers it or how AI visibility behaves. The existing range regression passed. No new Vulkan or target GPU timings were obtained.

## Experiments in priority order

### 1. Preserve small plumes and avoid empty work

Compare the existing box against pooled, world-aligned local blocks with a stable cell size. Allocate only occupied blocks, distribute particles across overlapping blocks once per cell, and pad edges for filtering. Track dirty regions. Test plumes moving across boundaries, overlapping, separating and disappearing. Avoid a box per particle and avoid redrawing empty air between distant plumes.

Project occupied bounds and clip against scene depth. For small patches retain the direct path. For large coverage, test half width and height, then reconstruct against full-resolution depth. At 1080p the latter shades 518,400 positions instead of 2,073,600 before clipping. This does not promise a fourfold speedup. Recheck ambiguous edges at full resolution to avoid halos around branches and people. Compare with [NVIDIA's off-screen particle method](https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-23-high-speed-screen-particles).

### 2. Use different scales for haze, fog and clouds

| Effect | First trial | Escalate only if needed |
| --- | --- | --- |
| Sky and distant haze | Reuse the current height model. Cache sunlight and atmospheric scattering in small lookup tables when conditions change. | Increase directional resolution near sunrise if banding is visible. |
| Nearby fog and light shafts | Use a camera grid with smaller depth intervals nearby. Compute light and extinction once per cell, then integrate in depth order. | Add local resolution for shafts or thin fog where the coarse grid fails. |
| Dense local smoke | Sample stable world blocks. Keep the same weather and visibility inputs for every view. | Feed blocks into the fog grid if many overlapping volumes make separate passes expensive. |
| Clouds | Constrain samples to weather layers. Skip empty regions using coarse coverage, sample fine detail near cloud boundaries and cache a sun-shadow texture. | Trial compressed distance fields only if fast flight through dense clouds remains too slow. |

[Hillaire's sky model](https://diglib.eg.org/items/8a3e5350-18b3-46bd-9274-3add5af88c75) supports the lookup approach. [Wronski's fog work](https://www.advances.realtimerendering.com/s2014/wronski/bwronski_volumetric_fog_siggraph2014.pdf) and [Frostbite's unified lighting](https://advances.realtimerendering.com/s2015/index.html) motivate the camera grid. [Epic's cloud guide](https://dev.epicgames.com/documentation/unreal-engine/volumetric-clouds?application_version=4.27) compares shadow maps with secondary sampling. [Guerrilla's Nubis³](https://www.guerrilla-games.com/read/nubis-cubed) demonstrates a more complex flight-capable approach. These are references, not equivalent hardware benchmarks.

For an initial 1080p comparison, a 16-pixel cell footprint with 48 depth slices gives 120 × 68 × 48 cells, about 2.99 MiB per RGBA16F field. An 8-pixel footprint with 64 slices gives 240 × 135 × 64 cells, about 15.82 MiB per field. History, lighting, intermediate targets and other cameras add to this. Compare the coarse option first. Count each density contribution once, including when mixing smoke and weather.

Reuse previous samples only for compatible views and stable lighting. Reject history after cuts, zoom changes, newly visible geometry, abrupt density changes and flashes. Test lower history weight for moving headlights. [Epic documents trails from fast-changing volumetric lights](https://dev.epicgames.com/documentation/unreal-engine/volumetric-fog-in-unreal-engine). Compare against a no-history reference in motion. Preserve minimum opacity independently of cosmetic quality, with no brighter gaps caused by missing data.

### 3. Spend shadow work on visible changes

Keep existing [texel alignment](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps). Count redraw reasons by layer. Test independent invalidation before splitting static and moving casters. Cache stable geometry for stationary local lights where reuse pays. Invalidate on moving lights, opening doors, damaged buildings, vegetation changes or terrain edits. Never reuse a shadow where the projection no longer covers the receiver. [Epic's cache guidance](https://dev.epicgames.com/documentation/unreal-engine/movable-light-mobility-in-unreal-engine) explains this trade.

Use sky and ground colours to approximate bounced light, with local probes in interiors. Compare actual view contribution against the current four strongest transient lights. Short flashes can light surfaces directly without accumulating in fog history. Test moving shadows, lost cover and light leaking through intact walls before accepting savings.

### 4. Reuse scene data across real camera views

Give each camera an authorised pose, projection, target, sensor, update priority and last valid frame. Share world geometry, materials, compatible shadow coverage and world-space smoke. Each distinct view needs its own visibility, depth and temporal history. Render an identical authorised feed once for several screens. Suppress recursive feeds by default.

Prioritise active scopes and vehicle sights every presented frame. Render only the needed lens rectangle where practical. Start testing visible mirrors at 30 Hz and passive monitors at 10–15 Hz, varying rates with movement and screen area. Stop rendering hidden displays unless another authorised viewer needs them. Treat loss of signal separately from a lower refresh rate. Never keep showing revoked information. The server and AI continue updating sensors regardless of whether the display is drawn. [Epic's capture controls](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/SceneCaptureComponent2D) illustrate scheduling captures independently.

## Decision tests

Use one Meridia route and identical weather seeds with clear air, local fog, separated plumes, dense smoke, storm clouds and sunset. Add an aircraft crossing a cloud, a reversing vehicle, overlapping lights, a moving door, a mirror and a magnified sight. Compare against high-sample and no-history references. Include the two-particle test above as a regression before fixing the renderer.

Capture CPU grid build and upload bytes, GPU timestamps per pass and view, peak VRAM, p95/p99 frame time and visible error in motion. Measure baseline and one change at a time on the §2 targets. Verify the same concealment, sensor limits and permissions at low and high settings. Reject trails, holes, shadow detachment and missing distant smoke. Do not count an effect as faster if it disappeared.
