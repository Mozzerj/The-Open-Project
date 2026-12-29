# Terrain profile checks

Run [terrain_profiles.py](../../tools/terrain/terrain_profiles.py) on the shared compiler's watershed outputs. The script is an offline diagnostic. It never writes to a survey. NumPy and SciPy measure the bakes. Only the optional alpine reference check needs GDAL and four local source tiles.

```sh
python tools/terrain/terrain_profiles.py --step 8 --label G10.5 build/study/cache/{A..H}ridge/watershed/Bed.npy
python tools/terrain/terrain_profiles.py --step 8 --label Skarv --quadrants build/terrain/skarv/watershed/Bed.npy
python tools/terrain/terrain_profiles.py --source path/to/tiles
```

Use a shell with brace expansion for the first example or pass space-separated file paths in order. The input survey must cover whole 4.096 km windows. The step is the vertex spacing in metres. The quadrants option requires one 8.192 km square. Rows 00, 01, 10 and 11 follow array row then column, starting at the first survey node.

## Reference data

The [Copernicus Digital Elevation Model GLO-30 Public](https://registry.opendata.aws/copernicus-dem/) was accessed on 29 December 2026. These 2021 release surface heights can include ice, vegetation and buildings. The eight independent high Alpine samples were chosen as morphological comparisons. No locations were inferred from photographs. They are a deliberately mountainous subset, unsuitable as universal targets for other regions. No elevation tile is part of a game package, a build dependency or an input to the generated terrain.

To repeat the comparison, see the [terms linked by the source](https://documentation.dataspace.copernicus.eu/APIs/SentinelHub/Data/DEM/resources/license/License-COPDEM-30.pdf). Save these [AWS tiles](https://copernicus-dem-30m.s3.amazonaws.com/readme.html) in one directory. For each tile ID replace TILE in both places in the path below. Use TILE.tif as the local filename.

```
https://copernicus-dem-30m.s3.amazonaws.com/Copernicus_DSM_COG_10_TILE_00_DEM/Copernicus_DSM_COG_10_TILE_00_DEM.tif
```

| Tile ID | Local file |
| --- | --- |
| N45_00_E006 | N45_00_E006.tif |
| N45_00_E007 | N45_00_E007.tif |
| N46_00_E007 | N46_00_E007.tif |
| N46_00_E008 | N46_00_E008.tif |

The script contains exact WGS84 window centres and pins tile SHA-256 checksums. Reproduce with GDAL 3.10.3, NumPy 2.2.4 and SciPy 1.15.3. Choose an independent workspace for source tiles.

## Interpreting each row

- GDAL area-averages the source to 128 × 128 cells in UTM 32N. Synthetic survey vertices become cell means by trapezoidal integration and averaging. Both grids use 32 m cells. Each landscape has the same weight in the reported median.
- Relief is the difference between 95th and 5th percentile elevations. Slope uses centred height differences and omits the outermost cells. The steep fraction counts slopes above 45 degrees.
- The turn column is the median angle between surface normals 128 m apart along either grid axis, with both slopes above 25 degrees. A lower value indicates more consistent face orientation at this scale. An absent qualifying pair gives NaN.
- Crest height and hollow depth are the 95th percentiles of the positive and negative signed residuals against a Gaussian-smoothed reference surface with a 256 m standard deviation, omitting a 512 m margin. These are local shape measures. They do not give the depth of a lake or the prominence of a named summit.
- A difference in slope can reflect the proportion of flat ground as well as the mountain shape. Compare views and individual cases alongside aggregate results. No 8 m fracture detail can be validated from a 30 m surface model.

## Source notice

Reference statistics were produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved.

The organisations in charge of the Copernicus programme by law or by delegation do not incur any liability for any use of the Copernicus WorldDEM-30.
