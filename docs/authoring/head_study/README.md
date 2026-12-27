# C05 unmasked head study

Extract the head_study folder into Mods, restart and select **Sandbox - Unmasked head**.
Use F2 to examine the standing sample. This optional package depends on
Sandbox 1, loads without the body study and leaves the playable character
and all collision and injury settings unchanged.

## Editing

The model record loads unmasked.glb through the standard model compiler.
Edit it in Blender and keep UV0, the joint names and material slots.
The character maps the face material to the head slot and selects it with
head_style. The eyes and face share that slot so they hide together.
The fitted garment uses the uniform slot. The standing clips move the head.
The expression and gaze are fixed. Hair, brows and stubble are textured.
No facial controls or additional engine code are required.

The close mesh contains 4,932 head and eye triangles and 11,152 total
including clothing. These counts exclude weapons and load-bearing gear.
The 1024 × 1536 colour atlas contains a cropped skin, eye detail and hair.
The GLB also carries a 128 × 192 roughness map for authoring. The current
game prop shader uses base colour and its own lighting, so highlights differ
from the Blender review.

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
