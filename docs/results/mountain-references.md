# Mountain terrain reference checks

Use this checklist for every mountain generation or presentation iteration. The photographs are private review material. Match the original filenames in the owner's saved files. D also appears as image(20261229-183807).webp. Both copies are identical.

| Case | Photograph | What to inspect |
| --- | --- | --- |
| A · Channelled summit | image(20261229-183144).webp | Follow the long dark ribs on both sides of the central white chute. |
| B · Pyramidal peak | image(20261229-183756).webp | Keep the sharp apex and the diagonal fins that descend into a shaded V-shaped valley. |
| C · Glacial basin | image(20261229-183801).webp | Preserve broad, smooth snow in the foreground and broken walls on both sides. |
| D · Ice shelf and headwall | image(20261229-185023).webp | Separate the broad shelf, its broken lip and the abrupt dark rock below. |
| E · Forested foothills | image(20261229-185035).webp | Trace the main chute through the treeline into the lower valley. |
| F · Spire and saddles | image(20261229-185038).webp | Separate the narrow summit from its smaller neighbours and the foreground ridge. |
| G · Broken crest | image(20261229-185042).webp | Preserve offset tops, a notch and snow ramps across the lower faces. |
| H · Glacier panorama | image(20261229-185049).webp | Keep multiple peaks legible above broad rolling snowfields, with roughness concentrated on exposed faces. |

## Repeatable comparison

1. Compare every case against the photograph and the previous result at each step. Record the tool version, public recipe, seed, camera, lighting and resolution so the view can be repeated. Use the shared public compiler for both official and mod examples. Keep photographs and traced guides outside the shipped tool.
2. Inspect bare geometry before materials. Check ridge connections, negative space, gullies and the balance between rough and smooth terrain. Then assess snow, exposed rock and lighting separately. Compare side views and distant views for silhouette loss or seams.
3. Keep a fixed seed for regression and include a fresh seed without retuning. Vary parameters through the same tool. A traced silhouette or screen-space snow mask cannot establish generalisation.
4. Report improved, unchanged, worse or untested for each applicable feature of each case. Include a short reason and the worst regression. If a reference is missing, identify the gap. Compare bake time, memory, queries and rendering cost for equivalent work where affected.

The initial single-view relief study fits A's outline by construction. [G10](g10.md) provides the first independent geometry baselines for all eight cases.

[G10.1](g101.md) repeats the cameras and adds a third seed and a same-guide control. Retain both recipe generations for regression checks.
