# Equipment components · 23 December 2026

Scope agreed after the [project review](project-review-2026-12-23.md). Master v0.3 §§4, 7, 11 and 13, corrections C13–C14, [ownership](../architecture/RUNTIME.md) and [handling](../architecture/SIMULATION.md) govern this change. The playable fixture retains the same stock, controls, reach, handling times, walking speed and jumping rules. No loot generation, new medical rule or soldier access is included.

## Research and decisions

| System | Evidence and alternatives | Decision for Ridge |
| --- | --- | --- |
| Item identity | [Flecs relationships](https://www.flecs.dev/flecs/Relationships.html) describe a source and target. A tag alone has no payload. An inventory list on every actor would require coordinating several lists when gear moves. | Keep one location per item. Its parent and slot identify the destination. Resolve contents by identity, so two identical bags remain distinct. |
| Storage and access | [Reforger storage](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__UniversalInventoryStorageComponent.html) and [manager queries](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceInventoryStorageManagerComponent-members.html) expose separate container and transfer checks. The old visibility mask tied reach to item number. | Data specifies available sockets, capacity, garment acceptance and access cost. The world provides visible IDs and placement. The simulation checks both endpoints and checks again when timed work commits. Garments cannot be stored in garments, which rules out containment cycles in this model. |
| Weapons and ammunition | [Lyra definitions and instances](https://dev.epicgames.com/documentation/unreal-engine/lyra-inventory-and-equipment-in-unreal-engine) separate shared definitions from mutable instances. [Reforger attachment storage](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__WeaponAttachmentsStorageComponent.html) exposes slot acceptance. A shared chamber or stack count cannot preserve two different loaded weapons. | Keep the chamber on the weapon instance, well and fittings on that weapon’s slots, and ordered cartridges on the magazine. The serving rifle controller handles timing. UI, ground and first-person models read the same identities. |
| Component storage | [EnTT component pools](https://github.com/skypjack/entt/wiki/Crash-Course%3A-entity-component-system) illustrate separating component membership from entities. The discarded draft allocated a magazine stack for every item. | Use compact C++ vectors for actual magazines and weapons. IDs are append-only within a range session. Linear searches are easy to verify here. Measure larger workloads before adopting sparse indices or a framework. |
| Transfer conflicts | [Version checks](https://learn.microsoft.com/en-us/ef/ef6/saving/concurrency) motivated the stale-request test. Checking only a source misses a move away and back. | Stamp player requests with one revision covering the local inventory. Return stale after changes or reset. A timed repack renews its version after each successful round. The coarser check can invalidate an unrelated pending request. Zero is reserved for immediate local intents. |
| Replay | [Checkpoints and changes](https://dev.epicgames.com/documentation/en-us/unreal-engine/demonetdriver-and-streamers-in-unreal-engine) offer an alternative to full snapshots per input. Ridge must still compare exact end states. | Share consecutive equal equipment snapshots. Record action progress and revision separately. The tape still grows with input and equipment changes. |

These are comparisons of public interfaces and techniques. No dependency or third-party code was added.

## Verification

The new tests in [range.cpp](../../tests/range.cpp) exercise independent loaded packs of one type, rejection of nested garments, equal items in the panel, restricted storage and weapon hosts, two carbines with distinct chambers, magazines and parts, a ground pickup query at ID 69, an invalid pocket, a stale request after a return and a request from before reset. The interrupted repack test retries the stale command, verifies rejection, then issues a fresh request and checks the exact remaining order.

## Limits

The range uses a player and one physical case as its default hosts. Other hosts receive access only through a trusted world query or an isolated test. No additional world interaction is enabled. Item IDs are local indices. Before concurrent play or durable saves, bind them to the world’s persistent identities and generation checks, define per-endpoint conflicts and command retry results, and measure large active stocks. The current panel and replay still inspect the range stock. Current ammunition definitions cover one compatible family. The previously reported posture change on opening inventory and the 80-hit score limit remain separate issues.

## Measured results

Compared the final candidate with **0da81b5** in a Debian x86-64 guest on AMD EPYC 9V74, GCC 14.2, C++20, -O2. The focused range test and complete `python3 tests/build.py --render` suite passed, including Mesa 25.0.7 software OpenGL. The deliberate omitted update in the probe was detected as expected. AddressSanitizer and UndefinedBehaviorSanitizer passed on the range tests and CPU panel driver with leak detection disabled. Native Windows and graphics hardware remain untested.

Temporary drivers ran baseline, candidate, candidate, baseline twice per workload. Repeated the outdoor test twice more in the reverse order to check the slowdown. Numbers below are medians with ranges across all final runs.

| Workload | Baseline | Candidate |
| --- | ---: | ---: |
| 150 warm 1280 × 720 CPU panel paints, changing hover, four runs each | 149.51 ms (119.30–212.75) | 112.60 ms (107.93–115.25) |
| 10,000 outdoor ticks with 400 shots, eight runs each | 607.23 ms (573.95–666.32) | 651.15 ms (598.14–772.79) |
| Process peak RSS for 30,000 alternating mouse deltas with unchanged grid stock, four runs each | 33,356 KiB (33,352–33,356) | 22,168 KiB (22,156–22,180) |

All panel runs produced the same sampled checksum of 569380924. The outdoor runs used five 2,000-tick cycles, resetting after 80 shots each. Timing excludes scene construction and final verification. Both simulation drivers verified replay. Peak memory includes the full process, not just inventory. The unchanged-stock workload favours snapshot reuse. The median outdoor time increased 7.2%, about 4.4 microseconds per tick. The timing ranges overlap. Profile lookup and snapshot costs before increasing the active stock. These are local measurements, not estimates of Windows frame rates or multiplayer capacity.
