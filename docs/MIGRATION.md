# Public content migration · 24 December 2026

Read [the authoring guide](PACKAGES.md) for working examples. The main
acceptance test is whether a package can replace a definition, start a
session and change simulation without an edit to the engine. A field
in the editor alone does not meet that test.

## Evidence and ownership

This follows the master design, the [engine decisions](architecture/DECISIONS.md)
and the [authoring boundary](architecture/AUTHORING.md). See the
[original investigation](CONTENT.md) for references. We compared the
compiled range fixtures with the public package by tracing each consumer.

- A single global row per item role lost identity on transfer. The compiler
  now resolves names once. An inventory retains the immutable definitions
  and mutates instance locations and ammunition. The two-helmet test swaps
  items, changes the active mission and rechecks the old inventory.
- Rendering and hit tests need identical body proportions. A shared rig feeds
  both. Each patient retains independent injuries. Distinct rigs in one
  session remain a separate problem.
- Jolt owns wheel contact and drivetrain load. The package supplies validated
  dimensions and links. The helicopter bench has no ground or flight solver.
- The scene must exist before a spawn can sample soft ground. Both the
  desktop and the parity test prepare the mission after terrain creation.
  The survey affects gameplay and remains required in a headless load.
- The native menu and offline editor share public presets. A replacement
  namespace test removes the base manifest entirely. This catches hidden
  base references that a derived preset would inherit unnoticed.

## Stage ledger

The right column records remaining limits. A supported example does not
imply that every compiled example has been retired.

| Stage | Public path today | Remaining limits |
|---|---|---|
| 1 | Standalone package IDs and mission selection | Diagnostic CLI shortcuts still select core examples |
| 2 | Namespaced catalogue and checked definition handles | Handles are local to a load |
| 3 | Instance state separate from item and assembly definitions | One active set of session defaults |
| 4 | Reusable named component records | Supported component behaviours are compiled |
| 5 | Typed tank, starter, engine, transmission and drive links | No general electrical network |
| 6 | Presets inherit fields and can remove parts | Single parent |
| 7 | Link, count, slot and live inventory validation | Some settings checked only when referenced |
| 8 | Optional models and headless mission loading | Simulation resources still required |
| 9 | Item definition keys separate from behaviour | Item enum still selects behaviour |
| 10 | Multiple definitions per role in one inventory | Manifest and runtime resource limits |
| 11 | Configurable slots, mounts and container volumes | Slot vocabulary and UI positions fixed |
| 12 | Calibre and socket compatibility | No arbitrary compatibility predicates |
| 13 | Wearable mass, capacity and protection | Worn silhouettes use existing geometry |
| 14 | Rifle interval, recoil, reload and feeds | Existing weapon action model |
| 15 | Cartridge mass and velocity, magazine size and mounts | Ball and tracer lots, 60 rounds per store |
| 16 | Issued kit, supplies, crate and soldier stock | RangeStock retains diagnostic defaults and lot allocation |
| 17 | Shared character and roster profiles | One active body profile |
| 18 | Rig dimensions used by poses | Humanoid joint hierarchy fixed |
| 19 | Named hit regions and trauma tuning | Ten supported regions |
| 20 | Medical parameters and treatment timing | Treatment procedures remain code |
| 21 | Procedural gait settings | Pose solver remains code |
| 22 | Factions, actor placements and loadout overrides | Three range actor slots |
| 23 | Vehicle record selects entry behaviour | Two internal chassis adapters |
| 24 | Four, six and eight wheel configurations | Paired wheel slots and one live truck |
| 25 | Engine and transmission parameters | One drive chain per ground vehicle |
| 26 | Wheel mounts, pressure, steering, brakes and suspension | Shared tyre settings |
| 27 | Starter battery, fuel use and temperature | No electrical bus or overheating failure |
| 28 | Seat role, facing, doors and aisle dimensions | Seat zero drives, up to ten seats, fixed boarding routes |
| 29 | Collision boxes, damage factors and leaks | Fixed damage channels |
| 30 | Solid boxes, hinged panels, portable objects and supports | No general machinery graph |
| 31 | Public utility and carrier definitions plus a six-wheel variant | Compiled fallback geometry |
| 32 | Survey, terrain layers and soil profiles | Terrain algorithms and material classes compiled |
| 33 | Tree mix, density, scale and trunk bounds | Existing four-species renderer |
| 34 | Time, sun direction, exposure and wind settings | No dynamic weather simulation |
| 35 | Effect parameters and cue levels | Existing particle and sound algorithms |
| 36 | Optional meshes, part bindings and colours | Existing material and animation programs |
| 37 | Flat world, object lists, actor and vehicle spawns | Original range structures and winter routes still built in code |
| 38 | Mission references and tick-based infantry commands | No general script runtime |
| 39 | Creator presets, package toggles and palette settings | One edited preset per export, fixed menu layout |
| 40 | Standalone and equivalent-drive comparisons | Keep remaining fixtures until each replacement passes parity |

## Reproduction

Run the standard suite with python tests/build.py on a configured host.
tests/content.cpp exercises the replacement namespace, missing art, mixed
stock, invalid packages and disabled files. tests/content_parity.cpp runs
600 settling steps, 352 boarding steps and 500 driving steps. It compares
body state, fuel, temperature, RPM and geometry counts. Timing is diagnostic.
Peak memory is process-wide. Neither measurement establishes a performance
guarantee. Run node tests/creator.cjs with an empty output directory to
export presets. Use the Windows player to check layout and controls.

The next retirement test should replace a compiled range structure with
public geometry and compare collision, spawn clearance and replay against
the existing scene. Persistent package compilation remains deferred.
