# Sandbox body comparison

The base game includes this preview. Choose **Play → Sandbox - Body comparison**.
The two figures share standing clips. The original is at x = −0.65 m and
the candidate at x = +0.65 m. Use **F2** to inspect the rear and sides.
The preview leaves the player unchanged.

The build installs `body_study` version 1 with its dependency `sandbox`
version 1. To customise a copy, use a new package ID in `Mods`, update
the `body_study.*` references and enable **Content → With mods**.
See the source repository's [content organisation guide](../../../docs/CONTENT_STANDARD.md).

## Source record

[MakeHuman source revision](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data)
under `makehuman/data/`. Each file header explicitly releases that asset
under [CC0](https://creativecommons.org/publicdomain/zero/1.0/) in September
2020. These are SHA-256 hashes of the checked source bytes.

| File | SHA-256 |
| --- | --- |
| `3dobjs/base.obj` | `8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c` |
| `targets/macrodetails/caucasian-male-young.target` | `70e228ba7164737dae664454394536fc5935fa48d333c1a97d77e2dc6eacc5f5` |
| `targets/macrodetails/universal-male-young-maxmuscle-averageweight.target` | `c171ff9cc95e96273beb3e3b1969a01988c2d4982ebc6fe04bf81cf72ee3b295` |

The shape uses the two target deltas at 1.0 and 0.42. Scale the body
reference to 1.77 m, allowing for footwear. The fitted garment derives
from the HM08 helper-tights topology. It is trimmed at the boots, reshaped
at shoulders, elbows, waist and cuffs, and weighted to the project rig.
The original project supplies the 53-joint skeleton, clips, atlas, boots,
belt, gloves and masked head from `assets/characters/woodland.glb` at
revision `a82f2f24`. Only the fitted shell uses MakeHuman geometry.
No MakeHuman program code, extra community assets or external textures
are bundled. The CC0 source licences apply to their respective inputs.

The GLB is editable in Blender. Keep the named materials and existing
skeleton when exporting replacements. Changing the reference's material
slots only affects the preview. Use the ordinary model compiler for both.
