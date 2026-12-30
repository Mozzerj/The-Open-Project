# C05 faces and fitted headwear

The base game includes both previews. Choose **Play → Sandbox - Faces and
headwear** and use **F2** to move along the row. **Sandbox - Unmasked head**
shows the first subject alone. Both leave playable characters unchanged.

The build installs `head_study` version 2 with its dependency `sandbox`
version 1. To customise a copy, use a new package ID in `Mods`, update
the `head_study.*` references and enable **Content → With mods**.
See the source repository's [content organisation guide](../../../docs/CONTENT_STANDARD.md).

## Choosing a look

The six character records below appear in increasing world X order. Point
a world prop's character field at one of them, or inherit the subject and
set head_style in your own package with a dependency on head_study version 2.

| Character | head_style | Appearance |
| --- | --- | --- |
| head_study.subject | face | Original close crop |
| head_study.sweep | sweep | Broad jaw, swept brown hair |
| head_study.curl | curl | Short textured top, faded sides |
| head_study.shaved | shaved | Shaved scalp and beard shadow |
| head_study.carbon | carbon | Charcoal, higher nose coverage |
| head_study.olive | olive | Olive, wider vertical opening |

Example definition inside your package

```json
"observer": {"preset": "head_study.subject", "head_style": "olive"}
```

## Editing

The public model compiler reads unmasked.glb. All variants share one
fitted body, UV0 convention, skeleton and standing clips. In Blender isolate
a single head material alongside body, hands and undersuit to inspect a look.
The full mesh contains overlapping alternatives. Keep joint names intact.
Map any new head material with wear.<material> set to head on the common
subject. Each character selects one material including eyes and hair or
cloth. These are fixed appearances. The masks have no equipment effects,
inventory items or separate equip action. Facial expression and gaze are fixed.

A dressed subject draws 11,152 triangles with exposed face or 10,842 with
mask, excluding weapons and load-bearing gear. Hidden alternatives still cost
asset storage and load time. Base colour is used in game. The embedded
roughness map is for authoring and studio highlights can differ.

## Sources and permissions

The fitted body, rig, standing clips and garment texture come from the
project's C04 body study at 887d6967. The following MakeHuman inputs
were explicitly released as CC0 in their source headers.

[HM08 source files](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/makehuman/data)
with SHA-256 of the unmodified inputs

- 3dobjs/base.obj — 8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c
- targets/macrodetails/caucasian-male-young.target — 70e228ba7164737dae664454394536fc5935fa48d333c1a97d77e2dc6eacc5f5
- targets/macrodetails/universal-male-young-maxmuscle-averageweight.target — c171ff9cc95e96273beb3e3b1969a01988c2d4982ebc6fe04bf81cf72ee3b295

The geometry uses the two target weights 1 and 0.42. Extracted the head
and neck, shaped the brow, eyelids and jaw, simplified with meshoptimizer,
fitted the collar and assigned the existing head and chest joints.
The eyes are separate geometry with original iris detail.

[MakeHuman skin and CC0 material declaration](https://github.com/vidya-hub/makehuman-core/tree/06e129ac920593f9f315e03d6d5b3f843504de7f/data/skins/young_caucasian_male)
from the mirrored system assets. The material young_caucasian_male.mhmat
names young_lightskinned_male_diffuse.png, SHA-256
862a26e335e958b70534cb5f0d7c47ef30ab148a56c42b3e9da969cf76f12963.
Only head and neck islands were retained and recoloured. No MakeHuman
application code ships with the study. CC0 applies to the identified inputs.

Version 2 reuses these same inputs. Additional faces reshape the cranium,
jaw, cheeks, mouth and nose and rebake colour and scalp details. The two
cloth shells, hems, seam and knit patterns are original project work.
Only the eye region of the underlying head is retained under each shell.
No external hair or mask assets or runtime dependencies were added.
