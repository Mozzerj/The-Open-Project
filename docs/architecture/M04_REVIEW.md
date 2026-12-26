# M04 · Controllers, character ownership and handover

Research proposal, 26 December 2026. Awaiting owner discussion. [Master §§2, 3, 6, 7, 10 and 13](../MASTER_DESIGN.md), [roadmap](../ROADMAP.md), [layout](LAYOUT.md), [audit](AUDIT.md) and [M03](../results/m03.md) govern this review. No engine changes.

## What happens today

On `f0df56a` the [LAN host](../../src/range/lan.hpp) takes the first unoccupied configured slot when a peer first sends input. In a disposable directory run build/Server core.grid and run build/lan_test core.grid twice in separate fresh directories with only the same assets linked. Allow 400 ms between processes. On Linux the two clients both moved and fired as slot 1 at server ticks 145 and 310. The [test](../../tests/lan.cpp) checks a hat transfer, prediction and ammo with 35 ms simulated lag each way. The server has no proof the second caller is the first player. This reproduces immediate slot reuse on loopback. It does not demonstrate public network access.

The host calls state.tick before participant actions. [Participant](../../src/range/participant.hpp) temporarily swaps movement, weapon, inventory work, result, care and projectile state with the local player. It also exchanges inventory wearer and actor/medical views. [Simulation](../../src/range/simulation.hpp) already rechecks access and physical capabilities. [Care](../../src/range/care.hpp) tracks a supply, wound and remaining time. [Crew](../../src/range/crew.hpp) checks entry and hands. Keep those rules. Host-first execution risks contention bias. Benchmark the actual race before attributing any lost action or performance cost to swaps. Retain in-flight shots, disconnected casualty lowering and cooldowns.

[Participant tests](../../tests/participants.cpp) and [LAN regressions](../../tests/build_network.py) are useful baselines. [Authority](../../tests/acceptance/authority.cpp) is a planned test only. No M04 command-latency or scale measurements exist yet.

## Six recommendations

1. **Keep the character in place.** A session maps verified player or AI controller to one checked actor handle for direct physical control. Other orders remain requests to crew or squads. Camera and spectator permissions are separate. A controller change moves permission alone. Reuse M03 handles and short-lived references into actor-owned state, shared inventory, vehicle and world stores. No extra actor per connection. [Epic controllers](https://dev.epicgames.com/documentation/unreal-engine/controllers-in-unreal-engine) illustrate separation of control and body. We need no new object hierarchy.
2. **Use one command path.** Translate input devices, AI and permitted script requests to the same actor actions. Bind controller identity from the session. Validate session, actor generation, control generation, sequence, role, target and physical conditions on the authority. Reject commands from a former owner even if the same player later returns. Keep the latest continuous intent per tick and preserve ordered one-shot actions exactly once within bounded retry history. Reset prediction on control change. Reuse [M03 checks](../../src/engine/public/commands.hpp), fixed steps and [prediction](../../src/range/prediction.hpp). [Unity command streams](https://docs.unity.cn/Packages/com.unity.netcode%400.6/manual/command-stream.html) illustrate tick inputs. Keep existing transport and defer general network scheduling to M05.
3. **Settle conflicts together.** At the boundary process revocations and invalidations first, then eligible requests and commits. Earlier authority admission ticks win. For equal ticks use a deterministic rotating actor order within the conflicting set, then per-controller sequence. Record admission order and rotation for replay. Apply priority only for explicitly authorised takeover. No client timestamps or host preference. Existing reservations stand while valid. Compare against fixed ID priority for repeated tie bias. Do not wait for slow peers. Return one terminal outcome per request, with permitted reasons only.
4. **Reserve only what the current step needs.** Reuse inventory, wound and entry checks. Acquire all needed hands, item, wound or station together or none. Recheck access and item revision before each irreversible change. Keep completed work, release unused resources on interruption, and expire abandoned approaches. Separate wounds can receive compatible care. Two agents cannot spend one dressing. A released projectile continues. [Epic reservation slots](https://dev.epicgames.com/documentation/en-us/unreal-engine/smart-objects-in-unreal-engine---overview) and [ability cancellation](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-gameplay-abilities-in-unreal-engine) support this split. A whole-character lock would block unrelated work.
5. **Separate occupying a seat from operating its controls.** Retain direct, cabin and walkable access, anchors, paths and clearance. Claim the destination at the start of actual entry, never during a distant approach. Revalidate on arrival. Give each control group one operator. A permitted copilot takeover changes the group generation without moving either character. Clear stale steering and trigger inputs, preserve vehicle motion and mechanical state. [Bohemia compartment configuration](https://community.bistudio.com/wiki/Arma_Reforger%3ACar_Creation/Prefab_Configuration) provides a data-driven access example. Expose existing vehicle capabilities through the same official and mod definitions. New flight physics stays outside M04.
6. **Reserve a return right separately from control.** Immediately revoke control on disconnect, clear queued inputs, interrupt hands-on work safely and keep the body vulnerable. Honour the server-configurable 120-second default. Check verified identity or a session-scoped LAN return credential before restoration. [Unity session management](https://mp-docs.dl.it.unity3d.com/netcode/2.0.0/advanced-topics/session-management/) distinguishes player and connection IDs. [Valve identities](https://partner.steamgames.com/doc/api/steamnetworkingtypes) include generic IP identities. Never restore by IP, name, slot or claimed client ID. Use established platform randomness and protected transport for a short-lived single-use credential, rotate after successful return, exclude from scripts, logs and saves. Require host approval when proof is unavailable. No accounts required offline. Validate current life, group, occupancy, equipment and collision readiness. Never evict a rightful operator or restore old gear. Stop the timer with process shutdown and never reuse credentials in a new session.

## Decisions for the owner

- Default to a vulnerable body with no new voluntary inputs. Keep independent physical processes running. Allow a mission-selected AI substitute. On expiry release the personal claim and apply mission eligibility to the existing body. Use monotonic server time for the claim even while an empty server pauses simulation.
- Return a verified player to their eligible living character, including unconscious state. For temporary AI control, interrupt at the next safe step and return control without waiting for the entire task. For death, loss of eligibility or a changed rightful assignment, use mission role selection or permitted spectating. Never force a respawn.
- Require consent for ordinary player-to-player transfers. Allow explicit mission-authorised emergency takeover of eligible control groups and separately permissioned game-master reassignment. Require reasons and record overrides. An order alone grants no control.

## Implementation order if approved

| Stage | Work and proof |
| ---: | --- |
| 1 | Freeze f0df56a serial, host, dedicated and mod fixtures. Record outcomes, work, allocations and timings. |
| 2 | Reproduce fresh peer reuse and add failing item, treatment and entry races with reversed host roles. |
| 3 | Trace every local, guest, AI, script, replay and presentation reader. Define one owner per state field. |
| 4 | Validate public mission eligibility, return, substitution and transfer policy using official and copied mod presets. |
| 5 | Bind connection, identity and role at admission. Reject incompatible profiles and protocol versions before control. |
| 6 | Add checked control generations, revocation and bounded return claims using M03 lifetimes. |
| 7 | Bind physical state to actors. Compare existing participant outcomes before removing exchanges. |
| 8 | Translate existing device inputs, AI intents and authorised script requests into shared commands. |
| 9 | Order, deduplicate and validate on one fixed tick across solo, hosted and dedicated paths. |
| 10 | Route movement and interactions through the acting character with common reach and injury checks. |
| 11 | Acquire conflicting resources atomically and report filtered outcomes. Exercise repeated ties and starvation. |
| 12 | Migrate item transfers, reload and firing. Preserve mixed rounds, detached magazines and launched shots. |
| 13 | Migrate care, carrying, release and rescue. Interrupt either actor at every commit boundary. |
| 14 | Bind vehicle entry, movement inside, exit and failed approaches to physical station reservations. |
| 15 | Transfer authorised control groups. Reject delayed driving and firing after handover. |
| 16 | Apply disconnect, pause, substitution, expiry, return and duplicate-login policy with a controllable test clock. |
| 17 | Refresh permitted state and prediction on transfer. Check death, stale callbacks, replay and restart. |
| 18 | Remove verified swaps and redundant scans. Compare sparse and dense work with the simple serial path. |
| 19 | Run real LAN, delayed/lost/retried inputs, two clients, mods and scale tests. Measure combined hosting. |
| 20 | Repeat M01–M03 checks and both Windows routes. Record gaps and rollback instructions before owner review. |

## Optimisation and acceptance

Use direct actor lookup and reused command storage. Process active actions, changed assignments and due deadlines. Do not poll idle characters for disconnects. Start with a small active list. Measure before indexing or parallelising. Preserve independent physiology and physics. Compare five alternating matched pairs at Small, Standard, Large and Stress scales from §2, including a dense contested station and idle populations. Label synthetic loads separately. Compare identical accepted and rejected actions, final inventories, wounds, station occupants, events and tick debt. Record p50/p95/p99 input admission to commit separately from network delay, handover latency, tick CPU, allocations, peak and retained memory, queued retries, drops and frame pacing. Reject speedups that skip work. Do not alter graphics settings.

If command layout changes, bump protocol 5 and reject mismatched builds explicitly. Preserve authored IDs and saves, migrate only on copies and retain the previous executable and content for rollback. Keep a single LAN endpoint. Scope admission to installed compatible profiles and safe control readiness. M05 owns general disclosure, reliable delivery and late-join recovery. M07 owns durable campaign checkpoints. M09 owns profile acquisition tooling. M11 owns expanded AI behaviour. No new dependency, public authentication service or host migration is proposed.
