# Decision and coverage register

The owner accepted the [Phase 14 audit recommendations](AUDIT.md). The [Phase 15 roadmap](../ROADMAP.md) and [source layout](LAYOUT.md) record delivery and verification. See the [handover](../HANDOVER.md) for implementation status.

Historical R001 proposal. [Master Design v2](../MASTER_DESIGN.md) governs reviewed topics, including version retention, external code editing and native code restrictions. See the [review sequence](../MASTER_DESIGN.md#review-sequence) and [Phase 11 research](PRESENTATION_REVIEW.md).

[Design index](README.md) · 23 December 2026 · R001 · Master v0.3

This is a cross-reference for implementation reviews. It records design coverage, not implementation completion. The owner’s latest instruction takes precedence. Preserve confirmed outcomes, expose configurable ones to their designated controller and keep exclusions out. Resolve ambiguities explicitly. The private handbook retains its own ADR identifiers. This register neither renumbers those records nor publishes their source material.

## Coverage by master section

| Section | Primary design | What must be demonstrated |
| --- | --- | --- |
| §1 Engine | [Runtime](RUNTIME.md), [validation](VALIDATION.md) | Same simulation across modes, measured resources and uninterrupted accurate remote work |
| §2 World | [World](WORLD.md) | Seamless traversal, retained edits, weather, water, vegetation and usable interiors |
| §3 Graphics | [Presentation](PRESENTATION.md) | Original assets with moderate modelling detail, lights, PiP, atmosphere, sensor limits and equal visibility at low settings |
| §4 Interaction | [Simulation](SIMULATION.md) | Movement, reach, hand occupancy, equipment, posture, vehicles and control devices |
| §5 Anatomy | [Simulation](SIMULATION.md) | Local injury, treatment, exertion, fatigue and agency with settings varied |
| §6 Animation | [Presentation](PRESENTATION.md) | One pose across views, adaptable anchors, impact response and contextual physical recovery |
| §7 Weapons | [Simulation](SIMULATION.md) | Individual flight, equipment compatibility, magazine identity and physical handling |
| §8 Ground | [Simulation](SIMULATION.md), [world](WORLD.md) | Independent response, components, crew, mounted stores, damage and recovery |
| §9 Aircraft | [Simulation](SIMULATION.md) | Surface and rotor behaviour, accessible controls, separation, damage, sensors and crew |
| §10 Physics | [World](WORLD.md) | Sweeps, sleep, wake, constraints, collapse, persistent rubble and obscurants |
| §11 AI | [Simulation](SIMULATION.md) | Same physical rules, limited knowledge, leadership, autonomous action and mod extension |
| §12 Sound | [Presentation](PRESENTATION.md) | Travel time, obstruction, equipment, proximity speech, AI hearing and radio permissions |
| §13 Logistics | [Simulation](SIMULATION.md) | Physical stock, engineering, servicing, conservation and optional mission economy |
| §14 Creator tools | [Authoring](AUTHORING.md) | Live-test scripted rules, collaborative edits, restricted game masters and saved changes |
| §15 Multiplayer | [Sessions](SESSION.md) | Authority, prediction, admission, offline operation, recovery, monitoring and administration |
| §16 Mods | [Authoring](AUTHORING.md) | Compatible content, safe scripts, explicit native trust and unresolved release terms |
| §17 Corrections | This register | Check C01–C36 before a change is accepted |
| §18 Decisions | This register | Resolve applicable O entries before treating candidates as permanent |
| §19 Evidence | [Validation](VALIDATION.md) | Comparable workloads, failed controls, preserved evidence and honest status |
| §20 Final scope | [Authoring](AUTHORING.md), [validation](VALIDATION.md) | Initial content, player tools, portable deployment, channels and minimum host |

## Proposed engineering choices

All rows are RECOMMENDED for investigation. None selects a permanent dependency. Use the named gates in [validation](VALIDATION.md) and revert to the comparison path when the candidate fails. A version-specific audit of reuse, support, licence, cost, portability and removal is required before adoption.

| Question | Candidate and reason | Alternative and decision evidence |
| --- | --- | --- |
| Core | Keep the existing independent C++20 fixtures to minimise migration risk | Compare a managed host and selective reuse on equal headless work, deployment, ownership and interop costs. E001–E002 and rights review remain open |
| Storage | Generation-safe directory and dense domain pools give explicit lifetime and efficient iteration | Compare simple full scans and sparse membership under creation, deletion and dense changes. E003 |
| Scheduling | Shared bounded jobs with deterministic merge provide one place to measure contention | Compare serial and fixed partition execution including failure and saturation. E004 |
| Position | Integer cells and local offsets support simultaneous distant origins | Compare global doubles with local extraction under precision, seam, packet size and physics tests. E007–E008 |
| Physics | Narrow world-query and body adapters allow replacing solver internals | Compare focused custom kernels and reviewed libraries on continuous contact, stacking, constraints, portability and retained state. E007–E009 |
| Rendering | The owner selected Vulkan 1.3 for the game, live menus and offscreen checks. Keep simulation independent of the graphics device. | Use [matched Vulkan captures](../RIDGE.md#evidence-and-limits). Compare CPU submission, GPU time, memory and driver coverage on equivalent workloads before claiming gains. E011–E012 |
| Effects | Data-driven client emitters and independent sound consumers support multiple causes | Compare current shader-specific code against matching single events, overlapping sources, load and disabled devices. E005 and E011 |
| AI | Event wakes, scheduled decisions and a capability-aware route graph preserve individual agency | Compare exhaustive reference updates and alternative navigation backends under dynamic edits, limited information and active workloads. E003–E006 |
| Network | Trial a reviewed datagram transport with reliable channels and replaceable messages behind a service interface | Compare independent candidates and a loopback reference for offline support, loss, reorder, queue growth, latency and platform behaviour. E005–E006 |
| Persistence | Versioned full checkpoints with changed pages and verified publication constrain recovery work | Compare full rewrites and bounded delta chains on long campaigns, interrupted writes and peak memory. E009–E011 |
| Script host | Restricted embedded text runtime with explicit serialisable state supports authoring and recovery | Compare candidate VMs with identical API examples, quotas, debugger hooks, platform support and migration tests. Creator workflow and E010 |

## Correction checks

| Master IDs | Review rule |
| --- | --- |
| C01, C02, C05 | Windows and Linux. Separate scale targets from limits and distinguish minimum hardware from suggested reference hardware |
| C03, C28, C36 | Preserve remote accuracy and server-local AI. Validate collision simplifications independent of observer distance |
| C04, C26, C32 | Preserve source and distribution intent, informed native access and external package workflows |
| C06, C07, C29, C31 | Allow complete structural collapse and settled collision. Preserve persistent changes. Avoid full soft bodies and leave generic body parameters open |
| C08, C09, C10, C33, C34, C35 | Retain agency, direct treatment, extensible anatomy and independent visual severity. Optional food and water. No sleep requirement |
| C11, C12, C30 | Use authored foundations, procedural adjustments and adaptable rigs. Attach casualties. Contextual ragdoll only |
| C13, C14, C15 | Capacity and access matter. Preserve exclusions for weapon faults and kit degradation. Use purpose-specific surface behaviour |
| C16, C17, C18, C19 | Detailed underlying flight, accessible controls, ordinary taxi, no jettison, one fuel resource, naval extension points only |
| C20, C21, C22 | Retain physical supplies, heavy service access and general resources. No compulsory specialist part, building inventory or crane system |
| C23, C24, C25, C27 | Script-first missions and optional rules. Separate preview and live privileges. Server discovery and dependency offering remain separate from mod browsing |

## Open decisions and resolved exceptions

| Master IDs | Status and decision point |
| --- | --- |
| O01 | OPEN. Confirm representative load, maximum-battle applicability and acceptance statistic before a performance verdict |
| O02, O03 | OPEN. C++20 is in use. Final stack and wider reuse audit require comparative evidence. No external source imported by this review |
| O04, O05 | OPEN. Validate coordinate range and precision. Retain both terrain sources without committing to procedural settlement scope |
| O06, O07 | See [§11](../MASTER_DESIGN.md). Natural proportions, moderate geometry and native performance targets. Secondary display scaling is separate from full-frame upscaling. |
| O08, O09, O10 | PARTIAL · 24 December 2026. Owner approved additional abdominal volumes, observation and examination, persistent disability, natural recovery and a black screen during complete unconsciousness or death. No speech while unconscious. Mission controls respawn. Drug choices and detailed non-graphic cues remain open. [Implementation status](../results/ridge-medical.md) |
| O11, O12, O13, O14 | OPEN. General body properties, ground component separation, cargo volume and aircraft towing remain distinct from confirmed requirements |
| O15, O16 | OPEN. Heavy handling and spare part consumption must preserve physical stock without compulsory specialist equipment |
| O17, O18 | OPEN. Choose collapse thresholds, consolidation, propagation, particle and debris limits through tests and explicit retention rules |
| O19, O21 | APPROVED in [§9](../MASTER_DESIGN.md). Optional personality, configurable memory decay, opt-in scavenging, explanations and replaceable decision stages. Benchmark implementations before selection. |
| O20 | RESOLVED inclusion of reconnaissance and attack drones. Detailed behaviour and roster remain open |
| O22, O23, O24 | [§12](../MASTER_DESIGN.md) approved. Embedded JavaScript, direct map queries, editable mission-owned functions, external code editors and local preview only. Exact signatures remain open. |
| O25 | [§10](../MASTER_DESIGN.md) approved. GameNetworkingSockets is the preferred candidate. Validate release, identity, compensation window and rates |
| O26 | RESOLVED exclusion of after-action replay, statistics recording and debriefing. Retain diagnostic checks only |
| O27 | [M07](M07_REVIEW.md) requires isolated campaign slots, locked dependencies, validated copies and no implicit state transfer across missions. Full recovery remains under verification. |
| O28 | RESOLVED distribution direction. Personal repositories, conditional Workshop, no mod browser |
| O29, O30 | OPEN. Specific rosters and variants, assisted climbing, special breaching and radio capture are unselected |
| O31, O32, O33, O34 | OPEN. Licence, standalone fee, third-party and contributor terms and governance require separate decisions |
| O35 | MIXED. Optional scripted capture remains possible. No mandatory depot rules or inferred campaign transfer. Respect resolved exclusions |

## Configuration authority

| Controller | Scope | Conflict handling |
| --- | --- | --- |
| Server operator | Admission, roles, permitted mods, update limits, save intervals, logging, rotation and optional empty pause | Refuse incompatible sessions before play. Record policy and reason |
| Mission through validated API | Camera, HUD, respawn, medical, fatigue, suppression, morale, injury presentation policy, environment, crater modes, debris limits, logistics, communication, AI and optional objectives | Replicate the effective version and save it. Validate dependent systems before changing it |
| Player | Bindings, supported devices, presentation quality, mute, permitted assists and reduced graphic content | Allow stricter personal graphic filtering. Never grant extra information or alter shared outcomes through quality |
| Creator and package | Definition capabilities, assets and script behaviour within declared permissions | Validate on load. A package cannot grant itself operator or native privileges |

Record conflicts with their exact source and affected interface. Keep unresolved decisions reversible. Revisit this register when requirements, measured limits or implementation evidence change.

## 25 December 2026 · Mission runtime and LAN trial

- Store only explicitly written JSON variables and objective text by
  qualified mission ID and schema version. Full session checkpoints stay
  deferred. Local preview owns an isolated replacement interpreter. A
  network session pins the sources and only the authority executes them.
- Resolve script routes and human control against the same authored roster
  on the authority. Characters continue through the standard movement and
  vehicle systems. Package identity never selects a controller.
- [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets/tree/v1.4.1)
  passed a Linux build and UDP loopback trial. Use direct IP for trusted
  testing. The existing simulation drives both host types. Inputs use
  reliable delivery. Full pose samples normally use replaceable datagrams.
  Large samples use reliable delivery. O25 still needs loss, scale,
  authentication, stale input handling under congestion and prediction tests.
- The [Vulkan uniform layout](../../src/range/uniforms.glsl) retains 96
  vectors for 32 headlight pairs, three per pair. Test both contributions
  independently with fixed scene geometry.

## 25 December 2026 · Multiplayer gameplay

- Combat and care use the existing primary-character action code with
  scoped owner mapping. Separate guest inventories would allow double
  consumption. The authorisation point remains the live server query.
  [Epic's ordering guidance](https://dev.epicgames.com/documentation/unreal-engine/replicated-object-execution-order-in-unreal-engine)
  informed the choice to validate stock revisions independently of input
  delivery order. In this trial all participants are trusted with the data.
- [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets)
  supplies ordered reliable messages for inputs, stock, effects and terrain.
  Samples are replaceable when small. The soil renderer already tracks
  changed rectangles. Use that information for updates and existing modified
  tiles for joins. Repeated full terrain saves would grow with track history.
- [Unity prediction](https://docs.unity.cn/Packages/com.unity.netcode@1.0/manual/prediction.html)
  motivates replaying unacknowledged movement with the same controller.
  [Snapshot interpolation](https://gafferongames.com/post/snapshot_interpolation/)
  informed the separation of local prediction and remote visual motion.
  This first pass blends up to the latest transform. It has no adaptive
  jitter buffer, vehicle resimulation or lag compensation. Recheck under
  packet loss and different client frame rates before choosing production rates.
