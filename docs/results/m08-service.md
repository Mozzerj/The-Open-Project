# M08 stage 18 · Vehicle service and recovery

See the [public fields](../PACKAGES.md#vehicle-service-and-recovery) and
[master design](../MASTER_DESIGN.md#74-local-damage-separation-and-repair).
LAN 11 requires matching server and client builds. Start a fresh M08.3
campaign. Keep previous slots with their original executables.

## Player check on Meridia

Start Free Roam. The maintenance utility is about 11 m behind the carrier.
The workshop area extends 14 m from the utility's original position. Move
away from the workshop to check the different limits.

1. Look at a damaged area on a stationary vehicle, scroll to Inspect and
   use Space. Select a repair. Walk away, return and resume the same job.
   The worker must remain close. X interrupts the local job.
2. With the maintenance vehicle nearby, try field repair on a missing wheel.
   Check steering and ground contact. Move the maintenance vehicle away and
   check that basic work alone cannot replace a missing wheel.
3. Aim at the powered front point of the utility and take the cable with
   Space. Walk to an attachment on the carrier and connect it. Return to
   the utility and select Winch / stop. Pay out adds a metre of slack.
   X drops a carried end. Disconnect at the source after use.
4. Park the utility at the workshop with the passenger seat empty. Try the
   seat and rack conversion. Repeat with the seat occupied or rack loaded.
   The blocked conversion should leave both people and inventory intact.

## Ordered implementation record

| Stages | Scope |
| --- | --- |
| 1–5 | Shared assembly, policy and attachment definitions, limits and reference validation. Existing authored trailer chains retain their order checks. Recovery uses independent endpoints. |
| 6–10 | Inspection at the hit section or nearby empty mount, qualitative condition reports and capped in-place repairs. |
| 11–15 | Inventory capabilities, supplies, interruption, manual suppression, worker checks and a single active work order on each vehicle. |
| 16–20 | Physical cable collection, rated local points, tow bar, powered winch and fixed scenery anchors. |
| 21–25 | Tension release, self and assisted pulling, side attachments for righting, detached-body endpoints and a fixed deck restraint. |
| 26–30 | Mobile or fixed facilities, reconstruction, fuel, battery, suppression and ammunition stores, and reversible seat-to-rack configuration with validation before committing. |
| 31–35 | Shared character inputs, authority script queries, mission options, scoped replication, disconnect handling and campaign records. |
| 36–40 | Stock and inherited assemblies, interrupted work and conservation checks, packet and loopback regressions, timing and staged Meridia interaction. |

## Evidence and limits

The service runner exercises a model-free inherited assembly, malformed
content, fire suppression, interrupted progress, consumption, configuration
conflicts, wheel reactivation, towing in reverse placement order, a powered
pull, overload release and mission queries. The winch moved the test chassis
1.365 m over 220 ticks. The staged mission case checks rejection at spawn,
moves the worker beside the mount, sends the field action through the normal
tick and advances to the last fraction of a second to verify completion.
Run the service executable with the staged package path and `bothnia.explore`
to include that case. The standard `--m08` runner uses the local fixtures.

The Linux runs covered range, damage, components, campaign, disclosure,
package and mod validation, isolation, content parity, software OpenGL,
and dedicated loopback with the pinned cached transport. The network run
covers transport, reconnect and handover. A live guest winching during a
reconnect still needs a manual check.

### Timing

Five vehicles on the flat automated fixture, six alternating runs per build
after the network suite, Linux AMD EPYC 9V74 virtual environment, GCC 14.2,
Jolt adapter at O2 and harness at O1. Table values are medians of run
percentiles in microseconds. Baseline 2590e33. No active line or service
job in this comparison. The fixture state hashes matched.

| Activity | Previous p50 | New p50 | Previous p95 | New p95 | Previous p99 | New p99 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Parked | 0.09 | 0.09 | 0.091 | 0.10 | 0.131 | 0.13 |
| One moving | 118.02 | 117.55 | 177.29 | 179.64 | 302.41 | 339.38 |
| Five moving | 204.58 | 205.12 | 307.66 | 276.67 | 476.08 | 419.13 |
| Settled | 75.58 | 75.21 | 100.89 | 106.97 | 148.50 | 156.25 |

The tails varied in both directions. A preliminary run alongside other
tests had worse five-moving p95. This does not establish a speedup or
qualify Windows performance. The release mission now contains another
vehicle, so label its benchmark results separately.

### Outstanding checks and boundaries

- Check close interaction placement, cable visibility, rollover recovery,
  multi-vehicle pulls in mud and sustained session costs on Windows Vulkan.
- A fixed anchor uses the scenery hit. There is no tree-specific load rating,
  rope wrapping or pulley simulation. One outgoing line per vehicle.
- Recovery uses existing vehicle bodies. Aircraft flight and marine behaviour
  require their respective solvers. Character commands are shared, while AI
  route and recovery planning is separate.
- Workshop changes cover a declared passenger seat and cargo rack. General
  loadout editing is outside this implementation. Service stores are finite
  vehicle counters. They do not yet model commodity mass or feed personal
  magazines. Reconstruction retires the original detached body. Separate
  salvage credit and an independent market for recovered parts remain open.
