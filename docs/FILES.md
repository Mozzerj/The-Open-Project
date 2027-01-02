# Repository guide

[Project overview](../README.md) · [Progress](PROGRESS.md) · [Content standard](CONTENT_STANDARD.md) · [Current review](architecture/REVIEW_2026_12_30.md)

Start in [assets](../assets) to change what a mission uses, [tools](../tools) to change how content is built, or [src](../src) to change how the game runs. The links below open the folders and files in the revision you are browsing.

![Repository overview showing authored content, build tools, runtime and checks](map.svg)

## Author a map, mission or asset

Start with the [content standard](CONTENT_STANDARD.md) and [Creator](../tools/Creator.html). The [package guide](PACKAGES.md) explains fields and examples. [View the package tree](tree.svg) for the difference between editable source, the collection and runtime files.

| Task | Where to start |
| --- | --- |
| Change the core package | [Package metadata](../assets/source.json) and [gameplay members](../assets/Packages). Each local ID lives in a `definition.json`. The [flat manifest](../assets/package.json) remains available for compatibility. |
| Select what ships | [Collection](../assets/collection.json) lists packages, templates and mission selections. See the [Windows build](../Build.bat), [package compiler](../tools/build_package.py) and [distribution tool](../tools/package_game.py). |
| Create a mod or mission | [Templates](../assets/templates) include [Outpost](../assets/templates/Outpost) and [Night Signals](../assets/templates/NightSignals). See [core mission presets](../assets/Packages/scenarios/missions) and [scripts](../assets/scripts). |
| Edit environments | [Worlds](../assets/Packages/scenarios/worlds) · [weather](../assets/Packages/climate/environments) · [clouds](../assets/Packages/climate/volume_profiles) · [surfaces](../assets/Packages/materials/surfaces) · [vegetation](../assets/Packages/landscape/vegetation) · [tree species](../assets/Packages/landscape/tree_species) |
| Equip characters | [Characters](../assets/Packages/people/characters) · [equipment](../assets/Packages/equipment/equipment) · [loadouts](../assets/Packages/inventory/loadouts) · [medical settings](../assets/Packages/care/medical) · [weapons](../assets/Packages/arms/weapons) · [ammunition](../assets/Packages/ammunition/ammunition) |
| Define vehicles and effects | [Vehicles](../assets/Packages/motorpool/vehicles) · [H-45 example](../assets/Packages/aviation/vehicles/h45/definition.json) · [assemblies](../assets/Packages/aviation/assemblies) · [effects](../assets/Packages/particles/effects) · [emitters](../assets/Packages/particles/emitters) · [audio](../assets/Packages/sound/audio) |

### Map sources

| Folder | Examples |
| --- | --- |
| [Bothnia](../assets/maps/bothnia) | Meridia [Free Roam](../assets/maps/bothnia/missions/explore/definition.json), [SAR](../assets/maps/bothnia/missions/flight/definition.json), [Training Airfield](../assets/maps/bothnia/missions/training/definition.json) and the [Winter Convoy background](../assets/maps/bothnia/missions/convoy/definition.json). |
| [Skarv](../assets/maps/skarv) | [Alpine Survey](../assets/maps/skarv/missions/explore/definition.json), [terrain design](../assets/maps/skarv/design.json), [world settings](../assets/maps/skarv/worlds/world/definition.json) and [habitats](../assets/maps/skarv/habitats). |
| [Sandbox](../assets/maps/sandbox) | [Flat test map](../assets/maps/sandbox/missions/test/definition.json), [Mage Marines](../assets/maps/sandbox/missions/deathmatch/definition.json), [Freight Yard](../assets/maps/sandbox/missions/freight/definition.json) and [other test missions](../assets/maps/sandbox/missions). |
| [Flight Test](../assets/Packages/flighttest) | [Aircraft sections](../assets/studies/f16/vehicles/f16c/definition.json), [missions](../assets/Packages/flighttest/missions), [fault selection](../assets/Packages/flighttest/missions/brakes/failures.js) and [paired results](results/fw05.md). |
| [Airframe comparison](results/fw06.md) | [A-10](../assets/studies/a10), [C-130H](../assets/studies/c130), [pilot profiles](PACKAGES.md#aircraft-profiles) and [flight test](../tests/fw_taxi.cpp). |
| [Fjell](../assets/maps/fjell) | [Mountain design](../assets/maps/fjell/design.json), [erosion](../assets/maps/fjell/erosion.json) and [geology](../assets/maps/fjell/strata.json). |

The [world editor guide](PACKAGES.md#world-editor-and-shared-map-build) covers survey editing and [terrain tools](../tools/terrain). [Character studies](../assets/studies) are separate from map sources.

## Trace a change through the game

| Area | Implementation and checks |
| --- | --- |
| Play | [Mode and map choices](../src/game/ui/mission_browser.hpp) · [Windows controls](../src/range/shell.hpp) · [Acceptance test](../tests/acceptance/mission_browser.cpp) |
| Startup and content | [Windows player](../src/range/windows.cpp) · [server](../src/range/server.cpp) · [catalogue](../src/content/catalog.hpp) · [mission resolution](../src/range/content.hpp) · [package tests](../tests/test_game_package.py) |
| Simulation | [Session](../src/range/session.hpp) · [tick](../src/range/simulation.hpp) · [AI](../src/game/ai) · [control](../src/game/characters/control.hpp) · [vehicles](../src/range/vehicle.hpp) · [rescue](../src/range/response.hpp) |
| Multiplayer and saves | [LAN](../src/range/lan.hpp) · [observations](../src/range/observations.hpp) · [network rules](../src/engine/network) · [campaign storage](../src/engine/persistence/storage.hpp) |
| Terrain and rendering | [Streaming](../src/range/landscape.hpp) · [plants](../src/range/ground_cover.hpp) · [presentation](../src/range/presentation.hpp) · [Vulkan renderer](../src/range/vulkan_renderer.hpp) |
| Vulkan shaders | [Vertex](../src/range/ridge.vert) · [fragment](../src/range/ridge.frag) · [uniforms](../src/range/uniforms.glsl) · [smoke](../src/range/smoke.glsl) · [volumes](../src/range/volume.glsl) · [cutout shadows](../src/range/branches.frag) · [crowns](../src/range/crowns.comp) · [compiler](../tests/vulkan_shaders.py) |
| Offscreen graphics checks | [Vulkan regressions](../tests/range_vk.cpp) · [mission captures](../tests/scenic.cpp) · [Linux commands](RIDGE.md#evidence-and-limits) |
| Diagnostics | [Frame measurements](../src/range/performance.hpp) · [incidents](../src/range/incidents.hpp) · [benchmark](../src/range/benchmark.hpp) · [rescue route](../src/range/rescue_benchmark.hpp) · [Windows instructions](WINDOWS.md) |
| Verification | [Tests](../tests) · [acceptance cases](../tests/acceptance) · [Creator](../tests/creator.cjs) · [world editor](../tests/world_editor.cjs) · [results](results) |

## Design and history

The [master design](MASTER_DESIGN.md) sets requirements. The [planned layout](architecture/LAYOUT.md) includes placeholders. Many running systems still live in [src/range](../src/range). Check the [handover](HANDOVER.md) and [review](architecture/REVIEW_2026_12_30.md) for verified behaviour and known gaps.

For the earlier snapshot, see the [file inventory](https://github.com/Mozzerj/The-Open-Project/blob/80f6e20/docs/FILES.md) and [source diagram](https://github.com/Mozzerj/The-Open-Project/blob/80f6e20/docs/tree.svg) preserved at `80f6e20`.
