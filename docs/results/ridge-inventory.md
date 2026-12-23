# Range inventory checks · 23 December 2026

The revision introducing **inventory.hpp** follows master §§4, 5, 7
and 13 for capacity, access, carried load and a physical supply crate.
The [capture](../ridge-inventory.jpg) is frame 32 of the offscreen
OpenGL test. The original pictograms use the supplied layout reference.

## Behaviour

The Linux automated suite passed with rendering. The headless range
also passed address and undefined behaviour sanitizers with leak
detection off. The checks cover inaccessible and stale transfers, slot
compatibility, overflow, stacking by fill, click and drag input, load
changes, equal walking speed, jump height, reload exclusion, slower
pack reload, replay and reset. The renderer test moves a magazine,
resizes the view and switches between the score and inventory overlays.
All 31 existing captures matched the earlier range files byte for byte.

Two initial graphics checks failed because a flash-only fixture read a
previously fired magazine and a crate test inherited the preceding aim.
The former uses fresh ammunition again. The latter now resets the range
and freezes the patrol for repeatable comparisons.

## Cost

A temporary C++20 driver built with GCC 14.2 -O2 on a Debian 13 guest
reporting AMD EPYC 9V74 ran the headless range with both actors active.
Five 2,000-tick cycles selected the rifle, fired four strings of 20
shots with 12 ticks between triggers, requested reload on tick 260 of
each 500-tick string and reset at the end of each cycle. Each run
confirmed 80 discharges before each reset and verified replay outside
the timed interval. Scene construction was excluded. An initial driver
failed the discharge check because it omitted rifle selection after
reset. Both revisions used the corrected input below.

| Run order | 10,000 ticks and 400 discharges, ms |
| --- | ---: |
| 0f8db3f | 635.475 |
| Inventory | 654.175 |
| Inventory | 647.234 |
| 0f8db3f | 612.206 |

The mean increased by 4.3% in this small sample. This includes the
new case geometry and the larger replay snapshots. It does not isolate
the cause or measure interactive transfer or drawing cost. The panel
uses a 1280 × 720 RGBA sheet, about 3.52 MiB on the CPU after first use
plus graphics storage. Unchanged panel draws reuse the upload.
Native Windows controls and GPU cost require the [Windows check](../WINDOWS.md).
