# Snow between the wheel tracks · 27 December 2026

![Forest on foot, vehicle view and open track, before and after](wheel-snow.jpg)

Bothnia 12 is on the left and 13 on the right. The cameras and weather
match across each pair of offscreen Vulkan captures.

The forestry preset used to retain just 10.5% of local snow across
the whole road. The [shared route settings](../PACKAGES.md#winter-forests-and-road-margins)
now apply that value only inside its existing wheel cuts. All five
Bothnia road types inherit surrounding snow across undisturbed ground.
Older mods can still request cleared roads and varied margins.

The close terrain reuses the surveyed cut samples. At distance the
shader approximates the grooves from wheel spacing and fades them
as they become smaller than a pixel. Live traffic leaves separate
marks that weather can fill. The underlying road remains after thaw.

## Verification

- Sampled both wheel lanes and seven undriven positions at 119 stations.
  Weather, thaw and checkpoint tests passed on both package versions.
  A deeper print can persist through an intermediate update. The test
  checks publication counts separately from the final terrain state.
- All 12 images from the packed mod and official map matched pixel for
  pixel. Returning to the same camera pose reproduced the same image.
  Also inspected a temporary 50 mm snow preset. OpenGL linked offline.
- Checked 34,816 tile edge pairs, 12,000 wheel contacts and a local
  host with two guests moving and firing.

## Rendering cost

GCC C++20 O1 with assertions disabled, offscreen Vulkan on llvmpipe
with four workers on six logical CPUs, 1280 × 720 and 10 km visibility.
Five timed draws per warm view across nine views. These timings exclude
simulation, page preparation and presentation.

| Version | Median | P95 | Worst |
| --- | ---: | ---: | ---: |
| 12 | 204.82 ms | 397.41 ms | 521.51 ms |
| 13 | 210.19 ms | 387.58 ms | 561.48 ms |

Median and worst draw rose while P95 fell. The reference run overlapped
a test build. A single pair on shared software rendering cannot establish
GPU performance. Check moving views and native GPU timings in the next
scheduled Windows batch.
