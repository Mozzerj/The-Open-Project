# M08 stage 17 · Vehicle damage

The shared assembly loader compiles named zones and connections for official
and installed content. The vehicle owns their condition and separated bodies.
The mission chooses the damage policy. See [package fields](../PACKAGES.md#vehicle-damage-and-separation)
and [the design](../MASTER_DESIGN.md#74-local-damage-separation-and-repair).

## Implementation and evidence

| Work | Behaviour exercised or implemented |
| --- | --- |
| 1–5 | Reuse assembly names, legacy box slots and the existing placement path. Reject unknown targets, excessive assigned mass and a chassis that could lose all its hull boxes. Exercise all three policies. |
| 6–10 | Test local volumes and armour, route projectile and collision loads, and continue exposed hits into the existing occupant injury path. Collision direction uses velocity change and a leading-face estimate. |
| 11–15 | Separate lost function from broken attachment. Propagate supply failure and apply condition to propulsion, steering, braking, cooling and stored resources. |
| 16–20 | Transfer surviving descendants once, subtract mass, preserve motion, rebuild the parent collider and instantiate Jolt bodies. Test a flap lost before its outer section and a complete attached branch. |
| 21–25 | Exclude departed wheels from contact, retain the existing belt path, distinguish a jammed door from a missing one, release a secured crate and exercise a rotor assembly without a flight solver. |
| 26–30 | Run local drain, overheating, fire transfer, suppression and one-shot ammunition effects. Exercise automatic suppression and verify a secondary event damages its parent only once. |
| 31–35 | Use the same vehicle for player and AI commands. Stock carrier and utility data supply strengths. Verify the authority script query, inherited content and exposed versus private state. |
| 36–40 | Round-trip a split vehicle, step restored suspension, decode a late-join packet, run campaign and disclosure regressions, and remove a wheel in the staged Meridia mission. |

## Checks on Linux

- The focused test is included in `python tests/build.py --m08`. Pass
  the staged package path and `bothnia.explore` to the damage executable for
  the release case. Forty simulation ticks after the hit the wheel remained
  detached and had no suspension contact. The remaining vehicle weighed
  13,421.4 kg. This checks impact handling directly, without firing a weapon.
- Components, package and mod validation, staged package tests, benchmark
  archive tests, range, campaign, session isolation, content parity and
  disclosure passed. The old campaign fixture could count millimetres of
  lateral drift as a route crossing on the baseline too. The test now follows
  the fixture road and requires crossing the longitudinal cell boundary.
- Software OpenGL passed the existing rendering checks. The dedicated loopback
  used the cached pinned GameNetworkingSockets build and system runtime libraries.
  It covers session behaviour including return and handover. The split state
  check uses the packet codec directly. A live split during reconnect is pending.

## Outstanding

Use matching LAN 10 builds and a fresh M08.2 campaign. Preserve older slots with
their original executable. There is no conversion of old vehicle records.

On the next scheduled Windows run, inspect Meridia wheel and panel separation
at rest and in motion, check the remaining vehicle steers, and compare a
rejoined observer with the host. Check close dents, optional broken meshes,
smoke and shadows in Vulkan. No target hardware performance claim is made.

Detached pieces currently travel with the parent's replication scope and save
their rigid state. Independent debris streaming, towing or recovering a piece,
repair actions and full solver cache restoration remain open. Released cargo
retains its own identity rather than staying fastened to a loose rack. Ammunition
heat uses a declared store. Inventory consumption, detailed cockpit warnings,
manual firefighting and aircraft flight effects still need their respective
systems. A rotor bench and a nested wing fixture establish assembly behaviour
only. Detailed art variants require authored meshes.
