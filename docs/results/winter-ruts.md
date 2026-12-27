# Wheel grooves and reflected sky · 27 December 2026

![Previous and revised gameplay captures](winter-ruts.jpg)

The first three rows show Bothnia 13 on the left and 14 on the right. Views cover the
same forest, low camera and reverse view. The final row compares mixed ice and liquid with standing water in 14. Compare the [menu](../../assets/scenes/winter.jpg)
separately. It has a different track, sky exposure and permanent artistic
wetness. The darkest forest portions still receive little sky light.

## Work in implementation order

| Stages | Change and check |
| --- | --- |
| A · 1–10 | Recorded the previous published route and repeated the camera loop with menu lighting. Held terrain, view direction and lens selection fixed between builds. Matched mode retains physical weather. |
| B · 11–20 | Kept the 88 mm depth parameter. Increased forestry width per wheel from 0.50 to 0.56 m and lip ratio from 0.26 to 0.43. Reduced wear variation from 0.86 to 0.51. This also affects the existing drainage variation. |
| C · 21–30 | Extended 12.5 cm sampling across worn cells near the observer, including the outside of each two-metre block. Preserved 25 cm boundary anchors and 10 cm live edits. |
| D · 31–40 | Used cut depth to choose mud relief under wheel wear. Kept the existing height search, close grain, raised gravel and packed atlas path. |
| E · 41–50 | Applied physical slope, sill height and available water to pool coverage. Separated the damp sheen from submersion. No water transport between individual grooves. |
| F · 51–60 | Cached two cloud elevation bands over 32 directions. Sampled the two broad sky octaves once. The shader applies current sun direction and overcast, with direct glints handled by shadowed lighting. |
| G · 61–70 | Used the four existing static horizon probes. Filtered adjacent directions for rough surfaces, blending sharp and broad skylines by material. No secondary scene pass or moving-object reflections. |
| H · 71–80 | Packed independent liquid and ice values into the existing Vulkan weather slots. Tuned the western front for near-freezing conditions. Inspected dry, frozen, mixed, wet and drained views. |
| I · 81–90 | Shared the strip between lenses and used the same calculation in OpenGL and Vulkan. Skipped retention math without surface supply. Kept snow cover, view distance and optic policy fixed. Measured the cost of nearby refinement. |
| J · 91–100 | Rebuilt the public package, checked defaults and invalid profiles, compared a packed mod, ran weather, replay, wheel, streaming and network checks and compared timed renders. Hardware acceptance remains open. |

## Evidence

- [Public workflow](../PACKAGES.md#winter-surface-example). Seven compiler tests
  and the game package test passed. The new optional route field leaves
  older route records readable. Rebuild both endpoints and shaders together.
- The weather fixture measured +0.058°C at the test point. The repeating
  front changes temperature locally. The earlier annual-amplitude trial
  changed the seasonal cycle and failed the print recovery test, so it
  was discarded. The final 144-cell annual relative water error was
  6.89 × 10⁻⁷. Checkpoint restore, print loss and retained wear passed.
- The contact test changed from 70 to 74 ticks to resume forward travel
  and 56.8 to 66.1 mm maximum clearance over 12,000 contacts. It reached
  10.17 m/s. This measures one vehicle and route. The region test passed
  34,816 edge pairs. Two local network guests moved and fired at tick 1,000.
- Vulkan shaders compiled and the OpenGL pair linked offline. The
  directional table occupies 512 uniform bytes, up 384. No new persistent
  terrain texture, saved state or network channel was introduced.

## Frame cost

Linux GCC C++20 O1, assertions off, offscreen Vulkan on llvmpipe running
four workers on six logical CPUs, 1280 × 720 at 10 km. Measured five
completed draws per warm view for nine views. These figures exclude
simulation, page preparation and presentation. The reference uses its own
compiled shaders. Published and packed mod captures matched exactly across
12 images, including the optic. Each candidate pair includes one of each.

The first comparison rose from 196.20 to 212.31 ms median. Shortening the
detail radius to 7 m gave 233.34 ms in a single noisy trial and visibly
changed the foreground. We kept 9 m. The final shader shares a falloff
between the cloud and atmospheric terms and skips clear-sky work under
full cloud. The maximum change compared with the first candidate was
three levels in any 8-bit colour channel across the 12 images.

Terrain uploads rose from 12,599,600 to 13,140,608 bytes at ground level
and 18,149,872 to 18,625,984 bytes with PiP. The closest visible terrain
layer grew from 85,348 to 89,224 triangles at ground level.

| Draw time in ms | Samples | Median | P95 | Worst | Ground median | PiP median |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 13, runs either side of final tests | 90 | 201.21 | 408.46 | 488.83 | 207.44 | 403.01 |
| 14, final shader | 90 | 206.79 | 397.93 | 424.41 | 211.34 | 396.73 |

The final median was 2.8% higher. The earlier and later reference passes
varied enough to preclude a native performance claim. Including the first
reference as well gives 200.21 ms over all 135 reference draws. Check
motion, glints, streaming and repeated PiP transitions in the next scheduled
Windows batch. Interactive OpenGL and target GPU timing remain unverified.

For reproduction use the existing forest capture tool with the release
asset manifest, capture prefix and mode. Use `published` for timing,
`matched` for lighting, `edges` for a round trip and `films` to change
only the liquid and ice supply. The last mode keeps soil moisture fixed.
Returning to the first camera reproduced the exact image. Removing the
water and ice after the mixed and wet samples reproduced the same dry
image with no residual pool.
