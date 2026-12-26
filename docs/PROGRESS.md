# Development progress

[Home](../README.md) · [Acceptance criteria](ROADMAP.md) · [Performance](PERFORMANCE.md) · [Open tasks](TODO.md) · [Handover](HANDOVER.md)

![Four closed milestones, M05 through M07 in verification with M08 in development and three planned](milestones.svg)

## What each milestone delivers

The owner closed M01–M04 on 26 December 2026. The milestones differ in scope. Closing one records a decision to proceed while its outstanding checks stay in the [backlog](TODO.md).

| Stage | State | Evidence or next acceptance check |
|---|---|---|
| [M01 · Measurement](results/m01.md) | Closed | Separate diagnostics from normal play and detect skipped work. |
| [M02 · Memory](results/m02.md) | Closed | Bound impact history and test delayed readers and terrain publication. |
| [M03 · Sessions and entities](results/m03.md) | Closed | Isolate sessions, invalidate stale work and check package selection. |
| [M04 · Character authority](results/m04.md) | Closed | Test competing actions, reconnects and consent to hand over control. Host load and interrupted actions still need coverage. |
| [M05 · Multiplayer disclosure](architecture/M05_REVIEW.md) | In verification | [Linux evidence and open checks](results/m05.md) for revocation, delivery and rejoining. |
| [M06 · Spatial work](architecture/M06_REVIEW.md) | In verification | [Ordered contacts, sight and moving observers](results/m06.md) with official and modded rosters. |
| [M07 · Persistent world](architecture/M07_REVIEW.md) | In verification | [Campaign slots, snow and restart tests](results/m07.md). Regional history and platform checks remain open. |
| [M08 · Shared gameplay](architecture/M08_REVIEW.md) | In development | [Shared equipment, vehicle and fleet evidence](results/m08.md). Stress timing remains open. |
| M09 · Creator and scripts | Planned | Build, export and reload content with the public tools. |
| M10 · Presentation | Planned | Verify lighting, visibility, audio and frame pacing at fixed settings. |
| M11 · Integrated game | Planned | Run training and territorial warfare with AI, civilians and aircraft under load. |

## Where the work lives

[Open the full vertical tree](tree.svg) · [Browse all 520 files by folder](FILES.md) · [Read each file’s intended role](architecture/LAYOUT.md)

[![Repository groups by file count, with sizes in KiB](map.svg)](FILES.md)

The [layout](architecture/LAYOUT.md) names 154 paths. The linked folder inventory is a historical snapshot. Many responsibilities still run elsewhere. For example, [control.hpp](../src/game/characters/control.hpp) implements M04 control while the planned control.cpp remains a placeholder. The tree shows the first scheduled milestone for each file. Zoom in to inspect individual branches.

| Area | Running code or example | Remaining work |
|---|---|---|
| Simulation | [Range](../src/range) · [session lifetime](../src/engine/runtime/session.hpp) · [tests](../tests/acceptance) | Move responsibilities only after equivalent behaviour is verified. |
| Multiplayer | [Admission](../src/engine/network/admission.hpp) · [LAN setup](PACKAGES.md#trusted-lan-test) | Keep tests on trusted networks with matching protocol 8 builds. Public deployment remains out of scope. |
| Terrain and rendering | [Meridia](results/meridia-phase-g.md) · [streaming](results/streaming.md) · [Vulkan](results/ridge-vulkan.md) | Investigate crossing spikes and reference memory growth. |
| Characters and equipment | [Inventory](results/ridge-inventory.md) · [medicine](results/ridge-medical.md) · [rescue](results/ridge-rescue.md) | Verify integrated behaviour across actors and complete casualty movement. |
| Vehicles and physics | [Driving](results/ridge-vehicle.md) · [soil](results/ridge-soil.md) · [cargo](results/ridge-objects.md) | Test combined loads, terrain changes and persistent state. |
| Content and missions | [Packages](PACKAGES.md) · [templates](../tools/templates) · [migration](MIGRATION.md) | Complete the public workflow and migrate remaining examples. |

## Updating the snapshot

At each milestone decision, reconcile the README, this table and milestones.svg with the roadmap and handover. Keep the closure evidence and link unresolved tasks. Refresh the file index and maps after layout changes using Git blob sizes and the layout’s list of implemented paths. Retain the snapshot revision. For new benchmark pairs, follow the [testing cadence](../AGENTS.md#permanent-testing-cadence) and add comparable rows to the [performance history](PERFORMANCE.md) before refreshing the graphs.
