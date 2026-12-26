# Sessions, networking and saves

Historical R001 proposal. [Master Design v2](../MASTER_DESIGN.md) governs reviewed topics, including version retention, external code editing and native code restrictions. See the [Phase 5 evidence](WORLD_REVIEW.md), [Phase 6 evidence](CHARACTER_REVIEW.md) [Phase 7 evidence](VEHICLE_REVIEW.md) and [Phase 8 discussion](PHYSICS_REVIEW.md).

[Design index](README.md) · Proposed contract · §§1, 14–16, 20

## Hosts and clocks

Solo starts one authority and one in-process client. Local hosting attaches remote peers to that same authority. Dedicated hosting starts the authority without a client. Editor play creates a new isolated session from an immutable document revision. Local delivery can omit serialisation but must apply identical admission, permission, visibility and input rules. Run a loopback serialisation test so local shortcuts cannot conceal wire failures. One server process owns AI and gameplay. No authority migration or external AI clients are required.

Use the authority tick for simulation, independent configurable snapshot scheduling and a synchronised estimate of server time on each client. Track round-trip time, jitter and clock offset. Smooth ordinary correction, rebase on epoch change, and freeze speculative progress after the supported outage window. Network rate changes must leave solver fidelity intact.

## Join and leave

1. Discover via direct IP and port, LAN or public server list. Allow self-hosting without a central account or internet. Negotiate protocol, build compatibility, mission and mod manifest, admission policy, password or whitelist where configured, and role. Use reviewed platform or transport services for authentication. Offline identities stay scoped to the operator's trust domain.
2. Resolve permitted dependencies with explicit errors and offers for missing packages. Never grant native execution through a server offer. Create a fresh connection epoch, participant ID and permitted control leases. Separate persistent participant identity from the character and session connection.
3. Pin a permitted snapshot at tick B. Send manifest, required region state, aliases, entities, fields, ownership and mission state in bounded chunks. Buffer revisions after B. The receiver validates references in staging, acknowledges a complete baseline, applies the ordered tail and then enters play. Restart from a fresher baseline on gaps or buffer exhaustion.
4. Accept input only after control is confirmed. Expire held input on loss. On disconnect revoke leases immediately and apply mission policy for AI takeover, removal or retention. Release reservations or retain a valid continuing action under its owner. Reconnect validates identity and reissues fresh leases. A spectator receives only mission-authorised views.
5. Session shutdown stops admission, settles command results, checkpoints if configured and closes leases. Rotation issues a new epoch. An empty server can continue simulation or pause according to operator settings.

## Traffic classes

| Class | Ordering and contents | Recovery |
| --- | --- | --- |
| Admission and lifecycle | Reliable ordered per dependent scope. Spawn, leave, delete, authority transfer, baseline and schema changes | Acknowledge applied sequences. Hold dependent deltas until ready. Resynchronise or close a stuck connection explicitly |
| Transactions | Reliable request and result with scoped idempotency key, expected revisions and validation | Retain results for the retry window. Reject stale sequences outside it. Persist durable outcomes across reconnect |
| Controls | Sequenced held state with recent redundancy, tick and last acknowledged input. Discrete actions carry unique IDs and acknowledgements | Drop stale samples, expire held intent. Retry discrete actions without replaying consequences |
| Component state | Replaceable deltas per alias, incarnation, component and acknowledged baseline revision | Skip obsolete revisions. Request a fresh keyframe on unknown base. Never build a delta against unsent state |
| Transient effects and voice | Dated, independently sequenced and permission-filtered | Deduplicate and expire late samples. Persistent fields, damage and injuries travel on state paths |
| Creator messages | Declared schema, authority, audience, reliability and size or rate budget | Reject unknown types and unauthorised recipients. Synchronised variables join the baseline |

The server validates sender, epoch, lease, sequence, bounded timestamp, finite input, action eligibility, rate, storage and resource constraints. Never accept a client's claimed hit, position, inventory, radio recipients or privileged role as fact. Limit parser work before allocation. Isolate bulk transfers from control traffic. Keep administration on a separate permission path. Server-side validation is required. Kernel anti-cheat is excluded.

## Per-peer knowledge

Compute **permission first**, including faction, equipped sensors, mission UI, game master scope and private data. Then compute relevance from permitted viewpoints, interactions, attachments, threats and audible events. A sound without visual contact may require a direction and intensity without a precise hidden entity transform. Apply component-level disclosure even when an entity is relevant.

Maintain a sparse ledger of known aliases, acknowledged revisions, in-flight changes, dependency references and age. Prioritise lifecycle and control, then imminent interactions, then ageing ordinary state. Measure worst age and reserve capacity for starvation prevention. A relevance exit removes the replica only. Destruction commits a tombstone. Re-entry gets a fresh alias incarnation and current baseline. A stale removal cannot delete a new occupant. Pending material changes and their collider revisions must arrive before dependent movement is trusted.

Estimate wire cost from actual payload plus headers, resend, baseline, voice and dependency traffic. For peer p, measure bytes per interval as the sum over transmitted component records and all auxiliary classes. Aggregate host egress across peers. Track tail age, not just mean bandwidth. If a peer cannot keep up, coalesce replaceable updates, restart the baseline or disconnect with reason. Never lower remote simulation accuracy to meet a network budget.

## Prediction and historical queries

Run the shared control kernel for locally owned movement and permitted vehicle controls. Save bounded input and predicted-state history. On authoritative receipt restore the acknowledged pose and controller state, discard acknowledged inputs and resimulate subsequent entries against known collision revisions. Smooth visual error only. Snap and refresh on teleport, changed lease, invalid history or a missing collision revision. Remote entities interpolate between allowed samples and extrapolate only within a tested interval. UI marks pending transactions until accepted.

For latency-sensitive actions validate the requested time against server estimates and a declared history horizon. Query an immutable historical slice of relevant poses, dynamic blockers and geometry versions. Do not rewind the live world. A projectile still traverses its flight path. Prevent a late action from duplicating a discharge or reversing a committed ownership change. When data is missing, apply a documented present-time fallback or reject the request explicitly. Test a closing door and a target crossing a tile boundary under delay. The compensation horizon and supported rates remain experimental.

## Checkpoint contract

A checkpoint is a complete logical world at a committed tick. Store schema and engine compatibility, content fingerprints, mission revision, allocator marks, simulation time, random streams, environment, stable IDs, components, attachments, inventories, terrain and structure deltas, tombstones, sleeping and active bodies, ongoing effects with gameplay consequences, timers, AI knowledge and plans, pending authoritative actions, script state, objectives, participant recovery records and game-master edits. Include queued stimuli that can still affect gameplay. Keep render buffers, transient particles, network aliases, secrets, raw device state and past voice samples out.

1. Pin immutable pages and record the exact revision set at a commit fence. Continue with copy-on-write under a budget. A slow writer can fail without destroying the previous checkpoint.
2. Write a new generation to temporary storage with a manifest of required chunks, versions, lengths and integrity data. Flush, reopen, verify references and required content, then publish the generation through a recoverable platform-specific commit. Keep the previous known-good generation.
3. Recover the latest valid compatible generation. Report a corrupt or missing generation and any fallback tick. Never silently load incompatible content. Migrate a copy through explicit version steps and preserve the original.
4. Allocate fresh runtime handles, resolve stable references, rebuild derived indices, reconstruct deadlines and validate invariants before activating the world. Reissue network epochs and baselines. A failed restore leaves the prior session or save intact.

Bound delta chains by periodically materialising a verified base. Persist mission changes for long-running campaigns. Retention, cross-mission transfers and mod migrations require declared policies. Never infer a global unlock system. The range verification tape remains a developer test. No player replay, mission-statistics recording or debrief feature.

**Administrative surface.** Provide authenticated role-limited server, player and mission management, remote administration, configurable gameplay, administration and error logs, health metrics, save cadence, recovery, pause and rotation. Record decisions and failures without exposing credentials. Exercise offline startup, access denial, duplicate commands, packet loss, alias reuse, late join during collapse, interrupted writes and restore during crew transfer.
