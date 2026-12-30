# Phase 12 · Mission scripting, modding and development tools

26 December 2026 · Research record. [Master Design v2 §12](../MASTER_DESIGN.md) incorporates the owner’s decisions. No implementation is authorised.

## A creator's first mission

Create a mission on Meridia. Place a group, draw a pickup area and mark a shelter. Choose a transport helper. Preview the result, move the pickup boundary, then test a late join and a blocked road. Export the mission and run it on a clean installation with its declared dependencies. The same tools must produce an official example and a community version.

The important test is what happens when the default behaviour is almost right. Change the helper in the mission, then replace only the driver's destination scoring using an authorised script. A reusable replacement system with its own API belongs in a mod. None of these steps should require editing an installed package or rebuilding the game.

## What the current code supports

At `2b149f72` the [portable build](../../tools/package_game.py) bundles an [offline browser-based Creator](../../tools/Creator.html) and copies [Outpost](../../assets/templates/Outpost/package.json). Its [JavaScript](../../assets/templates/Outpost/scripts/main.js) imports a rules module and uses editor hints in [mission.d.ts](../../assets/templates/Outpost/scripts/mission.d.ts). The example and the [package guide](../PACKAGES.md) are useful starting points. They do not demonstrate all six integrated workspaces or a Meridia rescue mission.

[Mission loading](../../src/range/content.hpp) resolves declared modules. [QuickJS-NG bindings](../../src/range/mission_script.cpp) provide callbacks, timers, circular entry checks, an objective, stored data and basic orders. [Steering](../../src/range/mission_orders.hpp) follows points. The current entry callback uses coordinates, and the snapshot describes the local player. It cannot stand in for a general multiplayer area query. Expose the actual entering actor and authority explicitly.

[Progress](../../src/range/mission_progress.hpp) covers selected JSON values and the objective. It does not resume an entire world. Local preview can reject a bad script replacement. A later callback can still fail. Report failures at the event that caused them.

The [content regression](../../tests/content.cpp) rebuilt on Linux and passed. The existing [parity regression](../../tests/content_parity.cpp) passed checks including module loading, progress, preview rejection, live edit locking and group orders. No Windows editor, remote client or proposed authoring workflow was verified.

## Six recommendations

### 1. Keep one editable project folder

New Mission opens a blank project. Keep examples available separately. Use the existing manifest, declared JavaScript modules and optional UI and asset folders. Save custom locations when authored. Keep generated hints, caches, previews, saves and release archives separate from authored data.

The six approved workspaces share one project, asset search, selection, undo history and validation results. Start in Mission or Asset. Open World for base geometry, Package Manager for local dependencies, Simulation Inspector for evidence and Function Library for examples. Keep external text editors and Blender. No separate scripting language, node graph or compulsory programming installation.

### 2. Let spatial data change without rewriting scripts

Query existing map features directly by ID, type and location. Only author additional locations when the mission needs them.

[Eden layers](https://community.bistudio.com/wiki/Eden_Editor%3A_Layer) demonstrate organising related placements. Support points, routes, polygons, height-limited volumes and reusable compositions in linked 2D and 3D views. Keep IDs independent of labels. Show references before deleting a used object. Preserve IDs on moves. On duplication, remap internal links and preserve intentional outside references. Hiding an editor layer changes author visibility only. Activation at runtime is explicit.

Keep mission-specific road, vegetation and terrain edits as overrides. An explicit export can create a reusable map variant. Avoid modifying a shared map or a campaign save in place.

### 3. Make the public API its own guide

[Arma 3's Functions Viewer](https://community.bistudio.com/wiki/Arma_3%3A_Functions_Viewer) makes registered functions discoverable. [Factorio publishes machine-readable API data](https://lua-api.factorio.com/latest/auxiliary/json-docs-runtime.html). [JavaScript editor support](https://code.visualstudio.com/docs/nodejs/working-with-javascript) and [JSON schemas](https://code.visualstudio.com/docs/languages/json) can use local project files.

Use one versioned description per public contract to generate offline reference pages, JavaScript editor hints, property forms and validation metadata for the active profile. Test actual behaviour separately. Include units, accepted types, return values, failure reasons, permissions, save and network behaviour, cost warnings and a runnable example. Show disabled APIs with the reason and provider requirement. Keep JavaScript as the authored language.

Using a reusable script function automatically brings its editable source and script dependencies into the mission. Run that local copy. Record provenance and offer an explicit diff for updates. Native API operations and required mod providers retain their existing boundaries.

### 4. Give creators control at the right level

| Change | Proposed place |
| --- | --- |
| Move a pickup area or configure a vehicle from existing parts | Mission data or a saved asset variant |
| Add a custom parameters page, objective or group transport rule | Mission scripts and UI |
| Change recognition before detection, score destinations or change target selection for one group | Authorised mission decision hook under §9 |
| Supply a new reusable AI, weather or vehicle system with its own public API | Mod provider selected in the profile |
| Change native engine internals | Separate source build under §4 |

[Reforger's data modding guide](https://community.bistudio.com/wiki/Arma_Reforger%3AData_Modding_Basics) illustrates asset overrides. Show where every resolved field came from, the old and new values, the winning override and any conflict. Give creators a one-click way to revert their own override. Keep original packages intact. Start with mod-defined property panels and previews using the same public schema. Consider more general tool extensions only after a demonstrated need.

Keep authority explicit. The server owns gameplay. The UI requests changes and displays permitted results. Expose events and bulk queries before per-frame script work. A script error must identify the package, file, line where available, callback and affected entity. Stop the affected preview action with a clear reason. Never silently replace a required provider.

### 5. Make failure easy to reproduce

[Roblox Studio testing modes](https://create.roblox.com/docs/studio/testing-modes) demonstrate local server and client views. [Epic's network emulation](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-network-emulation-in-unreal-engine) shows how delays and loss reveal issues that loopback can hide.

Provide one Play control with solo, dedicated authority plus local clients, and headless checks. Start with a single client on limited hardware. Offer two local players on demand. Allow late join, disconnect, delayed messages, missing dependencies and saved starting conditions. Use real authority and disclosure rules. Label the current viewpoint. Keep privileged inspection separate from client-visible information.

Support pause, step, variables, current orders, event history, CPU time, memory, callback frequency and bandwidth by package. Repeat with the same inputs and seed. Preview changes are temporary. Apply only selected design changes after showing a diff. Reload safe edits in local preview. If a change needs a restart, say why. Preserve the working version after failed validation. Keep live multiplayer code locked.

### 6. Validate, export and operate

Run required checks at export with the same loader used by players and servers. Catch missing references, provider conflicts, invalid connections, undeclared imports, incompatible save formats and missing capabilities. Make measured performance issues warnings by default. Show dependencies, package sizes, permissions and server-only content separately. Preview the files joining clients receive. Exclude saves, private files, caches and external dependency bytes. Reopen the exported package in a clean profile before marking it verified. Keep local export available offline. Publishing is a separate explicit action.

A live game master uses approved actions for placement, orders, possession, objectives and environment changes. Multiple game masters may have distinct roles and visibility. Record accepted changes in the campaign. Never grant code editing or private debug access through this role. Introduce collaborative project editing later, with conflict handling and per-author undo.

## Owner decisions

1. Start blank. No guided mission wizard.
2. Query maps directly through the API. Save custom locations separately and offer Copy coordinates.
3. Automatically include and run the editable mission copy of each used script function.
4. Let mods describe custom fields, panels and previews within existing workspaces first.
5. Provide one-click local multiplayer testing and retain short repeatable test scenarios with projects.
6. Keep preview changes temporary with a selective Apply action and a visible diff.
7. Offer a pre-export report of conflicts, dependencies, permissions, size and measured costs. Block invalid content and leave performance warnings advisory.

## Suggested acceptance test

Move the pickup zone without editing JavaScript. Rename the group and duplicate the shelter without breaking references. Close a road and inspect why transport is blocked. Replace only destination scoring, then switch back to the default. Load a custom vehicle from a second package, remove it and verify the missing dependency report. Join late, save and restore, and verify six passengers are still six distinct people. Confirm the player sees the objective but never the server's private AI observations. Export, reopen offline and compare the official and community builds.

Also run a mission with no drawn zones. Locate an existing settlement and its buildings through the API. Use a helper that calls another helper, edit the local copy and update the installed library. Verify preview and a clean hosted export still use the edited code. Remove one required local file and confirm validation reports the missing dependency.
