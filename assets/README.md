# Package sources

Start with the [content standard](../docs/CONTENT_STANDARD.md). This directory is
the collection root. Gameplay definitions live in [member packages](Packages). Open [source.json](source.json) for its metadata and
[collection.json](collection.json) for release selection. Edit individual files such as
[ball ammunition](Packages/ammunition/ammunition/ball/definition.json), [the rifle](Packages/arms/weapons/rifle/definition.json)
or [the H-45](Packages/aviation/vehicles/h45/definition.json). [Maps](maps), [studies](studies) and
[templates](templates) are regular packages. The player and older tools read
the generated package.json compatibility export.
JSON has no comments. Keep explanations here and field examples in
[the package guide](../docs/PACKAGES.md).

The catalogue resolves paths from the package that owns each resource.
Maps provide survey heights for simulation. Trees and vehicles supply
presentation meshes. The terrain colour array supplies material layers.
Headless loads still need the survey when a world uses it. Preserve the
relative folders when copying a standalone package.

## Rescue airframe

The H-45 uses `core.rescue_airframe` in package.json. The editable
`vehicles/rescue.glb` is original placeholder art for The Open Project.
No geometry, materials, decals or animation were taken from the reviewed
EC 135 download. The GLB uses metres, Y up and forward along +Z.

To replace it, assign your model ID to the vehicle's `model` field.
Use `body` and `distant` for the two exterior meshes, `cabin` for the
near interior and `seat` for one seat relative to its eye anchor.
The vehicle supplies the four sliding panels, controls, live displays
and spinning blades. Leave their travel and the windows clear.

# Terrain colour maps

Eight existing Poly Haven colour textures under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
Source WebP copies from [The Lost Storm's asset manifest](https://github.com/marginsystems/the-lost-storm/blob/344d1d54b6f72f489133e92c0fb0547597df1bb8/ASSETS.md)
at public/textures/half. Only the maps listed below are included.
terrain.rgb contains these maps resized to 128 × 128, concatenated in
layer order, unsigned RGB8, with no header. The Vulkan renderer generates
the mip levels when it uploads the texture array.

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
alpha threshold coverage for cutouts. Vulkan loads these levels directly.
Keep the whole folder when copying the project.

GR06 adjusted only existing opacity samples in the 64² and 32² levels
of the birch and dead trunk with the public [crown coverage tool](../tools/crown_coverage.py).
The CC0 sources and credits above remain the same. For a replacement atlas,
run this on a copy before packaging, choosing a new output file.

```sh
python tools/crown_coverage.py source/crown2.rgba prepared/crown2.rgba
```

The tool estimates the filtered area above a 0.5 cutoff for each view.
It leaves dense views and already sufficient coverage alone. Check the
result from several distances before placing it alongside its original
detail map in your package's tree resource. It never overwrites its input.
Keep empty space around each sector to avoid neighbouring samples.
The last solid tree level uses the same image with a real trunk at its
foot. Keep the original proportions and the 8 m by 20.48 m card framing,
with the ground line 0.5 m above its lower edge.

## Rigid vehicles

The BTR-80 is original project geometry. The client loads
`assets/vehicles/btr80.mesh` on the first Finland draw. No Blender install
is needed to run or build the game. To edit the source, run from the root
with Blender 4.3.2 or a compatible version:

```sh
blender -b -t 1 -P tools/btr80.py
```

This creates editable named parts in build/btr80.blend and exports
build/btr80.gltf and its buffer. The parts overlap at their mount origins
by design. Isolate one at a time in Blender. To repack an edited export:

```sh
python tools/pack_gltf.py build/btr80.gltf assets/vehicles/btr80.mesh
```

The offline importer accepts a restricted rigid glTF 2.0 subset. Use
applied transforms, flat named nodes, indexed triangles, separate local
buffers, metres and Y up. Use material names like `32_606344` for the
engine material number and sRGB tint. The runtime reads little-endian
millimetre positions, RGB, material and 16-bit indices. It derives flat
normals and samples the existing photographic plaster and silt layers
in part space for paint wear and grime. Hinges, wheel transforms, access
rules, seating and collision live in the vehicle simulation. No imported
weapon logic, licensed vehicle mesh or generated image is required.

### Fjell local bedrock and scree

Both Poly Haven sources below were retrieved on 29 December 2026 under
[CC0 1.0](https://polyhaven.com/license). The source checksums identify
the versions used. The derivatives are in assets/maps/fjell.

- [Boulder 01](https://polyhaven.com/a/boulder_01) by Rico Cilliers.
  The 1K glTF and shared binary have MD5 values
  `26e2eef4a1f68c9557c65cd375b21d6c` and `27a19fa031d8b4c3a09261f19c444dc5`.
  Only positions and indices were used. Welded, rotated, normalised and
  simplified with meshoptimizer to 460 and 72 triangles in boulder.json.
- [Rock Face](https://polyhaven.com/a/rock_face) photographed by Greg Zaal
  and processed by Dario Barresi. The 1K diffuse JPEG has MD5
  `220c637db6056b45e7c0a17e6ed8514e`. Brightened and desaturated,
  resized to 256 pixels square for rock.jpg and baked to a 128 pixel
  square terrain layer. Fjell v5 packs sharpened luminance and two derived
  gradients into this layer. No other source maps are included.

### Fjell v8 close rock material

The five original 1K JPEGs under assets/maps/fjell are from
[Rock Face](https://polyhaven.com/a/rock_face), photographed by Greg Zaal
and processed by Dario Barresi. Retrieved 29 December 2026 under
[CC0 1.0](https://polyhaven.com/license). Each input was verified against
the publisher's file metadata. No attribution conditions. Build output
desaturates and adjusts the albedo, packs OpenGL XY normals and AO with
displacement and roughness into two BC3 layers, and includes filtered mips.
The v5 photo remains available for distant or unsupported views.

Skarv reuses byte-identical copies of the five CC0 files below and the
derived `rock.jpg` in its own source directory. Each map builds independently
through the same terrain compiler, with its own material settings.

| Source file | SHA-256 |
|---|---|
| rock_face_AO.jpg | `eea694f92d0cb0658a07915707d2f1d0d34231b534483901a107824824d54d03` |
| rock_face_Diffuse.jpg | `cce4b50517161264bdef196f5e247e328ca3739083cd6044ad3cc54d88cb82e2` |
| rock_face_Displacement.jpg | `83a23e8bcdaf6e3cc29c202d2d64eb82b687bc8ecd56f21b1bf4847647e61b35` |
| rock_face_Rough.jpg | `70ddfc5d7f292909d18ad56dbb1ff7c3a65809dc031854356c7a6978cb446219` |
| rock_face_nor_gl.jpg | `e2682e1286c8b6aca7e01ba7b8fe1726cb6606042b9ee70d097aa67470d410ef` |
