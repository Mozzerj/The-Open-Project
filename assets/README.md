# Terrain colour maps

Eight existing Poly Haven colour textures under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
Source WebP copies from [The Lost Storm's asset manifest](https://github.com/marginsystems/the-lost-storm/blob/344d1d54b6f72f489133e92c0fb0547597df1bb8/ASSETS.md)
at public/textures/half. Only the maps listed below are included.
terrain.rgb contains these maps resized to 128 × 128, concatenated in
layer order, unsigned RGB8, with no header. OpenGL builds the mip levels.

| Layer | Source | Poly Haven | Artist |
|---|---|---|---|
| 0 | plaster | [Worn Plaster Wall](https://polyhaven.com/a/worn_plaster_wall) | Dimitrios Savva |
| 1 | grit | [Gravel Stones](https://polyhaven.com/a/gravel_stones) | Amal Kumar |
| 2 | pebbles | [Dry River Pebbles](https://polyhaven.com/a/dry_river_pebbles) | Amal Kumar |
| 3 | meadow | [Withered Grass](https://polyhaven.com/a/withered_grass) | Charlotte Baglioni |
| 4 | dirt | [Brown Mud Rocks 01](https://polyhaven.com/a/brown_mud_rocks_01) | Rob Tuytel |
| 5 | mud | [Brown Mud 03](https://polyhaven.com/a/brown_mud_03) | Rob Tuytel |
| 6 | silt | [Aerial Beach 01](https://polyhaven.com/a/aerial_beach_01) | Rob Tuytel |
| 7 | wet_rock | [Seaside Rock](https://polyhaven.com/a/seaside_rock) | Dimitrios Savva |

## Winter trees

The bark and twig maps use [Poly Haven CC0 assets](https://polyhaven.com/license)
from [Fir Tree 01](https://polyhaven.com/a/fir_tree_01) and
[Pine Tree 01](https://polyhaven.com/a/pine_tree_01), photographed by Rob
Tuytel and modelled by Rico Cilliers. Only the texture inputs were used.
No third-party tree geometry is included. The fir needles stand in for
Norway spruce. The bare birch uses a lighter treatment of the shared bark.

The inputs are the 1K diffuse, OpenGL normal, roughness and twig alpha
maps. The branch cutouts combine cropped, rotated and tinted sprays
along a central stem. The four crown atlases contain four orthographic
views each, baked from our close meshes at 45-degree intervals.
They correspond to spruce, pine, birch and dead trunk in that order.

Each file in trees/ stores nine consecutive square levels from 256 to 1
texel per side, unsigned RGBA8 without a header. The .rgba files hold
colour and coverage. The .nrsm files pack normal X and Y, roughness and
snow mask. Lower levels use opacity-weighted colour and adjust the
alpha threshold coverage for cutouts. Both renderers load these levels
directly. Keep the whole folder when copying the project.
