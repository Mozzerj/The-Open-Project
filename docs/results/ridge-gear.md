# Ridge mixed loads and ground equipment · 23 December 2026

The owner requested mixed ammunition, dropping and retrieval, and
model-based icons. This range slice follows master §§4 and 7 and the
[simulation contract](../architecture/SIMULATION.md). The range provides
four compatible magazines, ball and tracer cartridges, one carbine and
one rangefinder. It uses the same projectile physics for both loads.
Dropped items rest on support surfaces and have no rigid-body dynamics.
Containers remain fixed. No external art or new dependency was used.

## Evidence

- The range test chooses the mixed magazine via the menu. Seven shots
  produce ball first from the chamber and tracers on shots two and seven.
  Shift+R leaves the 13-round magazine in the world. Pickup and a single
  Shift-click repack place token 80 at the feed lips. The donor retains
  19 rounds and the receiver has 14. Equal counts with different orders
  stay separate. Identical sequences stack outside repack mode.
- The same replay covers dropping the loaded rifle, denied firing and
  attachment changes while absent, restoring its exact contents, missing
  optics, insufficient space, looking away during a timed pickup and reset.
  Separate checks cover blocked sight, distance and failed placement.
- Linux EGL on Mesa llvmpipe exercised pointer input, a frozen scene,
  pickup, live tracer rendering, expiry and the unchanged ball frame.
  All 14 item types have geometry. [Frame 32](../ridge-inventory.jpg)
  shows the crate and starting kit. Of the original 31 world captures,
  21 matched d80d5fb exactly. Frames 14–17 and 26–31 changed by 38 to
  759 pixels each after fixing the shared fitted carbine builder, which
  previously overwrote receiver triangles with the magazine.
- An early EGL test had a duplicate local name. After pickup began
  equipping the rifle, the floor comparison also caught the changed HUD.
  The final test separately checks equipped state and compares both
  floor frames with the same camera and HUD.
- GCC address and undefined behaviour sanitizers passed the headless
  range and the redraw loop at -O1 with leak detection disabled.
  Native Windows input, GDI text and hardware rendering remain unverified.

## Paired measurements

Debian guest, AMD EPYC 9V74, GCC 14.2 C++20 -O2. Temporary drivers
compiled against d80d5fb and the revision introducing **ground_items.hpp**.
The first paints the 1280 × 720 inventory with the crate visible, changing
hover for 150 paints after one warmup. This excludes initial thumbnail
generation and GPU upload. The second runs five 2,000-tick cycles at
10 ms on the range with the menu closed. Each cycle selects the rifle,
fires 20 times at 12-tick intervals per 500 ticks, requests reload at
offset 260 and resets on the last tick of the cycle. Every run confirmed
400 shots and verified replay after timing.

| Run order | 150 CPU paints, ms | 10,000 ticks, ms |
| --- | ---: | ---: |
| d80d5fb | 121.76 | 583.43 |
| Candidate | 108.93 | 652.87 |
| Candidate | 98.43 | 612.32 |
| d80d5fb | 147.94 | 558.00 |

The candidate averaged 0.69 ms per warm paint against 0.90 ms.
Headless tick time increased from 57 to 63 microseconds in this pair.
The small sample cannot isolate the cause or predict native frame time.
