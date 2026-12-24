# Inventory layout · 24 December 2026

The self-care change left a centred 1600 × 720 texture inside a
1600 × 900 view. At 1280 × 720 the old first panel began 120 pixels
down and each row had only 40 pixels. Enlarging the whole texture
uniformly would cut off the side columns. Stretching it vertically
would distort model images and labels. Microsoft's [game text
guidance](https://learn.microsoft.com/en-us/xbox/accessibility/accessibility-feature-tags)
motivates checking readability at the actual display resolution.
This change does not implement user text scaling or certify compliance.

The sheet now starts its panels about 26 pixels down at that resolution.
The seven rows each have about 53 pixels. Item titles use 18 reference
units and most details 15, up from 15 and 12. Volume sits below the
garment name. Item model sizes are unchanged. The character uses a
uniform scale of 330 instead of 296 for drawing and picking. The top
right remains clear. No new gameplay state or dependency.

InventoryMenu maps the pointer once into the centred reference view.
PanelState supplies list dimensions for drawing, scrolling and selection.
The shader samples the full height. The cached RGBA texture grows by
1,152,000 bytes, with the same additional CPU pixel storage. On this
Linux host, two runs of 200 forced supply case paints cycling hover
with GCC -O2 and Cairo averaged 0.88–0.89 ms before and 1.10–1.12 ms
after. This excludes GL upload and does not predict Windows frame time.
Unchanged panels still reuse their texture.

Run `python3 tests/build.py --render` for gameplay and offscreen GL.
Coverage includes letterboxing, a wide window, scrolling down to the
eighth item, the bottom edge, equipment exchange, nested storage,
repacking and self-care targeting. Reviewed [crate](../ridge-inventory.jpg),
[soldier](../soldier-inventory.jpg) and [forearm](../ridge-self-care.jpg)
captures from Mesa at 1280 × 720. Native GDI text, mouse behaviour
and display scaling still need the [Windows check](../WINDOWS.md#inventory-layout).
