# Phase 11 · Graphics, animation and audio

26 December 2026 · See [Master Design v2 §11](../MASTER_DESIGN.md) for confirmed direction and the [volumetric and lighting study](VOLUMETRICS.md) for pending technical proposals. The owner excluded eye adaptation. See the [mobile rendering comparison](MOBILE_RENDERING.md). No implementation or dependency change is authorised.

## Judge the result in motion

Use a repeatable route on Meridia. Start inside a dim building at dusk, step into low sunlight, look across a wet road, drive past snow-covered spruce, observe through a magnified optic and return to the same spot. Repeat in rain, fog and darkness. Compare a person on foot, a vehicle occupant and a fast airborne camera. Use an equivalent community package. These are review fixtures, not new playable maps.

At `9c7b0d6a`, [Vulkan](../../src/range/vulkan_renderer.hpp) already renders two sunlight shadow layers, repeats world drawing for the magnified view and selects up to four transient effect lights by intensity. [Shaders](../../src/range/ridge.frag) already use linear colour, exposure and roughness. [Animation](../../src/range/animation.hpp) shares body dimensions and joint transforms between views. [Sound](../../src/range/sound.hpp) provides stereo direction, filtering and propagation delay. [Windows audio](../../src/range/audio_windows.hpp) delivers the mix through XAudio2. Preserve these working pieces while measuring gaps. None of this certifies the target hardware.

## Six recommendations

### 1. Make materials and scale consistent

Keep efficient geometry, natural human proportions and recognisable silhouettes. Use simple tiled textures at a consistent physical scale. Start with base colour, roughness and a metal flag. Add normal maps where small relief is visible. Supply reusable material presets through Creator. Wetness, snow, dirt and damage read the shared world state. Use stable world coordinates on terrain and local coordinates on moving equipment.

[Filament's material guide](https://google.github.io/filament/main/materials.html) provides a practical reference for consistent material inputs. [Khronos on mipmaps](https://docs.vulkan.org/tutorial/latest/Building_a_Simple_Engine/Advanced_Topics/Mipmaps_and_LOD.html) explains filtering distant textures. Compare grazing-angle filtering, terrain detail transitions and shadow movement separately before attributing ground shimmer to a texture.

In the software-rendered depot reference, road markings and silhouettes are easy to distinguish. The mottled verges draw attention next to relatively uniform container faces. Start with consistent texture scale and material variation on those surfaces. This still frame cannot establish temporal stability or the appearance of the whole island.

Compare native-resolution edge smoothing on thin wires, distant tree cutouts and railings. [Khronos MSAA guidance](https://docs.vulkan.org/samples/latest/samples/performance/msaa/README.html) gives a geometric edge reference. Test foliage coverage and texture filtering separately. Do not commit to a method until motion clarity, lens sharpness and memory have been compared.

### 2. Keep lighting stable in motion

Use the native-resolution Vulkan raster path for play and [matched offscreen captures](../RIDGE.md#evidence-and-limits). Use one daylight and exposure model across terrain, props, vehicles, characters and optics. Preserve dark nights. Use stable exposure across interiors and outdoors. Use buildings, headlights, handheld lights and short-lived effects together. Trial light selection by visible contribution if the current brightest-four approach drops nearby events. Compare local light lists only if needed.

[Microsoft's shadow guide](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps) explains why moving shadow edges require a camera-motion test. Compare the same world landmarks through a turn and return, and check off-camera shadow casters. Prefer simple sky and local reflection probes for water, glass and metal. Keep ray tracing and upscaling outside the baseline.

### 3. Preserve distant detail and usable optics

Share mesh data across instances. Stream nearby ground and trees in detail, transition to simpler silhouettes and distant forest groups according to projected size. Retain important gaps and consistent concealment. Reuse cached geometry across views, but evaluate each view's visibility and detail separately. A magnified optic can reveal an object that is tiny in the main view. Test lens-only drawing against the current second world pass. Never advance particles or animation twice.

[Khronos on indirect drawing](https://docs.vulkan.org/tutorial/latest/Advanced_Vulkan_Compute/07_GPU_Driven_Pipelines/04_multi_draw_indirect_mdi.html) describes batching work with GPU-generated draw lists. Trial this only if profiling shows submission or visibility costs justify it. Keep the simpler CPU path as a measurement reference. Test 5, 8, 10 and 20 km views under §2. Preserve PiP, night vision and thermal equipment limitations. Thermal response should reflect surface heat and sensor properties, not a recoloured daylight image.

### 4. Share atmospheric and visibility conditions

Use the same underlying weather, smoke and dust for camera views, AI observations and applicable sensors. Model haze, fog, volumetric clouds, precipitation, wind and local effects. Let quality settings change sampling, soft edges, reflections and cosmetic particles. Preserve gameplay obstruction and essential lighting. Use particles for evolving effects and a density field where thick smoke needs depth. Avoid canned explosion animations.

[Epic's fog guidance](https://dev.epicgames.com/documentation/unreal-engine/volumetric-fog-in-unreal-engine?lang=en-US) describes the trade between coarse volumes, temporal smoothing and trails from moving lights. Test sweeping headlights, rapid flashes and fast camera turns. Reject a cheaper option that clears concealment or leaves misleading trails.

### 5. Use one character across views

Use authored locomotion and action clips, then adjust hands and feet to grips, controls, ladders, moving cabins and uneven ground. Keep gameplay pose, eye position, clearance and hand contacts consistent across first person, third person, AI and observers. Preserve free look, bracing, natural low reloads, posture under low ceilings, injury-specific reactions, casualty attachments and contextual ragdoll recovery. Avoid a continuously simulated body skeleton.

[Epic's hand retargeting example](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-hand-ik-retargeting-in-unreal-engine) demonstrates correcting hand placement across body proportions. Expose named joints and contact anchors in Creator, with previews for custom bodies and props. Scale decorative sling motion, facial expression, eye tracking and loose gear before essential body movement or signals.

### 6. Make location and communication audible

Keep one physical sound event with distinct arrival times for each listener. Separate playback from AI hearing. Add obstruction through doors, walls and vehicle interiors, then room and outdoor ambience. Distinguish reports, passing sounds and impacts. Drive vehicle layers from RPM, load, airflow and damage. Vary footsteps by material, footwear and burden. Account for headsets, ear protection and hearing impairment.

Compare the current stereo mixer with optional headphone spatialisation using [Steam Audio](https://valvesoftware.github.io/steam-audio/doc/capi/integration.html). Measure direction recognition, CPU and audio latency before adoption. Keep stereo speakers supported. Evaluate [Opus](https://www.opus-codec.org/) for integrated low-latency voice. Neither library is selected by this review.

Provide whisper, normal speech and shouting, vehicle intercom, equipment-based radio networks, simultaneous monitoring, relays, interference and mission-configurable complexity. Preserve faction-appropriate AI speech, lip motion and hand signals. AI receives permitted sound cues without requiring transcription. Authorise recipients on the server. A volume slider, mute or missing audio device cannot change simulation. Offer accessible captions without disclosing unheard or unidentified sources.

## Original choices and follow-up

1. Restrained realism with simple textures and natural proportions across official and community assets.
2. Automatic eye adaptation rejected. Light the space directly and keep ordinary camera exposure stable.
3. PiP by default for magnified optics. Scale lens detail before changing magnification, field of view or obstruction.
4. Enforce equivalent concealment across graphics levels. Reduce purely decorative detail first.
5. Keep one visible body. Allow separate player settings for camera bob, shake, blur and decorative gear motion without changing actual aim or posture.
6. Provide stereo speaker and optional spatial headphone modes, plus a reduced dynamic range option.
7. Include native push-to-talk proximity, intercom and radios. Make voice activation optional. Keep accessibility cues within the recipient's information rights.
8. Drive visible contamination of clothing, equipment and vehicles from exposure.
9. Share genuine picture-in-picture views across mirrors, cameras, vehicle sights and displays.

The owner chose a middle ground for asset complexity, prioritised economical lighting and shadows, required volumetrics, expanded PiP and accepted points 4–9. The owner rejected adaptation in point 2.

## Evidence before implementation approval

Capture matching routes with and without PiP, across daylight, dusk and night. Compare shadows disabled, flat materials and fixed exposure one at a time. Inspect ground, shadow and vegetation stability in motion. Check rain on metal, snow cover, light transitions and smoke visibility at each preset. Verify the same hands and feet on different character proportions, including a modded vehicle. Compare closed and open doors, delayed sounds, simultaneous sources, muted clients and a headless host.

Measure CPU submission, GPU pass times, p50/p95/p99 frame times, consecutive misses, streaming stalls, RAM, VRAM, audio processing time and underruns. Report the native 1080p Standard host-and-play workload separately from Large. A 60 FPS frame gives approximately 16.7 ms and 100 FPS gives 10 ms. CPU and GPU overlap. Measure each before assigning budgets. Use the existing island and public package tools. No benchmark result is implied by these targets.
