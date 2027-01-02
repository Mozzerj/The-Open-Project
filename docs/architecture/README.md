# The Open Project architecture

[Current implementation review](REVIEW_2026_12_30.md) · [Public source standard](../CONTENT_STANDARD.md) · [Build and compatibility checks](../results/content-layout.md)

[Current requirements](../MASTER_DESIGN.md) · [Delivery and acceptance](../ROADMAP.md) · [Planned files and existing counterparts](LAYOUT.md)

## Current renderer

The game, live menus and offscreen tests use [one Vulkan 1.3 renderer](../../src/range/vulkan_renderer.hpp). The dedicated server and simulation tests run without a graphics device. See the [shader build](../RIDGE.md#shader-build), [Linux graphics suite](../RIDGE.md#evidence-and-limits), [consolidation tests](../results/vulkan-only.md) and [Windows diagnostics](../WINDOWS.md#developer-diagnostics).

GR01–GR04 record the measurements made before consolidation. Their OpenGL comparisons describe those revisions. Use matched Vulkan captures for new changes.

## Earlier proposal · R001

Historical R001 proposal. [Master Design v2](../MASTER_DESIGN.md) governs reviewed topics, including version retention, external code editing and native code restrictions. See the [review sequence](../MASTER_DESIGN.md#review-sequence) and [Phase 12 creator review](CREATOR_REVIEW.md). See the [Phase 14 engine and game audit](AUDIT.md) for measured findings and remaining gaps.

23 December 2026 · Engineering proposal against master v0.3 · Source baseline `3d73662`

**Design review, no implementation.** The design has one shared simulation. A user can run it without a window, step it from an editor, or host it alongside a full client. A change in camera, particle budget or network audience must leave the world in the same state for the same accepted inputs. A creator must be able to replace the range mission without recompiling the engine.

The latest owner decisions and the master specification govern the product. Apply the corrections in §§17–20 before earlier drafts. The private master and developer handbook remain separate. The designs here describe engineering choices for review. They confer no licence, approve no dependencies and authorise no feature work. **Observed** refers to the source baseline. **Required** refers to product constraints. Algorithms, proposed names, layouts, rates and numerical budgets below are candidates unless explicitly identified as requirements.

## Read by responsibility

| Question | Contract |
| --- | --- |
| Who can write the world, and when? | [Runtime, storage and scheduling](RUNTIME.md) |
| How can aircraft, a moving passenger and a distant collapse share one space? | [World, streaming and physics](WORLD.md) |
| Who owns a hit, a casualty, a seat, a vehicle and an AI decision? | [Simulation domains](SIMULATION.md) |
| What belongs to gameplay, animation, effects, rendering and sound? | [Presentation and effects](PRESENTATION.md) |
| How should material filtering and texture costs be handled? | [GR02 review](GR02.md) and [results](../results/gr02.md) |
| How do clouds, exposure and local lights interact? | [GR03 lighting review](GR03.md) and [Kuusela results](../results/gr03.md) |
| Why do shadows redraw and what grounds an object in shade? | [GR04 shadow and contact review](GR04.md) · [results](../results/gr04.md) |
| Why does gravel extend beyond an access road and how should wear and snow blend? | [GR05 terrain review](GR05.md) and [results](../results/gr05.md) |
| How do foliage transitions, seasonal leaves and AI sight work? | [GR06 measurements](GR06.md) and [results](../results/gr06.md) |
| What did the first graphics audit measure? | [GR01 pipeline audit](GR01.md) and [corrections](../results/gr01.md) |
| How does a client join, recover a character or resume a campaign? | [Sessions, networking and saves](SESSION.md) |
| How do base content, edited missions and mods use the same API? | [Content, tools and permissions](AUTHORING.md) |
| Which existing code can stay, what should move and how do we prove it? | [Migration and validation](VALIDATION.md) |
| Which decisions remain open and which scope corrections apply? | [Decision and coverage register](DECISIONS.md) |

## Assembly

The diagram shows data flow. Each arrow crosses a contract. Within a process the records can be views over immutable memory.

```mermaid
flowchart LR
    Input[Player input] --> Gate[Command validation]
    Script[Mission and GM requests] --> Gate
    Gate --> Sim[Authority tick]
    Data[Validated definitions] --> Sim
    Sim --> State[Committed world]
    State --> Save[Checkpoint writer]
    State --> Filter[Permission and relevance]
    Filter --> Replica[Client state and events]
    Replica --> Display[Pose, views and effects]
    Replica --> Audio[Spatial audio]
    Replica --> UI[Interfaces and instruments]
```

| Assembly | Owns | May depend on |
| --- | --- | --- |
| Foundation | Time, types, allocators, jobs, diagnostics, platform interfaces | Standard library and selected platform adapters |
| Contracts | Units, IDs, versioned definitions, queries, commands, state views and facts | Foundation |
| World | Entity lifetime, component storage, spatial indices and committed revisions | Contracts, foundation and validated simulation assets |
| Simulation | Domain rules, physical queries, solver, AI, authorisation and tick commit | World and contracts. No graphics, device, editor, transport or mission package imports |
| Session host | Clock, admission, input queues, sandbox host, replication, checkpoints, administration | Simulation through its public host entry points and service adapters |
| Client | Local input, prediction, permitted replica, interpolation, UI, audio, effects and render submission | Contracts, presentation assets, pure shared movement kernels and device adapters |
| Authoring tools | Editable documents, import, validation, packaging, preview and debug controls | Content compiler, client and public session interfaces |
| Scenario | Maps, equipment definitions, objectives, scripted rules and UI | Public authoring API and assets |

These are dependency boundaries. Start with libraries inside one build where practical. A process per subsystem, an unrestricted global event bus and an independent copy of the world per subsystem would add work without resolving ownership. Select implementations at startup. Keep concrete backends private to the assembly that creates them. A domain reads another domain through typed read views and proposes changes through its owner.

**Build check.** Compile a server target with client and editor sources absent, then start a mission without a GPU, display, sound device, platform account, external AI process or internet. Inspect its dependency closure on Windows and Linux. Build the client against a recorded synthetic snapshot without linking world mutation. Compile mission examples using only published APIs. Treat any reverse dependency as a failed boundary check.

## Follow one shot

1. A bound fire action enters the same command path on a local host and a remote client. A speculative local kick can be keyed to that action.
2. The authority checks possession, posture, clearance, weapon state and ammunition. An accepted discharge consumes a round once. A rejected action cancels speculative presentation.
3. Motion and contact use the world query service with the correct time and pose. A contact identifies the exact instance, surface or body region. The weapon never selects a particle count or calls a sound driver.
4. The affected domains resolve injury, impulse, material change and audible stimuli. An actual explosion and a cosmetic range demonstration have distinct authority paths. Mission code can observe permitted facts and queue subsequent commands.
5. Commit publishes persistent revisions and short-lived facts together. Clients receive permitted state and cues. Effects, animation and audio advance independently. The checkpoint stores any continuing consequences.
6. A joining client sees existing smoke where visibility is impaired, a changed wall and an injured character. It does not hear an old shot or replay the flash. A server with no clients reaches the same physical result.

## Boundary for future changes

Identify the master clause, owner, reads, writes, timing, permission, failure behaviour, removal path and a falsifiable check before implementation. A dependency must solve a measured problem or supply a required capability. Keep temporary scenes in fixtures. Remove their special branches once the ordinary path passes the same checks. A milestone or an appealing demo is insufficient authority to add controls, gameplay or public APIs.
