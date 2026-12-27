# Terrain deformation seams · 27 December 2026

The owner reported bright openings after walking along the snowy Meridia
road. The source baseline is 03e784b, Bothnia 14. The shared regional mesh
builder tessellates a live half-metre cell at 10 cm, an authored road cell
at 25 cm, and a near road at 12.5 cm (its odd edge samples already lie on
the 25 cm line). The 10 cm and 25 cm edge breakpoints were incompatible.
The original observation was reproduced by moving
a real character across the road; one 32 m page showed 67 discontinuous
edge intervals with a maximum separation of 5.05 mm.

## Approved repair

- Reuse the existing live grid and cached authored depths. On an edge with
  no displaced live heights, follow the authored 25 cm polyline. If that
  mid-point is non-collinear, insert it in the affected subcell's row or
  column. Move existing samples in place and calculate just the added
  samples. An inserted mid-point on an edited edge stays on the original
  10 cm line; both owners retain all live contact samples.
- Retain the same quad diagonal, packed vertex format, shared CPU mesh
  preparation, resident GPU buffers, changed-page uploads and ordinary
  LOD skirts. Untouched tessellation, authoritative soil, collision,
  weather, content schema and persistence remain unchanged. The existing
  public map package path handles all regional maps, including mods.
- The new test measures actual overlapping edge intervals without counting
  skirts or water. Test four adjoining 32 m pages, real character ticks,
  wheel contacts, coarse and near authored grids, changed focus, restore
  and the original indexed upload layout. It checks the physical heights
  of all displaced lattice nodes in the fixture to 3 mm. Edge tolerance
  is 0.1 mm, allowing floating-point rounding.

## Linux evidence

GCC C++20 -O1, Bothnia 14, staged release mission. Eight rebuilds for each
case; no GPU, scenery or simulation time in the rebuild measurement.
Baseline/revised/revised/baseline process order, two medians averaged per
revision. These are four-page CPU mesh-build milliseconds, not frame times.

| Case | Baseline gaps | Revised gaps | Baseline vertices | Revised vertices | Baseline ms | Revised ms |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Before traffic | 0 | 0 | 83,496 | 83,496 | 3.60 | 3.52 |
| Walking | 93 | 0 | 97,374 | 98,826 | 5.62 | 5.31 |
| Wheel contacts | 187 | 0 | 101,730 | 103,908 | 4.98 | 5.70 |
| Coarse authored grid | 140 | 0 | 44,634 | 46,812 | 1.61 | 2.14 |
| Shifted focus | 187 | 0 | 109,434 | 111,612 | 5.25 | 6.18 |
| Restored terrain | 187 | 0 | 101,730 | 103,908 | 5.90 | 5.41 |

The worst baseline gap was 24.66 mm after wheels. All revised gaps were
below the 0.1 mm threshold (maximum residual 0.00003 mm). The wheel case
adds 2.14% vertices in those four edited pages and roughly 0.72 ms of
four-page rebuild cost; the coarse case adds 4.88% vertices and roughly
0.53 ms. Timings vary between runs; do not infer Windows or steady-frame
cost from them. No extra vertices or uploads are needed on unchanged
pages. An external mod inheriting the regional world and mission passed
the same gap, physical-height and indexed CPU staging checks with identical vertex counts.

Run the dedicated probe from the repository root with the staged package
manifest (optionally Mods path and mission id). It is also run by
`tests/build.py --island --vulkan` on the staged mission. Native Windows
and Vulkan visual/transfer checks are pending: Vulkan headers are absent
in this executor. The software OpenGL full regression aborted on both the
baseline and the revised source (bus error and segmentation fault,
respectively); no full graphics pass is claimed. Existing in-game saves
need no migration; no multiplayer simulation or protocol changes.
