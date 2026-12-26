# M07 · Persistent world

26 December 2026 · The owner approved the six recommendations and eighteen stages reviewed at b4b7200. [Master §§4.8, 5, 10, 13](../MASTER_DESIGN.md) and the [world review](WORLD_REVIEW.md) establish campaign behaviour. See [implementation limits and evidence](../results/m07.md).

## Starting point

[Windows](../../src/range/windows.cpp) and [dedicated](../../src/range/server.cpp) publish [mission progress](../../src/range/mission_progress.hpp) by mission and schema. The [script snapshot](../../src/range/mission_script.cpp) can retain declared values, an objective and random streams. The callback queue, zone history, physical world and crew relationships need explicit restoration. Distinguish session credentials from persistent game identity. Never export credentials with a campaign.

[Weather](../../src/range/weather.hpp) already advances a regional water model. [Soil](../../src/range/soil.hpp) has sparse ordered samples, checked serialisation and border ownership. Its save walks all touched samples. [Simulation](../../src/range/simulation.hpp) calls advanceWeather, which scans the complete snow mark set for every due weather step. This cost occurs at weather boundaries, including when a step leaves marks unchanged.

### Isolated baseline

Linux GCC C++20 -O2 pinned to CPU 3. Medians of seven trials per size on a shared machine. Synthetic regional map with half extent 4,096 m, 16 × 16 climate cells, flat ground, initial snow 100 mm, mean temperature −15 °C and no fronts. For sample i use tile floor(i/80), offset `80 + (i % 80)`, depth 5, packing 50, churn 50 and snow reduction 10 or 0 mm. Increment soil revision once. Encode, restore into fresh soil, check equality and time one climate step separately using calendar rate 1 and tick 17. Both runs use the climate codec. No disk I/O, graphics, network or solver. Samples are individual changed ground points, not whole tyre tracks.

| Changed samples | Encoded bytes | Encode ms with marks | Restore and compare ms with marks | Weather ms with marks | Weather ms without marks |
|---:|---:|---:|---:|---:|---:|
| 0 | 6,200 | 0.007 | 0.005 | 0.007 | 0.007 |
| 10,000 | 166,200 | 0.153 | 1.432 | 1.031 | 0.009 |
| 100,000 | 1,606,200 | 2.459 | 33.476 | 19.753 | 0.013 |
| 500,000 | 8,006,200 | 18.201 | 335.903 | 168.222 | 0.018 |

A compact file alone cannot prevent a weather hitch. At 100 Hz a single simulation tick has 10 ms. The current weather step exceeded this in the 100,000-mark case. No inference about Windows FPS or real-world traffic density.

## Six recommendations

1. **Separate campaigns from content.** One immutable published package set. Each campaign has a unique identity, package and provider lock, schema versions and slots. Preserve existing selective JSON progress. Offer a fresh start, resume and explicit independent fork. Use identical validation and public data contracts for official missions and mods.
2. **Separate residency from existence.** Keep stable IDs and map coordinates independent of rendering. [Epic's streaming sources](https://dev.epicgames.com/documentation/en-us/unreal-engine/world-partition-in-unreal-engine) illustrate demand-driven cells. Here cameras only request presentation. Authority requests physics, interactions and distant work. Move linked occupants, cargo and attachments together. Pin active revisions and block dependent commits on missing essential data. Reclaim disposable caches first.
3. **Pay for changed ground.** Keep existing 8 m patches and 10 cm samples. Separate bed, compaction and temporary cover. First skip unaffected weather cells. Trial a monotonic per-cell sum of the exact rounded absolute snow changes with a reset generation for complete melt. Store a marker when a patch is synchronised. Split by cell at boundaries. Resolve outstanding changes before reading, editing or replicating and notify affected consumers. Compare with eager stepping across snowfall, thaw, repeated partial melts and new tracks. Preserve signed banks. Keep drainage and runoff stepping in order. Never infer track loss from net snow depth alone. Reclaim empty patches and budget background cleanup. No permanent trail event list.
4. **Capture one committed tick.** Start with a full reference snapshot. Record identity, clock, random streams, active physics and contacts, AI, patients, crew, inventory, interactions, world edits, objectives and script registrations. [Jolt state recording](https://jrouwe.github.io/JoltPhysicsDocs/5.3.0/class_physics_system.html) merits a matched-build restart test. Rebuild typed objects and validate links before activation. Never treat raw pointers or VM closures as portable. Require stable named handlers and serialisable arguments for outstanding persistent timers. Reject unsupported full persistence with a precise explanation. Preserve ordinary temporary missions.
5. **Trial SQLite behind the save interface.** One local database per campaign, one bounded writer. Compare [rollback journal transactions](https://sqlite.org/atomiccommit.html) against full files and [WAL](https://sqlite.org/wal.html) with equivalent durability. Start with rollback journalling and full synchronisation. WAL adds checkpoint work and companion files. Measure stalls and physical writes before selection. Bundle a pinned build only if licensing, Windows/Linux builds, recovery and performance pass. Store versioned changed records and tombstones, indexed by identity or region. Retain two verified generations and independent validated backup for file-level loss. Test the [backup API](https://sqlite.org/backup.html) for explicit forks. Never duplicate the database by copying a live main file alone.
6. **Recover without surprises.** Keep five simulation minutes and clean shutdown as campaign defaults. Coalesce redundant automatic requests, preserve manual requests and expose failures. Keep edits made during a write dirty. Restore a validated previous generation on damage and report its time. A package mismatch needs resolution, never silent downgrade. Migrate copies only. Freeze offline by default. Optional environmental catch-up advances weather and permitted recovery only. Retain mission-defined cleanup and protect live references. Rejoining guests receive only M05-authorised data.

## Approved order

1. Freeze current progress, weather, terrain, replay and LAN fixtures. Add a repeatable campaign baseline with timings and byte counts.
2. Specify public campaign modes, package locks, versioned provider records, IDs and compatibility errors.
3. Compare full files, SQLite rollback journal and WAL on disposable data with interrupted writes, slow media and disk exhaustion. Decide the backend from evidence.
4. Separate presentation requests from simulation needs and establish durable region coordinates.
5. Transfer related identities and attachments exactly once across boundaries. Test fast travel and missing data.
6. Build a complete direct reference snapshot at the commit barrier. Reject incomplete providers.
7. Restore live characters, actions, equipment, vehicles and physics in isolation. Compare subsequent ticks with continuous play.
8. Rebind named mission handlers, zone state, deadlines, objective data and random streams without replaying start effects.
9. Integrate regional weather, calendars, empty-server policies and optional offline environmental elapsed time.
10. Compare cell-based snow recovery with the eager reference, including seams, crossings and thaw.
11. Persist changed terrain, vegetation and authored edit records using shared operations. Verify collision, traction, AI and presentation agree.
12. Apply lifetime rules, wake dependencies and bounded compaction. Measure long-lived disk and memory growth.
13. Publish incremental checkpoints through a bounded background writer. Validate changed-during-write handling and backpressure.
14. Add slots, manual saves, timed saves, shutdown and interrupted-write recovery.
15. Validate forks, package mismatch handling and migration on copies. Confirm the source is unchanged.
16. Restore solo, hosted and dedicated sessions through the same path. Verify filtered late join under loss.
17. Run [Campaign](../../tests/acceptance/campaign.cpp) with a loaded vehicle crossing wet ground while the camera leaves. Interrupt, restore, rejoin and fork. Compare against uninterrupted play with equivalent official and community profiles.
18. Publish matched results, limitations, rollback and remaining qualification. Include capture pauses, tick debt, cold travel, pinned and temporary bytes, queue waits, disk amplification, restore time and failed writes.

M05 and M06 remain in verification. Keep the routine Windows pair after M08. A new native dependency may justify a targeted build check if automated coverage cannot resolve a material platform risk.
