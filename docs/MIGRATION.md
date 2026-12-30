# Public content migration · 24 December 2026

**Historical implementation record.** For the 30 December migration, read the
[current standard](CONTENT_STANDARD.md) and [compatibility evidence](results/content-layout.md).
The helicopter and distribution notes below describe the 24 December build.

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

## Scene consolidation and evidence

The official package publishes only Test range and Koivu. The launcher
uses package shortcuts for both the interactive diagnostic run and the
benchmark. The two benchmark passes on Koivu replace the old Finland
fixture. Do not compare those frame times directly with old runs.
Unlisted regression fixtures still exercise older layouts. A user mod can
add its own Play entries. Mods derived from the five removed missions or
their retired world IDs need to select a surviving parent.

The test range previously built cover, stairs, firing targets, obstacles
and the vehicle circuit with loops in the scene constructor. Replaying
the same placements from public records produced a byte-identical
1,087,488-byte sequence of vertices and collision boxes on the Linux host.
The diagnostic geometry probes read those records too. Component
programs, procedural mesh generation and physics integration remain C++.

The package compiler now retains the source of each inherited field.
A third package derived from a replacement package passed without an
extra direct dependency. That author cannot introduce new links to a
transitive dependency. The Creator and diagnostic resolver use the
manifest's namespace, version and authoring references.

The runtime uses a serial and a definition handle for each cartridge.
It allocates each order vector to its actual capacity. A 90-round test
used two ammunition definitions with different masses and checked the
chamber and remaining load. The old numeric lot formula is confined to
unpackaged test inventories.

Jolt's VehicleTransmission and WheeledVehicleController in the bundled
5.3.0 source expose forward ratios, a negative reverse ratio and
differential weights. The compiler checks authored ratios and normalises
weights before the physics backend creates wheel constraints. A matched
Koivu run and its derived package each produced 1,631,646 vertices,
2,968.26 RPM, 73.9886 L and 17.1177 °C on the Linux test host. The test
compares exact simulation state before formatting those numbers.

## Stage ledger

The right column records remaining limits. A supported example does not
imply that every compiled example has been retired.

| Stage | Public path today | Remaining limits |
|---|---|---|
| 1 | Standalone packages and public diagnostic shortcuts | Qualified IDs disambiguate duplicate names |
| 2 | Namespaced catalogue and checked definition handles | Handles are local to a load |
| 3 | Instance state separate from item and assembly definitions | One active set of session defaults |
| 4 | Reusable named component records | Supported component behaviours are compiled |
| 5 | Typed tank, starter, engine, transmission and drive links | No general electrical network |
| 6 | Preset inheritance, link provenance and part removal | One parent per preset |
| 7 | Link, count, slot and live inventory validation | Some settings checked only when referenced |
| 8 | Optional models and headless mission loading | Simulation resources still required |
| 9 | Item definition keys separate from behaviour | Item enum still selects behaviour |
| 10 | Role-optional items, treatment sets, attachment effects and ammunition compatibility | Manifest and runtime resource limits |
| 11 | Wearer slot masks, mounts, labels and container volumes | Existing slot vocabulary and screen positions |
| 12 | Calibre and socket compatibility | No arbitrary compatibility predicates |
| 13 | Wearable mass, capacity and protection | Worn silhouettes use existing geometry |
| 14 | Rifle interval, recoil, reload and feeds | Existing weapon action model |
| 15 | Definition-backed mixed loads, custom round mass, speed and appearance | 4,096 rounds per store and 65,535 issued serials per inventory |
| 16 | Stock, soldier issue, pouch contents and loading patterns | Unpackaged regression inventories keep their original fixture |
| 17 | Shared character and roster profiles | One active body profile |
| 18 | Rig dimensions used by poses | Humanoid joint hierarchy fixed |
| 19 | Named hit regions and trauma tuning | Ten supported regions |
| 20 | Medical parameters, treatment timing and supply roles | Procedure logic remains compiled |
| 21 | Stride length, cadence, stance width, scan and sway | Existing pose solver |
| 22 | Factions, patrol length and facing, spawn positions, optional casualty and kits | Up to 256 authored members using three behaviours |
| 23 | Clean chassis configuration per definition with direct or walk-in entry | Shared Jolt world, two boarding behaviours |
| 24 | Four, six and eight wheel configurations | Paired wheel slots and up to 64 placements |
| 25 | Forward ratios, reverse gear, automatic thresholds and torque weights | One propulsion chain per ground vehicle |
| 26 | Wheel anchors, steering, parking brakes, suspension and pressure | Paired axles and shared tyre dimensions |
| 27 | Starter battery, fuel use and temperature | No electrical bus or overheating failure |
| 28 | Seat role, facing, doors and aisle dimensions | Seat zero drives, up to ten seats, fixed boarding routes |
| 29 | Collision boxes, damage factors and leaks | Fixed damage channels |
| 30 | Solid boxes, hinged panels, portable objects and supports | No general machinery graph |
| 31 | Public utility and carrier definitions plus a six-wheel variant | Compiled fallback geometry |
| 32 | Survey, soil, channel and road shape settings | Terrain algorithms and material classes compiled |
| 33 | Tree scale, mix, sapling frequency and trunk bounds | Four species slots |
| 34 | Sun direction, time, exposure, wind and initial wetness | No evolving weather simulation |
| 35 | Particle size, opacity and budgets, sound levels and distance attenuation | Existing effect and sound programs |
| 36 | Optional rigid art on both entry styles, wheel, panel and seat anchors | Existing shader and worn animation programs |
| 37 | Test zone structure records, physical object lists and map parameters | Base terrain generators, grid markings and special fixture geometry remain compiled |
| 38 | Script callbacks, preview, progress, roster orders and LAN slots | Synchronous handlers, direct routes and partial guest replication |
| 39 | Import standalone presets, remove inherited parts, export derived packages, select profiles | One preset per export and fixed menu layout |
| 40 | Two shipped missions, geometry comparison, replacement packages and Koivu parity | Regression fixtures and remaining role adapters retained |

## Reproduction

Run the standard suite with python tests/build.py on a configured host.
tests/content.cpp exercises the replacement namespace, missing art, mixed
stock, invalid packages and disabled files. tests/content_parity.cpp runs
600 settling steps, 352 boarding steps and 500 driving steps. It compares
body state, fuel, temperature, RPM and geometry counts. Timing is diagnostic.
Peak memory is process-wide. Neither measurement establishes a performance
guarantee. Run node tests/creator.cjs with an empty output directory to
export presets. Use the Windows player to check layout and controls.

A separate temporary mission with actors disabled and a one-item loadout
ran ten simulation ticks. It created one helmet, no weapon and no hidden
soldiers. A second test applied freeze and activation orders together,
resumed them and repeated the sequence after reset.

A temporary package adds a fourth member and repeats a guard issue.
The regression checks position and separate inventory after reset.
Behaviour implementations remain compiled. QuickJS-NG now runs scripts from declared package resources. Persistent package
compilation remains deferred.
