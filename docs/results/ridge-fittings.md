# Ridge attachments and magazine repacking · 23 December 2026

The owner requested working attachments and repacking under master
§7 and a cleaner inventory screen. The revision adding **kit_art.hpp**
uses the existing simulation, equipment actions, replay and renderer.
See the [in-engine capture](../ridge-inventory.jpg).

## Checks

The headless test fires five and seven rounds with a reload after each
string. The two partially filled magazines start at 14 and 13. It checks
cancellation after two transfers, completion at 7 and 20, feed order,
68 distinct remaining rounds, an unchanged chamber, replay and reset.
It rejects wrong sockets, self-transfer, full receivers, non-magazines,
the seated magazine and lost crate access. It also checks the longer
muzzle near cover and compares kick for the base and fitted rifle.

The EGL path moves a brake into its slot and removes the reflex sight
using inventory pointer events. It compares aiming with and without
the red dot. A naming collision in the new graphics test was fixed before
the successful run. The first 31 non-inventory frames matched the earlier
inventory build byte for byte. The headless range and a separate panel
redraw loop passed address and undefined behaviour sanitizers with leak
detection off.

## Cost

Temporary C++20 drivers used GCC 14.2 -O2 on the Debian EPYC 9V74
guest. The simulation driver repeats the [10,000-tick range input](ridge-inventory.md)
with the inventory closed. All runs verified 400 shots and replay. The
other driver repeatedly painted the 1280 × 720 inventory with the crate
available and changing hover after an untimed paint. Both versions drew
their full starting loadouts. The candidate includes two new backpack
items, active mounts and native text. The test excludes the GPU upload
and draw. The first benchmark build needed an explicit cmath include
for the old standalone panel header.

| Build in run order | 150 paints, ms | 10,000 ticks, ms |
| --- | ---: | ---: |
| bb522fb | 41.97 | 541.77 |
| New panel before text cache | 236.35 | 586.95 |
| New panel before text cache | 250.31 | 609.43 |
| bb522fb | 46.86 | 586.16 |
| bb522fb | 52.13 | 562.22 |
| New panel with cache | 109.64 | 635.25 |
| New panel with cache | 113.09 | 585.63 |
| bb522fb | 48.62 | 584.42 |

The cache reduced average CPU paint time from 1.62 to 0.74 ms. The
previous panel averaged 0.34 ms in the final pair. An unchanged panel
reuses its texture. The final headless pair averaged 6.5% longer than
the baseline pair. These small samples do not isolate individual costs.
Windows GDI text, native input and GPU cost need a [Windows check](../WINDOWS.md#attachments-and-repacking).
