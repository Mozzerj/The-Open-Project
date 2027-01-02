# One Vulkan renderer · 2 January 2027

## Decision

The game and Creator used Vulkan before this change. The remaining
OpenGL work was in diagnostics, regression tests and scene capture.
The owner approved transferring those checks and retiring the second
renderer after [GR04](gr04.md). See [Master Design §11](../MASTER_DESIGN.md#11-graphics-animation-and-audio).

The player, live menus, Creator, Windows diagnostics and offscreen tests
now use the same Vulkan 1.3 implementation. There is no OpenGL fallback.
The CPU landscape checks and dedicated simulation remain independent
of a graphics device. A normal map labelled OpenGL still means a texture
coordinate convention. Existing packages, mods, settings and saves keep
their formats.

## Build and checks

- Use the existing Windows `Build.bat`. Developer [launcher 39](../WINDOWS.md#developer-diagnostics)
  preserves preview, benchmark and rescue. A retired renderer argument stops
  before touching the last log.
- The [build script](../../tests/vulkan_shaders.py) assembles native Vulkan
  [shader stages](../RIDGE.md#shader-build). It reads one [uniform layout](../../src/range/uniforms.glsl)
  to produce the matching C++ fields and binding sizes. No runtime source
  conversion, extra draw pass or new dependency.
- [Linux tests](../RIDGE.md#evidence-and-limits) use `--vulkan`.
  `--render` runs the same checks. Add `--island` to exercise the staged
  scene tool. The optional timing in [scenic](../../tests/scenic.cpp) submits
  and waits for the Vulkan queue only in the offline tool.
- The optimised Linux scene tool compiled in 232.5 seconds on this host.
  Allow up to 480 seconds for Vulkan C++ compilation in the test runner.
  Runtime checks retain their original timeouts. The optimised capture
  matched the unoptimised capture at 640 × 360.
- Use the [last dual-renderer revision](https://github.com/Mozzerj/The-Open-Project/tree/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99)
  for historical comparisons. Rebuild the executable and shaders together
  when changing revisions.

## Evidence

Compared against GR04 at fixed settings on Linux x64, GCC 14.2, glslang
15.2.0 and Mesa llvmpipe with LLVM 19.1.7. All four SPIR-V binaries
and the generated C++ header matched byte for byte. Deliberately changing
a field offset, a binding or a vector array type failed layout validation.

| Check | Observed result |
| --- | --- |
| Kuusela workshop, 1920 × 1080 | All 19 frames identical, including yaw, return, clock advances and movement. Matching shadow layers, draws, triangles, tree counts, device copies and upload counters on every frame. |
| First frame and stationary repeat | 409 draws, 344,748 triangles and two shadow layers initially. 174 draws, 143,882 triangles, zero layers redrawn and zero recorded copies or uploads on repeat. |
| Winter Convoy, 640 × 360 | All seven images identical. Live and cached composition and repeated menu highlights passed. |
| Stock mission and renamed public copy, 640 × 360 | Identical pixels, 379 draws, 328,072 triangles and 18,960 trees each. Zero pending or deferred terrain tiles. |
| [Graphics suite](../../tests/range_vk.cpp) | Passed headless presentation, resize, light and shadow probes, models, foliage, optics, camera motion and repeat frames. A failed shader load after shadow pipeline creation unwound and a new pipeline succeeded on the same device. |
| Characters and content | 132 and 264 skinned characters passed repeated frames. Nine public compiler tests and one portable distribution test passed. |
| Portability | CPU landscape compiled without Vulkan headers. Vulkan landscape and forest syntax checks passed. MinGW x64 parsed the diagnostic and player sources. Static launcher checks covered nine argument combinations and Windows line endings. |

## Timing and limits

Two old / new / new / old sequences repeated the same Kuusela route.
Each process rendered 19 frames. Exclude its first frame from timing.
The table covers 72 subsequent frames per version. The camera harness
used unoptimised C++ and four software raster workers. Each measurement
includes a blocking readback. Other work shared the host, including a
compiler during the repeat. Peak RSS covers the whole test process.

| Measurement | GR04 Vulkan | Consolidated Vulkan |
| --- | ---: | ---: |
| First sequence mean, ms | 920.62 | 960.45 |
| Repeat mean, ms | 951.66 | 924.10 |
| Combined mean, ms | 936.14 | 942.28 |
| Combined median, ms | 806.61 | 874.37 |
| Slowest, ms | 2,556.55 | 2,480.65 |
| Highest peak RSS, MiB | 698.01 | 697.66 |

The median rose 8.4%. The mean moved 0.7% and the two comparisons went
in opposite directions. The identical shader binaries, frame contents
and workload counters establish equivalent work. These measurements
cannot establish an FPS gain or exclude a regression on target hardware.
The maintenance saving is about 1,400 fewer lines across source, tests
and build tools.

The [Windows follow-up](../TODO.md#gr04--shadow-follow-up) still covers
native MSVC linking, SDL and networking, player and Creator startup,
desktop presentation and hardware frame times. Linux offered FIFO and
mailbox. Immediate presentation and display timing were unavailable.
The graphics regression, targeted captures and packaging tests ran
separately. The full game regression matrix and optional island drive
were not rerun.
