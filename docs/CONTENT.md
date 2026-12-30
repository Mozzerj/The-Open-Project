# Starting the game and adding content

**Current authoring workflow** · [Folder standard](CONTENT_STANDARD.md) · [Working fields](PACKAGES.md) · [Migration checks](results/content-layout.md).
The dated stages and proposals below record earlier design work. Use the current guides
for installation, units and file paths. The player now keeps one window through menus and play.

Historical first pass. See [the current migration status](MIGRATION.md).

First implementation · 24 December 2026 · [Current package guide](PACKAGES.md)

The approved sequence below records the delivery boundaries. Later design
sections describe the target, including capabilities still to migrate.

| Stage | First implementation and remaining work |
| --- | --- |
| 1. Engine and game data | Public definitions live in assets/package.json. C++ retains mechanics and legacy role defaults. |
| 2. Universal packages | Core and Mods manifests share the same parser and compiler. |
| 3. Stable identifiers | Package-local definition names and named parts, exact dependency versions. |
| 4. Components | Typed power inputs, tanks, engines, transmissions, rotors, axles, seats, doors and boxes. |
| 5. Presets | Single parent plus keyed overrides. |
| 6. Validation | Duplicate, dependency, cycle, type, numeric and resource checks. Full clearance checking remains open. |
| 7. Optional visuals | Default equipment visuals and geometry from vehicle hull boxes. |
| 8. Compilation and cache | Resolved records cached in memory. A persistent build cache remains open. |
| 9. Registry | One catalogue per process. Bind one mission before creating scene or renderer objects. |
| 10. Equipment | Mass, names, storage and access timing for the existing roles. One variant per role in a mission. |
| 11. Weapons and ammunition | Rifle interval and reload timing, cartridge mass and launch speed. Legacy feed capacities remain fixed. |
| 12. Vehicles | Ground powertrain, fuel and temperature, hull boxes, seats and mirrored panel anchors. Two existing chassis layouts. Helicopter bench only. |
| 13. Vegetation and environment | Resource references, density, scale, seed, channel and time of day. Compiled tree species remain. |
| 14. Maps and missions | Six missions, five layout presets and solid box placements. Existing terrain generators remain. |
| 15. Portable installation | Build.bat stages an executable, shaders, assets, creator, guide and licence into a clean ZIP. |
| 16. Lifecycle | A persistent player menu starts an isolated session and reclaims its process on exit. |
| 17. UI | Win32 drawing and input for the menu. Browser controls for local editing. In-game HUD remains separate. |
| 18. Main menu and settings | Display, scope, mute and performance options persist in profile.ini. |
| 19. Selection | Show mission, world, vehicle layout and time. |
| 20. Asynchronous loading | Menu stays responsive. Esc withdraws the ready event. The worker finishes current preparation before unwinding. |
| 21. Profiles | Base and local mods profiles with activation checks. No individual package toggles yet. |
| 22. Graphical creation | Standalone offline preset editor, property fields, component links, plan view and preview. |
| 23. Import and assignment | Fit local bounds from flat glTF. Packed artwork remains a separate import. |
| 24. Parity | Compare identical definitions and repeat a scripted Finland drive. Windows GPU and VRAM parity remain unmeasured. |
| 25. Standalone creation | Export a JSON package, enable it and play its mission without rebuilding. |

The menu uses a separate session process so legacy static world and GPU
caches cannot retain a previous map. The transition costs a second manifest
read. Revisit this once all legacy objects have explicit session ownership.
No content package executes code during discovery.

## Owner requirements · One path for all content

Apply the same discovery, validation, compilation, cache, loading,
streaming and runtime systems to official and community content. Include
maps, missions, vegetation, equipment, characters, vehicles and their parts.
The official game must use the same public authoring tools and presets.
Package origin can determine trust and permissions. It must never select
a faster simulation or rendering path.

A creator can define usable content without modelling it. Gameplay
properties and functional parts come from data. Rendering is optional.
An imported mesh can be assigned to a part later. Removing that mesh
must leave physical behaviour and interactions intact. Supply editable
presets for ordinary use. Require no C++ or scripts to combine supported
behaviours. Mission logic remains script-first.

## Proposed workflow · To review

Choose New, select a preset, change the name and properties, then press
Test. Assign a stable package-local ID once. The editor and hand-edited
files share one schema with units, defaults, allowed ranges and error
messages. Show inherited values, changed values and reset controls.
Export only dependencies actually used. Example source, subject to review:

```json
{
  "id": "north.patrol_helmet",
  "preset": "core.helmet",
  "name": "Patrol helmet",
  "massKg": 1.25
}
```

The helmet preset supplies the head slot, coverage, protection profile,
fit and dropped shape. The author can change any of these. The example
uses no model reference. In the editor show the resolved properties before
publishing, including inherited protection. A name change never changes ID.

| Preset | Functional data the preset can supply | Optional artwork |
| --- | --- | --- |
| Helmet | Wear slot, fit, coverage, mass and protection | Shell and attachments |
| Rifle | Feed compatibility, timing, grip and muzzle anchors, handling and collision | Body, sights and moving parts |
| Wheeled vehicle | Hull, suspension, wheels, floor, doors, stations and access routes | Body panels, interior and wheels |
| Container | Bounds, capacity, permitted items and access | Crate, locker or bag |
| Tree | Growth placement, trunk collision, cover and break response | Trunk, canopy and seasonal materials |
| World | Terrain layers, surface rules, stream cells and spawn references | Materials, decoration and preview |

Reuse the existing inventory capabilities. A seat is a named location in
parent coordinates with facing, occupant clearance, role and reachable
entry. A door has a hinge, limits, collider and interaction region. A
creator can place these handles in an empty 3D view or select a model part
and assign a role. Resolve imported transforms into gameplay data during
compilation. One part can have several capabilities, such as a hinged
door with storage. A seat can ride on a moving parent. Validate reachable
routes and clearance before play. Retain the same physical entry rules for
players and AI. Do not infer behaviour from mesh names.

Optional art and missing data are different cases. Propose common fitted
visuals when no artwork is supplied. Derive simple visible shapes from
physical parts for unusual layouts. Use the resolved appearance for item
previews. Keep gameplay obstacles legible. Permit invisible logic records.
Report a broken explicit reference and reject missing required gameplay
properties with a precise field path. A dedicated server needs no visual
fallback.

## Proposed runtime and migration

Resolve one base preset plus explicit changes at build or import time.
Use stable part IDs for edits, never list positions. Reject cycles and
incompatible components. Pin preset versions with the other package
dependencies. Flatten definitions into shared, immutable typed data.
Instances keep only changing state such as contents, occupancy or door
angle. Resolve names to compact handles once. Avoid parsing text or
following preset links during simulation. Cache by source, dependencies,
target and compiler version. Distribute prebuilt data to either origin.
A first local import may still have a separate compilation cost.

The current item enumeration, rifle constants, vehicle specification,
cabin coordinates and fixed BTR mesh path are migration points. Use one
helmet and a variant as the first end-to-end test, then one weapon and a
vehicle with a movable seat and hinged door, then a Koivu world and two
missions. Migrate the existing official examples and remove temporary
layout adapters after matching the controls. Keep the automated fixtures.

For parity, install the same package in official and user roots in
separate clean profiles. Compare resolved gameplay records, checkpoint
round trips, physics results, cold and warm loading, peak RAM and VRAM,
simulation time, draw counts and frame-time distributions. Record any
one-time verification or import costs separately. Test altered art, no
art, invalid references and a headless session. Content complexity and
active scripts still affect cost. Equal work should have equal cost within
measured run-to-run variation.

References for comparison include [Flecs shared prefab data](https://www.flecs.dev/flecs/PrefabsManual.html)
and [Unreal data assets](https://dev.epicgames.com/documentation/en-us/unreal-engine/data-assets-in-unreal-engine).
Neither dependency is required.

## First five minutes

A player extracts a release and opens The Open Project. No terminal,
development SDK, account or build step. Show a small, immediately usable
menu over a still captured in Koivu. Keep square edges, high contrast,
clear type, visible keyboard focus and restrained motion. Use the same
navigation with a mouse or keyboard. A missing optional package must
never stop the player reaching settings or another mission.

**Play** opens a list on the left and a preview on the right. Each row
names a mission and its map. Filters narrow by map, game mode and available
content. Selecting Winter Drive shows a Koivu screenshot, starting
conditions, BTR availability, required content and the playable boundary.
Start launches the selected mission. Selecting a map alone in the editor
opens a clean world. A free exploration option is a small sandbox mission.
Only expose actions that work in the installed build.

| Destination | Player action |
| --- | --- |
| Continue | Resume the last compatible checkpoint. Offer details if content changed. |
| Play | Start a mission, load a save, host locally or join a server as supported. |
| Editor | Open mission, terrain and asset tools from one place. |
| Content | Import local packages, manage profiles, inspect dependencies and resolve conflicts. |
| Settings | Adjust display, audio, controls, accessibility and interface scale. |
| Quit | Close cleanly after pending saves finish. |

Escape closes the topmost interface first. In play it opens Resume,
Settings and Return to menu. Pause only an eligible local simulation.
Leaving multiplayer disconnects that participant. Offer save actions only
where the mission and host permit them. Confirm loss of unsaved work.

## Release and start-up

Today tests/Windows-Test.bat builds and runs checks. src/range/windows.cpp
selects a compiled layout and constructs Scene before LocalClient. Some
asset paths are fixed in island.hpp, carrier_model.hpp and surface_data.hpp.
Installing another map file alone cannot introduce a playable world.

Keep the test launcher and headless benchmarks. Produce a separate portable
release from a clean build with compiled shaders, platform runtime files,
initial packages and required notices. Resolve installation paths from
the executable. Use per-user writable locations for profiles, saves,
installed packages, logs and disposable caches. Verify launch from another
working directory and a read-only installation. Test without developer tools.

Start the window and a minimal UI independently of a simulated scene.
Reuse the existing panel drawing and input paths for a menu prototype.
Evaluate RmlUi on focus, text entry, lists and scaling before committing
to a larger editor framework. A separate launcher would duplicate settings
and error handling. A complete live background would load a world before
the player has chosen one.

## One loading path

1. Read package manifests and small previews. Index typed IDs without
   loading every tree, map or texture. Rebuild a stale cache from source.
2. From the chosen mission, save or server, resolve the map, required
   packages, permitted overrides, versions, host roles and permissions.
   Present the exact broken dependency chain before starting the world.
3. Stage the session. Workers read and decode content. The graphics owner
   uploads visible resources. Simulation prepares initial authoritative
   regions, collision, occupants, scheduled events and saved modifications.
4. Show named phases and measured item counts where possible. Stay
   responsive. Cancel releases staged resources once readers finish.
   Reject stale results from a cancelled selection.
5. Enter play when essential state and a usable first view agree. Stream
   details and distant cells separately. Missing collision is pending.
   Returning to the menu releases mission resources without restarting.
   Dedicated servers skip client rendering and playback entirely.

## Content model

Use one loader for official and community packages. Start with readable
versioned JSON manifests in folders. The manifest describes ID, version,
schema and engine compatibility, dependencies, typed entries, declared
overrides, roles, provenance and permissions. Store bulk data separately.
Use stable namespaced IDs for references. A path, display name or menu
index must never become a save identifier.

| Record | Example | Owns |
| --- | --- | --- |
| Asset | core.spruce | Mesh, levels of detail, material references and physical proxies |
| Vehicle | core.btr80 | Asset references, seats, doors, wheels, handling and component settings |
| World | meridia | Terrain cells, roads, drainage, climate and permanent placements |
| Mission | koivu.winter_drive | World reference, spawn, weather rules, placements, required content and text logic |
| Checkpoint | A particular drive on day three | Exact package fingerprints, time, entity state and changed terrain |

Store checkpoints outside packages. Preserve incompatible saves and report
the mismatch. Never silently substitute a renamed vehicle or drop an edit.
A package can supply several record types. Reuse referenced assets rather
than bundling another copy of an entire dependency.

### Creator workflow

- **Asset** · Choose a preset. Optionally import a model from Blender through glTF. Extend the current
  limited rigid mesh importer. Validate units, axes, scale, materials, LODs,
  collision and named sockets. Preview, save a definition and build. Test
  vehicles using real entry points and driving controls. Use separate
  importers for terrain layers, texture channels, animations and audio.
- **Map** · Create a world or import elevation, paint material and vegetation
  layers, place roads and structures and build only changed cells. Check
  joins, navigation and traversability. Preview using the normal loader.
- **Mission** · Choose a map, place objects in 2D or 3D, set conditions
  and edit text logic against the mission API. Start an isolated preview.
  Stop returns to the exact editor document. Detect all dependencies,
  including explicitly declared runtime choices. Export the mission and
  its own files with references to required packages.
- **Player** · Import through Content or copy an unpacked package into the
  user content directory. Inspect the changes and enable a profile.
  Report duplicate IDs, missing packages, cycles and conflicts. Resolve
  dependency order first, user order only for permitted overrides.

Add a single portable archive for distribution once folder loading works.
Validate paths, expansion limits, manifests and integrity before activation.
Indexing must never execute scripts. Keep normal scripts isolated and native
extensions subject to separate explicit approval. A joining player can
review a server's required downloads and permitted content. Preserve manual
installation and fully offline LAN play. No integrated marketplace or
general online mod browser. Server approval and integrity checks remain
authoritative. No scripting language or new dependency is selected here.

## Proposed order and proof

1. Ship a portable development build. Boot to Play, Settings and Quit.
   Select existing scenes through temporary descriptors. Keep CLI tests.
2. Separate window, menu and session lifetime. Exercise repeated entry,
   Escape, cancellation, failed loads and clean return. Profile cold start,
   time to the first playable frame and memory after repeated switches.
3. Add manifest discovery, version checks and a local Content screen.
   Reject an incompatible package while keeping valid content playable.
4. Move one complete Koivu example to data, including its spawn, time,
   vehicle and terrain references. Load a second mission on it without
   rebuilding C++. Prove the same with an externally authored map and
   asset before calling mod support complete.
5. Add the authoring workflow, validation, preview and export. Test on
   a clean second machine without the source project.
6. Extend the same resolver to saves, headless hosting and joining.
   Verify offline operation, permission failures and version mismatch.

## References

[Project authoring contract](architecture/AUTHORING.md) ·
[Session contract](architecture/SESSION.md) ·
[Unreal asset registry](https://dev.epicgames.com/documentation/en-us/unreal-engine/asset-registry-in-unreal-engine) ·
[Godot threaded resource loading](https://docs.godotengine.org/en/stable/classes/class_resourceloader.html) ·
[Khronos glTF](https://www.khronos.org/gltf/) ·
[RmlUi Vulkan backend](https://github.com/mikke89/RmlUi/blob/master/Backends/RmlUi_Renderer_VK.h)
