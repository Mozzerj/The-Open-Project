# Ridge 26 · Vulkan comparison

The owner selected Vulkan before Finland. Keep OpenGL selectable for comparison
until the Windows checks pass. No changes to simulation authority or tick rate.

## Implementation decisions

- The existing presentation layer supplies both backends with the same scene,
  geometry, material data and cameras. The build converts the existing GLSL to
  SPIR-V and generates the matching uniform layout to avoid maintaining a second
  lighting model. The converter handles the declarations in Ridge only.
- Use [dynamic rendering](https://docs.vulkan.org/samples/latest/samples/extensions/dynamic_rendering/README.html)
  instead of a render-pass object and framebuffer combinations for every target.
  Remap clip [depth](https://docs.vulkan.org/guide/latest/depth.html) at the vertex
  output. Keep offscreen images in the reference orientation and flip at presentation.
- Use one graphics/present queue and one fenced frame for straightforward ownership.
  The acquire semaphore follows the frame. The [present semaphores](https://docs.vulkan.org/guide/latest/swapchain_semaphore_reuse.html)
  follow swapchain images. FIFO presentation requires an opaque UNORM blit target.
  Multiple frames in flight and narrower [barriers](https://docs.vulkan.org/samples/latest/samples/performance/pipeline_barriers/README.html)
  can be evaluated if native profiling identifies stalls.

## Linux checks · 24 December 2026

Run `python3 tests/build.py --render --vulkan` with the existing EGL/Cairo
dependencies, Vulkan headers and loader, a Vulkan 1.3 driver and glslang-tools.
Both graphics runs and the automated simulation suite passed on Mesa software
drivers. Separate Vulkan regression and headless presentation runs with Khronos
validation and synchronisation validation produced no validation errors.
The optional headless surface check presented seven frames at widths 640,
800 and 640 again. It skips when VK_EXT_headless_surface is unavailable.

- The two 1280×720 RGB captures in build/ (ridge.ppm and ridge-vk.ppm) differed
  by 0.087 on average per 8-bit channel. 2,229 of 2,764,800 channels differed by
  more than one, with a maximum difference of 105. Pixel parity is incomplete.
- Both ground turn probes measured spread 1.60626. Truck rear, side, shadow
  and sight readings matched at 61, 98, 75 and 47. The wall differed by one.
- A temporary 640×360 grid comparison turned the armed camera and moved the
  truck 0.025 m each frame, including synchronous readback. GCC -O1, four Mesa
  threads, three warm-up frames then 37 timed frames per run. After other
  tests finished, mean milliseconds per frame in run order were OpenGL 62.51,
  Vulkan 61.70, Vulkan 53.88, OpenGL 50.23. A concurrent run varied from
  59.80 to 130.11 ms. These software timings cannot establish a GPU speedup.

The Win32 Vulkan translation unit cross-compiled with MinGW after specifying
the existing XAudio2 defaults explicitly. Native MSVC linking, driver support,
window orientation, minimise/restore, ground motion and device loss remain
unverified. Follow [Windows checks](../WINDOWS.md) and measure native 1080p
CPU submission, GPU timing and memory during hosted play before assessing
the master performance targets.
