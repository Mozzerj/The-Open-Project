# Content standard

One editable source layout, one public builder and one runtime catalogue for official content and mods.
The game team works as package authors. A new cartridge, tree, vehicle or mission using existing
capabilities belongs in a package. Add engine code only to implement a genuinely new capability,
then expose it through the same public fields and tools.

## Where to work

In the source checkout, `assets/` is both the core package and the home of the collection.
Each child package starts again at its own `source.json`. Any author can work in an independent
folder, including a copy outside the checkout. No ID, folder name or publisher unlocks special fields.

| Authoring location | Owns |
|---|---|
| `assets/source.json` | Core ID, version, Creator shortcuts and supporting files |
| `assets/collection.json` | Selected packages, templates, release overrides and benchmark mission IDs |
| `assets/Packages/` | Versioned members and shared providers listed below |
| `assets/maps/bothnia/`, `assets/maps/skarv/`, `assets/maps/fjell/` | Meridia, Skarv and Fjell terrain recipes, worlds and local content |
| `assets/maps/sandbox/` | A flat world and exercises, without a terrain bake |
| `assets/studies/` | Body and head comparison packages |
| `assets/templates/` | Outpost, NightSignals and Simulation, examples built with the public tools |
| `assets/local/<your_package>/` | Suggested working location for an independent package. Unlisted work stays outside the release. |

The installed game reads `assets/package.json`, `assets/Packages/<folder>/package.json`
and enabled `Mods` and `Missions` exports. The same C++ catalogue resolves them. Keep local
installs in the last two folders because builds replace managed packages. Never overwrite
someone else's source to change their content. Use a new package ID, declare the dependency
and inherit the definition. A duplicate of a bundled child package is ignored. Other ID
collisions can fail loading. Do not rely on load order.

## One folder per definition

Put each editable record at `<category>/<name>/definition.json` directly below its package
root. The local `id` inside the file is authoritative. Use lower-case letters, digits and
underscores. Keep it stable when renaming folders, changing art or translating a label.
Use a full `package.local_id` in references and declare direct dependencies in `requires`.
Keep version strings exact. Use scalar fields in the units declared by the existing contract.
A new item can use a compatible `preset` and specify only what differs.

| Category | What belongs there | Example in core |
|---|---|---|
| `ammunition` | Cartridge mass, speed, projectile behaviour, optional tracer emitter | `ball`, `tracer` |
| `weapons`, `magazines`, `equipment`, `loadouts` | Weapon fit and links, capacity and calibre, wearable or carried items, feed patterns and initial kit | `rifle`, `mag`, `ammobox`, `kit` |
| `characters`, `skeletons`, `animations`, `medical` | Body, rig bindings, clips and care profiles | `human`, `human_rig`, `walk`, `trauma` |
| `vehicles`, `assemblies`, `objects`, `structures` | Motion, typed part links, seats, doors, damage, collision and spatial layout | `h45`, `helicopter`, `door0`, `targets` |
| `worlds`, `missions`, `rosters`, `factions` | Layout and placements, rules and scripts, participants and affiliations | `grid_world`, `grid`, `team`, `friendly` |
| `navigation`, `decisions`, `perception`, `senses` | Movement policy, AI choices, sensor sets and channels | `foot_navigation`, `infantry_decisions`, `human_senses`, `eyes` |
| `environments`, `volume_profiles`, `surfaces`, `habitats`, `vegetation`, `tree_species` | Weather, cloud, ground and planting rules | `winter`, `layered_weather`, `surfaces`, `spruce_tree` |
| `emitters`, `effects`, `impact_materials`, other effect profiles | Visual and physical response definitions | `trace_light`, `impacts`, `impact_snow` |
| `audio`, `interfaces`, `controls` | Sound, colours and bindable actions | `levels`, `palette`, `controls` |
| `models`, `resources` | Reusable art with levels of detail, named file and directory references | `rescue_airframe`, `convoy_script` |

The full import naming table is `tools/categories.json`. A flat import without enough
information to identify an inherited type uses `definitions/`. Moving its folder to the
right category keeps its identity. No new runtime type is implied by a folder.

## Try a cartridge

Create `assets/local/field/source.json` with the following metadata.

```json
{
  "id": "field",
  "version": "1",
  "requires": {"core": "1"}
}
```

Create `assets/local/field/ammunition/practice/definition.json`.

```json
{
  "id": "practice",
  "preset": "core.ball",
  "name": "Practice",
  "visible": false
}
```

That gives the cartridge the name `field.practice` and inherits the physical settings in
`assets/Packages/ammunition/ammunition/ball/definition.json`. The `core.tracer` sibling demonstrates an emitter.
A cartridge alone adds no Play entry. Select it in a loadout's `feed.default` and reference
that loadout from a mission. Magazines and boxes own capacity. Remaining rounds, damage
and location are runtime state. A package author should never need to edit inventory code
to add a variant.

Keep private files beside their owner, for example `weapons/example/body.glb`, with a
model definition whose `source` is that package-relative path. Use qualified model IDs in
supported fields. Shared meshes, textures, effects and scripts have one owner and multiple
references. The H-45 uses `core.rescue_airframe` and `vehicles/rescue.glb`. Cartridge flight
currently uses the ammunition fields and tracer emitter. A loose mesh beside a cartridge
does not create a new rendering capability. Keep artwork optional. Include attribution,
source, rights evidence and changes for every imported asset.

## Maps and missions

1. Copy one map source and give it a new package ID. Update self-references and the survey
   resource filename. Keep existing references to other packages and declare dependencies.
2. For a surveyed map use `design.json`, `ground.json` and the appropriate shore image
   or geology recipe. Optional erosion, strata, routes, painted layers and habitat rules
   stay beside the design. A simple flat map can use a world definition alone.
3. The World editor opens the source folder. Save exported changes there. The compiler
   caches the watershed separately and republishes declared resources on cache hits.
4. A world selects its survey, surfaces and placements. A mission selects a world, roster,
   environment, loadout, rules and optional script resources. Keep the published world
   immutable. Save campaign changes separately. Menu missions must be local with no
   network slots or saves. Only eligible playable missions belong in Play.
5. Use the same creation tools for official packages. Add a complete package to the
   explicit collection only if it is meant to ship. Keep personal test work unlisted.

## Reusable game modes

Use a normal mission as the rules preset. Give it a `mode_name` and an optional
`mode_description`. Give its world a `map_name`. Creator exposes these text fields
on mission and world presets. In split source, edit them in the corresponding
`definition.json`. Maps contain the geometry and placements. Missions select
the world, actors, rules, environment and scripts. Keep the common rules on the
parent and override only the parts tied to the next map. Set `preset_only` to
true on a parent that should never launch on its own.

For example, put this in `missions/late_shift/definition.json` inside a package
that declares `"requires": {"sandbox": "1"}` in `source.json`.

```json
{
  "id": "late_shift",
  "preset": "sandbox.freight",
  "name": "Late shift",
  "hour": 17
}
```

It joins **Mage Marines → Freight Yard** beside the original mission. The
existing `sandbox.freight` inherits `sandbox.deathmatch` and supplies another
world. For a different layout check the spawn points, patrols, collision
and navigation before sharing it. For helicopter rescue compare
`bothnia.training` with `bothnia.flight`, including the crew, pads and sites.
A placement on one map has no implied counterpart on another.

Play groups matching labels exactly. Use the same mode and map names to
publish another mission under an existing choice. Missing mode names go
under **Other** and an unnamed map uses its qualified world ID. Labels group
the rows only. Launch, scripts and saves use the qualified mission ID.
Background missions and unplayable presets stay out of Play. The details
come from resolved mission settings and the declared dependency graph.
A medical profile and a weather profile can both come from one package.

## Split a collection into packages

Group data that changes together. Ordinary standalone packages keep their own public IDs.
Use members when a collection needs to preserve public IDs across a split. For example,
a parent named `expedition` lists `"members":{"alpine":"1"}`. The child named `alpine`
at version `1` declares `"requires":{"expedition":"1"}`. Its local `winter` record
is now `expedition.winter`. Place the child in `Packages/alpine/` under the parent for
Creator folder imports. Every public record has one supplier. To replace a record,
derive a new ID and select that ID in the mission. Keep the original file intact.

| Area | Member folders under `assets/Packages/` |
|---|---|
| Environment, terrain and vegetation | climate, landscape, materials |
| Effects and audio | particles, sound |
| Characters and possessions | people, equipment, inventory |
| Weapons and ammunition | arms, ammunition |
| AI and medical | awareness, behaviour, care |
| Vehicles with damage, service and recovery settings | motorpool, aviation |
| Controls, UI, factions, structures and mission presets | interface, sides, structures, scenarios |

Shared ground, medicine and tactics presets retain their independent IDs. Core owns
shared resources, models and the Creator shortcuts. The mission lock includes the
suppliers of effective links, their preset ancestry and declared dependencies.
Changing a selected package changes its identity even if only one record is used.
A mod using `core.ball` still declares `core`. The resolver adds ammunition.
Use the full folder picker when editing a split collection in Creator.

## Replace simulation calculations

Use the [Simulation template](../assets/templates/Simulation) as a local mod. In a
release copy Templates/Simulation to Mods/Simulation and refresh Content. The
observation study changes one AI's decisions. The pedal study gives the utility
vehicle a progressive throttle. Other missions keep their normal behaviour.

1. Create a resource with a relative path to a .js function expression or a
   portable .wasm module. Keep the editable source alongside the resource.
2. Add a record of kind `simulation_provider` with `api` set to 1, `contract`
   set to a stage below and `program` set to the resource ID.
3. Choose a mission preset in Creator and enter the provider ID in its simulation
   field. Empty fields inherit. Use `native` to restore the built-in calculation.
   Declare every external package used by the mission.
4. For individual exceptions edit the definition file. For example,
   `"simulation.decision.actor.2":"native"` uses the authored actor ID.
   For vehicles the placement wins over the type, which wins over the
   mission default. Use `simulation.drive.type.core.utility` or
   `simulation.drive.vehicle.primary` for the single vehicle slot. For fleets
   the suffix is the name from `vehicle.<name>.definition`.

A replacement owns the indicated calculation. The engine retains world access,
validations and execution. Select several stages together to change a system.
The current API does not expose an arbitrary world object, replacement physics
backend, fixed-wing solver or a native plug-in loader.

### API 1

A JavaScript file contains one synchronous function expression taking a
Float64Array and row count. Modify the supplied array in place and return
nothing. No imports, mission object or promises. A Wasm module exports
`memory` and `update(i32)` with no return. The argument is the row count.
Reserve memory from byte zero for up to 1,024 rows of eight little-endian doubles.
Keep your stack and constants clear of that area. No imported functions or WASI.
Leave at least 64 KiB for the buffer. Supply a regular portable module. The engine
does not accept precompiled machine code. No player tools are required.

For sampled contracts write one result to cell 7 of each row. Cell 0 is the
input, sampled at 257 evenly spaced points from 0 to 1. Other cells are reserved.
The game interpolates adjacent values and clamps inputs at the endpoints.
Use these for smooth response curves. The evaluator is discarded after loading.
In this example half pedal produces one quarter throttle.

```js
(data, count) => {
    for (let i = 0; i < count * 8; i += 8)
        data[i + 7] = data[i] * data[i];
}
```

| Contract | Cell 0 | Cell 7 | Override scope |
|---|---|---|---|
| sight, hearing | Signal after physical checks | Evidence strength 0–1 | Mission, actor |
| travel | Ground drag | Added traversal cost 0–8 | Mission |
| snow | Temperature relative to freezing, −10 to +10 °C | Snow fraction 0–1 | Mission |
| bleeding | Positive loss rate | Loss per second 0–4 | Mission |
| exertion | Activity | Effective activity 0–1 | Mission |
| recoil | Aim fraction | Base kick 0–0.1 radians | Mission |
| drag | Relative speed × drag coefficient × 0.01 | Velocity fraction removed 0–1 | Mission |
| drive | Positive pedal | Throttle 0–1 | Mission, type, placement |
| lift | Collective | Rotor lift factor 0–2, replacing collective, translation and axial response | Mission, type, placement |
| damage | Positive component loss after resistance or unzoned load | Applied loss 0–4 | Mission, type, placement |
| repair | Completed service fraction | Work rate multiplier 0–4 | Mission, type, placement |
| winch | Tension divided by rated pull | Reel rate multiplier 0–2 | Mission, type, placement |
| fuel | Ground engine demand or rotor power fraction | Interpolation factor from idle to full use 0–4 | Mission, type, placement |

Two live contracts use the same row layout. Write every requested output.
Validation runs a probe before play. A bad result stops the affected run and
reports an error. Remove the faulty change and reload a compatible checkpoint.

- `decision` works at mission and actor scope. Inputs in cells 0–5 are actor ID,
  tick, known contact count, strongest belief, stress and loaded flag. Cell 6 is
  one persistent number per actor, initially zero, bounded to ±1 billion. Cell 7
  selects duty (0), observe (1), investigate (2), protect (3), reload (4) or
  engage (5). Return duty for the all-zero probe. The engine retains contact
  ranking, order precedence, safety, permissions, movement and valid-action checks.
  Explicit mission requests take precedence. Only due AI need decisions.
- `trajectory` controls the mission's projectile velocity integration. Input
  cells 0–2 contain velocity in m/s, 3–5 the effective wind and 6 the drag
  coefficient. Write updated velocity to cells 0–2 for one 0.01 s tick and
  mark cell 7 with 1. Include gravity if desired. Maximum speed is 10,000 m/s.
  The engine integrates the mean velocity and traces contacts. Selecting both
  a custom drag curve and a custom trajectory is invalid.

Use only explicit state. JS globals and Wasm memory are scratch and are recreated
on load. Neither is checkpointed. Provider bytes and sampled results contribute
to save and network compatibility. Keep algorithms deterministic. The source
limit is 64 KiB per provider and 1 MiB per mission, with at most 64 providers.
JS has a 4 MiB heap limit per runtime and a 10 ms interrupt watchdog per batch.
Wasm has a 1 MiB linear memory limit and a fuel budget. These guardrails do
not guarantee frame rate or bound all native compilation and host memory.

## Select systems for a mission

Use **Creator → mission preset** or edit the mission definition. A blank field inherits
its preset. Select a listed option or enter a qualified record ID. The browser shows
the resulting settings and packages. Use the Content page for rejected manifests and
missing dependencies. Install trusted dependencies manually and refresh. No downloader
runs during discovery.

For a complete example save this as `Mods/fieldtest.json`. It uses the existing
Arena match with a modified medical profile. Other matches retain their own settings.

```json
{
  "id": "fieldtest",
  "version": "1",
  "requires": {"sandbox": "1", "medicine": "^1"},
  "definitions": {
    "care": {"preset": "medicine.trauma", "blood_loss_scale": 0.5},
    "match": {
      "preset": "sandbox.deathmatch",
      "name": "Arena medical trial",
      "provider.medical": "fieldtest.care",
      "provider.weather": "disabled",
      "provider.deformation": "disabled"
    }
  }
}
```

| Mission field after `provider.` | Accepted selection |
|---|---|
| `weather` | Environment ID or `disabled` for fixed conditions |
| `volumetrics` | Volume profile ID or `disabled`. An explicit selection overrides the weather link |
| `surfaces`, `medical` | Surfaces or medical ID. Defaults come from the world and character |
| `deformation` | `disabled` by default. Use `physical` only on terrain with a soil contact area |
| `perception`, `decisions`, `navigation` | Corresponding AI record or `disabled`. Decisions and navigation require perception. Rescue requires navigation |
| `vehicle_damage` | Per vehicle by default. Override with `threshold`, `components` or `disabled` |
| `towing` | `enabled` permits existing hardware. `disabled` removes hitch, drawbar and recovery points |
| `effects`, `audio`, `interface`, `character`, `roster` | ID of a record of the corresponding kind |
| `loadout` | Equipment profile ID or `disabled` for an empty starting inventory |
| `script`, `module.<name>` | Script resource ID for the existing mission sandbox. The main script also accepts `disabled` where mission rules permit |

Declare one direct dependency per external owner referenced by your own fields.
Creator adds a wildcard for an unknown external provider. Pin tested versions before
publishing. Each dependency table maps package IDs to version strings.

- `requires` adds the named package and its dependencies.
- `optional` adds a package if installed and enabled. Its version must then match.
  An unconditional link to a missing optional record still fails.
- `recommends` supplies advisory information only.
- `conflicts` rejects a matching pair in the same activation. Separate missions can use different packages.

An exact string such as `1` matches literally. `*` accepts any installed version.
Numeric constraints accept up to three components, with missing components treated as
zero. `>=1.2` sets a minimum. `^1.2` also stays within major version 1.
For a zero major, `^0.2` stays within minor 2 and `^0.0.3` pins that patch.
Install one version per ID. Keep missions with different package requirements in
separate packages. The lock covers the owning package and its dependencies.

These selections replace data and sandboxed logic within existing engine contracts.
Required profiles cannot be disabled. A new native solver needs an engine change.
The host controls the session. Use a fresh campaign after changing the package graph
and keep the previous install with its original saves.

## Build, test and share

Use Python 3.10 or newer for authoring. The terrain tools additionally use NumPy, SciPy and
Pillow. The Windows game build prepares terrain dependencies locally. Players need none of
these tools to play. These PowerShell examples start in a checkout and use fresh outputs.

```powershell
python tools/build_package.py assets/local/field build/Game/Mods/field
python tools/build_package.py assets/maps/skarv build/review/skarv --cache build/terrain/skarv
python tools/build_package.py --collection assets build/review/assets --cache build/terrain
python tools/build_package.py --check assets
```

Use `Build.bat` for the whole game. The last two package commands build the selected runtime
asset tree and check the core compatibility export respectively. The checkout includes development fixtures in the scenarios member. The collection profile marks those missions as presets,
removes the diagnostic script and selects the baked survey. Profile changes apply to
the staged copy. In a collection, `packages` names the source folders to mount and
`templates` names editable examples for distribution. A `patch` entry targets an existing
root definition by local ID. Use `overrides` keyed by collection folder name to apply the same changes to a child package. A field value replaces that field. A null field removes it
and a null entry omits the entire definition. The Windows distributor uses `retire_files`
only to clean up matching unmodified legacy files. Additional packages and templates
pass through the same builder.

In a portable install the same compiler is under `tools/`. To turn a flat Creator export
into editable folders, put its `package.json` and referenced resources together, then run

```powershell
python tools/build_package.py --split Templates/Outpost Work/Outpost
python tools/build_package.py Work/Outpost Missions/Outpost
```

Use a fresh output. Enable **Content → With mods** and choose the mission in Play.
Keep source, output and cache separate. Use a unique ID and update self-references before
installing a copy of an already active package. The splitter imports runtime records and
declared files. A compiled map cannot recover its sculpting and erosion history.

## Checks and compatibility

- `source.json` selects folder authoring. The checked-in `package.json` beside it is a
  compatibility export for existing readers. Edit the source files. The builder preserves
  exact export bytes when the typed data matches, and uses source changes on the next build.
  For a deliberate change, review the diff and run `python tools/build_package.py --refresh SOURCE`
  followed by `--check SOURCE`. Commit the updated export with its sources. A package with
  only `package.json` remains a valid flat package.
- The builder stages declared resource paths, model sources, LOD and shadow files and
  local glTF buffers and images. List additional files such as licences in the optional
  `include` array in `source.json`. Use package-relative paths with forward slashes.
  Keep private work outside declared directory resources. Do not put native code in content.
- The public builder checks the file layout. The runtime catalogue checks links, kinds,
  dependencies, fields and capability rules. Test a fresh client and headless load, plus
  a renamed mod copy. Compare deployed manifests, binary resources and campaign keys
  with the last release before claiming compatibility. Test cached terrain and clean builds.
- M08.4 campaigns lock the mission package and its transitive requirements.
  Keep dependencies accurate. A change anywhere in a required manifest can
  block restore. Back up matching builds, packages and `Saves` together.
  Start fresh for M08.3 and earlier. LAN matching still uses the whole catalogue.
