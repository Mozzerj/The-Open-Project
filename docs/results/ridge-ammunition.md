# Direct ammunition transfers · 24 December 2026

The owner approved Space for contextual use, V for jump and drag-to-transfer
after reviewing the control conflict, repack mode and box design. Master
v0.3 §§4, 7 and 13 and the [simulation contract](../architecture/SIMULATION.md)
inform the physical storage, handling and round conservation rules.

## Design evidence

- [Windows key events](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-keydown)
  distinguish first presses from repeats. The prompt and Space use the same
  availability flag. The simulation checks reach again for each transfer.
  I still opens the player's inventory anywhere. Esc and I close it.
- [ACE3 magazine repacking](https://ace3.acemod.org/wiki/feature/magazinerepack)
  offers a type-based menu. Here two magazines can have the same type and
  different feed sequences. Individual rows let the player choose both ends.
  [Epic's drop handler](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/UMG/UUserWidget/OnDrop)
  illustrates separating the dragged payload from its target. The existing
  C++ menu already has both identities. No UI dependency was added.
- One [ammunition store](../../src/range/equipment.hpp) component serves
  magazines and boxes. Definitions provide calibre, capacity, volume and
  tare mass. Only a magazine fits a well. The range has one rifle calibre.
  A fixed buffer holds up to 60 ordered identifiers per store, including
  spare space in magazines. A 16-bit identifier preserves the additional
  ball and tracer lots through transfers and chambering. The fixture has
  no persistent save migration or new network interface.
- Ground visibility is checked independently for the donor and receiver.
  Filling a dropped item requires no new placement. Soldier and crate
  permissions still apply. Work stops on lost access, stale state, cancellation
  or closing the inventory. The action tracks total duration for progress
  lines on both rows. The simulation moves one round every 25 ticks after
  access delays. Boxed ammunition affects load but cannot supply R directly.

## Checks

The Linux suite passed with `python3 tests/build.py --render`. The range
and 150-panel tests also passed under ASan and UBSan with leak checks off.
The grid test accounts for 280 distinct cartridges including chambers.
It checks both box lots, full and empty endpoints, dropped boxes, loss of
access, stale commands, carried mass, automatic reload selection, chambering
above ID 255, reset and replay. Existing magazine and mixed-load tests
now use direct selection. The Mesa offscreen test filters the case, drags
a magazine onto a box, interrupts, reverses the move and verifies replay.

See the [Space prompt](../range-interaction.jpg), [transfer](../ammo-transfer.jpg)
and [Windows checks](../WINDOWS.md#interaction-and-ammunition-boxes).
Windows input and native graphics remain unverified. Target scoring still
records only the first 80 hits, regardless of extra ammunition.

## Cost

GCC 14.2 -O2, shared Linux x86-64 host, alternating prior/current/current/prior.
The first four timing samples varied widely, so both timing tests were
extended to twelve samples per build. All samples are included in the medians.

| Workload | 3afb59d | Current |
| --- | ---: | ---: |
| 150 warmed crate panel repaints at 1280×720 with changing hover | 125.5 ms | 92.2 ms |
| 10,000 outdoor ticks, 400 shots, replay checked separately | 646.9 ms | 674.5 ms |
| Peak process RSS on 30,000 grid look inputs, four samples per build | 27,362 KiB | 27,366 KiB |

The outdoor median rose 4.3%. The ranges overlap (603–819 ms and 574–892 ms).
The new panel has different pixels and a different checksum. The memory run
keeps stock unchanged, so it does not measure the cumulative cost of saving
a larger equipment snapshot on every transferred round. These timings do
not measure Windows frame rates.
