# Finland 01 · Launcher 30 performance review

The owner approved a measurement and optimisation pass under Master v0.3.
[Presentation](../architecture/PRESENTATION.md) owns visibility and graphics
resources. [Simulation](../architecture/SIMULATION.md) owns vehicle contact
and deformation at 100 Hz. The [Windows benchmark](../WINDOWS.md#automatic-benchmark)
exercises both paths. Read timings as diagnostics. No clock sample, render
visibility result or frame counter feeds back into simulation.

## Matched drive

The starting point was commit 446286c. A Linux C++20 harness used the same
scene, Jolt library, steering towards the track six metres ahead and 6 m/s
speed target in both runs. It began seated with low range, lower tyre
pressure and locked differentials. The finish was the first tick starting
past z = 170 m. A separate terrain view followed the vehicle every other
tick. The 1920×1080 Vulkan samples used an offset of (0, 5, −9) metres,
four draws with readback at each position, comparing the last draw.
Mesa llvmpipe ran with four software workers. Build and test activity
overlapped some measurements. These single runs establish workload and
correctness. They cannot predict Windows GPU frame rates.

| Measure | Launcher 29 | Launcher 30 |
| --- | ---: | ---: |
| First active vehicle step | 474.89 ms | 1.94 ms |
| Mean subsequent vehicle step | 2.78 ms | 2.57 ms |
| Mean soil view update | 3.10 ms | 0.74 ms |
| Submitted triangles at spawn | 1,721,220 | 1,701,676 |
| Submitted triangles at tick 3,000 | 2,320,112 | 2,235,896 |
| Submitted triangles at tick 6,500 | 2,163,332 | 2,007,678 |
| Finish tick | 6,844 | 6,844 |
| Final soil revision | 6,839 | 6,839 |

The saved soil matched byte for byte. Respectively 21, 55 and 138 pixels
differed out of 2,073,600 in each capture, concentrated near the carrier.
The largest single-channel differences were 1, 28 and 33 on a 255 scale.
Moving rigid transforms and face normals to the vertex shader changes
rounding. The images are close, with no claim of pixel identity. Check
the cabin, mirrored panels, moving wheel shadows and distant trees on Windows.

## Decisions and trade-offs

1. The original Windows capture reported about 41.7 FPS while driving,
   19.4 ms GPU and 15.6 ms main-thread time. The clocks can overlap.
   Frame logging now separates simulation, scene preparation, command
   recording, fence wait, uploads and presentation. GPU timestamps are
   retrieved when reusing a completed frame slot. See the
   [Khronos timestamp sample](https://docs.vulkan.org/samples/latest/samples/api/timestamp_queries/README.html).
2. Two fenced slots on a windowed Vulkan surface allow CPU and GPU overlap.
   Each owns its acquire semaphore, command pool, descriptors, mutable
   buffers, targets and queries. Present semaphores follow swapchain images.
   The slots share fixed environment and tree geometry. The extra targets
   and per-slot caches cost memory. Offscreen capture uses one slot.
   See [frames in flight](https://docs.vulkan.org/tutorial/latest/03_Drawing_a_triangle/03_Drawing/03_Frames_in_flight.html)
   and [semaphore reuse](https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html).
3. Static geometry uses device-local buffers. Dynamic buffers retain
   mapped capacity. Rigid parts use model-space vertices and per-instance
   transforms for both views and shadows. OpenGL keeps CPU transforms.
   Terrain uses the same 8 m sections and diagonals as before. A generation
   per section lets either slot catch up after multiple edits or LOD changes.
   Rebuilds reuse sampled elevations and surface classes on edited sections.
   The existing Batch workers handle bursts of eight or more sections on
   machines reporting at least four hardware threads. Small updates run inline.
4. Camera planes reject invisible trees and ground. Each shadow projection
   tests casters separately. Static shadows can be reused while unchanged.
   Moving sunlight invalidates the maps. There is no reduced sun update rate.
   Ground sections add draw calls, sharing one descriptor binding per pass.
5. A separate Vulkan headless presentation run used the scripted boarding
   fixture and 6,800 drive ticks. At drive ticks 6,494 and 6,496 each slot
   received 176 sections (18,208,008 terrain bytes). The next four frames
   updated 3, 3, 2 and 2 sections (1,522,560–1,755,936 bytes) with zero new
   Vulkan buffer or image allocations and 432 draws each. GPU query IDs
   tracked the correct earlier submission. The run reached z = 164.07 m.
6. Preparing the Jolt world moves static collision construction to loading.
   Initialising the chassis before occupant mass was known changed the
   route. Chassis creation now waits for the first active step. Jolt reuses
   a 4 MiB temporary arena with malloc fallback and height update scratch.
   A two-worker Jolt experiment averaged 3.24 ms against 2.36 ms for a
   single thread over 1,700 ticks. Keep the single-thread solver for this
   workload. A more aggressive collision patch shortcut also failed the
   route comparison and was removed. Preserve all four collision substeps
   and the existing full refresh after revision gaps. See the bundled
   [Jolt release](https://github.com/jrouwe/JoltPhysics/tree/v5.3.0/Jolt/Core).
7. Per-wheel observations help distinguish spinning tyres, rolling drag,
   ground contact and belly resistance. This pass leaves traction, soil
   strength, gearing and player inputs unchanged. The scripted drive
   does not prove an arbitrary approach will get through.
8. Load the carrier asset and common pipelines during setup. Persist the
   optional [Vulkan pipeline cache](https://docs.vulkan.org/guide/latest/pipeline_cache.html)
   under build/ridge.cache. Check header, vendor, device, UUID and size
   before reuse. Missing or incompatible caches start empty. Remove that
   file with the application closed to measure a cold application cache.
   Driver-managed caches are separate.

## Validation

The native Linux suite covers crew, replay, deformation, reset and the
benchmark boarding sequence. Graphics tests exercise a camera turn,
offscreen shadow casters, edited soil, stable repeated uploads, changing
light, UI, PiP and resize. Run Vulkan with the Khronos validation layer and
synchronisation checks. Both Windows backends were cross-compiled with
MinGW. Native MSVC execution, monitor presentation, VRAM pressure, frame
pacing and the owner's mud incident still need the Windows capture.
