# Development progress

[Home](../README.md) · [File guide](FILES.md) · [Roadmap](ROADMAP.md) · [Handover](HANDOVER.md) · [Open tasks](TODO.md)

**M01–M04 remain closed.** M05–M07 are in verification, M08 is in development and M09–M11 are planned. The owner’s closure decisions are unchanged. Working features below can be tried before their wider milestones pass acceptance.

## Recent work and open checks

| Area | What is available | What to verify |
| --- | --- | --- |
| Play and saves | [Five modes and 23 playable missions](PACKAGES.md#play). Campaigns check the selected package and its dependencies. | Check native Windows menu layout and hosted recovery with fresh M08.4 slots. |
| Content and Creator | [Editable assets](../assets), [maps](../assets/maps) and [templates](../assets/templates) follow the [content standard](CONTENT_STANDARD.md). [Creator](../tools/Creator.html) opens split sources and flat packages. | Build official and mod examples through the [public compiler](../tools/build_package.py). Check resources in the staged game and compatibility with prior saves. |
| Alpine terrain | [Skarv / Alpine Survey](../assets/maps/skarv) has a [valley study](results/g11.md), [seasonal ground cover](results/skarv-vegetation.md) and [volumetric weather](results/vol01.md). | Use F2 above the lake and inspect ridges through the optic. Check tree repetition and grass transitions in motion before extending the valley work. |
| Characters and combat | [Sandbox missions](../assets/maps/sandbox/missions) exercise movement, AI and team deathmatch. [Character studies](../assets/studies) provide reference models. | Check player and AI responses to smoke, injury and handover. Review what remote observers can see in weather. |
| Fixed-wing flight | [Fjell](results/fw06.md) compares three unarmed aircraft on the same course. The F-16C also supports [staged control loss](results/fw05.md). | Check the transport approach and review the next batched Windows timings. |
| Rescue and vehicles | [Meridia / Rescue Flight](../assets/maps/bothnia/missions/flight/definition.json) pairs a human pilot with an AI medic. [Vehicle damage](results/m08-damage.md) and [service](results/m08-service.md) have separate evidence. | Check pickup, hospital handover and the next call using the [rescue benchmark](WINDOWS.md#rescue-flight-benchmark). |
| Measurement | [Incident capture](results/incidents.md) is limited to explicit diagnostics and benchmarks. [Performance history](PERFORMANCE.md) records earlier comparisons. | Verify equivalent work, GPU attribution, frame tails and memory on the [minimum system](MASTER_DESIGN.md#2-performance-and-scale). The 1080p, 60 FPS target remains unverified. |

The [30 December review](architecture/REVIEW_2026_12_30.md) records the `80f6e20` baseline and distinguishes reproduced failures from risks traced in source. For later changes and outstanding platform checks, use the [latest handover](HANDOVER.md).

## Formal milestones

![M01 to M04 closed, M05 to M07 in verification, M08 in development and M09 to M11 planned](milestones.svg)

| Stage | State | Evidence or acceptance work |
| --- | --- | --- |
| [M01 · Measurement](results/m01.md) | Closed | Separate diagnostics from play and detect skipped work. |
| [M02 · Memory](results/m02.md) | Closed | Bound transient history and check delayed readers. |
| [M03 · Sessions and entities](results/m03.md) | Closed | Isolate sessions and reject stale work. |
| [M04 · Character authority](results/m04.md) | Closed | Verify competing actions, ownership and handover. |
| [M05 · Multiplayer disclosure](results/m05.md) | In verification | Test revocation, delivery and rejoining. |
| [M06 · Spatial work](results/m06.md) | In verification | Compare contact ordering, sight and moving observers under load. |
| [M07 · Persistent world](results/m07.md) | In verification | Verify campaign recovery, regional changes and continuity. |
| [M08 · Shared gameplay](results/m08.md) | In development | Exercise shared equipment, vehicles and fleets under stress. |
| M09 · Creator and scripts | Planned | Build, export and reload content through the public tools. |
| M10 · Presentation | Planned | Verify lighting, visibility, audio and frame pacing at fixed settings. |
| M11 · Integrated game | Planned | Exercise training and territorial warfare with AI, civilians and aircraft. |

Update the formal table and [milestone graphic](milestones.svg) when the owner changes a milestone’s status. Keep unresolved work in the [backlog](TODO.md) and record comparable runs under the [testing cadence](../AGENTS.md#permanent-testing-cadence).
