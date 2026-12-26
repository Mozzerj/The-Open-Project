# M03 · Sessions and entities

Approved by the owner, 26 December 2026. Reviewed `304ac66` against [Master §§2 and 13](../MASTER_DESIGN.md), [roadmap](../ROADMAP.md), [layout](LAYOUT.md) and [audit](AUDIT.md). The evidence below predates the migration. See [M03 results](../results/m03.md) for the implementation.

A creator should be able to preview a changed weapon on a different map, discard the preview and resume the original mission with its own time, equipment and terrain intact. A failed load must leave the running session usable. A dedicated host must work without graphics. No changes to controls, gameplay rules, mod installation or graphics settings are proposed.

## Evidence

- [Content](../../src/range/content.hpp) installs human dimensions, movement, care, weapon, ammo, vehicle and map settings into shared variables. In an isolated C++20 probe, load assets/package.json with a temporary Mods/trial.json requiring core version 1. Derive trial.slow from core.rifle with interval_ticks 15, trial.kit from core.kit with item.rifle set to trial.slow, then trial.demo from core.grid with that loadout. Install core.grid, construct one Rifle and read its interval after installing core.grid, trial.demo and core.grid in turn. The same object reported **12 → 15 → 12 ticks**. The required isolation result is **12 → 12 → 12**, while the preview reads 15. This reproduces shared configuration through sequential installs. It does not establish a live multiplayer incident.
- [Meridia](../../src/range/meridia.hpp) builds activeMap once and checks the revision only on first construction. Its terrain function also reads current resources. A later install risks mixing the first survey with new settings. [LAN](../../src/range/lan.hpp) uses a single active callback target. Exercise delayed delivery after restart before releasing any old state.
- [Entities](../../src/entities.hpp) already checks world, slot and generation, but each store owns one packed type and a fixed capacity. [Actors](../../src/range/actors.hpp) includes a linear byHost lookup and slot-indexed conditions. Test deletion and slot reuse across all owners. [Simulation](../../src/range/session.hpp) and [dedicated hosting](../../src/range/server.cpp) need the same tick rules.
- The existing [runtime](../../tests/runtime.cpp) and [entity](../../tests/entities.cpp) tests passed on Linux x86-64, AMD EPYC 9V74 guest, GCC 14.2, C++20 -O2 -pthread. Seven additional runs of the entity test gave these medians in microseconds **per 100 ticks** for 4,096 rows. Tick one publishes all rows. All three worker configurations matched the reference output.

| Changes per subsequent tick | Full derivation, inline | Indexed publication, inline | Indexed, one worker | Indexed, four workers |
| ---: | ---: | ---: | ---: | ---: |
| 0 | 4879 | 47 | 138 | 254 |
| 41 | 4157 | 136 | 8846 | 20977 |
| 1024 | 5283 | 2353 | 12317 | 28459 |
| 4096 | 4733 | 5851 | 19654 | 35477 |

Both timers exclude marking changes. Only indexed publication includes its checks and commit. Worker comparisons within that path are useful. The full pass is a reference calculation. Require equivalent end-to-end timings before selecting a crossover or claiming a frame gain. These proxy runs cannot qualify Windows or the minimum PC.

## Six recommendations

1. **Give each running world one owner.** Pass explicit session data to solo, hosted, dedicated and preview consumers. Systems own their mutable records. Keep process services limited to shared resources such as workers and transport initialisation. Swapping global settings around a tick leaves background readers exposed. Separate processes duplicate memory. Use two overlapping headless worlds as the test, with one active LAN endpoint per process for M03. Route by registered connection and lifetime, never a global current world. [Unity's world model](https://docs.unity.cn/Packages/com.unity.entities%401.0/manual/concepts-worlds.html) illustrates the identity boundary.
2. **Resolve content once at load.** One virtual Assets view for official and mod packages. Freeze exact dependencies, versions, content identities, settings and provider order. Share immutable data only on matching resolved inputs, keep edits and stream state local. Resolve names and typed links to compact indices before ticking. Validate one selected provider or disabled per system, ordered extensions and complete required APIs. Report the package, field, expected contract and reason before activation. Preserve the previous preview on failure. [Cargo's lock model](https://doc.rust-lang.org/cargo/guide/cargo-toml-vs-cargo-lock.html) illustrates separating author requirements from fixed selections.
3. **Use one identity directory per session.** Keep durable IDs for saves, remap on restore and check live handles at access. Store hot fields together by use, uncommon components only where present. Index owners directly where measured. Dense row positions can move. Grow reserved storage at safe boundaries within budget and reject unaffordable requests before mutation. [EnTT](https://github.com/skypjack/entt/wiki/Entity-Component-System) offers paged sparse pools. [Flecs](https://www.flecs.dev/flecs/Relationships.html) describes how many relationship combinations can fragment tables. Reuse our checked C++ storage first. Reconsider a dependency only if measured joins or maintenance warrant it.
4. **Keep one fixed tick and one writer per world.** Validate authority, lifetime and revision, consume accepted actions once, run due and continuous work, resolve immediate dependencies, then commit and publish typed changes. Keep 100 Hz, bounded catch-up and visible debt. Throttle admission and pause with reasons on unrecoverable overload. No lost accepted input. Keep gameplay random streams by system and subject with saved progression independent of rendering. Compare scheduled wake-ups with always-active results. [Fixed timestep analysis](https://gafferongames.com/post/fix_your_timestep/) explains overload. [Counter-based streams](https://www.thesalmons.org/john/random123/) are an alternative if order-independent parallel draws become necessary. Preserve existing sequences during migration.
5. **Keep small work inline.** Reuse [batches](../../src/batch.hpp) and [publication](../../src/changes.hpp). Use one CPU allowance across worlds, streaming, rendering and library workers. Freeze input views, preallocate private results, merge by stable system, subject and command order. Never use worker arrival or movable dense indices to break ties. Prefer ordered output ranges to sorting. [Unity's playback example](https://docs.unity.cn/Packages/com.unity.entities%401.0/manual/systems-entity-command-buffer-playback.html) demonstrates scheduling-independent ordering. Reject incomplete output as a unit. Measure whole batches including waits before enabling more concurrency.
6. **Make retirement explicit.** Stop admission, invalidate the lifetime, unregister routing, cancel obsolete queued work, drain active readers and release pins before destroying owners. A token cannot make a dangling pointer safe. A stalled essential job must keep its storage alive, report the wait and prevent partial commits. Retain consumed event positions per reader and bound transient records under M02. Preserve protocol 5 and existing saves. Bring incompatible changes back for approval.

## Proposed implementation order

| Stage | Work and proof |
| ---: | --- |
| 1 | Freeze serial outcomes, settings, work counts, timing and memory for solo, hosted, dedicated and preview fixtures. |
| 2 | Add failing two-world, rifle, map revision and late callback cases to [isolation](../../tests/acceptance/isolation.cpp). |
| 3 | Trace mutable state, consumers and lifetimes through load, reset, restore and shutdown. |
| 4 | Introduce session ownership and a fresh lifetime on restart. Verify independent clocks and teardown without a GPU. |
| 5 | Mount official and external inputs through the same catalogue. Compare equivalent packages from different roots. |
| 6 | Resolve and lock dependencies and overrides. Reject conflicts, missing versions and cycles before activation. |
| 7 | Validate disabled systems, selected providers, extensions and required APIs with precise errors. |
| 8 | Compile component definitions, subassemblies and typed links once. Test data-only assets and invalid references. |
| 9 | Move weapon, inventory, human, medical and vehicle settings into resolved session data. Repeat the rifle probe. |
| 10 | Bind terrain, survey, overlays, queries and stream requests to their session. Alternate maps and revisions. |
| 11 | Introduce one checked directory. Exercise identical IDs across worlds, deletion, exhaustion and restore. |
| 12 | Bind typed pools and owner lookups. Verify moved rows, optional fields, growth failure and stale slot rejection. |
| 13 | Route validated commands and permission-filtered bulk queries through revision-bound views. Reject stale pages. |
| 14 | Unify fixed-step entry points. Test pause, debt, one-shot input, overload and headless parity. |
| 15 | Isolate random streams and deadlines. Compare restart, wake boundaries and differing graphics rates against serial outcomes. |
| 16 | Publish ordered changes once per commit. Exercise overflow, delayed readers, insufficient scratch and failed work. |
| 17 | Bind scripts, transport callbacks and asynchronous consumers to lifetimes. Delay a result across restart and reject it safely. |
| 18 | Exercise shared worker limits with stalled jobs. Verify shutdown, held pins, recovery and exact serial equivalence. |
| 19 | Sweep change density and batch size with equivalent checks, writes, queue time, marking and allocation costs. Keep inline unless a repeatable gain survives combined load. |
| 20 | Alternate worlds and repeat full restarts with real and mod content. Run M01/M02, replay, restore, LAN and Windows regressions. Record gaps and remove only proven redundant adapters. |

Compare committed IDs, component values, accepted and rejected actions, event order, debts, stream progression and terrain revisions against each isolated run. Report load and restart times, p50/p95/p99 tick and frame costs, waits, allocations, peak overlap and retained memory after teardown. Keep the prior fixtures and compare against the frozen revision. If activation fails discard the candidate. If equivalence fails retain the working path and revert the affected migration before proceeding. Test saves on copies.

M04 retains controller and actor handover, M05 recipient-specific replication and M06 spatial acceleration. This proposal adds no new editor UI, simultaneous public servers, replacement scripting language or automatic graphics adjustment.
