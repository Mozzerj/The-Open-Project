# Starting the game and adding content

Design for discussion · 24 December 2026 · No runtime or format decision yet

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

Today Windows-Test.bat builds and runs checks. src/range/windows.cpp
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

- **Asset** · Import a model from Blender through glTF. Extend the current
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
