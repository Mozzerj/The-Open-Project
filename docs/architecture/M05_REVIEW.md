# M05 · Multiplayer disclosure and delivery

26 December 2026 · **Approved with mission-selected visibility, physical examination and active views.** See [implementation evidence](../results/m05.md). Read [Master §§2, 4, 10, 13](../MASTER_DESIGN.md), [Phase 10](NETWORK_REVIEW.md), [decisions](DECISIONS.md), [audit](AUDIT.md), [layout](LAYOUT.md) and [M04](../results/m04.md). Keep private LAN scope. Keep M04's control grants and one endpoint. No new dependency or public service.

## Evidence at d7f1943

- [Packet](../../src/range/replication.hpp) writes the primary patient and every roster member's movement and patient data. It also writes vehicle occupants and controls, object state and objective text. The receiver expects the same roster and remaps the viewer. Stock includes all locations, magazine orders and chambers. Hiding a menu would leave the data available. A map or mission package can also reveal initial placements. Audit what a downloaded client can reconstruct before calling anything secret.
- Isolated Linux GCC C++20 diagnostic using the [participant fixture](../../tests/participants.cpp), built outside the tree with -O0 and existing native adapters. Initialise core.grid, connect first slot before a tick, count four bytes per packet word. Three roster members, 3,792 bytes for snapshot and 1,868 for stock separately. Set objective to seven ASCII characters and snapshot becomes 3,820 bytes. These are serialised bodies only. The older audit's 81,916 bytes at 200 members is a historical comparison point. Repeat the entire sweep on the current build.
- [Session](../../src/range/lan.hpp) defaults to publication every five ticks. Initial, rebuilding and over-3,000-word snapshots use reliable delivery. Stock revision advances on transport enqueue. The existing input acknowledgement cannot certify a client applied a state revision. Current inputs use reliable sends. Effects and terrain have separate messages. [Delivery](../../src/range/delivery.hpp) bounds dirty patches and already supports rebuilding. Keep that recovery pattern.
- [Prediction](../../src/range/prediction.hpp) replays walking against the received bodies. Removing hidden actors affects collision and interpolation. The authoritative world must still resolve contacts. Also inspect the listen host, local queries, scripts, inventory, medical UI, camera, audio, recordings and debug views. The server process remains trusted. A server operator can inspect its own world.

## Six recommendations

1. **One permission check before encoding.** Compile declared public field groups at package activation. Same rules for official and mod packages. Unknown fields stay private and invalid required declarations reject with a reason. Missions can grant within the server's permitted scope. Give each recipient a view of public appearance, authorised interactions and private owner data. Keep hidden state out of client defaults, notifications, raw references, global change counters and client scripts. Security tests compare two worlds differing only in a hidden fact.
2. **Share candidate work.** Start with an exhaustive reference and reuse current regions, changed components and M03 publication lists. Check exact permission after gathering candidates. Cache only reusable work with clear invalidation on movement, doors, weather, ownership and viewpoint changes. Avoid permanent player-by-world matrices. [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/replication-graph-in-unreal-engine) describes persistent shared lists. [Riot](https://technology.riotgames.com/news/demolishing-wallhacks-valorants-fog-war) shows why hiding positions requires testing visibility transitions and audio. An open island with vehicles and long optics needs its own tests. M06 owns broader spatial indexing.
3. **Send changes from confirmed state.** Keep bounded per-peer references to permitted revisions, sharing identical immutable blocks where measured useful. Acknowledge only successfully applied state. Use explicit removals, expiry and permission generations. Recheck queued updates before sending. A newer revoke beats a stale packet. Already transmitted knowledge cannot be recalled. Replace a missing baseline with a fresh permitted subset. [Fiedler](https://gafferongames.com/post/snapshot_compression/) explains acknowledged baselines. Delay bit packing, lossy precision and general compression until measured.
4. **Separate delivery by consequence.** Trial three [GameNetworkingSockets lanes](https://github.com/ValveSoftware/GameNetworkingSockets) using the existing headers. Reliable ordered ownership, removals, committed outcomes and grants. Replaceable absolute motion and short-lived effects. Bounded background transfers. Give critical traffic priority and share remaining capacity between motion and background. Limit chunks and queues. Never assume ordering across lanes. Keep discrete inputs reliable with action IDs and bounded deduplication. Retain relative input until acknowledged or convert safely to an absolute sample. Compare single-lane scheduling under impairment before keeping additional complexity.
5. **Keep control responsive.** Preserve immediate view, replay unacknowledged valid inputs, interpolate only permitted actors. Validate driving against a shared controller and reset on stale collision, teleport or transfer. Authoritative transactions remain final. Test bounded pose and moving obstruction history, falling back to current authority when history is unavailable. Preserve projectile travel. Do not implement speculative inventory or future aircraft physics.
6. **Join from permitted current state.** Capture a consistent revision, catch up subsequent changes and gate control on local collision, actor, kit and relevant station readiness. Send unrelated terrain later. Reuse on overflow, reconnect, role change and handover. Keep server-only scripts and spawn records out of shared packages. Validate shared content before granting control. Limit administrative access explicitly and log policy changes without secrets. Defer download UX to M09, persistence to M07 and public exposure until transport and authentication review.

## Owner decisions

Use a mission setting for fog of war, all friendly positions or all positions. Require close examination. Update sensors only while active and authorised. These decisions supersede the alternatives below.

### Original choices

1. Default friendly awareness. Recommend only direct observations plus explicitly shared reports and mission markers. A reported position ages and never silently follows the source. Alternative is continuous squad GPS.
2. Default care. Recommend visible distress at distance and relevant wound details during an authorised close examination. Alternative is automatic nearby squad diagnosis.
3. Remote views. Recommend live information from active authorised views only, including simultaneous displayed feeds. Inactive feeds retain no live updates. Alternative is continuous preloading for all accessible cameras. Measure switch delay before expanding.

## Proposed order

1. Freeze M04 fixtures, capture payload and wire costs, enumerate shared package and host exposure.
2. Add failing disclosure tests for private fields, stale grants, audio, objectives and hidden initial state.
3. Define recipient permissions, mod schema validation and a compatible shared profile. Reject mixed protocols.
4. Build a simple permitted reference view with explicit removals. Compare host and dedicated consumers.
5. Separate owner state, exterior appearance, care and container access. Preserve actor-relative IDs.
6. Filter occupants, sensors, simultaneous views, effects, terrain edits and mission data.
7. Add shared candidate lists and compare against exhaustive decisions, including dense worst cases.
8. Implement applied revision acknowledgements, bounded history and fresh subset recovery.
9. Order action results and deduplicate retries across reconnects and ownership changes.
10. Separate obsolete samples and background work. Test scheduling and queue limits.
11. Validate interpolation, prediction, contact corrections and history fallback.
12. Gate joins, rejoin and recovery on permitted local readiness. Exercise role and admin changes.
13. Run authority, hidden-world comparisons, custom packages, two real clients, loss, duplicate, delay, reorder and slow-reader tests.
14. Repeat roster and scale sweeps, compare serial and optimised paths, rerun earlier regressions and document rollback and gaps.

## Acceptance and cost

Use actual encoded and decoded fields, including absence of indirect IDs and stale caches. Test opening and closing a bag, leaving treatment range, a moving door, hidden shooter, a crew monitor shutting off, revoked control, host spectator and joining a changed bridge. Check no duplicate physical outcome and no obsolete packet restoring access. No claim of eliminating all traffic timing side channels.

Measure five alternating matched pairs. Use 3, 32, 100, 200 and 256 roster members, stationary, moving, hidden, injured and mounted. Include empty change sets and all-visible churn. Separately test §2 workloads where representable and label synthetic overflow cases. Compare permitted outcomes with an exhaustive reference. Count candidates, encoded fields, actual bytes per peer including resends, queue age, drops, repairs, CPU and allocations, peak and retained memory, p50/p95/p99 tick, action, correction and join times. Include hosting and fixed graphics. Try loopback, 35 ms each way, then controlled jitter, loss and bursts. Tests must fail if restricted state appears even when bandwidth falls.

Use the [testing cadence](../../AGENTS.md#permanent-testing-cadence). Keep d7f1943 and matching assets for isolated private rollback. Restart all peers together. No silent fallback to unrestricted protocol 6. Keep public deployment disabled.
