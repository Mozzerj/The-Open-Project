# Phase 10 · Multiplayer and networking

26 December 2026 · Research record. [Master Design v2 §10](../MASTER_DESIGN.md) includes the six recommendations and seven approved defaults. Technical verification remains open. No gameplay change, dependency upgrade or public deployment is authorised.

## A useful test

A guest joins a persistent mission while another player drives a loaded vehicle across a recently damaged bridge. The guest takes a crew station, disconnects and returns. The server must preserve the character and inventory exactly once, agree on the bridge and vehicle state, and reject delayed input from the earlier connection. The guest should never receive another group's private AI observations merely because both groups use the same mod.

## Existing evidence

At `eea5a70f`, [the dedicated process](../../src/range/server.cpp) runs the shared mission and simulation. [The LAN session](../../src/range/lan.hpp) uses GameNetworkingSockets, roster slots, periodic snapshots and queued terrain patches. [Movement prediction](../../src/range/prediction.hpp) covers local movement. Steering still waits for the host. [The packet writer](../../src/range/replication.hpp) sends the roster, medical state and shared equipment. [The LAN guide](../PACKAGES.md#trusted-lan-test) correctly limits this to trusted guests. A released slot can be claimed by another guest. Matching mission records alone cannot prove identical asset files.

The [participant test](../../tests/participants.cpp) was rebuilt with current source and existing simulation dependencies. It passed guest actions, stale inventory rejection, treatment and terrain edits. The loopback portion of [the Linux network runner](../../tests/build_network.py) passed with existing server and guest binaries for core.grid, core.island and trial.session. It checks two distinct slots, movement, reconnect and rejection of a mismatched mission. [The client](../../tests/lan.cpp) requests 35 ms simulated delay in each direction. Reclaiming a free slot does not establish a player's identity.

The transport and executables were not rebuilt in this review. The test did not cover an internet connection, public authentication, Windows interoperability, packet loss, production content or the target population. The Linux runner pins GameNetworkingSockets 1.4.1. [Valve's releases](https://github.com/ValveSoftware/GameNetworkingSockets/releases) document later security fixes. Before internet trials review the supported release, align builds and repeat compatibility and impairment tests. Do not infer the binary version from the build script alone.

## Six recommendations

### 1. Keep one authority and independent hosting

Use one simulation for solo, listen servers and GPU-free Windows and Linux dedicated servers. Host controls pass through the same gameplay checks. AI runs on that authority using local workers. Keep offline LAN, direct IP and port, private passwords, allowlists and an optional public directory. Community servers remain usable if the directory or a storefront is unavailable.

[GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets) supports reliable and replaceable messages and traffic priorities. Keep it as the first candidate. Its open-source transport does not itself provide the whole Steam identity, discovery or relay service. Make any platform integration optional. A direct connection may need host network configuration. Default new hosts to private sessions with deliberate public listing.

### 2. Decide who can know something before spending bandwidth

[Epic's relevancy model](https://dev.epicgames.com/documentation/en-us/unreal-engine/actor-relevancy-in-unreal-engine) describes selecting actors per connection. Apply two checks. First determine entitlement to each field, then prioritise what matters to the player. Seeing a backpack entitles a client to its appearance. Opening it legitimately may grant its contents. Remove that access when it closes. Hearing a sound should not automatically disclose the hidden actor's identity or precise location.

Apply the same distinction to optics, aircraft, crew instruments, radio channels, map markers, mission UI, spectators and game masters. Server-side AI can run custom perception and decision rules. Send permitted outcomes to players. Raw candidates, private beliefs, debug history and unrevealed objectives stay on the authority. Keep sensitive scripts in server-only packages. A downloaded mission cannot keep its source secret.

### 3. Keep controls responsive while protecting shared results

[Unity's prediction description](https://docs.unity.cn/Packages/com.unity.netcode@0.51/manual/prediction.html) explains applying an authoritative update and replaying later inputs. Predict local movement and authorised driving or flight controls where collision history is sufficient. Blend permitted remote samples. Drop prediction on a seat handoff or missing collision revision. Inventory, injuries, hits, section separation and shared ownership require server confirmation.

[Latency compensation](https://www.gabrielgambetta.com/lag-compensation.html) introduces a fairness trade-off when a player has already reached cover. Test a bounded history of actors and moving obstructions. Preserve projectile travel. Never undo a completed ownership change. If history is incomplete, use a documented fallback and record it. Determine limits from tests.

### 4. Send changes and support late joins

Use reliable ordered delivery for lifecycle changes, ownership transfers and confirmed transactions. Give each discrete request an identity so a retry cannot duplicate it. Use fresh, sequenced updates for movement. Drop obsolete voice and effects. Keep bulk terrain and mission downloads from delaying controls. Reserve bandwidth for less urgent updates. Maintain per-client acknowledged revisions and request fresh state when a dependency is missing.

On joining, verify protocol and the exact shared package lock. Offer missing content and sizes with consent through §4.8. Load a consistent permitted starting state, then apply newer revisions. Gate control on character, vehicle and nearby collision readiness. Continue streaming other terrain and distant changes. Recover without replaying the entire campaign. Keep network delivery rates configurable within tested limits and independent of simulation accuracy.

### 5. Separate connection, player and character

Use a verified player identity or server-issued reconnect credential appropriate to the session. Preserve account-free offline play. A new connection receives fresh control rights. Expire old input immediately. Propose a configurable two-minute claim reservation after unexpected disconnects. Leave the character physically present and vulnerable by default, with safe release of held controls. Missions may assign AI or remove the character explicitly. Death during absence still counts. Never duplicate a kit or evict a legitimate new occupant.

Use §5 saves for persistent hosting. When a listen host leaves, save where enabled and end the session cleanly. Start without automatic host migration. Support mission rotation and preserve the last verified save on failure.

### 6. Give creators networking tools with explicit permissions

Allow declared synchronised fields, persistent mission state and transient messages with sender, recipient, schema and resource limits. A late guest receives the current objective, not every past notification. Server validates custom requests like official actions. Reject incompatible APIs before play. Lock editing for live multiplayer. Keep separate permissions for players, spectators, game masters and administrators.

Provide a built-in player, server and mission management interface and a permissioned remote administration API. Log administrative actions, errors and configurable game events. Expose tick backlog, CPU, RAM, bytes per peer, queue delay, corrections and join progress. Retain server validation and avoid invasive kernel anti-cheat. Validate admission and requests before any public trial, consistent with [Godot's multiplayer guidance](https://docs.godotengine.org/en/stable/tutorials/networking/high_level_multiplayer.html).

## Seven approved defaults

1. Private hosting first, with explicit public listing. Keep direct connection and offline LAN independent.
2. Offer the exact temporary server profile once per change. Show sources and download sizes and restore the player's original profile on exit.
3. Reserve a disconnected player's claim for two minutes by default. Do not grant physical immunity.
4. Keep disconnected characters present by default. Let missions opt into AI takeover or removal.
5. Allow late joining once the relevant local state is ready. Missions may restrict joining to particular roles or phases.
6. Restrict ordinary spectators to approved friendly views by default. Require separate permission for unrestricted observation and inspection.
7. Save and close when the listen host leaves. Defer seamless host migration unless demand justifies the cost.

## Verification order

1. Rebuild the selected transport, server and clients on Windows and Linux. Test both cross-play directions, offline LAN, direct connection and deliberate content mismatches.
2. Check permissions against actual outbound fields for ordinary players, disconnected users, observers, admins and mod-defined AI. Test changing permissions during a join.
3. Add controlled delay, jitter, loss, reordering and bandwidth limits. Compare movement, crew handoff, stale requests and shared inventory with a clean reference.
4. Join during a collapse, terrain edit and load transfer. Interrupt the connection, resume, then restart from a checkpoint. Check object identity, access and collision consistency.
5. Run §2 workloads including 32 players and 100 AI, 64 and 200, and the 128 and 500 stress case. Measure actual client traffic, join time, correction sizes, tick backlog, queue age, memory and completed simulation work. Compare a host who also plays with a dedicated server. Never extrapolate capacity from loopback.
