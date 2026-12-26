# Phase 5 · World simulation and persistence

26 December 2026 · Research record. All six recommendations and five follow-up choices were accepted. [Master Design v2 §5](../MASTER_DESIGN.md) includes the final scope, including mission-controlled pauses and optional offline environmental changes. Technical trials remain proposals.

**Test case.** A crew leaves a loaded vehicle stuck beside a crater on Meridia. Another group is operating across the island. It snows, the server restarts and someone joins late. The vehicle must still have the right cargo and damage, snow can hide the marks and the rut beneath can still affect traction. A separate mission on the same map starts clean.

## What exists

At 525e7b5c, [map access](../../src/range/meridia.hpp) caches a read-only map for the process. Check that lifetime before switching profiles in one process. [Mission progress](../../src/range/mission_progress.hpp) stores opted-in script data and objectives by mission and schema. Two campaigns running the same mission need distinct save identities. The Linux weather and ground probes passed with `build/Mods bothnia.explore`, including partial restore and late join coverage. They do not prove a consistent campaign checkpoint. Retain that distinction when extending [world](WORLD.md) and [session](SESSION.md) contracts.

## What the research changes

| Evidence | Application here |
| --- | --- |
| [Epic streaming and hierarchical detail](https://dev.epicgames.com/documentation/en-us/fortnite/streaming-and-hlods-in-unreal-editor-for-fortnite) uses streaming sources to load nearby cells. | Stream art around views. Give simulation its own requests for collisions, active entities and events. A spectator cannot switch off a distant battle. |
| [Reforger persistence](https://community.bistudio.com/wiki/Arma_Reforger%3APersistence_System) tracks persistent instances, including custom components and scripts. | Use the same persistence declarations for official and mod systems. Validate references and report missing state before publishing. |
| [SQLite atomic commit](https://sqlite.org/atomiccommit.html) explains recovery from interrupted transactions and its storage assumptions. | Trial one local transaction for a consistent tick before designing a custom file journal. Test power interruption, disk exhaustion and write stalls. Storage choice remains open. |
| [Factorio migrations](https://lua-api.factorio.com/latest/auxiliary/migrations.html) records applied changes and preserves references through supported renames. | Keep stable identities, record migrations and verify a copy before activation. A new mod version alone cannot establish save compatibility. |

## Original recommendations

1. **One map, many campaigns.** Share immutable published data. A mission adds placements and rules. Each campaign records its own edits, destroyed originals, spawned entities and game-master changes. Start fresh, resume or explicitly fork a saved campaign. A fork gets a new identity.
2. **One world regardless of camera.** Use stable cells and local coordinates. Stream detail and network updates independently. Simulate active events anywhere. Put genuinely idle objects to sleep with wake conditions for impacts, changed support, water, weather or scheduled actions. Never approximate a battle by distance. Give each travelling entity one stable ID and one owner. Update its spatial index and attached passengers and cargo together.
3. **Save consequences.** Preserve changed structures, felled trees, physical craters, obstructing rubble, wrecks, placed supplies, injuries and inventories by default. Keep physical and visual craters independently configurable. Let purely cosmetic effects expire. Allow explicit mission cleanup for abandoned items and bodies, protecting occupied, referenced and objective objects. Never delete because the camera moved or memory ran low.
4. **Let the surface evolve.** Separate underlying material, deformed ground and temporary cover. Snow can fill visible tracks. Thaw can expose compressed ground again. Rain, drainage, freezing and traffic affect mud and puddles. Save changed patches and current conditions, avoiding one permanent record per footprint. Drop patches that return to base conditions. Keep collision, rendering and AI queries consistent. Detailed soil and damage mechanics belong in Phase 8.
5. **Use simulation time.** Default to pausing an empty persistent server after the last player disconnects. Hosts can choose continuous simulation. Freeze time while shut down. No automatic offline advances to battles, weather or mission deadlines. Missions retain their disconnect and character policies.
6. **Resume one consistent moment.** Offer fresh sessions, selected mission progress and full campaigns. Persistent campaigns default to automatic saves every five simulation minutes and on clean shutdown, with configurable intervals and manual saves. Keep the latest verified save and a previous recovery point. Warn on failure and report the recovered time. Block incompatible content separately from corruption.

## Technical checks before adoption

Capture one committed tick including the profile lock, clock, random streams, pending actions, timers, AI knowledge, component state, attachments, terrain and mission state. Write changed records in the background with a bounded queue. Keep changes made during the write dirty for the next save. Publish only after validation. A late join receives permitted state at a known revision followed by subsequent changes.

Compare full snapshots against incremental writes on identical long-running campaigns. Full copies are simpler but repeat unchanged data. Incremental records need deletion markers and careful recovery. Test many untouched cells and a heavily damaged island. Measure peak RAM, save stalls, storage growth, cold restore and tick backlog. Unique permanent damage still costs disk space. Report pressure and preserve the last good save if a write fails.

Verify two campaigns on one map, a loaded vehicle crossing a cell during a save, distant AI with and without a camera, snow followed by thaw, disconnect during transfer, interrupted writes, broken references, missing providers, rollback and late join. Compare against uninterrupted play. Test solo, hosted and dedicated operation with official and community equivalents. No new storage dependency or implementation is approved here.
