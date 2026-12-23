# Ground storage · 23 December 2026

The owner requested access to dropped uniforms, vests and backpacks
without equipping them. Master §§4 and 7 and the simulation contract
govern interaction, capacity and magazine access. The [open backpack
capture](../ground-storage.jpg) shows its contents in the left column.
No new item copies, input fields or persistence format are involved.

## Checks

- The grid test drops each garment, opens the pocket with pointer input,
  moves a child both ways, checks mass, rejects excessive volume,
  clears selection on loss of sight and verifies replay. Moving a mixed
  magazine into the pack adds 20 reserve rounds. Returning it restores
  the exact ordered inventory. A timed brake installation fails when
  sight is lost at completion.
- A wall test checks visibility separately for two dropped garments.
  Moving between them fails behind cover, succeeds in the clear and
  fails again outside reach. A loose canteen also moves back into
  a dropped backpack without equipping it.
- The EGL test on both ranges opens the backpack, moves the canteen
  into the vest and back, returns to Ground and equips the backpack.
  The first 38 captures match f75588a byte for byte. Frames 39 and 40
  exercise the new controls.
- A temporary menu driver used two visible ground pockets, clicked
  through Ground to move a canteen between them and back, dragged
  the aid kit onto Open and returned it to the uniform. All 1,000
  cycles restored the initial inventory. The 4,000 transfers took
  12.4 ms with synthetic visibility, excluding rendering and ray tests.
- GCC -O1 address and undefined behaviour sanitizer checks passed for
  the range and panel driver with leak detection disabled. Native GDI
  and Windows pointer input still need the [Windows drill](../WINDOWS.md#ground-storage).

## Paired measurements

Debian guest, AMD EPYC 9V74, GCC 14.2 C++20 -O2. The same temporary
drivers as the [wearable measurements](ridge-wearables.md) ran on
f75588a and this revision. The 1280 × 720 crate panel was warmed once
then painted 150 times with changing hover. The outdoor simulation ran
10,000 ticks with the menu closed, verified 400 shots and passed replay
on every run. The comparison covers existing workloads.

| Run order | CPU paints, ms | Outdoor simulation, ms |
| --- | ---: | ---: |
| f75588a | 103.86 | 580.47 |
| Candidate | 105.40 | 635.44 |
| Candidate | 123.82 | 603.00 |
| f75588a | 105.19 | 619.20 |

Mean warm paint rose from 0.70 to 0.76 ms and mean outdoor tick time
from 60 to 62 microseconds. Two runs per build cannot separate variation
from feature cost or predict hardware frame rate.
