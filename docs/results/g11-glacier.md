# G11 · Skarv valley geometry

## What changed

The [Skarv ridge guides](../../assets/maps/skarv/design.json) give the valley
broader shoulders with gentler flanks. The [historical ice recipe](../../assets/maps/skarv/erosion.json)
now uses 48 flow steps, an initial depth of 86 m, a 1,040 m snowline and
18 m of bank quarrying. These controls describe former glaciation. The
current snow cover can change independently.

[Quarrying](../../tools/terrain/erosion.py) approximates lateral retreat
by lowering the sloping sides of concave hollows. The extra cut scales
with the smoothed bed grade (capped at 1), concavity, motion, ice thickness,
bed erodibility and local erosion mask. The existing till, water, frost and
drainage passes then run on the modified bed. Everything happens on the
compiler's drainage lattice. A missing or zero `quarry_m` skips the calculation.

**The guide edits made the largest difference.** Changing only quarrying
from 0 to 18 m on the new guides increased the steep fraction from 33.78%
to 34.10%. An 85 m trial reached 35.03%. The 18 m setting kept some
bank incision without making the walls much steeper. The final bed changed
by −12.37 to +2.56 m relative to zero, including downstream erosion and
sedimentation. All 349 protected survey vertices agreed exactly.

## Elevation checks

Use the [profile commands, tile checksums and attribution](terrain-profiles.md)
with seed 840531 and 8 m survey spacing. Each row gives medians across
four Skarv quadrants or eight separate high Alpine windows at 32 m spacing.
Relief is the 95th minus 5th percentile. Turn measures how much surface
normals change across 128 m.

| Survey | Relief m | Median slope | P90 slope | Above 45° | Turn | Crest m | Hollow m |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Skarv f4702fd | 1,086 | 38.2° | 58.8° | 39.6% | 18.8° | 181 | 121 |
| Skarv G11 stage 2 | 1,114 | 35.7° | 57.1° | 34.1% | 18.8° | 169 | 116 |
| Copernicus GLO-30 | 1,141 | 32.8° | 52.6° | 24.9% | 14.2° | 149 | 84 |

Relief and steepness moved closer to the comparison set. The generated
valley still has too much steep terrain, deep hollows and rapid changes
in slope. Turn barely changed. The Alpine windows give context for these
statistics. They do not identify the locations of the photographs.

## Bare geometry review

Use the [G10.5 camera, lighting and recipe settings](g105.md) and the
[eight private references](mountain-references.md). Run the public world
compiler with and without the Skarv erosion file, setting water and
weathering to JSON null to isolate the historical ice pass. Leave each
G10.5 design unchanged. Inspect front, side and distant views at seed
74431, then compare front views at 514179 without retuning. Maximum
lowering is relative to the bare bed at the main seed.

| Case | Maximum lowering | Comparison with the photographs |
| --- | ---: | --- |
| A · Channelled summit | 27.5 m | Unchanged. Upper ribs reach the peak. The main chute still stops short. |
| B · Pyramidal peak | 37.0 m | The right saddle is slightly clearer and the tip stays sharp. Lower fins still merge. |
| C · Glacial basin | 37.4 m | The flank hollow is clearer. The broad foreground survives but the approach needs more depth. |
| D · Shelf and headwall | 36.2 m | The shelf lip stays too regular. The peak loses 15.9 m and maximum spill depth rises from 38.4 to 39.3 m. |
| E · Forested foothills | 35.1 m | Worse. The upper hollow deepens without connecting the main chute. Maximum spill depth rises from 7.0 to 10.9 m. |
| F · Spire and saddles | 29.7 m | Unchanged. The weakest silhouette remains too thin, especially from the side. |
| G · Broken crest | 31.5 m | Unchanged. Separate peaks survive but upper grooves still repeat. |
| H · Glacier panorama | 0.8 m | Unchanged. Little terrain reaches the historical snowline and the hollows stay shallow. |

E has the biggest regression in spill depth. D still has the deepest
depression. On the fresh seed the spire remains thin and H changes by
only 0.16 m. Median relief falls from 1,016 to 1,001 m on the main seed
and from 991 to 975 m on the fresh seed. No reference-specific tuning
or changes to the G10.5 fixtures were made. These checks isolate landforms.
Surface snow, materials, trees and rendering need separate assessment.

## Cost and compatibility

- Five interleaved fresh-process pairs on Linux (AMD EPYC 9V74) timed
  `geology.bake` on the 1,025 × 1,025 survey excluding imports and output
  checks. Median time rose from 5.29 to 5.83 s including the extra 16
  ice steps. Individual times ranged from 4.70 to 7.32 s on a shared host.
  Peak process memory was 175.3 and 172.3 MiB respectively. Bed, water,
  rock and loose material matched each version's reference output exactly.
- Isolating quarrying on the 257 × 257 drainage bed at 48 steps took
  2.24 ms extra per bake (median paired difference, 20 alternating pairs
  after two warm-ups). No new runtime queries or buffers were added.
- All eight cases loaded through the C++ survey reader. For seed 514179,
  40,000 ground queries took 8.17 ms before and 8.16 ms after, medians of
  13 repetitions per case then across cases. These figures do not establish
  a frame rate on minimum hardware.
- The stage 2 Skarv bake spans 401.57–2,183.92 m with 1.848 km² of lake.
  Local, maintained and track grades peak at 8.3%, 12.4% and 16.0%.
  Peak cuts or fills of 2.43, 5.22 and 4.81 m pass the unchanged 3, 6 and
  5 m limits. Renaming the package and map to isfjord produced a
  byte-identical survey. Later material and rendering stages are separate.
