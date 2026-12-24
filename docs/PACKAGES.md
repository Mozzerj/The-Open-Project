# Portable player and content creator

## Play

Extract the entire ZIP to a writable folder on Windows x64 with a Vulkan driver.
Open TheOpenProject.exe. Choose Play, select a mission and press Enter or click.
Esc closes inventory first. Otherwise Esc offers to return to the menu.
The menu saves display, scope, mute, performance and content profile options
in profile.ini next to the player. The base game works offline. Its two missions are Koivu and Test range. Content remembers individually disabled manifest
paths in the profile. Re-enable dependencies before loading their dependants.
A standalone replacement can supply its own complete package in Mods when
assets/package.json is absent. Keep all of its referenced resources beside it.

## Create your first mod

1. Open Creator from the main menu. The offline page uses your browser.
2. Keep the helmet preset and set package ID to north. Name it Patrol helmet,
   set grams to 1250 and choose Export package.
3. Save north.json in Mods beside the player. Content opens this folder.
   Keep only one file per package ID. When updating a file replace the old copy.
4. Select Content, switch the base profile to With mods and use Reload packages
   after later edits. Go to Play and choose Patrol helmet. Check the head slot
   in inventory. The original Test range mission keeps the original helmet.
5. Switch back to Base game for an unmodified session. If a mod fails at
   startup the player identifies the error and falls back to the base profile.

The creator exports one edited preset per package with associated references
and a playable mission when supported. Reopen a creator export for further edits.
For larger packages combine definitions in a text editor. The creator reads
its built-in preset library from the same manifest when the player is packaged.
No SDK, Python, account or rebuild is needed to create variations.

## Package format

A package is a UTF-8 JSON file in Mods or a subfolder containing package.json
and local resources. Use a unique lower-case ID and literal UTF-8 names.
Manifest fields are shallow objects with single-line scalar values. Use
ordinary decimal numbers, quoted IDs and versions. Escape quotes and
backslashes. Maximum manifest size is 4 MiB. Version 1 examples use the
exact dependency version and one preset parent per definition.

```json
{
  "id": "north",
  "version": "1",
  "requires": {"core": "1"},
  "definitions": {
    "helmet": {"preset":"core.helmet","name":"Patrol helmet","grams":1250},
    "kit": {"preset":"core.kit","item.helmet":"north.helmet"},
    "patrol": {"preset":"core.grid","name":"Patrol","loadout":"north.kit"}
  }
}
```

Use assets/package.json as the reference. A mission selects a world, a kit,
an initial hour and a time rate in game hours per real second. Worlds choose
an existing layout, resources, seed, vegetation and a compatible vehicle.
Box parts add visible solid geometry in metres with centre x, y, z, half
extents hx, hy, hz and a decimal RGB colour. Test your spawn clearance.

Equipment mass is in grams and volume in tenths of a litre. One tick is
10 milliseconds. A role selects behaviour. Multiple definitions with that
role can coexist and each physical item keeps its definition when moved.
Use the variant_kit preset on the test zone to compare the 980 g Light
helmet in the supply case with the heavier issued helmet. Each instance
retains its identity through a transfer.

- `item.helmet` selects a default. `actor.1.helmet` overrides it for the guard.
- `stock.000` set to `mag well 017` puts a magazine into the rifle at entry 017.
  Destinations can also be player or crate. Use unique zero-padded keys.
- `issue.0.00` set to `rifle primary self` equips the patrol. Later issue rows
  may reference an earlier row in the same issue list. Actor 2 is the casualty.
- `supply.light` set to `core.light_helmet` adds a specific variant to the crate.
- `mounts` lists compatible socket names. The well accepts a matching calibre.
  Magazine and box capacity is 1–4096 rounds with 65,535 serials per inventory.
- `wearer_slots` lists enabled wearer sockets. Every equipped item must fit.
- `feed.default` repeats a space-separated list from the bottom of a store
  to the top. `feed.0` overrides the first issued store. `feed.box_ball` and
  `feed.box_tracer` select the boxed lots. The words ball and tracer resolve
  through the active kit rifle. A fully qualified ammunition ID selects
  any other round. Set its visible flag for tracer presentation. Its
  name, mass and speed travel with it through transfers and chambering.

The rifle accepts intervals of at least 12 ticks and reloads of at least 30.
Ammunition controls individual cartridge mass and launch speed in m/s.
Stock models remain the default. Optional packed TOP1 meshes with a body
part replace the loose item and inventory preview. Worn and held animations
still use the existing character geometry.

## Power and geometry

Select the helicopter preset. Add a rotor named tail, choose its transmission,
change the ratio and move the throttle. The unloaded preview reports nominal
RPM, fuel use and temperature after a minute. A tank supplies an engine.
The transmission divides engine speed by its ratio and drives rotors or
a ground axle. The simple preview assumes constant throttle, no external
load and exponential warming. A dry tank stops the C++ test engine.
The helicopter is an assembly test, with no flight or mission entry.

Try utility, six_wheel or carrier. Use 4, 6 or 8 wheel slots in pairs.
Seat zero drives. Direct entry supports 1–10 seats and walk-in entry
supports 2–10 with four mirrored panel definitions. Give each part a unique
name and each indexed group contiguous slots starting at zero. A derived
preset can drop an inherited part with `"remove.tail": true`. Update its
links too. A starter can reference a battery with limited charge. Edit
the named station anchors, hull collision boxes, engine and final drive.
Wheel mounts link to the drive. The drive sets shared tyre dimensions,
pressures, brake torque and low range. Keep the visual model in sync.
The carrier's four panel definitions are mirrored across the centreline.
Angles are in radians. Run a mission and inspect Traction.csv in the player
folder for RPM, remaining litres and engine temperature. Jolt calculates
actual engine speed under load. Temperature currently has no damage effect.

For an optional model import flat glTF 2.0 with named mesh nodes, applied
transforms and POSITION min/max bounds. Select a seat, door or box, choose
a mesh and fit it. Check location, pivot and dimensions before exporting.
The editor copies local bounds into editable fields. It does not bake art.
Carrier seat and panel mesh names select matching parts in a compatible
packed model. Use fallback geometry for an unmodelled vehicle. The packer
in the source repository accepts flat named glTF with its material convention.
An explicit .mesh reference must exist beside the subfolder manifest.
Both entry styles accept a packed body. Optional distant, cabin, turret,
wheel, rolling, seat and panel parts use the vehicle anchors. Assign a wheel
mesh by name with part.wheel0.mesh. A missing wheel uses tyre geometry.
A missing distant mesh uses the body. The model belongs to the current
presentation, so a later mission can select different art.

The transmission reads descending forward ratios from part.gearbox.forward,
a positive reverse ratio and upshift/downshift fractions of the RPM range.
The drive weight on the first wheel of each pair sets its share of torque.
Weights are normalised and at least one must be positive. Per-wheel
steer_rad and parking override the axle defaults. The underlying Jolt
gearbox remains automatic.

## World and mission placement

Use layout flat on a new world for an empty terrain base. Set vehicle_x
and vehicle_z in metres on the world. Optional spawn_height_m on the
vehicle offsets the chassis origin above terrain. A mission separately sets
spawn_x, spawn_z and heading_rad for the player. Object support references
must point to an earlier object. Use the grid world as a worked example.
Set actors to false for a player-only mission. A roster lists up to 256
members in key order. Give each a stable positive integer id, a behaviour
(patrol, guard or casualty), a faction reference, x and z in metres,
optional y, yaw in radians and an issue number from 0 to 255. The mission
casualty switch filters casualty entries. Reuse an issue number for the
same starting kit. Every character receives independent item instances.
For example, add these definitions to a package named demo requiring core
version 1 to place another guard in the test range.

```json
{
  "team": {
    "preset": "core.team",
    "member.03.id": 77,
    "member.03.behaviour": "guard",
    "member.03.faction": "core.friendly",
    "member.03.x": 8,
    "member.03.z": 12,
    "member.03.yaw": 0,
    "member.03.issue": 1
  },
  "exercise": {"preset": "core.grid", "roster": "demo.team"}
}
```

For a different cast, define a fresh roster with kind set to roster.
Version-one standalone rosters with patrol_x and no member entries
still use mobile_count. When inheriting core.team, use member fields.

This complete loadout issues one item.

```json
{"kind":"loadout","crate_dl":10,"stock.0":"core.helmet head player"}
```

On a mission derived from core.grid, set actors to false and loadout to
the qualified ID of this record.

A timeline field such as
`"at.500":"infantry on simulation run"` sets two switches after five seconds.
Infantry takes on or off. Simulation takes run or freeze and controls the
existing training freeze. A reset starts the timeline again. Conflicting
orders for one switch at the same tick are rejected.

The test zone links two reusable structure definitions through targets and
obstacles. Keys such as place.010 are applied in lexical order. Override
a row with an empty string to omit it. A box row uses base-centre x, y, z,
full width, height, depth in metres, decimal RGB, solid (0 or 1), material
index and contact type. A container row takes x, y, z and decimal RGB.
Contact values 0–4 mean ordinary, scoring panel, steel, blast test and crate.
For example, the following two definitions add a concrete barrier at the
range. Include a mission derived from core.grid with world set to north.zone.

```json
{
  "barriers": {"preset":"core.obstacles","place.900":"box 8 0 20 2 1 0.5 8421504 1 17 0"},
  "zone": {"preset":"core.grid_world","obstacles":"north.barriers"}
}
```

Koivu exposes its road bends, channel width, rut and ditch depths through
island_world. The stand controls scale range and sapling frequency. The
environment wetness value is initial saturation input in the range 0–1.
Audio rolloff, air absorption, particle size and opacity, inventory labels
and colours live in their respective presets.

## Standalone replacements

The authoring object maps shortcuts and Creator examples to qualified
definitions. The diagnostic launcher uses default and benchmark. Creator
reads the selected package ID and version and writes those dependencies
into every export. Use Load standalone presets to choose a replacement
manifest with matching authoring keys. This changes the editor source only.
A derived preset may inherit another package's references without declaring
all of its dependencies. Any field you override must reference your own
package or a direct dependency.

## Current boundaries## Current boundaries

The compiled definitions are cached in memory per process. Switching missions
creates a fresh session. Edited source files take effect on reload. No persistent
binary cache, scripting runtime, save migration, network distribution, or
arbitrary new simulation behaviours ship in this version. Larger models and
worlds still cost more at runtime. Test new content in a separate folder.
