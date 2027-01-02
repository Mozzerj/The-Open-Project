# Phase 14 · Coverage index

[Findings and decisions](AUDIT.md) · Source baseline `1cd735a8`. Grouped inventory of tracked code, content, build, test and policy paths including the map authoring inputs. Inventory is broader than manual line review. Historical documentation, ignored build outputs and external toolchains are outside the inventory. The source groups describe audit scope, not a proposed module hierarchy.

The inventory keeps the original filenames. Links to the retired renderer, embedded shaders and graphics test point to `ed806ed`, their last shared revision. See [the current shader build](../RIDGE.md#shader-build) for the Vulkan implementation.

## Audio · 4

- [src/range/audio_events.hpp](../../src/range/audio_events.hpp)
- [src/range/audio_windows.hpp](../../src/range/audio_windows.hpp)
- [src/range/range_cues.hpp](../../src/range/range_cues.hpp)
- [src/range/sound.hpp](../../src/range/sound.hpp)

## Authority and history · 8

- [src/range/client.hpp](../../src/range/client.hpp)
- [src/range/contact_view.hpp](../../src/range/contact_view.hpp)
- [src/range/contacts.hpp](../../src/range/contacts.hpp)
- [src/range/replay.hpp](../../src/range/replay.hpp)
- [src/range/scene.hpp](../../src/range/scene.hpp)
- [src/range/session.hpp](../../src/range/session.hpp)
- [src/range/simulation.hpp](../../src/range/simulation.hpp)
- [src/range/world.hpp](../../src/range/world.hpp)

## Care and rescue · 4

- [src/range/care.hpp](../../src/range/care.hpp)
- [src/range/physiology.hpp](../../src/range/physiology.hpp)
- [src/range/player_health.hpp](../../src/range/player_health.hpp)
- [src/range/rescue.hpp](../../src/range/rescue.hpp)

## Collision and movement · 6

- [src/range/math.hpp](../../src/range/math.hpp)
- [src/range/object_physics.hpp](../../src/range/object_physics.hpp)
- [src/range/physical_objects.hpp](../../src/range/physical_objects.hpp)
- [src/range/queries.hpp](../../src/range/queries.hpp)
- [src/range/sight.hpp](../../src/range/sight.hpp)
- [src/range/structure.hpp](../../src/range/structure.hpp)

## Core identity and work · 8

- [src/batch.hpp](../../src/batch.hpp)
- [src/changes.hpp](../../src/changes.hpp)
- [src/entities.hpp](../../src/entities.hpp)
- [src/fixed_step.hpp](../../src/fixed_step.hpp)
- [src/peak_memory.hpp](../../src/peak_memory.hpp)
- [src/probe.cpp](../../src/probe.cpp)
- [src/spatial.hpp](../../src/spatial.hpp)
- [src/stages.hpp](../../src/stages.hpp)

## Infantry and AI · 14

- [src/range/actors.hpp](../../src/range/actors.hpp)
- [src/range/anatomy.hpp](../../src/range/anatomy.hpp)
- [src/range/animation.hpp](../../src/range/animation.hpp)
- [src/range/capabilities.hpp](../../src/range/capabilities.hpp)
- [src/range/collapse.hpp](../../src/range/collapse.hpp)
- [src/range/human.hpp](../../src/range/human.hpp)
- [src/range/infantry.hpp](../../src/range/infantry.hpp)
- [src/range/locomotion.hpp](../../src/range/locomotion.hpp)
- [src/range/mission_orders.hpp](../../src/range/mission_orders.hpp)
- [src/range/player.hpp](../../src/range/player.hpp)
- [src/range/player_pose.hpp](../../src/range/player_pose.hpp)
- [src/range/ridge_motion.hpp](../../src/range/ridge_motion.hpp)
- [src/range/soldier.hpp](../../src/range/soldier.hpp)
- [src/range/traversal.hpp](../../src/range/traversal.hpp)

## LAN · 5

- [src/range/lan.hpp](../../src/range/lan.hpp)
- [src/range/participant.hpp](../../src/range/participant.hpp)
- [src/range/prediction.hpp](../../src/range/prediction.hpp)
- [src/range/replication.hpp](../../src/range/replication.hpp)
- [src/range/server.cpp](../../src/range/server.cpp)

## Loadouts and actions · 6

- [src/range/equipment.hpp](../../src/range/equipment.hpp)
- [src/range/ground_items.hpp](../../src/range/ground_items.hpp)
- [src/range/interaction.hpp](../../src/range/interaction.hpp)
- [src/range/inventory.hpp](../../src/range/inventory.hpp)
- [src/range/object_control.hpp](../../src/range/object_control.hpp)
- [src/range/range_stock.hpp](../../src/range/range_stock.hpp)

## Map sources · 6

- [assets/maps/bothnia/design.json](../../assets/maps/bothnia/design.json)
- [assets/maps/bothnia/ground.json](../../assets/maps/bothnia/ground.json)
- [assets/maps/bothnia/habitats.json](../../assets/maps/bothnia/habitats.json)
- [assets/maps/bothnia/package.json](../../assets/maps/bothnia/package.json)
- [assets/maps/bothnia/routes.json](../../assets/maps/bothnia/routes.json)
- [assets/maps/bothnia/shore.png](../../assets/maps/bothnia/shore.png)

## Mission scripts and saves · 3

- [src/range/mission_progress.hpp](../../src/range/mission_progress.hpp)
- [src/range/mission_script.cpp](../../src/range/mission_script.cpp)
- [src/range/mission_script.hpp](../../src/range/mission_script.hpp)

## Packages and sessions · 6

- [src/content/assembly.hpp](../../src/content/assembly.hpp)
- [src/content/catalog.hpp](../../src/content/catalog.hpp)
- [src/range/content.hpp](../../src/range/content.hpp)
- [src/range/profile.hpp](../../src/range/profile.hpp)
- [src/range/session_assets.hpp](../../src/range/session_assets.hpp)
- [src/range/shell.hpp](../../src/range/shell.hpp)

## Platform and profiling · 3

- [src/range/benchmark.hpp](../../src/range/benchmark.hpp)
- [src/range/performance.hpp](../../src/range/performance.hpp)
- [src/range/windows.cpp](../../src/range/windows.cpp)

## Presentation · 24

- [src/range/card.hpp](../../src/range/card.hpp)
- [src/range/carrier_model.hpp](../../src/range/carrier_model.hpp)
- [src/range/first_person.hpp](../../src/range/first_person.hpp)
- [src/range/frame.hpp](../../src/range/frame.hpp)
- [src/range/gear_models.hpp](../../src/range/gear_models.hpp)
- [src/range/kit_art.hpp](../../src/range/kit_art.hpp)
- [src/range/lighting_probe.hpp](../../src/range/lighting_probe.hpp)
- [src/range/loose_view.hpp](../../src/range/loose_view.hpp)
- [src/range/mesh.hpp](../../src/range/mesh.hpp)
- [src/range/object_view.hpp](../../src/range/object_view.hpp)
- [src/range/presentation.hpp](../../src/range/presentation.hpp)
- [src/range/renderer.hpp](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/renderer.hpp)
- [src/range/rigid_asset.hpp](../../src/range/rigid_asset.hpp)
- [src/range/shaders.hpp](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/shaders.hpp)
- [src/range/shapes.hpp](../../src/range/shapes.hpp)
- [src/range/smoke_shader.hpp](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/src/range/smoke_shader.hpp)
- [src/range/vehicle_view.hpp](../../src/range/vehicle_view.hpp)
- [src/range/viewmodel.hpp](../../src/range/viewmodel.hpp)
- [src/range/vulkan_device.hpp](../../src/range/vulkan_device.hpp)
- [src/range/vulkan_frame.hpp](../../src/range/vulkan_frame.hpp)
- [src/range/vulkan_pipeline.hpp](../../src/range/vulkan_pipeline.hpp)
- [src/range/vulkan_renderer.hpp](../../src/range/vulkan_renderer.hpp)
- [src/range/vulkan_resources.hpp](../../src/range/vulkan_resources.hpp)
- [src/range/weapon_view.hpp](../../src/range/weapon_view.hpp)

## Root build and policy · 7

- [.gitattributes](../../.gitattributes)
- [.gitignore](../../.gitignore)
- [AGENTS.md](../../AGENTS.md)
- [Build.bat](../../Build.bat)
- [Shared preparation](../../tools/prepare-windows.bat)
- [README.md](../../README.md)
- [Windows-Test.bat](../../tests/Windows-Test.bat)

## Stock assets · 20

- [assets/README.md](../../assets/README.md)
- [assets/maps/meridia.map](../../assets/maps/meridia.map)
- [assets/package.json](../../assets/package.json)
- [assets/scripts/range.js](../../assets/scripts/range.js)
- [assets/terrain.rgb](../../assets/terrain.rgb)
- [assets/trees/bark.nrsm](../../assets/trees/bark.nrsm)
- [assets/trees/bark.rgba](../../assets/trees/bark.rgba)
- [assets/trees/crown0.nrsm](../../assets/trees/crown0.nrsm)
- [assets/trees/crown0.rgba](../../assets/trees/crown0.rgba)
- [assets/trees/crown1.nrsm](../../assets/trees/crown1.nrsm)
- [assets/trees/crown1.rgba](../../assets/trees/crown1.rgba)
- [assets/trees/crown2.nrsm](../../assets/trees/crown2.nrsm)
- [assets/trees/crown2.rgba](../../assets/trees/crown2.rgba)
- [assets/trees/crown3.nrsm](../../assets/trees/crown3.nrsm)
- [assets/trees/crown3.rgba](../../assets/trees/crown3.rgba)
- [assets/trees/pine.nrsm](../../assets/trees/pine.nrsm)
- [assets/trees/pine.rgba](../../assets/trees/pine.rgba)
- [assets/trees/spruce.nrsm](../../assets/trees/spruce.nrsm)
- [assets/trees/spruce.rgba](../../assets/trees/spruce.rgba)
- [assets/vehicles/btr80.mesh](../../assets/vehicles/btr80.mesh)

## Streaming and vegetation · 7

- [src/range/forest.hpp](../../src/range/forest.hpp)
- [src/range/ground_cover.hpp](../../src/range/ground_cover.hpp)
- [src/range/landmark_mesh.hpp](../../src/range/landmark_mesh.hpp)
- [src/range/landscape.hpp](../../src/range/landscape.hpp)
- [src/range/population.hpp](../../src/range/population.hpp)
- [src/range/soil_view.hpp](../../src/range/soil_view.hpp)
- [src/range/stands.hpp](../../src/range/stands.hpp)

## Terrain and weather · 11

- [src/range/erosion.hpp](../../src/range/erosion.hpp)
- [src/range/finland.hpp](../../src/range/finland.hpp)
- [src/range/island.hpp](../../src/range/island.hpp)
- [src/range/koivu.hpp](../../src/range/koivu.hpp)
- [src/range/landmarks.hpp](../../src/range/landmarks.hpp)
- [src/range/meridia.hpp](../../src/range/meridia.hpp)
- [src/range/road_network.hpp](../../src/range/road_network.hpp)
- [src/range/soil.hpp](../../src/range/soil.hpp)
- [src/range/soil_map.hpp](../../src/range/soil_map.hpp)
- [src/range/surface_data.hpp](../../src/range/surface_data.hpp)
- [src/range/weather.hpp](../../src/range/weather.hpp)

## Tests and measurement · 40

- [tests/build-jolt.bat](../../tests/build-jolt.bat)
- [tests/build-quickjs.bat](../../tests/build-quickjs.bat)
- [tests/build.py](../../tests/build.py)
- [tests/build_jolt.py](../../tests/build_jolt.py)
- [tests/build_network.py](../../tests/build_network.py)
- [tests/build_quickjs.py](../../tests/build_quickjs.py)
- [tests/check.py](../../tests/check.py)
- [tests/content.cpp](../../tests/content.cpp)
- [tests/content_parity.cpp](../../tests/content_parity.cpp)
- [tests/creator.cjs](../../tests/creator.cjs)
- [tests/entities.cpp](../../tests/entities.cpp)
- [tests/ground.cpp](../../tests/ground.cpp)
- [tests/heightfield.cpp](../../tests/heightfield.cpp)
- [tests/hinge-probe.sh](../../tests/hinge-probe.sh)
- [tests/island.hpp](../../tests/island.hpp)
- [tests/island_stream.cpp](../../tests/island_stream.cpp)
- [tests/lan.cpp](../../tests/lan.cpp)
- [tests/landscape.cpp](../../tests/landscape.cpp)
- [tests/measure.py](../../tests/measure.py)
- [tests/measure_movement.py](../../tests/measure_movement.py)
- [tests/measure_reuse.py](../../tests/measure_reuse.py)
- [tests/measure_spatial.py](../../tests/measure_spatial.py)
- [tests/mobility.cpp](../../tests/mobility.cpp)
- [tests/movement.cpp](../../tests/movement.cpp)
- [tests/package_results.py](../../tests/package_results.py)
- [tests/participants.cpp](../../tests/participants.cpp)
- [tests/range.cpp](../../tests/range.cpp)
- [tests/range_gl.cpp](https://github.com/Mozzerj/The-Open-Project/blob/ed806edc449072ee4223d2c2ecb4a72ffb5c4968c2e1a139d06c1a7adc94fd99/tests/range_gl.cpp)
- [tests/regions.cpp](../../tests/regions.cpp)
- [tests/runtime.cpp](../../tests/runtime.cpp)
- [tests/soil.hpp](../../tests/soil.hpp)
- [tests/soil_cost.cpp](../../tests/soil_cost.cpp)
- [tests/soil_drive.cpp](../../tests/soil_drive.cpp)
- [tests/spatial.cpp](../../tests/spatial.cpp)
- [tests/vehicle-backends.sh](../../tests/vehicle-backends.sh)
- [tests/vehicle_cost.cpp](../../tests/vehicle_cost.cpp)
- [tests/vehicles.hpp](../../tests/vehicles.hpp)
- [tests/vulkan_shaders.py](../../tests/vulkan_shaders.py)
- [tests/weather.cpp](../../tests/weather.cpp)
- [tests/yard.cpp](../../tests/yard.cpp)

## Tools and templates · 15

- [tools/Creator.html](../../tools/Creator.html)
- [tools/btr80.py](../../tools/btr80.py)
- [tools/pack_gltf.py](../../tools/pack_gltf.py)
- [tools/package_game.py](../../tools/package_game.py)
- [tools/portable.json at 80f6e20](https://github.com/Mozzerj/The-Open-Project/blob/80f6e20/tools/portable.json)
- [tools/survey.cpp](../../tools/survey.cpp)
- [assets/templates/Outpost/package.json](../../assets/templates/Outpost/package.json)
- [assets/templates/Outpost/scripts/main.js](../../assets/templates/Outpost/scripts/main.js)
- [assets/templates/Outpost/scripts/mission.d.ts](../../assets/templates/Outpost/scripts/mission.d.ts)
- [assets/templates/Outpost/scripts/rules.js](../../assets/templates/Outpost/scripts/rules.js)
- [tools/terrain/author.py](../../tools/terrain/author.py)
- [tools/terrain/grid.py](../../tools/terrain/grid.py)
- [tools/terrain/materials.py](../../tools/terrain/materials.py)
- [tools/terrain/roads.py](../../tools/terrain/roads.py)
- [tools/terrain/test_terrain.py](../../tools/terrain/test_terrain.py)

## User interface · 7

- [src/range/free_camera.hpp](../../src/range/free_camera.hpp)
- [src/range/interaction_view.hpp](../../src/range/interaction_view.hpp)
- [src/range/inventory_menu.hpp](../../src/range/inventory_menu.hpp)
- [src/range/inventory_sheet.hpp](../../src/range/inventory_sheet.hpp)
- [src/range/lettering.hpp](../../src/range/lettering.hpp)
- [src/range/panel_canvas.hpp](../../src/range/panel_canvas.hpp)
- [src/range/self_view.hpp](../../src/range/self_view.hpp)

## Vehicles · 4

- [src/range/cabin.hpp](../../src/range/cabin.hpp)
- [src/range/crew.hpp](../../src/range/crew.hpp)
- [src/range/vehicle.cpp](../../src/range/vehicle.cpp)
- [src/range/vehicle.hpp](../../src/range/vehicle.hpp)

## Vendored dependencies · 4

- [third_party/Jolt-5.3.0.zip](../../third_party/Jolt-5.3.0.zip)
- [third_party/Jolt-LICENSE.txt](../../third_party/Jolt-LICENSE.txt)
- [third_party/quickjs-LICENSE.txt](../../third_party/quickjs-LICENSE.txt)
- [third_party/quickjs-ng-0.19.0.zip](../../third_party/quickjs-ng-0.19.0.zip)

## Weapons and effects · 6

- [src/range/effects.hpp](../../src/range/effects.hpp)
- [src/range/particles.hpp](../../src/range/particles.hpp)
- [src/range/projectiles.hpp](../../src/range/projectiles.hpp)
- [src/range/rifle.hpp](../../src/range/rifle.hpp)
- [src/range/score.hpp](../../src/range/score.hpp)
- [src/range/smoke.hpp](../../src/range/smoke.hpp)

## Yard fixture · 3

- [src/yard/view.hpp](../../src/yard/view.hpp)
- [src/yard/windows.cpp](../../src/yard/windows.cpp)
- [src/yard/world.hpp](../../src/yard/world.hpp)
