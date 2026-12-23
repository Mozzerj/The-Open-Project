# Wearable storage and grid range · 23 December 2026

The owner requested interchangeable loaded gear, square inventory corners
and a flat default testing area. Master §§4 and 7 and the simulation
contract govern capacity, reach and ammunition access. The fixture
offers one patrol and one field version of each wearable. Its capacities,
weights and instant swaps are provisional. There is no nested storage.
Equip an item to access its individual contents. The case displays
occupied volume and the number of items inside each garment.

| Slot | Patrol | Field |
| --- | --- | --- |
| Uniform | 1.8 L, 800 g | 2.4 L, 950 g |
| Vest | 3.5 L, 1000 g | 5 L, 1450 g |
| Backpack | 8 L, 800 g | 12 L, 1350 g |

## Verification

- The headless range test swaps each garment at the case, rejects
  incompatible slots, nesting, unreachable transfers, and ammunition
  use from a stored vest. It swaps two differently loaded vests on the
  ground. The empty ammunition reserve returns to 60, the exact order
  arrays match and the canteen stays in the alternate vest.
- All three pieces can be removed at spawn without moving. The first
  search offsets were too close together for the larger gear. Wider
  lateral options and a player clearance check now allow three distinct
  support points. Reset and replay restore the initial loadout.
- The EGL test uses pointer events on both the outdoor and grid ranges
  for the three swaps, a backpack drop and retrieval, and existing
  attachment and magazine operations. The original 25 depot captures
  matched 18a61f1 byte for byte. Frames [26](../range-lane.jpg) and
  [32](../ridge-inventory.jpg) show the new grid and inventory.
- Initial compilation caught an unused webbing colour and missing
  lambda captures in the dropped model orientation. Both were fixed.
  The full Linux suite passed with python3 tests/build.py --render.
  The headless range and warm panel loop passed GCC address and
  undefined behaviour sanitizers at -O1 with leak detection disabled.
  Windows controls, text and hardware rendering need native testing.

## Performance

Debian guest, AMD EPYC 9V74, GCC 14.2 C++20 -O2 and Mesa llvmpipe for
graphics verification. Temporary drivers repeated the [previous
measurement](ridge-gear.md) against 18a61f1 and the revision adding
gridBay. Each run painted 150 warm 1280 × 720 inventories with the
case visible and changing hover, or ran 10,000 headless outdoor range
ticks with 400 shots and verified replay. The menu includes all three
new spares. Panel timings exclude initial setup and GPU upload.

| Run order | CPU paints, ms | Outdoor simulation, ms |
| --- | ---: | ---: |
| 18a61f1 | 124.57 | 649.81 |
| Candidate | 125.78 | 656.64 |
| Candidate | 124.59 | 676.49 |
| 18a61f1 | 116.13 | 625.72 |

Warm paint averaged 0.83 ms versus 0.80 ms. Outdoor ticks averaged
66.7 microseconds versus 63.8. Two additional grid runs took 78.04
and 77.61 ms with the same inputs, 400 shots each and replay verified.
The grid has much less scenery and collision geometry. These separate
figures cannot establish a speedup for the same workload or native FPS.
