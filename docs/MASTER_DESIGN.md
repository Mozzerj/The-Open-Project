# The Open Project · Master Design v2

**30 December 2026 · Content organisation.** The owner requires official work to follow
the same authoring and compilation workflow as community packages. See §4.1 and
the [public standard](CONTENT_STANDARD.md). The [current review](architecture/REVIEW_2026_12_30.md)
distinguishes implementation gaps from approved requirements.

26 December 2026 · Final specification · Approved requirements §§1–13 · Phase 14 recommendations accepted

This is the current design for the subjects below. It describes what the game must support. The [handover](HANDOVER.md) records what actually works. Latest explicit owner corrections take precedence, followed by this design, accepted engineering decisions and verified behaviour. Use the [Phase 15 roadmap](ROADMAP.md) for delivery and acceptance checks. For unreviewed subjects retain v0.3 with its §§17–20 corrections. Earlier R001 proposals yield to this document where they differ. Design approval alone does not start implementation.

**Windows distribution.** One build ships the game with solo and network play,
a dedicated server and the same content pipeline for official and community
packages. Start in borderless fullscreen by default, respect saved display
preferences and retain one window through menus, loading and play. Keep
diagnostic launchers and benchmark fixtures separate from distribution.


**Local free camera.** Keep detached inspection separate from character,
vehicle and pilot input. Start at 5 m/s with a 3× boost, 1.2× speed steps
and 0.0011 radians per mouse count. Preserve existing bindings, local-flight
permissions and the 20 m/s unit for mission ceilings.

**Character development.** Begin with Sandbox, a playable 1 km square flat
reference world in the shared package catalogue. Keep Meridia available.
Provide fixed neutral daylight, a metre grid, scale references, walls, stairs,
ramps and local free flight. Use this setting to evaluate one original woodland
infantryman first. Use simple placeholders with correct dimensions,
joint bindings and attachment points. Leave model refinement to artists. Defer the endless combat mission until the
character foundation is ready.

**Menu presentation.** Support both still images and live local package scenes.
Use one layout and visual style across Home, Play, Content, Settings and
Loading. Keep controls at native resolution, independent of background quality
and rate. Use the same bounds for selection and drawing.
Winter Convoy is the packaged default. Indicate loading and disabled motion.
Report live scene failures with the failed step and reason, then keep the menu usable.
A fixed camera is the default. Allow authored movement and a motion switch.
Continue behind small pages, pause behind large browsers and when inactive.
Compile backgrounds as local missions with the same public packages,
world builders, mission scripting runtime, environment, vehicle solver and
projectile queries as gameplay. Run live at a default 60 FPS render target with normal fixed simulation ticks. Stream actual maps around the camera. Share roster, crew, route and convoy orders with playable missions. Suspend hidden scenes and retire them before launch. Never record or cache replays for menu use.
Keep backgrounds out of Play, multiplayer, campaigns and persistent state. The first [live composition](MENU_SCENES.md) is Winter Ambush.
Winter Convoy looks down the snowy track from behind two BTRs travelling
forward. There is no infantry or withdrawal. Fire from an off-screen
PKM-style source uses the normal live projectile system and spatial audio.
Winter Ambush retains its single-carrier retreat. Author driving inputs,
timing, sound and effect bindings in the public package system.

## 1. Game and priorities

Build a complete, free, source-available military simulation sandbox for single-player, hosted co-op and multiplayer, including persistent dedicated worlds. Modern and Cold War combined arms, civilians and command are the starting point. Meridia is the first official island, a fictional northern Baltic setting near Finland with changing seasons on one map. Creators should be able to build a civilian aviation simulation with the same tools.

When goals compete, prioritise smooth, stable and scalable play, then a complete enjoyable game, creator freedom, a consistent persistent world, realism that changes decisions, presentation and finally content quantity. Keep complexity proportionate to the benefit. Prove the platform with a simple training or free-roam mission and a combined-arms territorial warfare mission towards the end. No mandatory campaign.

Simulate the behaviour that matters to gameplay using the least computationally expensive method that achieves the required result. Define the outcomes first, then verify them and measure total cost on representative workloads. Apply this across the engine, game and public systems. Preserve fairness, persistence and shared authority. Discuss changes to agreed behaviour before implementation.

| Owner | Responsibility |
| --- | --- |
| Engine | Reusable simulation, authority, storage, presentation and public interfaces. Deeper native changes use separate source builds. |
| Packages | Official and community authors supply content, systems and public APIs through the same tools and permissions. Official examples must be replaceable. |
| Mission | Select a map, packages, rules and providers. Use sandboxed scripts and permitted world edits. Save changes per campaign while preserving the published map. |

For each switchable system the profile selects disabled or one compatible provider. Extensions may coexist with it. For example, a mission may disable weather, drive an exposed weather API or select a different implementation supplied by a mod. A required capability must resolve before play. Clients cannot change authoritative rules for advantage.

## 2. Performance and scale

Target Windows and Linux on SSD, portable installs and a dedicated server that needs no GPU. Test hosting and playing together. Current minimum target is a Ryzen 7 2700X, GTX 1660 6 GB and **8 GB installed system RAM** at native 1080p, 60 FPS on Standard. Work towards Large on that machine. Recommended target is a Ryzen 5 5600, RTX 3060 and 16 GB RAM at native 1080p, 100 FPS on Large. These are goals requiring measured proof.

| Workload | Players | Active AI | Ground vehicles | Aircraft | Persistent objects | View km |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Small | 1–8 | 30 | 5 | 1 | 2,000 | 3 |
| Standard | 32 | 100 | 20 | 6 | 10,000 | 5 |
| Large | 64 | 200 | 50 | 12 | 50,000 | 10 |
| Stress | 128 | 500 | 150 | 30 | 200,000 | 20 |

These scenarios set no hard population or map limits. Aim for infantry views of 5 km, ground vehicles 8 km and aircraft 20 km, extending to the whole map where practical. Scale presentation fairly. Preserve gameplay accuracy off camera and at distance. Never replace distant participants with statistical outcomes. Long-running campaigns must keep working memory bounded over months and years.

Profile CPU, GPU, memory, storage and scripts under equivalent loads on clients, hosts and headless servers. Record frame and tick times at p50, p95 and p99, worst consecutive misses, simulation backlog, RAM, VRAM, I/O and completed work. Check cold and warm runs, heavy mods and long sessions. The current 100 Hz simulation is an implementation choice. Final pass thresholds beyond the targets above remain open.

### Graphics targets · 1 January 2027

The additional targets below use native 1920 × 1080. Keep the minimum
and recommended workload targets above. Record graphics preset and
simulation workload separately. The new targets still need matched
hardware tests. A preset name alone establishes no AI or player count.

| Hardware | Graphics setting | Target FPS | Time per frame |
| --- | --- | ---: | ---: |
| Ryzen AI 7 350, Radeon 860M | Low | 60 | 16.67 ms |
| Ryzen 7 2700X, RTX 3060 Ti | Standard | 120 | 8.33 ms |
| Ryzen 7 2700X, RTX 3060 Ti | High | 100 | 10.00 ms |
| Ryzen 7 2700X, RTX 3060 Ti | Maximum | 60 or more | 16.67 ms or less |

Use the same scene inputs in benchmark and gameplay views. Keep scripted
camera routes reproducible and version changes to the workload. Separate
frame work, start intervals and observed display timings. Attach delayed
GPU measurements to their submission and report gaps without extra waits.

### M02 memory and recovery decisions

Aim provisionally for 4 GiB resident memory across the player and local authority on the minimum Standard workload. Track GPU memory separately. Measure on the 8 GiB machine before enforcing subsystem budgets. Keep this a development target without hard limits on populations, assets or mission size.

Distinguish live payload, reserved capacity, scratch, pinned resources, queued work and persistent changes. Keep transient readers bounded. Preserve gameplay outcomes and ownership across delayed presentation and reconnects. Resynchronise slow peers from permitted current state and disconnect with an explicit reason if repeated recovery threatens stability. Preserve meaningful ground modifications until gameplay, environmental processes or mission rules remove them. Memory pressure alone must never erase campaign changes.

## 3. Playing the game

- Characters exist independently of their controller. Missions govern possession, reassignment, disconnection and game-master permissions. Humans and AI share physical limits, injury, equipment, vehicles and interactions.
- Ordinary player-to-player control transfers require consent. Missions and vehicle definitions may explicitly authorise emergency takeover of eligible control groups. Game-master reassignment requires separate permission. Record the reason for each override. An order alone grants no control.
- Use a unified body and first-person view. Anchor subtle contextual interactions to the relevant part, with selectable alternatives. Equipment supplies information. Avoid permanent counters, identifiers and markers. Server and mission rules govern third person and prevent seeing through cover.
- Preserve player choice. Missions can restrict roles, factions and equipment. The base simulation imposes no universal classes, progression gates or unlocks.
- Support thermal observation, mixed ammunition and repacking, mass and volume, fatigue, medical consequences and vehicle maintenance. Load can affect jumping while ordinary walking speed stays fixed. Hunger and thirst are optional. Exclude sleep, weapon cleaning, weapon wear, reliability failures, jams and manual engine startup from official play.
- Keep time of day, calendar and weather configurable independently of stable physics timing. Seasons change the same world.
- Model meaningful internal components and local damage. A damaged engine changes performance through its connections. Repair installed components in place without dismantling or mandatory spares. Destruction may detach an engine or wing. Removable equipment is separate. Avoid simulating every interlocking mechanical part.

## 4. Creator platform

### 4.1 Packages and discovery

**P02 · 30 December 2026.** Keep shared resources in the foundation. Group related gameplay definitions in versioned public packages. Preserve names through explicit collection membership. Resolve selected suppliers and their dependencies once per mission. Only activate reachable records. Use public data or supported mission script modules to customise behaviour. Engine code supplies reusable execution and validation. See the [collection contract](CONTENT_STANDARD.md#split-a-collection-into-packages).

**P01 · 30 December 2026.** Official packages ship installed and use the same public interfaces as mods. Document any technically necessary exception. Discover installed metadata separately from activating the selected mission. Resolve declared dependencies automatically, require consent for downloads, isolate broken content and cache unchanged compilation outside sources. Allow mission authors to replace individual compatible capabilities subject to server authority. Default new missions to fixed terrain while preserving surface properties. Retain physical deformation as an explicit option.

Ship core content in the normal build. Discover local Mods and Workshop installs on launch. Mount enabled packages into one virtual Assets hierarchy, for example Assets/Vehicles/Cars. Keep installation separate from activation. Support flexible folders and modular collections. Use stable namespaced IDs for references, independent of paths, and compact resolved handles during play. Declare cross-package references. Apply profile overrides without changing anyone's source files.

Use the [shared source layout](CONTENT_STANDARD.md) for every kind of content.
Group editable definitions by category and stable local ID within a package.
Keep private art and scripts beside their owner where practical. Reference shared
assets by ID. Use the same editable map recipes, optional layers, terrain bake,
catalogue and release checks for stock and third-party work. A distribution
selects packages explicitly through public data. A source location must never
change gameplay, privileges or the runtime cost of equivalent content.

### 4.2 Definitions and presets

Offer editable presets, compatible inheritance and saved variants through graphical tools and text. Separate appearance, collision, shared physical materials, anchors, behaviour, effects and sound. A weapon, helmet or vehicle must function before art exists. Provide fallback presentation, explicit collision and interaction geometry, and editable import fitting when a model arrives.

### 4.3 Components and relationships

Any compatible entity may combine reusable components. Use hierarchical tags for discovery and queries. Components declare configuration and instance state. Systems process groups of components. Named, typed inputs and outputs support multiple connections, subassemblies and inherited presets. Connect unambiguous defaults automatically, expose manual wiring and diagnose invalid links before play.

A helicopter can route engine power through a transmission to rotors. Authors tune RPM, fuel and temperature, assign damage volumes and choose consequences for continuous damage and named failures. Distinguish destruction, detachment and removal. Compile links once. Register custom component fields with the same editing, scripting, replication and persistence machinery.

### 4.4 Systems and programming

**P03 · 30 December 2026.** Keep built-in simulation kernels in C++ and expose bounded replacement stages through the [public simulation contract](CONTENT_STANDARD.md#replace-simulation-calculations). Select the mission default, then applicable type and entity overrides. Permit whole calculations and narrower responses. Keep authority, physical validation and publishing in the engine. Only one implementation owns a calculation. Batch recurring work and compile stable responses once. Preserve explicit state and pin compatible inputs. A failed replacement must stop with a diagnostic. Never silently switch an active simulation to a different provider.

- Validate the complete declared API of each provider, including types, results and required behaviour. Test behaviour against shared examples. Reject missing or incompatible contracts with the exact reason. Expose clear errors when a requested capability is disabled.
- Expose ordered events before actions, permitted changes during validation and results afterwards. Authority decides the outcome. Declare server-only, shared and client responsibilities and validate replicated and persistent fields.
- Prefer events, scheduled updates, dirty data and on-demand work. Reserve fixed ticks for continuous simulation. Keep background and rendering jobs separate. Avoid a script callback per object per frame.
- Use embedded JavaScript for accessible mission logic with no player installation of Java, Node or a compiler. Keep intensive work in shared C++ systems. Benchmark the current QuickJS-NG path before finalising the runtime. Wasmtime is the advanced API 1 simulation runtime. Keep portable Wasm separate from the mission script runtime. Restrict scripts to authorised APIs and resource budgets. Downloaded packages cannot load arbitrary native code.
- Use external code editors with in-game inspection and debugging. Reload validated edits in local preview only, retaining the previous working version on failure. Lock live multiplayer.

### 4.5 Missions

**Play and reusable modes · 30 December 2026.** Choose mode, then map even
when only one map is available. Offer a mission list for a map only when
several missions match. Each mode shares rules through a public mission
preset. Authored missions define valid pairings. Show systems and required
packages on selection, flagging differences across variants. Use the same
authoring fields, dependency resolution and launch path for every publisher.

A mission folder contains its scripts, setup, any authored spatial data and small supporting assets. Transfer it on join. Allow UI, images, audio, placements, simple props and variants. Distribute full new classes, maps and system implementations as packages. Missions select what to persist.

Expose the map directly through the scripting API. Let creators add named positions, routes, areas and volumes where useful. Automatically include the editable source of every reusable script helper a mission uses and run that local version under §12.

Support lobby, load, optional parameter screen and play, including joining in progress. Provide default parameter controls and custom mission UI and HUD. Preserve access to pause and accessibility controls.

### 4.6 Build and runtime

Use one public compiler and catalogue. Keep optional authoring dependencies off player machines. Incrementally prepare changed inputs, generate levels of detail and mipmaps, deduplicate and compress. Allow overrides and warn about costs without arbitrary art limits. Stream independently indexed archives asynchronously with priorities, cancellation and adaptive budgets with manual controls. Keep caches disposable, support safe profile switching without restarting and offer a reduced dedicated install.

Evaluate formats and libraries against representative assets. JSON, glTF, meshoptimizer, KTX2, BC formats, LZ4, Zstandard and Vulkan memory allocation helpers are candidates where relevant. Preserve public behaviour while allowing internals to change.

### 4.7 Integrated Creator

Provide six workspaces covering missions, worlds, assets, package management, simulation inspection and the function library. Use these for official work too. Interoperate with external modelling and code tools. Support 2D and 3D layers, snapping, bulk edits, undo, autosave and manual or rule-based placement. Preview with pause, step, possession, inspection, repeatable seeds and reset. Apply test changes only by choice. Separate permissioned live game-master tools from editing. Collaborative editing can follow later.

Expose autonomous, directed, strict, scripted and passive AI control. Tasks report progress, completion, blockage, recovery or failure with reasons. Creators can query roads, settlements, buildings, rooms and access, inspect knowledge and decision history and test repeatable scenarios. AI acts on what it can perceive or learn. Orders must never disappear silently.

#### 4.7.1 Map editor

[ME01](architecture/ME01.md) is the World workspace. Expose editable geological features and material presets through non-destructive layers. Support manual and automatic cliff selection, linked 2D and engine views, seasonal previews, diagnostic overlays and dependency-aware local compilation. Use the public compiler and retain the last valid build. The accepted first twenty steps extend Creator. Keep a map project as a normal public source package, store editor-only organisation separately, recover drafts and open an isolated local mission at the selected point. Use the Kuusela area on Meridia as the first workflow check. See the [measured scope](results/me01.md) for outstanding work.

[ME02](results/me02.md) extends the same workspace with fitted roads, manual pins, shared junctions and a small regional airfield. Use public presets, editable geometry and the ordinary survey compiler for stock and mod content. Keep derived engineering profiles in the authoring cache. Maintain one physical surface across collision, locomotion, navigation and rendering. Fit terrain offline and reuse the watershed when the axis and terrain inputs are unchanged. Kuusela demonstrates a gravel runway with grass shoulders, taxiway, apron, parking, markings, drainage, lights and a solid placeholder. See the [authoring contract](PACKAGES.md#roads-and-airfields-in-creator).

[ME03](results/me03.md) adds settlement authoring to Creator. Define property and building presets, a boundary and frontages along fitted roads. Generate repeatable lots offline, allow manual overrides and omissions, and show why a placement failed. Keep entrances, level ground, walls, vegetation clearance, movement, visibility and AI cover consistent across the public map pipeline. Use Kuusela on Meridia for the first 15–25 accessible single-storey placeholders. See the [settlement guide](PACKAGES.md#settlements-in-creator).

### 4.8 Dependencies, distribution and compatibility

1. Declare required, optional, incompatible and recommended dependencies, including capabilities. Resolve deterministically. Require explicit precedence for conflicting edits and explain unresolved conflicts.
2. Use semantic package versions. Version APIs, protocols and save formats independently. Activate one version per ID. Record exact versions and fingerprints in a profile lock. Retain protected versions for pinned profiles and campaigns where permitted.
3. Support Workshop, local installation, trusted community HTTPS repositories and portable offline or LAN use. Check integrity and applicable signatures. Preserve sandbox restrictions regardless of source. No marketplace is required.
4. Export profiles. On join, offer a temporary server profile, explain missing downloads and seek consent. Match shared content exactly, allow server-only packages and approved local extras, then restore the previous profile on exit.
5. Allow supported official and compatible ordinary updates automatically. Pin persistent campaigns. Server administrators control activation. Experimental updates require opt-in. External downloads cannot change a running session.
6. Block incompatible restores and identify missing requirements. Migrate a copy, validate before switching and retain rollback. Document experimental breaks, protect creators' work and deprecate stable APIs with a transition path. Never silently discard state.

**Asset sourcing and attribution.** Prefer verified public domain and CC0
assets. CC BY 4.0 is approved with attribution. Require rights to modify,
ship commercially and redistribute editable sources and compiled assets.
Review other licences including ShareAlike individually. Exclude NC, ND,
Arma-only and unverified extractions. Check each dependency independently,
including textures, rigs and animations. A licence label alone cannot
establish ownership.

The shared package compiler should generate in-game credits, distribution
notices and export attribution from the same provenance records for official
and mod content. Keep title, author and requested credit, source URL, version,
licence and link, notices, prior changes, our changes and evidence of rights.
Preserve downstream permissions on licensed content in distribution terms
and technical packaging. Flag missing or incompatible provenance before release.

## 5. World simulation and persistence

### 5.1 Shared maps and independent campaigns

Support seamless worlds with multiple islands, oceans and continental-scale travel by air and sea. Keep the published map immutable. A mission supplies placements and rules. Each campaign has its own identity and records changes against its locked map and packages. Allow multiple campaigns on the same mission, fresh starts, resume and explicit forks into independent scenarios. Preserve required dependencies when sharing a fork.

Players can dig, reshape terrain, clear forests, construct roads, buildings and fortifications where the mission permits. Preserve those edits and game-master changes across sessions. Use the same public operations for official missions, scripts and mods.

### 5.2 Continuous simulation

Keep stable world identities across streaming boundaries. Moving a loaded vehicle must preserve its occupants, cargo and attachments exactly once. Simulation, rendering and network relevance decide what they need independently. Distant aircraft, battles, AI orders and collapses continue accurately. Idle objects may sleep when contacts, support changes, weather, scheduled events and other relevant causes reliably wake them.

Optional components allow individual civilians to retain identity, home, occupation, relationships and possessions. Missions choose how much of this to use.

### 5.3 Retention and recovery

| State | Default lifetime in a persistent campaign |
| --- | --- |
| Destroyed buildings and bridges, physical craters, fallen trees, player works and significant rubble | Persist until changed by repair, removal or enabled natural recovery |
| Wrecks and dropped equipment | Remain until recovered or removed |
| Bodies | Mission policy |
| Cosmetic debris, blood and surface marks | Temporary |
| Footprints and tracks | Depend on surface and environmental history |

Expose cleanup policies to missions. Protect occupied objects, objectives and live references. Camera distance and memory pressure never authorise deletion. Support configurable long-term regrowth, erosion and overgrowth of abandoned roads. Keep deliberate permanent changes where recovery is disabled.

### 5.4 Evolving ground

Distinguish underlying material, physical deformation and temporary surface conditions. Ruts can hold water, freeze, disappear under snow and reappear during thaw. Rain, drainage, temperature and traffic affect traction and access. Configure physical craters separately from cosmetic effects. Keep rendering, collision and AI consistent. Store changed ground patches and current conditions. Reclaim patches that return to their base state. Budget for disk growth from lasting changes.

### 5.5 Passage of time

Pause an empty running server by default. Allow continuous operation or mission-controlled pauses. Respect disconnect and character policies. Freeze a shut-down world by default. Creators may opt into elapsed-time changes for environmental processes such as weather, seasons and vegetation. This option grants no offline advance to combat, AI orders or mission deadlines.

### 5.6 Saving and recovery

Use the mission package and its declared transitive dependencies for campaign
compatibility. Installing unrelated content must leave that campaign playable.
Match the selected mission, map revision, scripts and role. Keep session matching
strict for network play. The approved M08.4 transition starts new campaigns
and leaves old slots untouched.

Support temporary sessions, selective mission persistence and complete campaigns. A complete save represents one committed simulation tick including package locks, identities, clock, random state, ongoing actions, character and AI state, equipment, world changes, timers, objectives and declared script state. Late join and recovery must agree with continued play.

Offer multiple slots, manual saves and campaign duplication. Default to automatic campaign saves every five simulation minutes and on clean shutdown, with configurable intervals. Write changes in the background where practical. Validate before publishing, keep a previous valid recovery point, recover automatically from interrupted writes and report the restored time. Preserve good saves on failure. A package mismatch requires compatibility resolution under §4.8.

See the [world review](architecture/WORLD_REVIEW.md) for evidence and verification ideas. The storage engine and implementation remain open.

## 6. Characters, equipment and medical systems

### 6.1 Character identity and physical capabilities

Keep the same character, equipment and injuries when humans and AI exchange control. Apply the same rules to civilians. Support configurable appearance, age, height, build, weight, fitness and strength within reasonable bounds. Missions control permitted variation. Progression through experience is optional mission or mod behaviour. Official play requires no progression.

Derive available actions from physical condition, posture, reach, free hands and equipment. Use the other hand automatically where feasible. Distinguish slower actions from impossible ones and give the player, AI and permitted scripts the same reason for refusal. Preserve free look, conventional aiming, adjustable stances, physical clearance, climbing, swimming, resting, falls and recovery.

### 6.2 Effort, exposure and morale

Breath recovers quickly after exertion. Longer-term fatigue recovers gradually during rest or lighter activity. Strength, endurance, fitness, carried mass and distribution, terrain, altitude and exposure influence effort. Dropping a pack immediately reduces the burden and associated noise. Accumulated fatigue remains. Preserve selected walking speed under load. Physical injury can restrict mobility.

Clothing defines insulation, wind and water resistance, water absorption and breathability. Wet clothing can gain mass and lose insulation. Use breathing, steadiness and accessible feedback without a mandatory stamina display. Hunger and thirst are optional. No sleep requirement.

Suppression may affect breathing, concentration, hearing and steadiness. Preserve player control. AI responses can depend on training, experience and morale. Support recovery through rest, friendly presence and time away from danger. Missions configure fatigue, morale, suppression and medical systems independently.

### 6.3 Equipment, pouches and interruptible actions

Use capacity-based inventories with item mass, volume and compatibility. Compatible mounts accept pouches, holsters, radios and other equipment. **Each fitted pouch adds only its declared capacity to the host inventory.** A one-grenade pouch adds room for one compatible grenade in the vest. A magazine pouch adds no grenade space. Neither adds unrestricted storage. Existing general storage remains separate. Apply the same rules to official and modded equipment.

Keep inventory transfers simple. The vest presents the contents together while tracking which pouch holds each item. Count items and mass once. A full pouch cannot lend capacity to another category. Removing a pouch removes its contribution. Preserve contents with their container under the existing drop and transfer rules. Require no manual grid packing.

Access depends on where an item is carried. Hands, belts and accessible pouches are quicker than a pack. Prefer accessible compatible items and allow explicit selection. Show externally visible equipment on the character, including radios, slung weapons and contents visible in open pouches. Scale visual detail with distance independently of gameplay.

Reserve hands and items during physical actions. Recheck access at each irreversible step. Cancellation retains completed steps and releases unused reservations. A removed magazine stays where it was placed. Keep chamber state, ordered mixed rounds, compatible repacking, belts, attachment points, ready positions and physical obstruction. Armour protects only covered areas. Exclude personal equipment damage, armour degradation, weapon wear, overheating, jams and cleaning.

#### C08 · Weapons, ammunition and controls

See the [C08 implementation and test limits](HANDOVER.md). Use the same public definitions, validation and simulation for official and community content. Keep models optional.

1. Standard ballistics uses physical flight, gravity, drag, wind, retained energy, material penetration and ricochets. Scalable cosmetic effects must never decide hits.
2. Expose all existing gameplay actions in Settings → Controls, including infantry, interaction, inventory, vehicles and cameras. Official and mod actions use stable identifiers and the same binding system. Keep overrides in the local player profile and derive prompts from the active bindings. Support conflict checks, alternate bindings, reset and adjustable tap timing. Use Arma 3’s default control schemes wherever applicable across the game, unless the owner has explicitly agreed an alternative. Preserve existing custom bindings when defaults change.
3. Start with six functional placeholders covering an M4A1-style carbine, AK-74-style rifle, PKM-style machine gun, bolt-action rifle, semi-automatic pistol and pump-action shotgun.
4. Default to approximate magazine checks and explicit chamber inspection. Missions may opt into exact ammunition counts.
5. Perform routine weapon operations automatically and support contextual manual cycling, checks, safety and interruptions. Preserve committed changes and the exclusions in §6.3.
6. Default to right-click for toggled sights and a held right button for focused observation. Both gestures are rebindable. Double-tap Left Ctrl toggles low ready. A stance adjustment or modifier chord cancels the tap sequence. Neither Ctrl tap should crouch. X toggles crouch on foot and takes priority as emergency release during applicable interactions. Consume each gesture once.

### 6.4 Injury and recovery

Support the official standard preset focused on stabilisation and evacuation, a forgiving preset for short sessions and custom mission settings or mod providers. Use simplified anatomy, individual wounds, blood loss, circulation, breathing, consciousness, fractures, pain, trauma and hearing damage. Consequences depend on injury location and severity. Keep the initial supply set small. Add detail when it changes play.

Stabilisation can leave lasting impairments. Serious injuries can require evacuation, a medical facility and substantial in-game recovery time. Missions configure durations, permissions and treatment requirements. Expose combinations of supported effects as data. New behaviour uses registered providers with equivalent save, authority and validation contracts.

### 6.5 Recognising injuries and giving assistance

Show observable signs immediately. Examining a body region reveals less obvious findings. Appropriate equipment can supply further detail. Give plain-language findings and functional limits. Reserve exact internal diagnostics for authorised tools. Provide equivalent non-graphic cues when gore is disabled. AI and scripts acting for a character receive only permitted observations.

Anchor actions over the affected area with wheel selection and Space by default. Self-care uses hover and click on the inventory body. Preserve consent where applicable, drag and carry, and emergency release. Assisted walking remains deferred. Two-person carries and stretchers are excluded.

### 6.6 Consciousness, death and continuity

A conscious character may be incapacitated yet still able to crawl, communicate or operate accessible equipment. Unconsciousness removes voluntary control. Default to a dark view, no external camera, positional intelligence or in-character voice or radio transmission, and a subtle indication of assistance. Preserve pause, accessibility and connection controls.

**C13 · First continuous combat mission.** The sandbox package supplies
a daylight 250 m square arena for one player, seven allies and eight
opponents. The mission has no round end. Use ordinary navigation, weapons,
friendly fire, equipment and medical outcomes. A role determines initial
kit. It grants no special combat abilities. Only death starts an individual
reinforcement delay. Keep the score with the participant and leave the old
equipment behind. Delay replacements if all starting positions are unsafe.
Expose standings on demand through rebindable controls. Keep network
admission and persistent matches out of this first solo mission.

Condition determines recovery and death without a universal countdown. Death ends that character's life. Missions govern respawn, spectating and reassignment. Equipment stays with its physical owner until transferred. Complete saves preserve injuries, equipment ownership and committed action steps.

See the [character review](architecture/CHARACTER_REVIEW.md) for evidence and verification ideas.

## 7. Vehicles, aircraft and mechanical systems

### 7.1 Construction by function

Use the same public components and editable Creator assemblies for ground vehicles, aircraft, drones and future naval mods. Supply working presets for a 4×4, tracked vehicle, eight-wheeled carrier, articulated truck, single-engine propeller aircraft, twin-engine jet, conventional helicopter, tandem-rotor helicopter and quadcopter. Base content excludes boats and ships. Support moving platforms for extensions.

Start with a preset or an empty definition. Connect named, typed inputs and outputs for fuel, power, propulsion, transmission, hydraulics, electrics and cooling. Expose units, limits, ratios, consumption, temperatures, operating curves and damage effects. Validate links, preview under load and show where power stops. Define physical sections, collision, stations, anchors and damage volumes independently of artwork. Bind models later. Account for each component's mass and motion once.

### 7.2 Access and multicrew

Define direct seat access, accessible cabins or fully walkable interiors per vehicle. In a walkable carrier, open a door, enter and reach the station. Require usable paths for changing positions and emergency exit. Apply the same clearance, injury and hand requirements to players and AI. Support independent hatches, exposed positions, personal equipment where feasible, functional simplified interiors, instruments, optics, cameras and equipped intercom. Use rebindable controls and mission camera policy.

Assign control groups to stations, including driving, navigation, observation, communications, mounted systems, loading and custom responsibilities. Give each group one current operator. Support handover and authorised copilot takeover. Reject stale inputs. Missions may allow AI to fill vacancies. Commanders can order individual crew members while remaining at their station. Respect tasks that physically require another crew member.

### 7.3 Ground mobility

Use automatic shifting, configurable drivetrains and differentials, independent suspension, wheel contact and slip. Approximate supported track contact without simulating every link. Terrain history, pressure, weight distribution and changing surface conditions affect movement. Distinguish passable mud from a bog. Support configurable wading, amphibious capability, towing, trailers, winches and recovery. Collisions can injure occupants and damage parts. Preserve accuracy away from observers.

### 7.4 Local damage, separation and repair

Default to component damage. Missions may select an overall damage threshold or disable damage through the same provider selection used by mods. Use local dents, authored broken material variants and separable sections. Keep meaningful detached pieces persistent and recoverable. Damage and separation use the same definitions for every vehicle, regardless of controller or package origin.

Model local armour coverage and simplified internal components. Position and exposure determine crew injury. Damage can impair individual systems, interrupt connections, cause leaks, spread fire or ignite stored ammunition. Support suppression equipment and efficient local body deformation. Failures follow damage or operating conditions. Avoid arbitrary malfunctions.

**Destruction applies to individual parts and sections within a part.** A door, bonnet, wheel, external container, flight control surface or designated span of a wing can break away independently. For example, losing an outer wing section carries away only the surfaces and equipment attached to that section. The remaining wing continues to contribute according to its surviving area, condition and controls. A control surface can also detach while the surrounding wing remains. Define breakable boundaries and attachments through content for official and mod vehicles.

On separation update mass, balance, collision, forces, connections, cargo ownership and available controls together. Preserve the motion and identity of meaningful detached pieces, their contents and the parent's missing sections through saves and late joins. A failed part can stay attached. Routine servicing never requires dismantling.

Show symptoms and warnings first. Inspection identifies a faulty section. Exact internal readings require appropriate instruments or authorised Creator diagnostics. Repair damaged sections in place. Basic repair restores limited function, field work allows more substantial repairs with suitable equipment, and workshops permit major reconstruction. Missions control times, costs, roles, sites and restrictions. Allow optional generic repair materials without mandatory part-specific replacements. Preserve recoverable physical wrecks.

Default to balanced repair times, generally 20 seconds to five minutes. Permit field replacement of wheels and track running gear with suitable equipment. Reserve major reconstruction for authorised workshops unless the mission allows it elsewhere. Preserve completed work on interruption. Optional generic materials, technician qualifications and servicing rules belong to content. Use the same capabilities for any character, vehicle and package.

For physical recovery a character collects the line at a rated point, walks it to the attachment, connects it and operates the winch. Apply loads at those points. Allow slack, overload, towing, self-recovery, rollover recovery and transport. Use a simple constraint for each connection and inexpensive cable geometry. Share recovery state with the simulation authority, saves and eligible observers.

### 7.5 Cargo, configuration and service

Apply §6.3 to dedicated mounts. Ammunition racks, can holders, spare wheel mounts and equipment racks accept compatible items. General storage adds ordinary capacity. Seats add passenger positions. Allow independently accessible inventories and removable external equipment. Secure large cargo and transported vehicles at physical loading positions. Count passengers, cargo, fuel, ammunition and equipment at their actual locations for mass and balance.

Permit in-mission changes at suitable facilities through the same compatible definitions as Creator, including storage, seating, wheels and equipment. Validate before applying changes and preserve occupants and inventory. Support physical servicing and mission-permitted proximity service. Use one fuel resource with individual tanks. Retain compatible ammunition slots, loader roles, constrained mounts, stabilisation, sensors, warnings and protection systems.

### 7.6 Aircraft

**[FW01 · Agreed test sequence](architecture/FW01.md).** Begin in daylight on
Fjell with one unarmed AI F-16C, a following camera and a trackside camera.
Run the taxi and brake check first. The nose dip must follow actual tyre
loads and suspension travel. Review the result before developing flight.
Use ordinary public vehicle, map and mission definitions. Keep observer
controls local and give them no authority over motion. For the later
mountain circuit and touch and go, compare an intact run with a second
run that loses a flaperon and then the opposite horizontal tail. Measure
the response and the pilot's recovery attempt independently.

**[FW02 · Approved departure](results/fw02.md).** Carry the reviewed brake
test forward on the same vehicle. Release the brakes and taxi onto the runway,
align on the centreline, accelerate under thrust, rotate and lift off under
aerodynamic forces, retract after a sustained positive climb and establish a
stable climb. Show the actual run before extending it to the low-level circuit.
Keep the pilot in the ordinary command path. Data owns the flight surfaces,
actuator limits, wheel hinges, aircraft tuning and mission criteria.

**[FW03 · Mountain circuit](results/fw03.md).** Following the accepted
departure, keep the same pilot and vehicle. Follow the east valley, cross
a saddle and return along a second valley. Mission data owns the route,
speed, gates, pilot gains, cameras and pass conditions. Aim for 100–200 m
above the valleys at 150–220 m/s. Allow early climbs over ridges. Check
clearance across the whole flight path including the wings, trees and
terrain. The pilot must climb out or abort a blocked run and report why.
Use ordinary controls in the shared simulation. Show the chase view and
a fixed pass before extending the sortie to a touch-and-go. Later compare
other aircraft using the same mission and public vehicle definitions.

**[FW04 · Intact touch-and-go](results/fw04.md).** Continue from the reviewed
valley exit. Use one continuous local sortie with measured alignment, gear lock,
flare, sustained compression on both main struts, runway travel and renewed
acceleration. A low pass, bounce or abandoned approach must not earn a pass.
Confirm the second climb before retracting and hold for review once stable.
Preserve this intact flight for the later comparison with damaged aircraft.
Keep the procedure, gates, gear layout and tolerances in the public mission.

**[FW05 · Flight control damage](results/fw05.md).** Compare a continuous
intact sortie with a staged flaperon and opposite horizontal tail loss
after the second climb. Use the shared component graph, transferable
mass, collision, panel loads and optional hinges. Author faults through
a local observer mission. Keep fault timing outside the pilot. Judge
recovery from flight measurements and record the decision separately
from any later return or landing. Verify the same paths with renamed mods.

**[FW06 · Airframe comparison](results/fw06.md).** Fly unarmed, full-size
placeholders over the same geography using one seated pilot and one
combined thrust source per vehicle. Put mass, gear and panels in vehicle
definitions. Put pilot speeds, taxi points, climb planning and views in
public mission profiles. Derive clearance from the whole aircraft, with a
separate pavement check for the wheels. Keep the existing terrain query
limits. Leave individual engines and propeller aerodynamics for later.

**SAR01 · Agreed flight behaviour.** Target Arma 3 Advanced Flight Model
handling for a fictional medium twin-engine rescue helicopter. Use the
public vehicle assembly, mission and control paths for stock and mods.

1. Offer configurable pedal compensation and basic stabilisation. The
   pilot still controls the hover.
2. Define onboard stability augmentation per aircraft. Allow it to be
   switched off or lost through damage. Keep pilot assistance distinct
   from onboard systems and avoid applying the same correction twice.
3. Use a single start action with simulated spool-up and shutdown.
4. Let available power, mass, airflow and structural loads determine
   performance and the consequences of exceeding the flight envelope.
5. Resolve individual skid contacts with friction, sliding, tipping and
   impact damage.
6. Use a temporary pad at an existing Meridia airfield for the first
   playable flight and repeatable headless tests for physics validation.

**SAR02 · Approved controls.** Default to relative mouse cyclic with
virtual stick and camera-only alternatives. Support simultaneous flight
sticks, gamepads, throttle quadrants and pedals. Require smooth pickup of
the collective. Offer instant, release and reset trim. Auto-hover works
through ordinary flight controls within equipment, damage, power and
mission constraints. Expose axis calibration, live graphs, per-device
bindings and separate contexts in Settings. Resolve local hardware before
simulation and retain shared public actions for official and mod packages.

**SAR03 · Approved interiors and instruments.** Use the H-45 as the first
example of shared vehicle components. Follow the [delivery order](ROADMAP.md#sar03-helicopter-interiors-and-instruments).

1. Provide a complete simplified cabin with replaceable geometry. Keep seat
   viewpoints, clearance, interaction and collision independent of artwork.
   Animate cyclic, collective and pedals from actual control positions.
2. Fit three multifunction displays for primary flight, aircraft systems and
   navigation. Include low-speed hover guidance. Support analogue gauges
   through the same public instrument definitions.
3. Provide physical switch interactions, an optional mouse cursor and
   rebindable keyboard and HOTAS equivalents. All request the same authorised
   actions. Preserve simple startup and mouse flight when the cursor is off.
4. Show terrain, roads, waypoints and authorised mission information on a
   moving map. Enforce station and mission permissions.
5. Use simple battery, generator and supply connections. Allow display and
   sensor damage, warnings, acknowledgement and adjustable panel and cabin
   lighting. Show unavailable readings explicitly. Never invent telemetry.
6. Use physical doors, direct access to adjacent seats and an accessible
   rear cabin. Apply shared access checks to human and AI characters.
7. Configure units per instrument. Default to knots, feet and feet per minute.
8. Default to the physical instruments. Allow missions to enable a simplified HUD.

Creator presets and mods share the same validated sources, units, anchors,
ranges, warning limits, permissions, power links and refresh policies.
Keep supply and sensor state in simulation. Cache presentation work and
use §11.3 for actual camera feeds. Visibility cannot change the readings.

**SAR04–10 · Pilot-first rescue.** The pilot chooses where to land. The AI medic
exits, walks to the patient, provides basic care and escorts them back
through the door. Start with walking patients and hospital transfer. Repeat calls in the same evolving world. Missions own site
selection, staffing, destinations, service and timing through the same
public definitions as mods. Keep care, seats and interactions authoritative.
The cockpit reports the current task and verified deliveries.

**SAR01 implementation scope.** The first local flight uses a conventional
main and tail rotor, shared rigid body and package-defined powertrain.
The [flight guide](PACKAGES.md#meridia--rescue-flight) covers the temporary
pad. Flight handling and emergency behaviour still need pilot evaluation.
Other aircraft configurations, network play and saved aircraft state remain open.

The wider SAR mission will combine civilian and military response,
generate incidents from geography, weather and time, and let the player
take any crew role with AI filling the others.

Provide simple start and stop, ordinary taxiing, individual landing gear and braking. Preserve separate propulsion types and aircraft-specific onboard stabilisation. Offer selectable input assistance for keyboard, mouse, controllers and HOTAS, with mission and server restrictions. Assistance and AI use the same underlying flight limits and damage.

Model local airflow and forces on individual surfaces, mass distribution, external drag, atmospheric effects, stalls, spins, supersonic effects, structural limits and forced landings. Support different rotor arrangements, ground effect, vortex ring state, autorotation and rotor damage. Include navigation, avionics, displays, autopilot, remote operation, multicrew, drones, transport, sling loads, in-flight refuelling, equipped ejection and controllable parachutes. Retain station compatibility, physical release and bay clearance. Exclude external store jettison and mandatory cockpit or elaborate ground-handling procedures.

See the [vehicle review](architecture/VEHICLE_REVIEW.md) for evidence and implementation gaps. The current seat and placement limits are not product limits.

## 8. Physics, destruction and terrain

### 8.1 Shared physical behaviour

Use one physical world for characters, AI, vehicles, construction and movable objects. Retain Jolt as the current baseline. Give physical bodies appropriate mass, centre of mass, inertia, friction, restitution, collision geometry, constraints and buoyancy. Use simple shapes where they preserve behaviour. Account for fast and rotating objects crossing thin obstacles, stable stacking and conservation of motion. Support hinges, springs, ropes, towing, winches, sling loads and movement inside moving vehicles.

Let supported stationary bodies sleep. Wake them when contact, support, terrain, attachments, fluid conditions or forces change. Keep outcomes independent of the camera and distance. Expose the same physical operations and queries to creators.

### 8.2 Connected sections

Use the same destruction rules for every applicable asset, including buildings, bridges, vehicles, trees, fences and player constructions. Creator supports manual section boundaries, automatic generation and editing generated results. Allow finer divisions around openings, joints and flight surfaces. Keep intact sections grouped until separation. Allow local deformation and functional damage without mandatory separation. A physical break transfers attached parts and contents once under §7.4.

### 8.3 Structural support and openings

Distinguish surface marks, local breaches, partial collapse and complete collapse. Reassess affected supports after damage, construction, excavation or loss of ground contact. Account for remaining supports and spans. A room may fail while adjoining rooms remain usable. Floors, roofs and bridges can fall in sections. Player-built and map-authored structures obey identical rules.

Use actual clearance for sight, projectile passage, movement and climbing through openings. Support breakable glass, detachable doors, movable or damageable furniture and falling trunks and branches. Keep physical obstruction and visibility consistent across human and AI queries.

### 8.4 Persistent rubble and clearance

Simulate consequential debris as it falls. Let cosmetic fragments expire. Preserve significant settled rubble as solid, walkable or obstructing geometry. Combine resting shapes only where that preserves gaps, support, cover, identities and later movement. Allow suitable vehicles, winches and equipment to move debris, fallen trees and detached components within physical limits.

Invalidate obstructed routes promptly and update affected navigation when new paths open. Keep changed geometry, moving pieces, hazards and clearances consistent through streaming, late joins and saves. Apply mission retention policies under §5.3. Presentation budgets cannot erase physical obstacles.

### 8.5 Terrain and materials

Support editable material layers with relevant properties for grip, compaction, deformation, absorption, drainage, freezing, breakage, flammability and sound. Define excavation depth and suitable tools by material. Expose underlying layers as the surface changes. Keep local height edits for ditches, embankments, trenches, craters and damaged roads. Initially use separately authored solid geometry for caves, bunkers, tunnels and overhangs.

Share changes across collision, traction, AI, rendering and persistent state, including tile boundaries. Physical deformation and cosmetic crater effects remain independently configurable. Visual depth alone provides no cover. Allow natural recovery of vegetation and terrain on configured timescales. Constructed infrastructure requires deliberate repairs even if vegetation grows over it.

Use the same ground and contact data for official and community maps. Preserve real unevenness and the 10 cm lattice wherever local traffic changes elevation. Use close material relief for smaller detail and dense, instanced plants and debris. Characters and vehicles can press plants down through the same soil contacts. Vegetation recovery must leave persistent physical ruts intact. Decorative ground cover cannot determine detection or collision. See [terrain evidence](results/terrain-detail.md). Stitch mixed-resolution live and authored terrain at shared edges without discarding displaced contact samples or increasing the resolution of untouched ground. Keep the existing resident upload path. See [terrain seam checks](results/terrain-seams.md).

### 8.6 Environmental effects

E01 and E02 · 27 December 2026. Use shared, validated public emitter presets for official and community content. Start with signal, illumination and aircraft flares, metal sparks and ammunition tracers. Use selective HDR glow and local illumination at fixed exposure. Preserve wet material response. Use real projectile paths and event normals. Allow inexpensive cosmetic terrain and nearby geometry approximations. Reserve full gameplay collision and authority for outcomes that matter. Share emission across optics and the main view. Keep predictable effects GPU resident where practical, measure CPU and GPU costs separately and preserve visibility permissions. See [implementation and limits](results/effects.md).

E03 and E04 · 27 December 2026. Resolve the exposed material at impact from the existing collision and weather state. Let packages bind each role to an inherited response. Keep marks local, temporary and attached to the struck frame. Share compact GPU bursts across cameras. Let the authoritative body own consequential debris and its sleeping pose. Changes to visual retention, sound and fragment settings cannot change the ballistic result. See [impact checks and limitations](results/material-impacts.md).

E05 and E06 · 27 December 2026. One mission authority owns obscurants, exposure, combustion and persistent surface changes. Transport must respond to live openings and cover. Share optical depth across eyes, sensors and disclosure. Keep cosmetic turbulence and sparks local. Select fuel roles, propagation policy, timing and sensor response through the public catalogue. Retain vehicle section ownership after separation. See [delivery and remaining checks](results/atmosphere.md).

Keep pressure, individual gameplay fragments and cosmetic particles separate. Obstructions and enclosed spaces affect outcomes. Limit fire spread locally by default. Let missions disable spread or enable wider forest fires with explicit performance budgets. Account for fuel, moisture, rain, wind and vegetation. Support vehicle and building fires and persistent burnt surfaces.

Use shared smoke and dust conditions for gameplay visibility with appropriate sensor responses. Graphics quality cannot reveal what the simulation obscures. Wind affects vegetation, airborne particles and suitable bodies and loads. Support swimming, submersion, buoyancy, water entry, resistance, flooding and drainage. Detailed waves are lower priority.

See the [physics review](architecture/PHYSICS_REVIEW.md) for sources and verification scenarios.

## 9. Artificial intelligence

### 9.1 Decision-making and creator control

Use rule-based, event-driven AI by default. Separate perception, memory, decisions, planning, execution and communication. Check permissions, orders and physical feasibility before ranking options. Prefer continuing valid work over repeatedly switching tasks. No external model or learning service is required.

**Mission authors and modders can change how the AI actually thinks.** Expose each decision through the public API. In Creator, a mission author can inspect the inputs and results, copy a working implementation and supply a different rule or script for one stage. A mod can supply new reusable algorithms or replace the whole provider. Official AI uses these same contracts. Support selection by mission, group, role or individual with one effective policy for each decision. Preserve useful defaults for stages the creator leaves alone.

| Stage | What a creator can change |
| --- | --- |
| Perception | Which permitted stimuli to sample, how vision, hearing and equipment interpret them, detection thresholds, recognition and uncertainty |
| Memory and communication | What to retain, how confidence changes, what to report, who receives it and how it affects shared beliefs |
| Decisions | Goal selection, priorities, initiative, interruption, target selection, whether to fire or withhold fire and when to reconsider |
| Movement and planning | Candidate destinations, scoring, route costs, path choice, formations, local steering and responses to blocked access |
| Execution | Action sequences, equipment and vehicle use, completion tests, recovery and failure handling |

Expose inputs early enough to replace the default calculation. A final list of already detected actors cannot support custom vision. Provide bounded queries for candidate stimuli and relevant world conditions before recognition. Keep raw queries scoped to the active simulation authority and granted capabilities. Return ordinary action requests through shared validation. A custom rule cannot grant a client hidden information, fabricate a successful action or bypass physics. Keep mission scripting sandboxed under §4.4. Use mods for new engine-facing systems and their APIs.

**C09 agreed scope.** Give each observer separate evidence, recognition, ageing estimates and delayed reports. Use physical sight, equipment and gameplay sound events on the shared authority. Keep scheduling independent of the camera. Apply the same public stage profiles to official and community missions. Local preview can inspect reasoning. Hidden knowledge stays off the wire. See [current contracts and limits](PACKAGES.md#c09-perception).

**C10 agreed scope.** Individual infantry select eligible actions through
event-driven utility scoring, with variable reaction time, stress and recovery,
configurable initiative, order restrictions and physical weapon handling.
Use the existing action interfaces for movement, aim, loading and firing.
Offer a separate Sandbox combat mission for repeated encounters. Keep this
layer independent of future squad planning. See [contracts and current
limits](PACKAGES.md#c10-individual-combat-decisions).

### 9.2 Reliable orders

Default to directed tasks. Autonomous AI chooses goals within policy. Directed AI chooses how to reach an assigned goal. Strict AI follows the specified instructions and reports blockers. Scripted AI takes its steps from mission logic. Passive AI initiates no independent tasks. Allow per-task changes. Human players retain direct control.

Give orders stable identities, explicit completion conditions and observable acceptance, progress, interruption, blockage, recovery and final results. Distinguish rejection, cancellation, replacement, completion and failure. Include affected participants, reason and next permitted action. A group collecting six named passengers cannot complete after delivering five.

Support queue, replace, pause, cancel and resume. Creators specify permitted interruptions. Resume interrupted work by default after rechecking validity. Wait for relevant changes, try allowed alternatives or request instructions within a configurable deadline. Never silently drop an order or retry indefinitely without reporting.

### 9.3 Knowledge and communication

Use each character's observations and delivered reports. Account for sight, hearing, speech, equipment, injury, weather, smoke, camouflage and obstruction. Store the source, observation time, estimated position, identity and confidence. Let uncertainty change at configurable rates by observation type. Never follow hidden people through a live reference. Preserve the original observation time across relays.

Share information through available voice, gestures, intercom, sensors and radio paths. Hearing activity does not automatically reveal identity or words. Privileged mission and inspection data stay separate from character knowledge.

### 9.4 Navigation and interaction

Use roads and regions for long journeys and local paths for terrain, buildings, rooms, entrances, doors and stations. All controllers can plan against current terrain and physical obstructions. Character locations and intentions remain private under §9 perception rules. Account for injuries, load, clearance, permissions and vehicle capabilities. Aircraft need appropriate movement models. Reassess routes on new information and enforce real collision at execution.

C11 uses public navigation profiles, automatic cover candidates and optional author hints. Keep regional costs separate from local clearance. Route following uses the same movement and interaction commands as human control. The initial vehicle scope covers traversal costs only. Autonomous driving remains separate. Validate local behaviour in Sandbox - Navigation and regional costs on Meridia.

Prepare layered navigation from static map collision and update affected areas from live conditions. Share compatible regional directions within a group. Each character validates local movement and floor clearance independently. Infer rooms and entrances where geometry permits and accept optional author hints. Use local steering and expiring reservations at narrow passages. Schedule route work on the authority with bounded requests, priority ageing and cancellation. Persist outstanding requests and route progress. Derived caches are disposable and must never determine admission order. Use the same public profiles, preparation and mission API for stock and community packages.

Reserve scarce interactions such as seats, loading points and treatment tasks. Release reservations on cancellation, invalidation, incapacity or reassignment. Use the same physical controls and checks as players. AI must support every player-operable vehicle and applicable equipment, care and transport actions.

### 9.5 Groups, command and civilians

Leaders assign work, adapt formations, coordinate crews and request assistance or supplies. Replace incapacitated leaders automatically according to configurable succession. Transfer outstanding responsibilities and information available to the successor. Players can command individuals and groups through a friendly-unit commander interface. AI orders to human players are advisory.

Optional higher command coordinates objectives, transport, reserves, reinforcements and logistics using known information and actual resources. Opposing groups can operate without humans. Mission rules govern resources and objectives. Provide editable conventional, irregular and civilian profiles. Support optional initiative, caution, confidence and risk tolerance alongside skill, experience and morale. Use authorised stocks for routine resupply. Wider scavenging requires explicit permission. Civilian routines can use persistent homes, possessions, employment and relationships under §5.2.

### 9.6 Scripting, inspection and performance

Supply editable helpers for area patrols, building searches, group transport, assistance, defence, withdrawal, resupply, crew assignments and civilian routines. Expose named areas, allowed methods, progress and failure events. A building search distinguishes visited rooms from inaccessible ones. Example API names remain provisional.

Give players concise explanations through permitted communication. In Creator, authorised users can inspect an agent's knowledge, order source, current action, reservations, route, decisions, rejected alternatives and reasons. Make official and replacement policies equally inspectable. Keep detailed histories bounded.

Use event-driven updates with scheduled deadlines, spatial filtering, batched queries, shared static data, incremental paths and measured server-local parallel work. Preserve distant accuracy. Save tasks, memory, reports, controller ownership and timers. Recheck routes and reservations on restore. Benchmark response latency, completed tasks, time blocked and unnecessary replanning alongside §2 costs.

See the [AI review](architecture/AI_REVIEW.md) for sources, current gaps and test cases.

## 10. Multiplayer and networking

### 10.1 Hosting and authority

Use one simulation for solo play, hosting from the game and GPU-free dedicated servers on Windows and Linux. Support cross-play between both platforms. Run AI on the simulation authority with server-local parallelism. No separate AI clients. Apply the same gameplay validation to the host and guests. Clients submit requests and inputs. The authority determines outcomes.

Default to private hosting. Support passwords, allowlists, offline LAN discovery, direct address and port, and deliberate listing in a public server browser. Keep community hosting independent of official infrastructure and offline play account-free. Steam services are optional. Retain GameNetworkingSockets as the preferred transport candidate subject to release review and testing.

### 10.2 Information and bandwidth

Decide what each recipient may know before prioritising delivery. Filter individual fields as well as entities. Seeing a bag does not grant access to its contents. A sound can convey direction without disclosing a hidden character. Restrict private medical data, unrevealed objectives, AI observations and diagnostic history. Keep confidential logic on the server.

M05 owner decision · 26 December 2026. The mission chooses fog of war, all friendly positions or all positions. Position grants alone confer no access to inventory, diagnosis, crew controls, AI knowledge or confidential objectives. Require successful close examination for clinical details and restrict live camera observations to authorised active feeds. Apply the same package settings to official and community missions. See [verification](results/m05.md).

Account for authorised viewpoints, optics, remote cameras, crew instruments, sensors, voice, radio networks and map markers. Revoke access when permissions change. Track acknowledged revisions and send relevant changes. Preserve authoritative accuracy for all entities regardless of network audience. Support configurable network update rates within tested limits, independent of simulation timing.

### 10.3 Responsive control

Apply local looking immediately. Predict on-foot movement and authorised driving and flying controls using the shared controller. Reconcile with accepted server state and replay outstanding inputs where valid. Interpolate remote motion. Refresh prediction on handover, teleport or unavailable collision history. Keep transfers, treatments, damage, destruction and ownership authoritative.

Limit latency compensation to a tested history of relevant poses and moving obstructions. Preserve physical projectile travel. Never reverse committed ownership or repeat an action. Define and test the fallback for missing history.

### 10.4 Joining and synchronisation

Allow joining in progress by default. Missions can restrict phases, roles and eligibility. Check protocol and exact shared dependencies before joining. Present missing packages, sizes and sources for approval. Activate a temporary server profile, acquire the mission and restore the prior profile on exit under §4.8.

Start from a consistent permitted snapshot, then apply newer changes. Allow control once the character, surrounding collision, relevant equipment and vehicle are ready. Stream remaining world changes in the background. Recover missing revisions from fresh state without replaying campaign history.

Prioritise control and essential state, then interactions and nearby movement, ordinary changes and background transfers. Prevent large downloads and terrain transfers from blocking controls. Deliver ownership and transactions reliably, deduplicate retries and replace obsolete movement samples. Expire stale voice and effects. Keep late joiners current on persistent variables and objectives.

### 10.5 Disconnects and session continuity

Separate connection, verified player identity and physical character. Revoke stale inputs immediately on disconnect. Reserve the player's claim for two minutes by default, configurable by the server. Measure elapsed server time even while an empty server pauses simulation. On expiry release the claim and apply mission eligibility rules. By default the character remains present and vulnerable and initiates no voluntary actions. Physical processes continue whenever simulation advances. Missions may arrange immediate or delayed AI takeover, removal or custom handling.

When a verified player returns to an eligible living character under temporary AI control, hand back control at the next safe physical step without waiting for the entire task. Preserve completed actions and unconsciousness. Death and equipment changes during absence stand. Validate return to a group or station without duplicating gear or displacing another rightful occupant.

Restrict ordinary spectators to authorised friendly viewpoints by default. Missions can adjust view rules. Unrestricted observation and administration require separate permissions. When a listen host leaves, save where persistence is enabled and close cleanly. Permit later rehosting with the compatible save and packages. Defer seamless host migration. Support dedicated mission rotation and §5 recovery.

### 10.6 Creator access and administration

Automatically synchronise declared component fields within their visibility rules. Expose permissioned custom messages, synchronised variables, server and client script scopes, persistent state, connection events and network priorities. Validate sender, schema, recipients, rates, permissions and actions for official and community code alike. Keep live multiplayer editing locked.

Provide integrated player, server, mission, save and mod-profile management plus permissioned remote administration. Support configurable administrative, gameplay and error logs. Report CPU, memory, tick backlog, bandwidth, queue delay, corrections and join progress. Prioritise server validation and information restrictions. Exclude invasive kernel anti-cheat.

See the [network review](architecture/NETWORK_REVIEW.md) for current trusted-LAN limits and verification. Test §2 workloads under real network impairments before claiming capacity.

## 11. Graphics, animation and audio

### 11.1 Art direction and lighting

See the [GR01 pipeline audit](architecture/GR01.md) for the implementation
baseline and the [GR01 results](results/gr01.md) for presentation behaviour.
The graphics sequence is in the
[roadmap](ROADMAP.md#graphics).

**Lighting and colour · GR03.** Use neutral daylight, cooler open shade
and the natural warmth of a low sun. Keep a fixed authored exposure
across weather boundaries. An explicit camera sequence can animate it.
Use the same continuous observer sample for the visible weather front,
atmospheric extinction and moonlight. Cloud cover softens direct light
and shifts the balance towards diffuse skylight. Count each cloud shadow
once. Local lamps keep their own intensity. Disabling weather keeps the
mission calendar, day length, sun and moon. Test changes to AI vision
separately from display changes. See [lighting results](results/gr03.md).

**Shadows and shelter · GR04.** Keep continuous sun movement. A stable
camera can reuse visibility and optical projections when only light
moves. Preserve off-camera casters, shared terrain edges and moving
silhouettes. Derive shadow bias from the receiving plane. Use local
geometry for shelter, independent of absolute altitude. Apply it to
diffuse skylight alone. Never let a contact cue reveal an obscured
actor. See the [GR04 results](results/gr04.md).

**Vegetation · GR06.** Keep tree roots, trunk contacts and sight policy
independent of the camera, leaf colour and graphical detail. Authoritative
observers query explicit and streamed stands using the same rule. Match
the crown and its lighting through changes of detail. Only keep a short
overlap if it preserves concealment and is stable and affordable. Keep
living ground cover distinct from debris. A vegetation preset may select
a fixed leaf phase or provide a calendar evaluated at mission start.
An explicit phase wins. Preserve existing defaults and leave live changes
for a separate decision. Prepare casters only for active shadow layers.

**Natural shores and lakes · GR07.** Shape a connected lake's real
bank in the public terrain tools. Build its final water mask, material,
contact depth and directional shelter from that edited bed. Keep one
authoritative mean water level. On maps that opt in, weather drives
ripples and small waves. A world or mission can select a fixed state,
including perfectly still water. Use the same world coordinates and
mission clock across camera views. Fade any visual displacement at dry
land and mesh boundaries. Keep reflection precision independent of the
terrain detail setting. Budget with the main view and optics together.
See the [Citadel checks](results/gr07.md).

**Terrain transitions.** Use the surveyed road width, shoulder and
finite ends for the visible surface and physical queries. A property may
connect its drive to a named entrance through the public settlement tools.
Otherwise retain its gate approach. Keep surface wear distinct from water,
underlying material and snow. Anchor textures to the world and fade
detail continuously across distance changes. Use the existing materials
first. Roof shelter remains a separate weather decision.

**Shared materials.** Stock and mod authors use the same colour,
sampler and surface definitions. Treat glTF colour factors as linear.
Decode colour textures once, keep masks and data channels separate
and preserve UVs on moving and damaged parts. Author tile size in metres
on settlement surfaces. Keep colour-only art valid. Reuse immutable
images across in-flight frames and keep mutable targets local to each
frame. See the [material results](results/gr02.md) and
[authoring examples](PACKAGES.md).

**Display controls.** Give gameplay its own frame cap (120 FPS by default,
including an Unlimited option) and VSync (Auto, On or Off). Auto prefers
Mailbox. Use FIFO for On and as a visible fallback if the requested mode
is unavailable. The live background has its own fixed scale and rate,
defaulting to 100% and 60 FPS for new profiles. Preserve saved choices.
Diagnostics comparing presentation modes bypass player limits.

**Graphics direction · 1 January 2027.** Use the simple forms and clear
materials of games from around 2010–2012. Battlefield V is the ceiling
for visual ambition. Use Arma 3 as a reference for character and vehicle
detail, Half-Life 2 for economical buildings, Battlefield 3 for terrain,
Far Cry 3 for vegetation, Battlefield V for lighting and weather, and
Bad Company 2 for readable destruction. These are visual references only.
Use original or licensed work and preserve the functional placeholder rule.

Choose lighting and material quality before polygon count. Author real
textures at consistent physical scale and make every feature available
through the public package tools. Keep native output, fixed quality and
stable exposure. Never adapt resolution or settings to frame time.
Distance and projected size may select detail under a fixed policy.
Keep costly real-time global illumination and ray tracing optional.
Precompute and reuse stable work wherever safe. A cheaper image must
preserve visibility, cover, sensor restrictions and simulation outcomes.

Aim between stylised low-poly and full realistic modelling. Use natural proportions, recognisable silhouettes, convincing materials and restrained textures. Keep models feasible for small teams and individual modders. Provide reusable material presets, shared components and optional detail maps. Preserve model-free authoring under §4.2.

Prioritise convincing, stable lighting and shadows in motion at the lowest measured cost. Use approximation, reuse and caching wherever they preserve the result. Judge scenes at ground level, from interiors, through optics and from the air. Use [one Vulkan 1.3 renderer](results/vulkan-only.md) for the game, live menus, Creator, diagnostics and offscreen checks. Compare matched scenes against saved results from a known revision. Keep the dedicated server and simulation independent of graphics devices. Meet §2 at native resolution. Keep ray tracing outside the baseline.

Choose tree detail by apparent size, including altitude, instance scale and optics. Use simpler shadow geometry where the silhouette permits. Keep forest density and physical trees unchanged. Apply this to all supported species in official and mod packages, including live menus. Target an 80% reduction in combined tree and shadow triangles against the original full redraw, with visual checks taking priority.

Geological worlds · 28 December 2026. Preserve Meridia. A second fictional northern Scandinavian survey uses real landscape proportions as reference, seeded geological regions, connected ranges and an inland lake. No artistic peak ceiling. Authors can sculpt, paint geology and protect features on editable layers before erosion. Official and community maps share the public offline compiler and World 2 runtime. Start with a complete base survey and an 8 km square focus. The owner accepted the [G01 survey](results/g01.md). G02 bakes historical ice flow, runoff, sediment and slope weathering after sculpting and before final drainage and surface classification. Protect authored areas across coarse and fine scales. Keep geological history independent of mission weather. See [erosion review](results/g02.md).

[G03 formations](results/g03.md) derive connected exposures and loose boulders from the surveyed bed, geology and optional author strokes. Bundled and community maps share the same recipes, compiler and instance records. Physical surfaces stay independent of presentation detail. Use the existing terrain pages, atlas and instance passes. Retain a single immutable placement catalogue and construct vehicle collision only around active locations.

[G03.1](results/g031.md) trials one local face. Differential erosion of folded rock layers shapes the terrain. Authors can paint resistance before baking. Terrain, collision and navigation share the resulting surface. Loose rock may supply simplified scans and uses a stable convex contact shape. Keep broader rollout gated on visual review and measured rendering cost.

[G03.2](results/g032.md) retains one public geological recipe for official and community worlds. Bake fractured rock, eight-way debris transfer, selective metre-scale relief and page errors offline. The physical bed remains independent of visual LOD. Preserve sightlines, fixed graphics settings and separate optic demand. Review the single slope before wider deployment.

[G03.3 and G03.4](results/g033.md) trial one connected cliff cut on Fjell. Author the fault and bedding in the public survey recipe. Gate replacement on sustained slope, share the margins with terrain and keep a fixed physical face across all visual levels. Review the result before generalising to additional mountainsides.

[G03.5 and G03.6](results/g035.md) extend this one slope across terrain pages. Share the rock courses, continuous mineral masks and border normals with the neighbouring terrain. Bake retention, then drive seasonal cover from the mission weather on one survey. Limit relief work by view distance. Keep permanent contacts independent of visual snow thickness. Review the slope and hardware cost before expansion.

[G03.7 and G03.8](results/g037.md) use optional joint networks for permanent geometry and compiled scanned materials for close views. Keep one physical surface independent of quality settings. Use bounded parallax, filtered distant materials and height-sensitive snow on the same survey. Gate rollout on review and measured performance.

[G03.9](results/g039.md) extends the seasonal bed over Fjell. Derive optional cliff cuts from sustained steep terrain, respect protected areas and retain the locally authored study. Resolve the same immutable chart for collision and rendering. Far terrain uses the survey and material fields. Keep the map editor as a separate milestone.

[G10.5](results/g105.md) keeps directional ridges, connected shoulders, broad uplift and geological coherence optional in public geological sources. Check competing forms against all eight photographs and independent elevation windows at comparable scales. Keep observational inputs out of game packages. Terrain editing operates on the same reversible sources for bundled maps and mods. Inspect the compiled survey separately from its guides. [Skarv](../assets/maps/skarv) is a separate alpine survey for this work.

[G11](results/g11.md) develops one Skarv valley before wider use. Prioritise complete terrain coverage, connected glacial shapes, exposed bedrock, seasonal snow, believable forest stands, atmospheric depth and close relief. Author them through public map sources with the same tools for mods. A finer view or optic may change presentation work only. Retain the eight landform comparisons and qualify the minimum PC separately from visual review.

The [landscape studies](results/landscapes.md) extend the public editor with variable-width river guides and lake seeds. Bake level water and the bed together. Author summer and autumn crowns and calm-water reflections through package settings. Keep the same collision and visibility rules across visual settings. Verify the cost on Standard before wider adoption.

[G10.4](results/g104.md) cuts intersecting fracture planes into exposed bedrock offline. Share bedding, joints, erosion masks and drainage limits with the geological compiler. Bound fine cuts by local relief and keep runtime survey sampling unchanged.

[G10.3](results/g103.md) uses local cross-slope profiles and rock erodibility to lower flanks and deepen gullies while retaining ridge crests. Share the drainage lattice, protected areas and final interpolation with network shaping. Keep this optional and offline.

[G10.2](results/g102.md) adds optional bedding, joint relief and tributary cuts to the shared offline geological recipe. Preserve authored masks and closed basins, recompute drainage on the finished surface and keep runtime survey readers unchanged.

[G10.1](results/g101.md) adds optional connected bends, downhill branch variation, broader mountain bases and smooth valley transitions to the same authoring recipe. Judge them against identical cameras and a control with the same guides. Keep slopes and summits legible across seeds.

[G10](results/g10.md) establishes bare terrain geometry before erosion, snow and materials. Author crest elevations, widths and branching in the public geological recipe. Keep generation offline and verify from multiple angles before any production rollout.

Use the [eight mountain references](results/mountain-references.md) at each terrain generation and mountain rendering review. Test a range of shapes through one public toolchain and check new seeds before claiming generalisation.

[G04–G09](results/g04-g09.md) · 29 December 2026. Keep the regional geography and allow local erosion. Any eligible slope can receive refinement through the public map recipe. Connect sustained steep faces before splitting them for rendering and contact. Preserve significant ridges by projected error and filter fine surface signals at distance. Keep seasonal snow separate from the solid bed. Retire superseded official rock scatter while retaining compatibility for authored packages. Measure query cost and residency alongside visible geometry.

World authoring · 27 December 2026. Preserve Meridia’s geography and regenerate its detail through the same public tools and data as mods. Authors specify endpoints, optional intermediate points, road class and parameters. Support automatic terrain following and explicit alignments. Compose habitat, surface and regional erosion rules as editable layers. Bake expensive natural processes offline. Keep weather, wear and mission changes sparse and authoritative at runtime. Match the winter menu’s environmental quality in a playable kilometre from every direction before replacing its separate backdrop. Validate at fixed settings on the 8 GB minimum profile. See [implementation evidence](results/world-authoring.md).

Winter island · 27 December 2026. The owner approved dense, uneven forest stands with clearings, young growth near tracks, both maintained and neglected routes, and an initial 20–30 cm of snow with occasional snowfall. Preserve muddy wheel lanes and exposed banks. Habitat and route presets govern local cover. The mission calendar, precipitation and traffic change it. Use the same controls for every map package. Keep the live menu until the owner accepts the playable location from all directions. See [winter field review](results/winter-island.md).

Optics and winter terrain · 27 December 2026. Keep a live, full-rate magnified image and its surroundings at native sample density. Share resident data and illumination while selecting visible detail independently. Retain 10 km geometry with weather-dependent sight distances and mist concentrated in low ground. Keep destinations and junctions, allow local terrain-following realignment, and allow ecological regeneration to move individual plants. Apply public presets equally to mods. Compare like-for-like costs before evaluating changed scenery. See [review](results/optics-and-forest.md).

Wet surfaces and frame consistency · 27 December 2026. Diagnose slow frames at fixed quality and keep page publication bounded. Combine persisted deformation with local water retention, drainage, freeze and thaw. Contact and appearance derive from the same reservoir and bed. Use physical relief where contact or silhouette warrants it, packed material detail and instanced clutter elsewhere. Support sky, sunlight and cached local reflections. Only introduce selective screen-space reflections if measurements justify the cost. Keep the reference menu until a playable location meets the visual standard. See [surface review](results/wet-surfaces.md).

Track blending · 27 December 2026. Blend gravel, snow, mud and puddles by local height. Use irregular worn tracks with exposed stones and displaced lips. Support severe loss of mobility after sustained rain and traffic, with recovery from drying and ground frost. Keep physical effects independent of view settings. Combine rough sky reflections with the cached local skyline and shadowed sunlight. Defer screen-space tracing to a measured review. See [track checks](results/track-blending.md).

Snow on roads · 27 December 2026, revised. Leave undriven surfaces under the same seasonal snow as the surrounding ground, including the centre and both verges. Only the existing worn wheel grooves and actual traffic compress or expose snow. Do not paint a road-width winter strip or blend its sides. The surface beneath is visible as snow melts. Retain older margin profiles for mods. See [snow checks](results/wheel-snow.md).

Winter grooves and reflected sky · 27 December 2026. Show frequently travelled forestry tracks with broken mud ridges and seasonal pooling. Keep snow between the lanes and beyond them. Start the exploration mission near freezing through its weather profile. Use directional cloud samples and filtered static skyline probes in both lenses. Keep water and ice independently visible through thaw. The menu remains the visual reference. Keep individual tread history and screen-space tracing deferred. See [rut checks](results/winter-ruts.md).

Optimise terrain and vegetation for total frame cost at fixed user settings. Extra geometry is acceptable when measurements show a net saving without noticeable visual degradation. Start with simple caching, conservative visibility and specialised shading on the shared package path. Preserve surface response, cover, shadow silhouettes and detail inside magnified views. Evaluate the surrounding view at its own projection. Check movement, edits and return trips as well as stills. See the [renderer review](results/world-rendering.md).

**Vegetation · 30 December 2026.** Tune Skarv first on the shared renderer. Use the physical stand for trunks, collisions and cover. Vary the spacing, orientation and silhouette of grouped crowns within their existing cards. Let public habitat settings shape local patches of grass and fronds. Apply wind, flattening and snow cover without moving the roots or rewriting instances every frame. Keep debris still. Check matched winter and summer views, silhouette repetition, placement stability, draw cost and memory. See [Skarv vegetation](results/skarv-vegetation.md).

Interpolate terrain lighting across shared height samples, including wheel cuts. Preserve hard edges on manufactured objects. Vehicle definitions control beam output, aim and spread. Preserve highlight detail on snow with fixed exposure in the main view and optics. See [terrain lighting checks](results/terrain-lighting.md).

Exclude automatic eye adaptation. Keep ordinary camera exposure stable when moving between rooms and outdoors or looking towards a bright sky. Looking away from a light must not trigger a delayed change in brightness. Preserve real changes from weather, time of day, lamps and equipment. Keep night dark and interiors readable through deliberate lighting.

After twilight, remove the ambient brightness floor. Derive lunar phase, direction and rise and set from the mission calendar, geographic coordinates and local solar time. Attenuate moonlight through cloud. A new moon or one below the horizon leaves unlit ground black. Keep artificial lights independent. Use the same sky, directional shadows and fixed exposure in missions, live backgrounds and optics. A local dominant flare shares the two existing maps with the moon. During overlap give each one near projection. A flare alone retains both ranges. An out-of-range flare must leave the moon shadow intact.

### 11.2 Volumetrics, weathering and fairness

Volumetric atmosphere, fog, clouds and dense smoke are required. Scale sampling, resolution and cosmetic detail. Keep atmospheric conditions, visible depth and obstruction consistent with §8.6. Preserve meaningful vegetation, shadows, darkness, smoke and other concealment across quality presets. A graphics setting cannot expose a concealed player. Research and measure approximations before choosing techniques.

**VOL01 · 29 December 2026.** Use one public weather profile and mission clock for atmospheric visibility, fly-through cloud, mist and lighting. Combine wind-driven local smoke and dust with the weather along the sight line. Keep obstacle interaction local to the parcels. Use cached cloud shadows, approximate multiple scattering and depth-aware reconstruction. Retain independent optics and invalidate unsafe history. Skarv winter is the first example. The combined 1080p GPU target is 2 ms including the active optic on the §2 minimum PC. Keep ordinary CPU overhead below 0.25 ms and additional GPU working memory below 48 MiB. These are targets awaiting [hardware qualification](results/vol01.md).

Vehicles, clothing and equipment accumulate mud, snow, water, dust and other visible contamination according to exposure and world conditions. Drive appearance from the same state across views. Visual wear does not introduce weapon reliability or personal equipment damage.

### 11.3 Shared picture-in-picture views

Use genuine secondary views for magnified optics, vehicle weapon sights, mirrors, reversing cameras, cockpit instruments with camera feeds, security cameras and comparable creator-defined devices. Expose camera position, orientation, projection, sensor mode, display surface, resolution and update policy through the public content system. Respect server permissions, occlusion and sensor limitations. Share work where valid and avoid simulating a second world. Keep primary gameplay views responsive. Allow quality and refresh scaling for secondary displays.

### 11.4 Character and camera presentation

Keep one physical character across first and third person. Use authored animation with procedural contact adjustments for terrain, grips, ladders, equipment and vehicle controls. Preserve free look, natural reload posture, local injury responses, contextual ragdoll recovery and casualty attachments. Support custom rigs and proportions with editable anchors. Preserve meaningful poses and signals while scaling decorative motion.

Players can independently reduce or disable head bob, camera shake, motion blur and secondary equipment motion. Keep physical aiming, viewpoint permissions, injury and handling effects unchanged.

### 11.5 Audio and communication

Provide positional sound with travel time, obstruction, environmental acoustics, changing engine and equipment sounds, surface-dependent footsteps and hearing protection or impairment. Offer speaker and headphone modes and optional reduced dynamic range. Keep simulation and AI hearing independent of playback volume, mute and device availability.

Integrate proximity speech, vehicle intercom and equipment-based radio networks. Default to push-to-talk with optional voice activation and separate bindings. Preserve whisper, normal and shout levels, multiple monitored networks, relays, interference, appropriate AI speech, lip motion and permission-aware accessibility cues. No required external communication software.

### 11.6 Performance research

Keep useful GPU resources resident within budget and transfer only changed ranges when that reduces total cost. Reconstruct predictable geometry from shared layouts. Preserve the same controls for stock and community worlds. Never depend on GPU visibility or readback for simulation authority. Compare memory placement, mapped writes, device copies, waits, image differences and full frame time separately. See [GPU transfer results](results/gpu-transfers.md).

Consider mobile rendering techniques alongside desktop methods. Prefer reusing stable work, limiting unnecessary pixel shading and controlling memory traffic. Verify costs, motion quality and fairness on §2 hardware. See the [mobile study](architecture/MOBILE_RENDERING.md), [volumetrics study](architecture/VOLUMETRICS.md) and [presentation review](architecture/PRESENTATION_REVIEW.md). Algorithms, budgets and libraries require measurement.

## 12. Mission scripting, modding and development tools

### 12.1 Start with a blank project

New Mission opens a blank project without a guided wizard or generated gameplay. Use ordinary files in one project folder. Keep examples available to open separately. Integrate the six workspaces in §4.7 and use the same public tools for official and community content. Write JavaScript in external editors. Keep visual tools focused on placement, configuration, inspection and testing.

### 12.2 Query the map directly

Scripts can find and inspect existing map features through the public API, including settlements, roads, terrain, buildings, rooms and entrances. Support lookup by stable identity and spatial queries by type, area or proximity. For example, a script can find the nearest accessible building in a settlement without the author first drawing a zone around each building. Distinguish published map data from current world conditions such as a blocked doorway. Respect the caller's permissions and AI knowledge under §§9–10.

For mission-specific locations, save drawn points, routes, polygons and volumes separately from scripts. Offer Copy coordinates as well. Use stable references so moving or renaming an area leaves its scripts intact. A mission using only map queries needs no hand-authored location file. Keep map edits in mission overrides.

### 12.3 Run the editable mission copy

When a mission uses a reusable script function, automatically include its editable source and required script helpers in the project. Include each dependency once and show its origin and version. Preview, export, hosting and joining must all resolve the same mission-owned code in the appropriate execution scope. An installed library update cannot replace it. Offer an explicit comparison and update that preserves local changes. Missing required source must produce a clear error. Never silently substitute a global implementation.

This applies to reusable script functions. Native engine operations remain behind documented API calls. Required mod systems stay declared dependencies under §4.8. Keep server-only source out of client downloads under §10.2. Show the distinction in the Function Library before use.

### 12.4 Extend the tools

Provide searchable offline API help, examples, editor hints and validation from the active profile. Describe parameters, units, results, errors, permissions, persistence and networking. Let mods add property panels, configuration and previews within Creator. Show which package supplied each value, what an override changed and how to revert it. Preserve originals.

### 12.5 Test and apply changes

Offer one-click local multiplayer tests with a dedicated authority, selectable local clients and simulated latency and loss. Support solo preview, late joins, disconnection and repeatable starting conditions. Inspect events, script errors, variables, AI decisions and resource costs per package. Preserve normal disclosure rules in player views.

Discard preview changes by default. Let authors review differences and apply only selected changes to the project. Keep preview state separate from real saves. Live game masters retain permissioned gameplay actions without development or script editing privileges.

### 12.6 Validate and export

Use the public runtime loader to check exports in a clean profile. Report missing references, incompatible dependencies, conflicts, permissions, client and server files, sizes and measured performance before publication. Block invalid packages. Treat ordinary performance concerns as warnings and mark unmeasured costs clearly. Keep local export separate from publishing.

See the [creator review](architecture/CREATOR_REVIEW.md) for evidence and acceptance checks.

## 13. Engine architecture and internal design

Choose the best durable result for players and creators. Prefer simplicity among solutions that meet the requirements. Delivery speed alone never justifies lower quality or an unmeasured shortcut. See the [engineering review and comparison limits](architecture/ENGINE_REVIEW.md).

### 13.1 Ownership

Keep a modular C++ core. The session owns time, resolved packages, system ordering and commit. Each system owns its state. Use explicit calls for known dependencies and typed changes for other consumers. Transport, presentation and tools observe authorised committed data and submit validated requests. A dedicated session requires no presentation devices. Isolate sessions and reject stale asynchronous results after restart.

### 13.2 Time and correctness

Keep 100 Hz as a comparison baseline under §2. Validate input, run due and continuous work, resolve immediate dependencies in stable order, then publish. Consume one-shot inputs once. Persist gameplay random streams separately from presentation. Retain debt with bounded catch-up and report overload. Restrict new work and pause safely with an explanation if essential work cannot recover. Never silently lose accepted actions. Independent presentation, transport and storage rates cannot change gameplay.

### 13.3 Storage

Share immutable definitions. Separate dense frequently used state from uncommon data. Use durable IDs across saves and checked generational handles at runtime. Reuse scratch storage. Compare sparse updates with contiguous passes at high change density, preserving validation and publication guarantees. Prove sleep, wake and elapsed-time work equivalent to active simulation including boundary events.

M06 owner decision · 26 December 2026. Share conservative query bounds at the same committed pose revision. Preserve exact intersections, stable tie order, materials, permissions and current terrain across all packages. Measure index maintenance and scheduling against exhaustive queries. Keep Jolt responsible for its physical bodies. See [spatial evidence](results/m06.md).

### 13.4 Scheduling

Manage one CPU budget across simulation, presentation, streaming and libraries. Run small work inline. Batch independent work with explicit read and write boundaries, private outputs and stable merges. Keep a serial verification path. Account for waits, contention and backend workers. Avoid blocking compute workers on disk or dependent queued work. Compare under simultaneous hosting and play before changing scheduling.

### 13.5 Memory and streaming

Budget every system including temporary peaks, queued work and pinned data. Share spatial coordinates while loading simulation and presentation independently. Keep the map queryable without render assets. Prioritise essential state, then visible assets and speculative work. Require critical data before dependent commits. Bound background queues and discard obsolete previews. Keep sparse regional changes separate from published content. Retain the previous valid checkpoint on failure. Test the entire host and client with OS pressure on 8 GB installed RAM.

### 13.6 Public operations and evidence

Resolve stable names at load. Expose efficient native bulk operations, filtered events and bounded queries with explicit continuation to every package. Charge deferred and native work to its caller. Provide creators with integrated profiling for CPU, memory, script calls, network and assets subject to information permissions. Preserve editable helpers under §12.

Require comparable before and after evidence for significant features and optimisations. Follow §2 and the permanent rules. Include tail latency, work completed, input responsiveness and measurement overhead. Report repeatable regressions and justify any accepted trade-off. Keep fixed visual settings. No performance claim based on less gameplay work.

## 14. Audit decisions

Adopt the [Phase 14 dispositions](architecture/AUDIT.md). Keep the measured C++ foundations. Address diagnostic retention, bounded histories, session ownership, shared actor commands and private replication before increasing simulation scale. Preserve existing fixtures until their replacements demonstrate equivalent behaviour. Keep recorded limits visible until verified on the relevant platform.

## 15. Final specification and development roadmap

Sections 1–13 govern behaviour. The [roadmap](ROADMAP.md) specifies the delivery order, integrated demonstrations and performance checks. The [source layout](architecture/LAYOUT.md) assigns responsibilities and migration references. The implementation record belongs in the [handover](HANDOVER.md). A planned file is documentation until implemented and tested.

## Review sequence

Design phases 1–15 are recorded. M01 requires explicit diagnostic recording, bounded optional overlay sampling and separate reference and release-map workloads. Ordinary play, preview and multiplayer must avoid automatic diagnostic files and replay retention. Compare only complete equivalent work. See the [accepted measurement protocol](architecture/M01_REVIEW.md). Each milestone retains the research, discussion and approval process in [the project rules](../AGENTS.md).

On 26 December 2026 the owner closed M01 and M02 with Windows evidence on `304ac66`. The [remaining qualification and optimisation tasks](TODO.md) retain the original §2 targets. The owner approved the six [M03 recommendations and twenty stages](architecture/M03_REVIEW.md). Keep checked C++ storage, independent simulation and preview lifetimes, one LAN endpoint per process for now, and inline execution unless equivalent measurements favour a batch. The owner closed M03 on 26 December 2026 after both Windows workloads on `f0df56a`. See the [implementation record](results/m03.md) for tested boundaries and [remaining work](TODO.md) for outstanding qualification. The owner selected A, B, A for [M04 gameplay](architecture/M04_REVIEW.md#approved-gameplay-decisions). The owner approved all six recommendations and the [20-stage order](architecture/M04_REVIEW.md). Keep commands actor-relative, validate control generations on the authority, reserve contested resources at physical steps and rotate simultaneous claims deterministically. Use one operator per control group. Keep LAN return credentials outside script state, logs and saves. [Implementation and remaining limits](results/m04.md).

**Diagnostic retention.** Explicit interactive tests and formal benchmarks
may measure incidents. Merge nearby triggers and keep the worst 32 per run
with local context. Preserve complete benchmark inputs to validation and
percentile calculations. Keep ordinary play, player preview, F3 and
multiplayer free of automatic incident recording. Avoid waits for late GPU
results. See [incident criteria and overhead](results/incidents.md).

M04 closed by owner on 26 December 2026 with [Windows evidence](results/m04.md) on d7f1943 and [open qualification tasks](TODO.md). Apply the permanent [testing cadence](../AGENTS.md#permanent-testing-cadence). Keep per-implementation correctness and per-milestone regression and Linux performance checks. Run one staged Meridia benchmark every 3–5 milestones with earlier targeted exceptions for material risks. Include PiP and stock and assisted driving in that same run. Use the same release package for diagnostic play.

M07 owner decision · 26 December 2026. Approve the [persistent world plan](architecture/M07_REVIEW.md). Campaigns are explicit, separate from selective progress and scoped to a locked mission and its dependencies. Keep solo and network slots independent. Save on clean shutdown and every five simulation minutes by default. Pause empty dedicated campaigns and freeze offline time by default. Missions may enable empty-server simulation or environmental catch-up separately. Persist named script timers and preserve references across region boundaries. Recover a validated earlier generation, report its time and require an independent copy for conversion. Qualify any storage dependency on both platforms first. See [verification](results/m07.md).

M08 owner decision · 26 December 2026. Approve the [shared gameplay plan](architecture/M08_REVIEW.md), all six recommendations and four ordered checkpoints. Prefer compatible fitted pouches. Reject removal without a legal destination and allow explicit loaded drops. Repair attached parts in place. Structural reconstruction requires an authorised workshop unless mission policy explicitly changes that rule. Reserve Creator, final rendering and flight dynamics for their own work. Keep M05–M08 Windows qualification together. See [implementation status](results/m08.md).

Automatic direction changes · 27 December 2026. When the driver requests forward while reversing, disengage reverse immediately and use the service brakes until the existing safe shift speed. Select forward without another hold. Keep the deliberate hold for entering reverse. Releasing the pedals must allow rolling under gravity without engine-driven creep. Apply the same rule to stock and mod drivetrains.

Ground vehicle simplification · 27 December 2026. The owner approved [raycast wheels and spring suspension](results/vehicle-rays.md) shared by stock and mod vehicles. This supersedes the earlier cylinder contact requirement. Keep the rigid chassis, package-defined spring and damper settings, ground deformation, shared authority and handling checks. Retain 100 Hz and four substeps based on the comparison.

Vehicle presentation · 27 December 2026. Approved [V06–V10](results/vehicle-v10.md) in order. Separate mechanical updates from geometry, retain valid sun cascades and rigid parts, bound headlight work and compare identical fleets. Preserve full contacts, graphical quality, shared package inputs and simulation authority.

Vehicle activation · 27 December 2026. Approved [V01–V05](results/vehicle-v05.md) in order. Preserve full cylinder contacts, 100 Hz and four substeps. Share field selection, query pruning, incremental collision preparation, sleep and soil work across validated stock and mod vehicles. Never defer required contact or wake-up work. Rendering and further stages remain separate decisions.

Vehicle soil verification · 27 December 2026. Compare the effect of load on equivalent, unpowered ground contacts. Verify surface churn separately at controlled slip and during powered driving. Equal throttle can produce different slip distances. Keep the check common to wheel and belt contacts, including package-defined vehicles. See [test evidence](results/vehicle-soil-checks.md).

M08 vehicle optimisation · 26 December 2026. The owner approved the [20-stage contact and profiling pass](results/m08-vehicles.md). Preserve 100 Hz, four substeps, full cylinder contacts and shared authority for every controller. Prefer exact terrain queries and retain the general solver for ambiguous contacts. Worker adoption requires repeatable gains under load. The fleet budgets remain provisional.

M08 hybrid decision · 26 December 2026. Approve the [six recommendations and three decisions](architecture/M08_HYBRID_REVIEW.md) for controlled experiments. Permit cheaper contact on proven smooth support, retaining detailed fallback, 100 Hz and four substeps. Compare acceleration, braking and turning within 5% while preserving gameplay outcomes, authority, save continuity and repeatability. Review [evidence](results/m08-hybrid.md) before replacing the production solver. Treat timings as provisional.

M08 hybrid follow-up · 26 December 2026. The owner approved the [30-stage follow-up](results/m08-hybrid-followup.md). A damaged belt can leave the other side powered, with mobility determined by actual ground contact and resistance. Allow articulated chains subject to validated connections and shared resource budgets. Promote the hybrid automatically only after handling, persistence, multiplayer and performance checks all pass. Keep rollback available and preserve one authority across all vehicle definitions.

C02 · 27 December 2026. [Models](PACKAGES.md#models) remain optional.
Use one public glTF 2.0 source compiler and versioned TOP2 reader for
official and mod packages, with legacy TOP1 support. Prefer automatic
detail levels with authored overrides. Preserve named hierarchy, skin and
clip data for later animation work. Keep transforms, material inspection and
explicitly approved collision fits available to creators. Visual detail and
mesh availability cannot determine simulation behaviour.

C03 · 27 December 2026. The owner approved the woodland study and
stages 41–80. Use an original British-inspired infantryman around 10,000
equipped triangles, configurable clothing, heads and build, and deliberate
movement. Share one public character, rig, animation and model contract
between official and mod content. Drive live meshes from gameplay poses,
preserving authoritative grips, injury, rescue and seat positions. Keep
first-person visibility, mesh detail and palette residency local to
presentation. Review in Sandbox and test crowds independently of AI.

C04 · Base human anatomy and proportions. Use a fitted base layer and
a male reference first. Support mission-selected physical profiles via
the same skeleton package contract for stock and mod characters. The
approved goal includes physical stature, eye height, reach, collision and
hit regions. Do not derive strength or stamina from body composition.
Allow roughly 12,000 triangles for the closest equipped character before
separate weapons. Review the front, side and rear at stage 30 before the
deformation and gameplay integration pass.

C05 · Head review. Prioritise one unmasked male MakeHuman head, shown
from multiple angles in the existing fitted clothing. Keep it available
through an optional public Sandbox package during review. The reference
does not change the default playable character.

C05 · Appearance review. Compare additional male faces, hairstyles and
fitted balaclavas through character presets in the same Sandbox package.
Select a single head_style per character. Keep cosmetic choices separate
from equipment behaviour and protection.

C06 · Modular characters. Use one animated body and inventory-driven
clothing for human, AI and civilian characters. Keep face, hairstyle and
facial hair with the character across controller changes. Separate upper
clothing, trousers, gloves and boots. Balaclavas are physical, lootable
items. Author visual coverage and fitted substitutes independently from
protection. Use shared geometry, cached selections, compatible rig bindings
and view-dependent detail. The first reference is a fictional northern
European woodland kit. Official assets and mods use the same declarations.

**Art scope for all systems.** Keep existing C06 assets as placeholders.
Use minimal replacement geometry when needed to test functionality.
Prioritise simulation, performance and public authoring. Keep visual
quality capabilities in the renderer and animation system. Art direction
and final asset production belong to artists unless explicitly requested.
