# E01 and E02 · 27 December 2026

[Creator guide](../PACKAGES.md#flares-sparks-and-tracers) · [Optional Meridia example](../../assets/templates/NightSignals/package.json)

## Decisions and implementation

1–4. Reproduced the metal particle workload and traced the actor buffer revision through both backends. A moving tracer previously invalidated the entire dynamic actor mesh. Impacts on a vehicle arrived as ordinary ground. Retain the contact reader and existing smoke system.

5–8. The public catalogue resolves inherited emitter, ammunition, damage section and timed flare references when building the session. The Creator exports linked examples. Definitions use fixed units, lifetime bounds and typed shapes. Packages with legacy effects records still load. Only editable data crosses the package boundary.

9–12. Each contact has an incident direction on the authority and can carry a surface normal. Preserve reader independence, reset semantics and campaign round profiles. A shared mission tick evaluates scheduled launches including after join or restore. The scene's prevailing wind drives the analytical flight. Presentation owns cosmetic lifetime and overload accounting.

13–16. Reuse one 60-byte instance per spark burst with an event seed and creation tick. Keep the existing Vulkan changed-range uploader and in-flight fences. OpenGL streams the same format. The vertex shader derives the individual trajectories from elapsed time and a quad index. One analytic bounce uses the terrain height at the impact. This trades repeated vertex arithmetic for fewer writes and no simulation readback. See [Epic's lightweight emitters](https://dev.epicgames.com/documentation/en-us/unreal-engine/niagara-lightweight-emitters-overview) and [shared effects guidance](https://dev.epicgames.com/documentation/unreal-engine/scalability-and-best-practices-for-niagara).

17–20. Emit one instanced draw per populated burst batch per view. Cull expired instances and reject inactive quads before rasterisation. Both views use the same events and clock. Clip streaks to the near plane, preserve world depth, orient by the projected segment and limit subpixel flicker. Ordinary sprites retain the existing pass.

21–24. Use selective HDR halos evaluated analytically on the luminous quads, avoiding an additional fullscreen blur and new render targets. This is a local approximation of bloom. The four existing light slots now support colour, finite radius and material reflectance. No shadow map per emitter or automatic exposure change. Keep native resolution on thin streaks. [NVIDIA's low-resolution particle discussion](https://developer.nvidia.com/gpugems/gpugems3/part-iv-image-effects/chapter-23-high-speed-screen-particles) informed that choice.

25–28. Signal, illumination and aircraft presets use a bright core, wind-advected trail segments, drag, gravity, light and burnout. The optional mission inherits the published map. It requires no changes to Free Roam. The aircraft preset demonstrates the visual effect only. No launcher controls, seeker logic or AI night perception were introduced.

29–32. Resolve material on the actual section, including detached parts. Orient the immediate spray by the hit normal and reflected incident direction. Use seeded spread, speed, cooling and a short common flash. Markers and bursts are bounded separately. A full pool drops new cosmetic bursts and increments the overflow count. Geometry supplies the initial contact and subsequent depth occlusion. Secondary sparks do not sweep against individual moving boxes.

33–36. Visible ammunition selects its emitter through the cartridge profile. Use the actual live projectile tip and the backwards ballistic displacement over the configured shutter. Clip at ignition and expire with the projectile. Keep the main view, scope and character mesh independent. The actual local path is sampled at simulation tick rate. A hit before the first visible sample produces an impact only.

37–38. LAN 12 carries a normal on the existing visible impact event. A short-lived, unreliable packet can carry up to 32 visible tracer segments per recipient per snapshot. Test camera direction and obstruction at the tip, centre and tail. No shooter ID, flight handle or future position is sent. Guest streaks expire and can skip between sparse snapshots. Active flare launches reconstruct from the locked mission and clock. Rebuild client and server together. Retain previous saves with their original build and exercise restore on copies.

39–40. Rendered the packaged Meridia map with NightSignals in headless Vulkan. Reduced the light on snow and joined separated smoke samples on fast-moving flares. The comparison capture shows the unlit view, signal, illumination and aircraft pair with a synthetic tracer and metal contact. The last two inputs are isolated renderer tests, not scripted shots in the template.

## Measurements

The [isolated benchmark](../../tests/effects_cost.cpp) makes four steel contacts at 800 m/s every 10 ms for 3,000 updates without terrain or a renderer. Linux x64 virtual AMD EPYC 9V74, GCC 14.2, C++20, -O1. Baseline 03e784b and E01/E02 in alternating order. The clock covers the update and payload count. Results include cold growth and shared-host noise.

| Run | Mean instance bytes | Median µs | P95 µs | P99 µs |
| --- | ---: | ---: | ---: | ---: |
| Original 1 | 189029 | 89.80 | 137.45 | 205.63 |
| Bursts 1 | 27731 | 1.95 | 2.05 | 4.17 |
| Bursts 2 | 27731 | 3.85 | 3.95 | 4.02 |
| Original 2 | 189029 | 89.90 | 151.32 | 239.54 |

Prepared sprite and burst bytes fell 85.3%. This includes retained mark sprites. It excludes uniforms, GPU fetches, staging, contact construction, lights and actual transfer volume. The spark appearance and lifetime distribution changed. This measures the same arrivals, not identical pixels or total frame cost. A compacted buffer can still upload a changed suffix.

## Qualification

Linux checks include gameplay and replay, package parity, modded flare timing, clock wrap, saturation, independent consumers, changing camera and optics, renderer depth, campaign restore, package staging, vehicle damage, peer permissions and loopback. The visual captures use Mesa software Vulkan. Dedicated hardware frame and memory budgets remain unqualified. The loopback suite checks session behaviour but does not compare every transient packet or client pixel.

In the next Windows batch compare the same Meridia viewpoint with and without the template, simultaneous bursts, magnified sights and sustained fire. Record idle, normal and heavy GPU time, allocations, upload bytes, total frame tails and memory. Inspect occlusion and visual continuity from a second client. Check whether additional collision sweeps, light selection at distance or a shared bloom pass are justified by those observations.
