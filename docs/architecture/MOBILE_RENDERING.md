# Phase 11 · What mobile renderers can teach us

26 December 2026 · Research against `e25414a3`. [Master Design §11](../MASTER_DESIGN.md) governs the result. These experiments await discussion. No new platform, library or renderer is proposed.

## Stable exposure

[Presentation](../../src/range/presentation.hpp) uses a package exposure value and local cloud conditions. [The shader](../../src/range/shaders.hpp) maps the resulting radiance to display values. No eye adaptation loop was found here. Keep this distinction. A cloud can dim the ground. Looking up at the sky must not make the same ground darken, then slowly brighten again.

Lock the clock, weather and moving lights. Compare the same surface before and after turning to a bright window, waiting and turning back. Repeat at a doorway, at night with headlights and with a bright PiP feed. Test a stationary patch visible throughout the turn as well as the return frame. Hold view-dependent reflection and shadow changes constant when measuring exposure.

## Comparisons

| Reference | Published approach | Experiment for Meridia |
| --- | --- | --- |
| [SFS developer demonstration](https://www.reddit.com/r/Unity3D/comments/1kv8ugy) and [80 Level coverage](https://80.lv/articles/this-full-scale-planet-rendering-system-is-so-efficient-it-runs-on-mobile) | The demonstrated planet renderer generated 256 × 256 textures per chunk on the GPU. Normal maps supplied much of the fine lighting detail. | Compare existing terrain shading with a cached base colour and normal map for stable mid-distance tiles. Keep editable physical geometry for slopes, ditches and ruts. |
| [PUBG Mobile team and Epic](https://www.unrealengine.com/blog/chn-pubg-mobile-ue4-development-experience?lang=zh-CN) | Adjust culling for magnification, stream textures under a memory budget, batch instances by view and reuse materials between detail levels. | Retain distant foliage in the lens without raising detail over the entire main camera. Keep the same silhouettes and cover in an equivalent mod. |
| [Unity mobile lighting guidance](https://unity.com/how-to/optimize-lighting-mobile-games) and [Epic mobile shading](https://www.unrealengine.com/blog/physically-based-shading-on-mobile) | Approximate indirect lighting and simplify expensive material evaluation. | Try a few samples of ambient light inside buildings and simple response for distant surfaces. Recompute affected data after destruction. Keep direct sunlight and moving lights dynamic. |
| [Khronos mobile architecture](https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Mobile_Development/04_rendering_approaches.html) and [attachment guidance](https://docs.vulkan.org/samples/latest/samples/performance/render_passes/README.html) | Avoid loading and storing unused buffers. Some savings depend on the GPU keeping tiles on chip. | Count depth copies and attachment traffic on desktop Vulkan. Compare actual GPU timestamps rather than importing phone benchmarks. |

The SFS demonstration is evidence for chunk preparation, not a specification of every SFS2 build. It does not establish a real-time erosion algorithm or a performance target for a destructible multiplayer island.

## What to measure first

1. **Smoke and PiP.** Fix the [separated plume failure](VOLUMETRICS.md) before claiming savings. When soft effects are active, the [Vulkan view loop](../../src/range/vulkan_renderer.hpp) calls [copyDepth](../../src/range/vulkan_frame.hpp) per view over the entire depth extent. With PiP the lens can trigger a second full copy. The [D32 format](../../src/range/vulkan_resources.hpp) implies 1920 × 1080 × 4 bytes, or 7.91 MiB of payload per full copy. Two copies give 15.82 MiB per frame. This is logical payload, not measured bus traffic. Compare a bounded lens copy with a compatible read-only depth path. Preserve all sampled pixels, filtering borders and independent view depths.
2. **Terrain.** Existing packages already bake map inputs. Inspect the remaining repeated texture blends in the fragment shader. Trial one bounded cache for stable substrate, starting with road and soil variation at mid-distance. Compare preparing it in the common package build against filling it at tile load. Keep snow, moisture, deformation and tracks live. Terrain edits invalidate only affected tiles and border samples. Reject added memory or streaming stalls that outweigh shading savings. Avoid baking the whole island at close-up resolution.
3. **Foliage and optics.** [Current placement](../../src/range/surface_data.hpp) already responds to zoom. Compare per-view selection against the shared zoom-dependent set. Measure total submissions, overdraw and memory for open sights, a magnified sight, a remote vehicle camera and both together. Check distant cover and transition stability.
4. **Lighting.** Follow the [existing shadow experiment](VOLUMETRICS.md). Count redraws per layer before changing the cache. Compare moving doors, a breached wall, vehicles and trees at dusk. Reject visible light leaks or lingering shadows.

Run the same public package route at native 1080p on the target hardware. Report CPU submission, GPU time by pass, frame-time spikes, peak RAM and VRAM, cache misses and the cost of editing terrain. Keep only improvements that survive motion, flight, visibility and gameplay checks.
