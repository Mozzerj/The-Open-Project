# Shared content source migration · 30 December 2026

[Standard](../CONTENT_STANDARD.md) · [Source index](../FILES.md) · [Baseline review](../architecture/REVIEW_2026_12_30.md)

**Historical baseline.** These measurements precede the [mode browser and M08.4](play-modes.md). The current build uses new campaign slots.

## Scope

The old tree kept 162 core records in one file, six shipping packages under documentation
and two templates under tools. Those nine packages now have 290 editable records under
[assets](../../assets). The [collection](../../assets/collection.json) explicitly selects
the six additional packages and two templates. The former release settings are data in that
profile. Both appearance studies remain selected so the launch roster and locks stay stable.

We compared three approaches. One manifest alone made unrelated changes difficult to review.
Scanning hundreds of files at launch would add player I/O and change deployment. The
[public assembler](../../tools/build_package.py) groups work by definition offline and
keeps existing runtime manifests and resource paths. A checked-in export can drift. The
[regression suite](../../tests/test_build_package.py) checks each one against its sources.

## Compatibility against 80f6e20

| Check | Result |
|---|---|
| Source imports | All nine exports retained their exact bytes. Per-package counts were 162 core, 29 Bothnia, 4 Fjell, 53 Sandbox, 13 Skarv, 5 body, 11 head, 6 Outpost and 7 NightSignals. |
| Full collection | Clean old and new builds matched all 38 non-Markdown runtime files, 277,540,443 bytes. Compared relative names, lengths and SHA-256. Guide text changed. An empty diagnostic directory was omitted. Benchmark folder digests also include documentation, so their overall hash can change. |
| Terrain | Bothnia 51,635,239 bytes, Fjell 176,976,090 bytes and Skarv 30,976,327 bytes matched exactly. No landform, material or vegetation tuning in this migration. |
| Stock and mod | The C++ loader found 276 runtime records, 12 playable missions and two menu backgrounds. Dedicated loading found the same missions and zero backgrounds. Moving Skarv from bundled packages to a renamed Mods directory retained the catalogue counts, mission list and two tested lock strings. |
| Saves | The old staged collection wrote synthetic tick-100 records using the real campaign store and mission locks. The new and renamed-mod collections reopened them for Meridia Free Roam and Skarv. This tests the compatibility gate. Complete gameplay saves, live LAN and older package versions were outside that probe. |
| Cached maps | [Survey tests](../../tools/terrain/test_geology.py) stage a nested mission script on a fresh build and a cache hit. Habitat label changes invalidate material validation while preserving the watershed. |
| Creator and models | Both Node suites passed, including 154 presets, split and flat imports and failed-preview retention. Native Linux content and model checks passed. Tests cover sibling glTF buffers and images and reject missing files, bad paths, duplicates and conflicting destinations. |

The difference between 290 authored and 276 runtime records is 13 template definitions and
one development script omitted by the collection profile. The two development missions remain
usable as presets. They do not produce Play entries.

## Cost and limits

Five alternating warm-cache pairs after one warm-up pair measured offline asset staging in
this shared Linux environment. Each run used a fresh output with the same cached surveys.
Median wall time was 4.083 s before and 2.495 s after. Old runs ranged from 2.956 to
5.334 s and new runs from 2.062 to 2.828 s. Dependency preparation is shared across the
three terrains in one build. Host contention and filesystem caches were uncontrolled.
These timings exclude C++ compilation, navigation, packaging and rendering. They say
nothing about minimum-spec FPS. Gameplay reads the same flat files.

Run the following from the checkout. For a full comparison, stage each revision in isolation,
compare non-document assets and then open the new build with copies of the matching saves.
Never run an older game against the only copy of a live profile.

```powershell
python -m unittest discover -s tests -p "test_*.py"
python -m unittest discover -s tools/terrain -p "test_*.py"
node tests/creator.cjs
node tests/world_editor.cjs
python tools/build_package.py --collection assets build/review/assets --cache build/terrain
```

A Linux harness compiled the new navigation preflight body from
[server.cpp](../../src/range/server.cpp) against the real loaders and Recast, without
the network layer. It validated 12 missions and two backgrounds and prepared navigation
for four missions. In an isolated copy, enabling campaign slots on the menu preset
correctly stopped packaging at the inherited Winter Convoy background.

The two Python suites passed 13 and 74 tests. The portable archive test uses executable
stand-ins. Windows compilation, the actual native archive launch, GPU drawing, live
multiplayer and the minimum hardware workload remain open.

## Release precautions

[The previous Skarv update](skarv-vegetation.md) changed one manifest and blocked
an older synthetic restore, including on a different development mission. This migration
preserves the immediately preceding manifests. It does not recover incompatible saves.
Keep old versions together with saved data. Do not remove a study, change a manifest,
or rename a runtime ID and assume campaigns remain compatible.
