# Northern infantry

Build the current game and choose **Sandbox - Northern infantry**. F2 lets you
inspect the standing example. It shows the starting issue. Open inventory
to change your own kit. Drag either balaclava from the pack onto Mask,
remove the goggles to check eye fit, then remove the helmet and mask to
check hair restoration. Try dropping and retrieving the boots.
Koivu also uses the northern profile. The original Sandbox and the old
head and body studies still work independently.

## Using the public records

See [core.north_person](../../characters/north_person/definition.json),
[core.north_kit](../../loadouts/north_kit/definition.json) and
[core.north_model](../../models/north_model/definition.json). The Sandbox package
inherits them. A new package can do the same with a dependency on core 1.

- On a mission, set look.player or look.<persistent roster ID> to three
  space-separated material names in face, hair, beard order. For example
  `lauri parted moustache`. Use none for the beard. Use shorn for a
  shaved scalp on this mesh. The appearance field supplies defaults.
- On a character, style.<material> identifies face, hair or beard.
  region.<material> declares a coverage group. covered.<substitute>
  references the surface replaced while its region is covered. In this
  rig the eye insert preserves the selected face through a mask.
- Mark wearable material partitions in the character GLB with
  wear.<material> set to optional. A separate garment GLB only needs
  the chosen material, a compatible skin and the joints it uses.
  Rest transforms and inverse binds must match. Use a single weighted
  joint for a rigid worn shell. Keep the original material names in LODs.
- The loadout declares wearer_slots. Jacket, trousers, gloves, boots and
  facewear are independent inventory positions. Supply or issue the item
  in the usual way. Dropping it preserves its identity and contents.
  A visual has no authority over protection, collision or storage.
- The item selects worn_model, worn_section, fit and optional space-separated
  covers. A helmet can set under_hair. The optional preview_rgb integer
  supplies a flat tint for loose geometry and icons. An existing rigid
  model field takes priority there. Items can omit their visual fields.
  There can be up to 32 named coverage groups per fitted body.

An independent replacement jacket could use these definitions inside
a package called patrol with a dependency on core. The author supplies
jacket.glb with a material named shell. Assign patrol.issue to the
mission loadout and core.north_person to its character.

```json
{
  "art": {"kind": "model", "source": "jacket.glb"},
  "coat": {
    "preset": "core.north_uniform",
    "name": "Patrol jacket",
    "worn_model": "patrol.art",
    "worn_section": "shell",
    "covers": "basetop"
  },
  "issue": {"preset": "core.north_kit", "item.uniform": "patrol.coat"}
}
```

## Asset provenance

The near and distant northern GLBs reuse the project's C04 fitted body,
existing woodland equipment and textile atlas, and the approved C05
[MakeHuman inputs and licence record](../../studies/head_study/README.md).
The separated scalp boundaries, moustache, fitted eye inserts, garment
cuts, equipment placement, recoloured pattern and insignia are project
edits. Meshoptimizer was used for the distant model. No new third-party
art inputs or runtime dependencies were added.
