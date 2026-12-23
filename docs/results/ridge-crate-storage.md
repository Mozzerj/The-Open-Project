# Crate storage and equipment presentation · 23 December 2026

The owner requested access to uniforms, vests and backpacks inside a
crate, plus less stylised presentation. Master §§4 and 7 govern reach,
capacity and ammunition access. Each existing pocket keeps its identity.
The simulation checks the current parent of both endpoints. The client
never grants itself proximity. No input or storage format changed.

## Verification

- The grid test opens each stored patrol garment, selects a child and
  looks away. Both the view and selection clear. Transfer attempts then
  fail until the case is reachable. The test transfers each child through
  the case to its replacement garment and back, checks mass and compares
  the exact inventory. It rejects nesting and an oversized tool kit.
- A mixed magazine contributes 20 reserve rounds only after retrieval.
  Direct loading and repacking from stored gear remain unavailable. A
  170-tick fitting action fails when the crate leaves view at completion.
  Repeating with continuous access succeeds. Reset and replay pass.
- A temporary pointer driver ran 1,000 cycles of dragging a dressing
  onto Open, opening the uniform, returning the dressing via the Crate
  header and recovering it. Every cycle restored the initial inventory.
- Linux EGL with Mesa llvmpipe exercised pointer transfers on the grid
  and outdoor range. [Capture 41](../crate-storage.jpg) shows the stored
  patrol vest beside an empty field vest. The updated [inventory](../ridge-inventory.jpg)
  and [ground view](../ground-storage.jpg) use the same model cache.
- The complete Linux suite passed with python3 tests/build.py --render.
  GCC address and undefined behaviour sanitizers passed the range and
  panel drivers at -O1 with leak detection disabled. The [Windows
  drill](../WINDOWS.md#crate-storage) remains outstanding.

## Cost

Temporary drivers repeated the [previous workload](ridge-ground-storage.md)
on the Debian EPYC 9V74 guest with GCC 14.2, C++20 and -O2. Each panel
run used 150 CPU redraws at 1280 × 720 with changing hover, after a
warmup. Each simulation run used 10,000 outdoor ticks, 400 shots and
verified replay. The updated case includes additional tagged geometry.

| Run order | CPU paints, ms | Outdoor simulation, ms |
| --- | ---: | ---: |
| 9dbc5b5 | 136.69 | 629.33 |
| Candidate | 168.88 | 683.51 |
| Candidate | 256.75 | 635.26 |
| 9dbc5b5 | 139.52 | 679.96 |
| 9dbc5b5 | 109.09 | 593.44 |
| Candidate | 132.38 | 617.94 |
| Candidate | 155.47 | 559.63 |
| 9dbc5b5 | 132.06 | 621.21 |

Mean warm paint rose from 0.86 to 1.19 ms including the slow second
candidate run. Unchanged frames reuse the overlay. Mean tick time was
63.1 microseconds before and 62.4 after. The spread prevents a speed
claim. These checks exclude initial thumbnail generation, hardware
render costs and native Windows text.
