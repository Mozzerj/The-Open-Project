# Runtime, storage and scheduling

[Design index](README.md) · Proposed contract · §§1, 10, 14–15, 19–20

## One lifetime

Create platform services, validate configuration and resource budgets, open the content registry, create the job pool, construct world stores, load a mission or checkpoint in isolation, validate references, then admit participants. Clients create devices separately. Loading advances no mission time. Failed initialisation tears down only the parts that started, in reverse order.

The session runs through loading, running, optional pause, draining and stopped. During pause the host continues administration, connections and save requests at the last boundary. Simulation clocks, due events and physics stop together. On exit close admission, finish or abandon the uncommitted tick, seal any requested valid checkpoint, cancel speculative jobs, drain readers and I/O, release devices and stores, then join workers. Fence callbacks by session epoch so an old result cannot affect a restarted preview. A failed world stays quarantined until discarded or restored.

## Identity and data layout

| Name | Scope and resolution | Invalidated by |
| --- | --- | --- |
| Definition key | Package namespace, type and stable name. Resolve once against the session manifest into a dense index | Content version change requires rebinding |
| Persistent ID | Campaign namespace and nonzero monotonic serial. Authored placements carry stable placement keys. Persist the allocator high water mark | Deletion leaves a tombstone while required by a base map, checkpoint or consumer |
| Runtime handle | World instance, slot, generation. Validate all fields on use | Reuse increments generation, overflow retires the slot. New world invalidates all old handles |
| Peer alias | Connection epoch, alias and incarnation mapped to a permitted entity | Leave, reconnect or baseline reset. Never use an alias as proof of ownership |
| Event key | Session epoch, authoritative tick and ordinal in committed order | Epoch change. Retain causal parent and command sequence for deduplication |

A single world directory maps persistent IDs to generational handles. A slot has a membership record and indices into dense pools. Keep frequently traversed transforms, motion, collider bounds and active flags in contiguous columns. Keep variable inventories, anatomy records, script tables and infrequent configuration in separate pools. Immutable definitions can be shared by host and client. Instance ammunition, damage and fuel remain independent.

Use stable IDs at boundaries and short-lived row indices inside a frozen stage. Swap removal repairs both reverse maps before the next reader. Invalidate references on structural change. Retire deleted components after all pinned readers release them. Keep pending creates invisible until required components validate. Validate all references in a second pass on load. Reject duplicate durable IDs, impossible cycles and orphaned mandatory components. Never silently redirect an expired handle to a replacement occupant.

**Ownership example.** The item location relation has exactly one parent, such as world, hand, container or vehicle socket. The inventory index and vehicle mass are projections. A transfer checks both endpoint revisions, capacity, permissions and reach before reserving both changes. Commit the relation and derived changes together or leave both endpoints intact. Competing valid transactions resolve in stable command order. The loser gets a conflict and fresh revisions. A retry with the original command ID returns its earlier result.

## The tick

Use signed simulation ticks, monotonic wall time and a separate presentation clock. Keep the current 10 ms step and eight-step pump limit for Ridge comparisons. Neither fixes the shipping simulation or network rate. Express timers as integer due ticks with a defined rounding rule, and fractions within a step for continuous collision. Edge actions fire once, held controls persist until replaced or expired and mouse deltas are consumed once. Network publication, display refresh and sound mixing have independent rates.

```text
advance(T, committed, inbox)
    freeze inputs for T and pin the previous committed view
    validate epoch, sequence, control lease, permission and expected revision
    merge due timers, prior AI intents and accepted player or script commands
    reserve structural writes and resolve competing transactions
    derive controls, stance, pose constraints, environment samples and forces
    solve motion, contacts and dependent consequences in causal order
    reconcile attachments, damage, occupancy, visibility and spatial changes
    freeze resulting views for perception and permitted mission callbacks
    stage observations, memory, script state and intents due no earlier than T+1
    verify invariants and capacity, then commit T and its ordered facts once
    publish read views, change sets, command results and checkpoint fence
```

The host calls the sandbox against the frozen view through a capability interface. Scripts cannot import solver data or issue a recursive tick. Use transaction-local script writes. Checkpoint capture includes outstanding requests and their idempotency keys so a restore cannot process them twice.

Use a stable order within each dependency stage, for example effective tick, phase, substep time, origin ID and source sequence. The authority stamps arrival and enforces a bounded input window. Clients cannot choose their priority. Domain rules settle simultaneous cases, including mutual hits from projectiles already in flight. Resolve instantaneous dependencies within a step before integrating the remainder. For a destroyed support invalidate downstream contacts before continuing. Late callbacks cannot mutate an earlier phase.

Stage only changed rows or reserve undo data for recoverable transactions. If a fatal error occurs after in-place solver writes, discard the working session and recover the last verified state. Withhold uncommitted network, save and audiovisual output. Never advance the tick counter after partial failure. Gameplay randomness uses independent seeded streams by system and durable subject with persisted counters. Cosmetic draws cannot advance those streams. Compare equivalent builds exactly where repeatable. Declare tolerances before comparing platform-dependent floating point results. The server resolves disagreements.

## Work distribution and overload

The coordinator owns structural changes and commit. A bounded shared pool handles ready tasks from a dependency graph. Partition by component ranges, spatial cells or connected physics islands. Declare read sets, exclusive writes and output buffers before dispatch. Give a cross-cell pair one canonical owner. Use immutable snapshots, per-worker scratch and sorted reductions. A worker cannot wait on a child that needs the same saturated pool. Execute small batches inline. Retain a single-worker reference path.

Use independent asynchronous disk requests, ordered device submission and a real-time audio callback consuming ready buffers. Keep file access, logging, blocking locks and allocation out of that callback. Tag async results with world epoch, source revision and cancellation token. Publish through a bounded queue only after validation. Track failed and cancelled dependencies explicitly. Avoid creating nested backend pools without accounting for them.

| Pressure | Response | Evidence |
| --- | --- | --- |
| Tick debt | Limit catch-up per pump, retain elapsed debt, reduce optional work, report sustained overload and pause safely if necessary | Oldest due tick, debt, completed work, pauses |
| Essential queue full | Reserve before accepting work, apply backpressure, execute eligible work inline or reject unaccepted requests explicitly | Full duration, reason and sequence of every refusal |
| Slow snapshot reader | Pin immutable changed pages with a bounded lease. Coalesce optional display views. Restart lagging replication from a new baseline, abort an over-budget save safely | Pinned bytes, oldest revision and restarts |
| Device or cosmetic overload | Retire expired instances, shed optional detail and preserve gameplay visibility | Skipped instances by reason, GPU time, audio starvation |
| Allocation failure | Release optional caches first. Preserve committed data and decline new allocations or stop safely | Per-pool peaks, system pressure, warning and recovery |

Reserve reusable arenas per tick, render frame and worker. Count bytes pinned across barriers separately. Resize pools at safe points with telemetry. Avoid capacity-wide clears using touched sets and generation stamps. Record both changed values and explicit removal records. Each reader tracks its own acknowledged revision. A dirty bit cleared by the renderer cannot erase a pending save or replication change.

**Proof.** Compare normalised state, command results and ordered facts for single-worker, shuffled parallel completion, headless and local-host runs. Exercise cancellation, generation reuse, simultaneous transfers, time overflow, pause under load, failed stage publication and repeated world replacement. Intentionally omit one required operation to confirm the comparison detects it.
