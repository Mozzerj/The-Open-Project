# Meridia · Bothnian Sea · Phase B

World authors use this review to compare the [approved geography](meridia-phase-a.md)
with a sampled terrain before physical materials. It depends on the
[island plan](../ISLAND-PLAN.md), public World 2 reader and Koivu reference.
Stage 20 awaits owner review. V1 stays playable.

![Island heightmap with bathymetry and 20 metre contours](meridia-phase-b.jpg)

## 11–12 · Public survey and import

Run from the repository root with Python 3, NumPy, SciPy and Pillow.
These tools run offline for stock and community authors alike.

```sh
python tools/terrain/test_terrain.py
python tools/terrain/author.py assets/maps/bothnia out/bothnia
```

The output survey.map is ordinary World 2 text. Use a copy as the survey
in an authoring package. The public grid has 2,049 nodes per axis including
endpoints at ±16,384 m. Rows run north to south, columns west to east.
Each interval spans 16 m. Bed.png encodes the same survey. Water.png uses
zero for dry nodes. Both unsigned 16-bit rasters use metres = code / 100 − 200.
Water and Receivers.png are review layers only. No new game reader or live
state. The labelled plates are separate illustrations of these samples.

To import a single-band elevation model with valid coverage and vertical
units in metres, install GDAL for the authoring machine and supply a projected
metric CRS and centre. The fictional island uses no external elevation data.

```sh
python tools/terrain/grid.py source.tif out.map --crs EPSG:3067 --centre 300000 7000000
```

[GDAL warp](https://gdal.org/en/stable/programs/gdalwarp.html) handles
reprojection and bilinear sampling. Expanding by half a pixel puts the first
and last sample centres on the map limits. A synthetic 3 × 3 GeoTIFF
round-tripped in order and incomplete coverage failed. No vertical datum
conversion is assumed. Check the source licence, units and datum separately.

## 13–18 · Terrain

[Design controls](../../assets/maps/bothnia/design.json) use kilometres east and
south from the northwest corner except for focus (signed world metres),
step, half extent, elevation and datum (metres). Peaks give position,
uplift target and two radii. The seed fixes the rock grain. A short runoff
pass moves water and sediment downslope, followed by talus redistribution
and deposition. These are shaping tools, with no calibrated geological
timescale. NW–SE grooves, low ridges, saddles and a shallow offshore shelf
follow. The revised shore mask drops minor pond fragments and closes
isolated sea pixels. Dry land covers about 541.4 km² before fine detail.
Kiviselkä reaches 225.54 m. Deepest seabed is −82.47 m.

The 65 × 65 focus.txt holds offsets from koivu::node at 16 m spacing,
inclusive from −512 to +512 m. The runtime samples the centre for its
72 m datum and adds the original local node itself. This is why the raw
centre is 72 m and the game returns 72.0613 m there. The reference relief
is preserved within 0.005 m at other sampled nodes. Local depressions
remain inside this patch. Check the 256 m runtime blend separately in 3D.
The fine Koivu relief is conspicuous on the overview. Island-wide close
detail and material response remain later work.

## 19–20 · Water and review checks

shore.png codes sea as 0, land as 1 and lakes as 2–10 in list order.
River levels run downstream, with joins indexing earlier paths from zero.
Optional profile pairs give cumulative kilometres and water heights.
Nine flat lakes and eleven channels form one eight-connected network with
the sea. No uphill water samples or exposed stream beds. Minimum channel
cover is 0.15 m. A [Priority-Flood](https://arxiv.org/abs/1511.04463)
spill check required no rise to any water level. Before conditioning, about
16.47 km² had hollows deeper than 1 m, reaching 14.08 m. Review flat areas
for intended peat basins before using the grid for seasonal water storage.
Receivers.png traces spill paths to sea (0), lakes (2–10) and channels
(11–21 in order). Flat ties use node order. This estimates drainage
boundaries, without simulating seasonal flows.

![Proposed routes, one airport and three smaller airfields](meridia-routes.jpg)

Roads use straight survey legs, offset junctions and sharper bends. The
maximum sampled rise or fall per 100 m was 11.14 m on main roads, 10.51 m
on local roads and 13.97 m on tracks. No routes crossed lake or sea cells.
Reserve 18 main, 3 local and 4 track crossing candidates. Nearby hits within
90 m are grouped per route class. No decks, embankments or culverts exist.
There is no fill across the channels. Verify actual freeboard, sight lines
and drainage again when Phase E adds road geometry. Terrain-only 1.56 km
diagonal probes across the west gap and Harju saddle found about 2 m and
26 m of intervening terrain above an endpoint sight line at 2 m eye height.

| Proposed site | Runway | Ground above sea |
| --- | ---: | ---: |
| Meridia Airport | 2,600 m | 44.77 m |
| Saari | 1,100 m | 34.92 m |
| Kuusela | 880 m | 85.02 m |
| Niemi | 720 m | 20.21 m |

Airport records give name, centre, length in km and degrees clockwise from
east. The four level centre lines and eight 2 km approach probes at 3°
cleared bare terrain. Check obstacle widths, trees and structures later.
Only ground reservations exist. The C++ reader loaded all 4,198,401 samples
on Linux. Four offline tests passed and a second bake reproduced identical
rasters and survey. No Windows flight or performance test in this phase.
