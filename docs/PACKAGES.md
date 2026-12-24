# Portable player and content creator

## Play

Extract the entire ZIP to a writable folder on Windows x64 with a Vulkan driver.
Open TheOpenProject.exe. Choose Play, select a mission and press Enter or click.
Esc closes inventory first. Otherwise Esc offers to return to the menu.
The menu saves display, scope, mute, performance and content profile options
in profile.ini next to the player. The base game works offline. Content remembers individually disabled manifest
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
Try Test range at dusk. Swap the issued helmet for the 980 g Light helmet
in the supply crate. The guard also uses the light variant.

- `item.helmet` selects a default. `actor.1.helmet` overrides it for the guard.
- `stock.000` set to `mag well 017` puts a magazine into the rifle at entry 017.
  Destinations can also be player or crate. Use unique zero-padded keys.
- `issue.0.00` set to `rifle primary self` equips the patrol. Later issue rows
  may reference an earlier row in the same issue list. Actor 2 is the casualty.
- `supply.light` set to `core.light_helmet` adds a specific variant to the crate.
- `mounts` lists compatible socket names. The well accepts a matching calibre.
  Magazine and box capacity is 1–60 rounds.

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
The carrier expects body, distant, cabin, turret, wheel, rolling, seat and
the named panel parts. The default 4x4 uses its built-in geometric model.

## World and mission placement

Use the flat sandbox_world preset for an empty terrain base. Set vehicle_x
and vehicle_z in metres on the world. Optional spawn_height_m on the
vehicle offsets the chassis origin above terrain. A mission separately sets
spawn_x, spawn_z and heading_rad for the player. Object support references
must point to an earlier object. Use the grid world as a worked example.
A mission can schedule `"at.0": "infantry on"` or `"at.500": "infantry off"`.
These two commands run on simulation ticks. They do not execute arbitrary code.

## Current boundaries

The compiled definitions are cached in memory per process. Switching missions
creates a fresh session. Edited source files take effect on reload. No persistent
binary cache, scripting runtime, save migration, network distribution, or
arbitrary new simulation behaviours ship in this version. Larger models and
worlds still cost more at runtime. Test new content in a separate folder.
