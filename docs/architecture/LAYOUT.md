# Final source layout

[Delivery milestones](../ROADMAP.md) · [Master design](../MASTER_DESIGN.md) · [Existing implementation inventory](AUDIT_SCOPE.md)

The layout began with 154 comment-only files. M01 implements metrics.hpp and baseline.cpp and reuses the existing session, renderer and launcher. M02 implements [memory.hpp](../../src/engine/core/memory.hpp), [delivery.hpp](../../src/range/delivery.hpp) and retention.cpp alongside the existing worker and streaming owners. M03 integrates [lifetime and clock](../../src/engine/runtime/session.hpp), [session bindings](../../src/range/bindings.hpp), [worker limits](../../src/engine/core/worker_budget.hpp), the four public headers and isolation.cpp. The [stage record](../results/m03.md) maps the remaining responsibilities to existing owners. M04 puts the shared definitions in [control.hpp](../../src/game/characters/control.hpp), [actions.hpp](../../src/game/characters/actions.hpp) and [admission.hpp](../../src/engine/network/admission.hpp). [Simulation](../../src/range/simulation.hpp) binds the existing owners. [Authority tests](../../tests/acceptance/authority.cpp) exercise the resulting paths. M05 uses [disclosure.cpp](../../tests/acceptance/disclosure.cpp) for visibility and recovery. M06 implements [crowds.cpp](../../tests/acceptance/crowds.cpp) and keeps spatial ownership in [Sight](../../src/range/sight.hpp), [Actors](../../src/range/actors.hpp), [Queries](../../src/range/queries.hpp) and the [Jolt adapter](../../src/range/vehicle.cpp). Each remaining placeholder describes a responsibility, consumer, dependency, verification goal and first milestone. The references beside each group are working code or earlier examples to inspect before moving anything. A location in this layout does not imply a new library, dedicated thread or independent executable.

M07 uses [campaign.hpp](../../src/engine/persistence/campaign.hpp) for scheduling and copies, [state.hpp](../../src/engine/persistence/state.hpp) for live records, [storage.hpp](../../src/engine/persistence/storage.hpp) for publication and [profile.hpp](../../src/engine/persistence/profile.hpp) for mission policy. Ground, weather and Jolt keep their existing implementation owners. See [verified scope](../results/m07.md) before relying on planned files.

## How to read the boundaries

- **Applications** compose services. The server must be able to run without presentation devices. The player hosts the integrated Creator.
- **Engine** provides reusable operations. Public headers describe the contracts used by authorised bindings. Installing content never grants native code access.
- **Game** applies domain rules. A selected provider uses those operations through the same public contracts available to community authors. Game-specific identities and mission choices live in packages.
- **Creator** edits public sources. Its simulation preview owns a separate session. Runtime sessions never depend on an editor.
- **Packages** contains future mission source examples. They are unmounted until a real manifest and tests exist. Physical source folders do not define virtual asset names.
- **Acceptance** describes the result that must be proven. Existing tests remain executable while these files are still plans.

The current [stock source records](../../assets), [Meridia sources](../../assets/maps/bothnia), [templates](../../assets/templates), [build tools](../../tools), [dependencies](../../third_party) and [diagnostic game](../../src/range) stay in place. Keep the existing official assets and toolchain as the starting sources. Keep the checked-in compatibility export verified with the source. Do not hand-maintain duplicate manifests, empty binary resources, generated shaders, player saves or mod installations in version control.

## Browse by responsibility

### [src/apps](../../src/apps)

Compose the player, dedicated host, Creator and diagnostic entry points. Start with [windows.cpp](../../src/range/windows.cpp), [server.cpp](../../src/range/server.cpp), [probe.cpp](../../src/probe.cpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M01 | [player.cpp](../../src/apps/player.cpp) | Compose one playable client and optional local authority |
| M01 | [server.cpp](../../src/apps/server.cpp) | Run the dedicated authority with no graphics or audio device |
| M09 | [creator.cpp](../../src/apps/creator.cpp) | Open the integrated workspaces beside an isolated preview |
| M01 | [diagnostics.cpp](../../src/apps/diagnostics.cpp) | Run isolated benchmark and replay scenarios |

### [src/engine/platform](../../src/engine/platform)

Keep operating system calls and devices out of the simulation. Start with [windows.cpp](../../src/range/windows.cpp), [audio_windows.hpp](../../src/range/audio_windows.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M01 | [windows.cpp](../../src/engine/platform/windows.cpp) | Adapt Windows lifetime, input and device events |
| M01 | [linux.cpp](../../src/engine/platform/linux.cpp) | Adapt Linux lifetime and clocks for client and headless sessions |
| M01 | [storage.cpp](../../src/engine/platform/storage.cpp) | Read and publish local files through bounded asynchronous requests |
| M04 | [input.cpp](../../src/engine/platform/input.cpp) | Translate keyboard, mouse, controllers and HOTAS into device-independent intent |

### [src/engine/diagnostics](../../src/engine/diagnostics)

Observe the game with bounded overhead and opt-in recordings. Start with [performance.hpp](../../src/range/performance.hpp), [benchmark.hpp](../../src/range/benchmark.hpp), [replay.hpp](../../src/range/replay.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M01 | [metrics.hpp](../../src/engine/diagnostics/metrics.hpp) | Define workload, timing and memory counters with units |
| M01 | [profiler.cpp](../../src/engine/diagnostics/profiler.cpp) | Aggregate bounded frame, tick and queue samples per system and package |
| M01 | [replay.cpp](../../src/engine/diagnostics/replay.cpp) | Capture accepted commands and compare committed outcomes on request |
| M01 | [benchmarks.cpp](../../src/engine/diagnostics/benchmarks.cpp) | Drive Small through Stress with a fixed workload description |

### [src/engine/core](../../src/engine/core)

Share identity, memory and work management. Start with [entities.hpp](../../src/entities.hpp), [batch.hpp](../../src/batch.hpp), [stages.hpp](../../src/stages.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M02 | [identity.hpp](../../src/engine/core/identity.hpp) | Distinguish persistent identity from reusable runtime handles |
| M02 | [memory.cpp](../../src/engine/core/memory.cpp) | Account for persistent, streamed, pinned and temporary memory |
| M02 | [work.cpp](../../src/engine/core/work.cpp) | Dispatch independent batches or run small ranges inline |
| M02 | [queues.cpp](../../src/engine/core/queues.cpp) | Bound queued work by bytes, age and priority |

### [src/engine/runtime](../../src/engine/runtime)

Own world lifetime, time and the order of committed changes. Start with [fixed_step.hpp](../../src/fixed_step.hpp), [changes.hpp](../../src/changes.hpp), [session.hpp](../../src/range/session.hpp), [simulation.hpp](../../src/range/simulation.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M03 | [session.cpp](../../src/engine/runtime/session.cpp) | Own startup, pause, restart and shutdown for one isolated world |
| M03 | [clock.cpp](../../src/engine/runtime/clock.cpp) | Advance fixed simulation time and expose unpaid tick debt |
| M03 | [tick.cpp](../../src/engine/runtime/tick.cpp) | Order validation, immediate physical consequences and publication |
| M03 | [entities.cpp](../../src/engine/runtime/entities.cpp) | Group active component records independently of cold metadata |
| M03 | [events.cpp](../../src/engine/runtime/events.cpp) | Deliver ordered changes and retire consumed transient records |
| M03 | [deadlines.cpp](../../src/engine/runtime/deadlines.cpp) | Wake due work on time or on a relevant change |
| M03 | [random.cpp](../../src/engine/runtime/random.cpp) | Track reproducible gameplay streams by subject and system |

### [src/engine/public](../../src/engine/public)

Describe contracts exposed through approved bindings and tools. Start with [assembly.hpp](../../src/content/assembly.hpp), [capabilities.hpp](../../src/range/capabilities.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M03 | [components.hpp](../../src/engine/public/components.hpp) | Describe shared definitions, instance fields, tags and typed connections |
| M03 | [providers.hpp](../../src/engine/public/providers.hpp) | Define disabled, selected and extension behaviour per capability |
| M03 | [commands.hpp](../../src/engine/public/commands.hpp) | Describe requests, permissions, revision checks and outcomes |
| M03 | [queries.hpp](../../src/engine/public/queries.hpp) | Describe bulk lookups, disclosure rules and revision-bound pages |
| M09 | [scripting.hpp](../../src/engine/public/scripting.hpp) | Describe authority, scope, errors and cost for public operations |

### [src/engine/content](../../src/engine/content)

Resolve and prepare official and community packages once per profile. Start with [catalog.hpp](../../src/content/catalog.hpp), [content.hpp](../../src/range/content.hpp), [package_game.py](../../tools/package_game.py).

| First work | File | Responsibility |
| --- | --- | --- |
| M03 | [catalogue.cpp](../../src/engine/content/catalogue.cpp) | Resolve namespaced definitions to compact handles once |
| M03 | [mounts.cpp](../../src/engine/content/mounts.cpp) | Expose enabled sources under a single virtual Assets tree |
| M03 | [dependencies.cpp](../../src/engine/content/dependencies.cpp) | Resolve providers, versions, conflicts and package locks |
| M03 | [assemblies.cpp](../../src/engine/content/assemblies.cpp) | Compile reusable components, subassemblies and typed connections |
| M09 | [compiler.cpp](../../src/engine/content/compiler.cpp) | Build changed resources through one public pipeline |
| M07 | [archives.cpp](../../src/engine/content/archives.cpp) | Read independently indexed resources and deduplicate shared data |
| M09 | [distribution.cpp](../../src/engine/content/distribution.cpp) | Integrate local installs, Workshop and consented session downloads |

### [src/engine/network](../../src/engine/network)

M05 integrates [public policy](../../src/engine/network/visibility.hpp), [observations](../../src/range/observations.hpp), [applied baselines](../../src/range/replica_history.hpp), [the session](../../src/range/lan.hpp) and [disclosure checks](../../tests/acceptance/disclosure.cpp). See [evidence](../results/m05.md). The planned .cpp paths below remain placeholders.

Filter what each peer can receive and deliver it in time. Start with [lan.hpp](../../src/range/lan.hpp), [replication.hpp](../../src/range/replication.hpp), [prediction.hpp](../../src/range/prediction.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M05 | [transport.cpp](../../src/engine/network/transport.cpp) | Carry bounded messages across local, LAN and remote connections |
| M04 | [admission.cpp](../../src/engine/network/admission.cpp) | Validate compatibility, permissions and temporary profiles before joining |
| M05 | [visibility.cpp](../../src/engine/network/visibility.cpp) | Filter individual fields and entities before encoding |
| M05 | [replication.cpp](../../src/engine/network/replication.cpp) | Deliver authorised baselines, ordered transactions and deltas |
| M05 | [prediction.cpp](../../src/engine/network/prediction.cpp) | Reconcile permitted movement and vehicle inputs |
| M05 | [continuity.cpp](../../src/engine/network/continuity.cpp) | Handle disconnect, rejoin and late arrival from a consistent revision |
| M05 | [administration.cpp](../../src/engine/network/administration.cpp) | Apply authorised host settings, moderation and session policies |

### [src/engine/physics](../../src/engine/physics)

Compute contacts and physical response on authoritative data. Start with [spatial.hpp](../../src/spatial.hpp), [queries.hpp](../../src/range/queries.hpp), [vehicle.cpp](../../src/range/vehicle.cpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M06 | [spatial.cpp](../../src/engine/physics/spatial.cpp) | Find nearby candidates across cell boundaries |
| M06 | [collision.cpp](../../src/engine/physics/collision.cpp) | Resolve precise shape, sweep, clearance and support queries |
| M06 | [bodies.cpp](../../src/engine/physics/bodies.cpp) | Advance rigid bodies, contacts and constraints |
| M06 | [terrain.cpp](../../src/engine/physics/terrain.cpp) | Refresh only modified collision samples and required seams |
| M08 | [connections.cpp](../../src/engine/physics/connections.cpp) | Apply breakage, detachment and support changes atomically |

### [src/engine/world](../../src/engine/world)

Own geographic identity and regional simulation data. Start with [world.hpp](../../src/range/world.hpp), [meridia.hpp](../../src/range/meridia.hpp), [road_network.hpp](../../src/range/road_network.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M07 | [coordinates.hpp](../../src/engine/world/coordinates.hpp) | Keep durable positions independent of local rendering origins |
| M07 | [map.cpp](../../src/engine/world/map.cpp) | Expose immutable geography, roads, rooms and access points |
| M07 | [streaming.cpp](../../src/engine/world/streaming.cpp) | Prioritise required simulation data independently of presentation |
| M07 | [regions.cpp](../../src/engine/world/regions.cpp) | Move identities and their attachments between regional stores |
| M07 | [terrain.cpp](../../src/engine/world/terrain.cpp) | Combine underlying material, permanent shape and temporary cover |
| M07 | [edits.cpp](../../src/engine/world/edits.cpp) | Record authorised construction, clearing and reshaping |
| M07 | [calendar.cpp](../../src/engine/world/calendar.cpp) | Advance calendar and seasonal time independently of solver cadence |

### [src/engine/persistence](../../src/engine/persistence)

Store a recoverable revision without altering published sources. Start with [mission_progress.hpp](../../src/range/mission_progress.hpp), [soil.hpp](../../src/range/soil.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M07 | [checkpoints.cpp](../../src/engine/persistence/checkpoints.cpp) | Capture a complete committed revision or selected mission state |
| M07 | [regions.cpp](../../src/engine/persistence/regions.cpp) | Persist sparse regional edits and compact obsolete history |
| M07 | [migration.cpp](../../src/engine/persistence/migration.cpp) | Validate compatible conversions and fork independent campaigns |
| M07 | [retention.cpp](../../src/engine/persistence/retention.cpp) | Apply mission cleanup and recovery policies |

### [src/engine/scripts](../../src/engine/scripts)

Run sandboxed helpers and charge work to their caller. Start with [mission_script.cpp](../../src/range/mission_script.cpp), [mission_orders.hpp](../../src/range/mission_orders.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M09 | [runtime.cpp](../../src/engine/scripts/runtime.cpp) | Run embedded JavaScript in a bounded session context |
| M09 | [bindings.cpp](../../src/engine/scripts/bindings.cpp) | Expose typed public operations and provider extensions |
| M09 | [events.cpp](../../src/engine/scripts/events.cpp) | Dispatch subscriptions, zone changes and named timers when due |
| M09 | [state.cpp](../../src/engine/scripts/state.cpp) | Capture declared variables, objectives and ongoing script state |
| M09 | [modules.cpp](../../src/engine/scripts/modules.cpp) | Resolve editable mission helpers and their dependencies once |

### [src/game/characters](../../src/game/characters)

Share actions and physical limits across all controllers. Start with [actors.hpp](../../src/range/actors.hpp), [participant.hpp](../../src/range/participant.hpp), [physiology.hpp](../../src/range/physiology.hpp), [rescue.hpp](../../src/range/rescue.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M04 | [control.cpp](../../src/game/characters/control.cpp) | Assign control to a character independently of its identity |
| M04 | [movement.cpp](../../src/game/characters/movement.cpp) | Apply stance, traversal, leaning and physical movement |
| M04 | [actions.cpp](../../src/game/characters/actions.cpp) | Validate, reserve and interrupt shared physical actions |
| M04 | [interactions.cpp](../../src/game/characters/interactions.cpp) | Find available actions and part anchors for the acting character |
| M08 | [capabilities.cpp](../../src/game/characters/capabilities.cpp) | Combine effort, exposure, morale and injury into usable abilities |
| M08 | [injury.cpp](../../src/game/characters/injury.cpp) | Track local wounds, function, consciousness and death |
| M08 | [care.cpp](../../src/game/characters/care.cpp) | Support examination, self-treatment and assistance |
| M08 | [rescue.cpp](../../src/game/characters/rescue.cpp) | Coordinate consent, dragging, carrying and emergency release |

### [src/game/equipment](../../src/game/equipment)

Maintain item locations and apply equipment actions. Start with [equipment.hpp](../../src/range/equipment.hpp), [inventory.hpp](../../src/range/inventory.hpp), [projectiles.hpp](../../src/range/projectiles.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M08 | [inventory.cpp](../../src/game/equipment/inventory.cpp) | Maintain one owning location per physical item |
| M08 | [capacity.cpp](../../src/game/equipment/capacity.cpp) | Evaluate specialised pouches, mounts, mass and volume |
| M08 | [ammunition.cpp](../../src/game/equipment/ammunition.cpp) | Move ordered cartridges between compatible stores |
| M08 | [weapons.cpp](../../src/game/equipment/weapons.cpp) | Drive attachments, chamber, reload and firing state |
| M08 | [projectiles.cpp](../../src/game/equipment/projectiles.cpp) | Advance physical trajectories and resolve first contact |

### [src/game/vehicles](../../src/game/vehicles)

Model connected parts, occupants and forces. Start with [vehicle.hpp](../../src/range/vehicle.hpp), [crew.hpp](../../src/range/crew.hpp), [cabin.hpp](../../src/range/cabin.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M08 | [assembly.cpp](../../src/game/vehicles/assembly.cpp) | Bind authored mechanical sections and controls per instance |
| M08 | [crew.cpp](../../src/game/vehicles/crew.cpp) | Resolve access routes, seats, stations and shared control groups |
| M08 | [powertrain.cpp](../../src/game/vehicles/powertrain.cpp) | Propagate available power, fuel and heat through connected parts |
| M08 | [ground.cpp](../../src/game/vehicles/ground.cpp) | Apply wheel, suspension, steering and automatic drivetrain forces |
| M08 | [damage.cpp](../../src/game/vehicles/damage.cpp) | Resolve local component failures and detached sections |
| M08 | [service.cpp](../../src/game/vehicles/service.cpp) | Handle cargo, configuration, replenishment and in-place repairs |
| M11 | [flight.cpp](../../src/game/vehicles/flight.cpp) | Compute forces and moments on authored aircraft surfaces |
| M11 | [rotors.cpp](../../src/game/vehicles/rotors.cpp) | Connect rotor lift and torque to available power and controls |
| M11 | [avionics.cpp](../../src/game/vehicles/avionics.cpp) | Expose authorised instrument, navigation and autopilot functions |
| M11 | [flight_operations.cpp](../../src/game/vehicles/flight_operations.cpp) | Coordinate refuelling, external loads, bay clearance and emergency escape |

### [src/game/environment](../../src/game/environment)

Change material conditions, objects and physical visibility. Start with [weather.hpp](../../src/range/weather.hpp), [soil.hpp](../../src/range/soil.hpp), [object_physics.hpp](../../src/range/object_physics.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M07 | [weather.cpp](../../src/game/environment/weather.cpp) | Advance weather cells, wind and moving fronts |
| M07 | [surfaces.cpp](../../src/game/environment/surfaces.cpp) | Apply traffic, drainage, freezing, snowfall and thaw |
| M07 | [vegetation.cpp](../../src/game/environment/vegetation.cpp) | Track standing, fallen, cleared and recovering vegetation |
| M08 | [objects.cpp](../../src/game/environment/objects.cpp) | Handle hinged, sliding, carried and placed objects |
| M08 | [destruction.cpp](../../src/game/environment/destruction.cpp) | Resolve structural support, openings, collapse and rubble |
| M08 | [hazards.cpp](../../src/game/environment/hazards.cpp) | Apply blast pressure, fragments, fire and environmental consequences |
| M08 | [obscurants.cpp](../../src/game/environment/obscurants.cpp) | Expose shared smoke and dust conditions to permitted sensors |

### [src/game/communications](../../src/game/communications)

Determine who can exchange speech and reports. Start with [audio_events.hpp](../../src/range/audio_events.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M08 | [channels.cpp](../../src/game/communications/channels.cpp) | Determine valid voice, gesture, intercom and radio paths |
| M08 | [reports.cpp](../../src/game/communications/reports.cpp) | Deliver authorised observations to recipients |

### [src/game/mission](../../src/game/mission)

Coordinate public mission rules and lifecycle. Start with [content.hpp](../../src/range/content.hpp), [mission_progress.hpp](../../src/range/mission_progress.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M09 | [lifecycle.cpp](../../src/game/mission/lifecycle.cpp) | Coordinate mission selection, setup, parameters and play |
| M09 | [roles.cpp](../../src/game/mission/roles.cpp) | Manage faction, role, spawn and reassignment requests |
| M09 | [objectives.cpp](../../src/game/mission/objectives.cpp) | Track public objective changes and private mission progress |

### [src/game/ui](../../src/game/ui)

Show only permitted state and submit requests. Start with [shell.hpp](../../src/range/shell.hpp), [inventory_sheet.hpp](../../src/range/inventory_sheet.hpp), [interaction_view.hpp](../../src/range/interaction_view.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M09 | [shell.cpp](../../src/game/ui/shell.cpp) | Select play, profiles, missions, saves, accessibility and settings |
| M09 | [mission.cpp](../../src/game/ui/mission.cpp) | Present lobby, optional parameters, custom HUD and play |
| M09 | [interaction.cpp](../../src/game/ui/interaction.cpp) | Display selectable actions over the relevant physical part |
| M09 | [inventory.cpp](../../src/game/ui/inventory.cpp) | Show the player body, actual item models and supported transfers |
| M09 | [game_master.cpp](../../src/game/ui/game_master.cpp) | Apply permitted live changes independently of author editing |

### [src/game/ai](../../src/game/ai)

Select and execute explainable behaviour using perceived information. Start with [mission_orders.hpp](../../src/range/mission_orders.hpp), [actors.hpp](../../src/range/actors.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M11 | [perception.cpp](../../src/game/ai/perception.cpp) | Determine observations from sight, hearing and authorised sensors |
| M11 | [memory.cpp](../../src/game/ai/memory.cpp) | Track the origin, age and confidence of knowledge |
| M11 | [decisions.cpp](../../src/game/ai/decisions.cpp) | Select goals and actions through replaceable decision stages |
| M11 | [orders.cpp](../../src/game/ai/orders.cpp) | Manage autonomous, directed, strict, scripted and passive control |
| M11 | [navigation.cpp](../../src/game/ai/navigation.cpp) | Plan and revise routes for individuals and vehicles |
| M11 | [execution.cpp](../../src/game/ai/execution.cpp) | Drive the same commands as a human controller |
| M11 | [groups.cpp](../../src/game/ai/groups.cpp) | Coordinate teams, higher command and task allocation |
| M11 | [civilians.cpp](../../src/game/ai/civilians.cpp) | Maintain optional homes, occupations, relationships and routines |

### [src/creator](../../src/creator)

Use one project and six integrated workspaces for every author. Start with [Creator.html](../../tools/Creator.html), [pack_gltf.py](../../tools/pack_gltf.py), [author.py](../../tools/terrain/author.py).

| First work | File | Responsibility |
| --- | --- | --- |
| M09 | [project.cpp](../../src/creator/project.cpp) | Coordinate shared selection, layers, undo and autosave |
| M09 | [mission.cpp](../../src/creator/mission.cpp) | Author optional positions, areas, routes and parameters in a blank mission |
| M09 | [world.cpp](../../src/creator/world.cpp) | Edit map sources and explicit variants |
| M09 | [assets.cpp](../../src/creator/assets.cpp) | Edit presets, attachments, typed connections and model fitting |
| M09 | [packages.cpp](../../src/creator/packages.cpp) | Manage dependency locks, install sources, profiles and export reports |
| M09 | [inspector.cpp](../../src/creator/inspector.cpp) | Explain authorised AI choices, events, memory and timing |
| M09 | [functions.cpp](../../src/creator/functions.cpp) | Browse documented functions and include editable sources |
| M09 | [preview.cpp](../../src/creator/preview.cpp) | Start isolated solo and multi-client tests with local-only reload |

### [src/engine/presentation](../../src/engine/presentation)

Extract shared views and present body motion and audio. Start with [frame.hpp](../../src/range/frame.hpp), [animation.hpp](../../src/range/animation.hpp), [sound.hpp](../../src/range/sound.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M10 | [extract.cpp](../../src/engine/presentation/extract.cpp) | Publish immutable presentation data from committed changes |
| M10 | [camera.cpp](../../src/engine/presentation/camera.cpp) | Choose body, vehicle, spectator and permissioned free views |
| M10 | [animation.cpp](../../src/engine/presentation/animation.cpp) | Derive consistent body, hand and equipment poses |
| M10 | [audio.cpp](../../src/engine/presentation/audio.cpp) | Mix spatial sounds, delayed cues and obstruction |
| M10 | [voice.cpp](../../src/engine/presentation/voice.cpp) | Capture and play authorised speech with user controls |

### [src/engine/render](../../src/engine/render)

Choose visible resources independently of gameplay activity. Start with [landscape.hpp](../../src/range/landscape.hpp), [smoke.hpp](../../src/range/smoke.hpp), [frame.hpp](../../src/range/frame.hpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M10 | [frame.hpp](../../src/engine/render/frame.hpp) | Describe the common scene, authorised views and fixed quality settings |
| M10 | [visibility.cpp](../../src/engine/render/visibility.cpp) | Cull and group instances for each authorised view |
| M10 | [landscape.cpp](../../src/engine/render/landscape.cpp) | Stream terrain detail, vegetation and water meshes |
| M10 | [materials.cpp](../../src/engine/render/materials.cpp) | Bind authored textures and visible surface contamination |
| M10 | [lighting.cpp](../../src/engine/render/lighting.cpp) | Compute daylight, local lights and cached shadow coverage |
| M10 | [views.cpp](../../src/engine/render/views.cpp) | Schedule optics, thermal sensors and vehicle camera targets |
| M10 | [particles.cpp](../../src/engine/render/particles.cpp) | Present independent impact and environmental effects |
| M10 | [volumes.cpp](../../src/engine/render/volumes.cpp) | Represent separated smoke sources and atmospheric scattering |

### [src/engine/render/vulkan](../../src/engine/render/vulkan)

Submit gameplay, live menu and offscreen frames with the same Vulkan 1.3 renderer. Start with [vulkan_device.hpp](../../src/range/vulkan_device.hpp) and [vulkan_renderer.hpp](../../src/range/vulkan_renderer.hpp). Compare matched captures with [range_vk.cpp](../../tests/range_vk.cpp) and [scenic.cpp](../../tests/scenic.cpp). Measure device costs on target hardware.

| First work | File | Responsibility |
| --- | --- | --- |
| M10 | [device.cpp](../../src/engine/render/vulkan/device.cpp) | Own graphics device, window surfaces and resource lifetime |
| M10 | [resources.cpp](../../src/engine/render/vulkan/resources.cpp) | Manage resident buffers, textures and uploads |
| M10 | [passes.cpp](../../src/engine/render/vulkan/passes.cpp) | Record and submit visible passes with timestamps |

### [src/engine/render/shaders](../../src/engine/render/shaders)

Shade fixed-profile views with shared material rules. The [shader build](../../tests/vulkan_shaders.py) reads the [uniform layout](../../src/range/uniforms.glsl), [vertex](../../src/range/ridge.vert) and [fragment](../../src/range/ridge.frag) stages, [smoke](../../src/range/smoke.glsl) and [atmosphere](../../src/range/volume.glsl). It also compiles [cutout shadows](../../src/range/branches.frag) and [crown projection](../../src/range/crowns.comp). Generated SPIR-V and the C++ uniform layout stay in the build directory.

| First work | File | Responsibility |
| --- | --- | --- |
| M10 | [surface.glsl](../../src/engine/render/shaders/surface.glsl) | Shade terrain, vegetation, equipment and vehicles consistently |
| M10 | [lighting.glsl](../../src/engine/render/shaders/lighting.glsl) | Evaluate light, shadow and sensor responses |
| M10 | [volume.glsl](../../src/engine/render/shaders/volume.glsl) | Integrate visible media at bounded sample cost |

### [packages/training/scripts](../../packages/training/scripts)

Exercise basic mission authoring with public calls. Start with [main.js](../../assets/templates/Outpost/scripts/main.js).

| First work | File | Responsibility |
| --- | --- | --- |
| M11 | [main.js](../../packages/training/scripts/main.js) | Demonstrate a simple mission with editable objectives |

### [packages/territorial_warfare/scripts](../../packages/territorial_warfare/scripts)

Keep territory rules and mission options editable. Start with [rules.js](../../assets/templates/Outpost/scripts/rules.js).

| First work | File | Responsibility |
| --- | --- | --- |
| M11 | [main.js](../../packages/territorial_warfare/scripts/main.js) | Coordinate the territory scenario through public mission operations |
| M11 | [territory.js](../../packages/territorial_warfare/scripts/territory.js) | Keep objective ownership and capture rules inside the mission |
| M11 | [parameters.js](../../packages/territorial_warfare/scripts/parameters.js) | Expose optional mission parameters through the normal UI contract |

### [tests/acceptance](../../tests/acceptance)

Verify each milestone through existing and extended regression runners. Start with [build.py](../../tests/build.py), [participants.cpp](../../tests/participants.cpp), [regions.cpp](../../tests/regions.cpp), [content_parity.cpp](../../tests/content_parity.cpp).

| First work | File | Responsibility |
| --- | --- | --- |
| M01 | [baseline.cpp](../../tests/acceptance/baseline.cpp) | Compare equal work across performance profiles |
| M02 | [retention.cpp](../../tests/acceptance/retention.cpp) | Exercise changing inputs, resets, impact storms and delayed readers |
| M03 | [isolation.cpp](../../tests/acceptance/isolation.cpp) | Restart and overlap differently configured sessions |
| M04 | [authority.cpp](../../tests/acceptance/authority.cpp) | Compare actors under local, AI, guest and dedicated control |
| M05 | [disclosure.cpp](../../tests/acceptance/disclosure.cpp) | Inspect authorised snapshot fields and incremental delivery |
| M06 | [crowds.cpp](../../tests/acceptance/crowds.cpp) | Compare broad phase and direct queries with moving populations |
| M07 | [campaign.cpp](../../tests/acceptance/campaign.cpp) | Cross regions, save, reconnect and fork after weather and terrain changes |
| M08 | [components.cpp](../../tests/acceptance/components.cpp) | Exercise model-free items, people, connected parts and damage |
| M09 | [creator.cpp](../../tests/acceptance/creator.cpp) | Export, reload and play a mission with local helpers and UI |
| M10 | [presentation.cpp](../../tests/acceptance/presentation.cpp) | Compare views, audio cues and renderer outputs |
| M11 | [combined_arms.cpp](../../tests/acceptance/combined_arms.cpp) | Validate full missions from independent providers |
