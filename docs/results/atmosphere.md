# E05 and E06 · Smoke, dust and combustion

27 December 2026 · [Master §8.6](../MASTER_DESIGN.md#86-environmental-effects) · [Authoring](../PACKAGES.md#smoke-and-fire) · [Earlier rendering study](../architecture/VOLUMETRICS.md)

## Implementation and departures

1–8. Followed the contact stream from fixed mission time to disclosure, storage, presentation and both graphics backends. Reproduced the shared 48³ box losing both plumes with two emitters 200 m apart. A local grid per cloud would multiply the allocation and texture traffic. Reused the instance path instead.

9–16. Resolve inherited aerosol, combustion, flame, heat, propagation and sensor records at load time. The same compiler accepts Creator output, installed packages and stock content. NightSignals demonstrates timed release without changing the default map.

17–28. Each live cloud carries centre, three radii, medium, age and extinction. Wind, rise or settling, growth and decay run at 10 Hz. Dense vectors reuse capacity. Separation never changes resolution. At saturation the authority tries a local merge, then counts rejected births. Independent clouds approximate bulk motion. They do not simulate pressure, conserve mass during compression or reconstruct a room's flow.

29–38. Trace centre motion and six expanding sides against the live query scene. Test a closing barrier and its removal, overlapping clouds, long separations, clear rays and an eye inside. Axis probes can miss corner and diagonal leaks. Dynamic openings require actual changes to collision. Integrate parabolic density along the sight segment. Apply the response before accepting cached static visibility. Laser ranging and script queries use the same column integral. AI can use the query. The existing patrol system has no full autonomous combat perception loop to certify.

39–52. Render sorted projected bounds with a single closed-form segment integral per covered fragment. Clip to opaque depth. Reuse curl noise, approximate sun attenuation and apply local lighting. Turbulence may add opacity. Share instances with the optic. Vulkan updates changed ranges, GL streams compact instances. Far clouds shrink naturally. Sorted overlapping colours and one lighting sample are approximations. Dense overlapping volumes still incur overdraw.

The reduced-resolution path remains experimental. A separate GCC -O2 CPU probe integrated a 2 m radius cloud centred 4 m ahead with a diagonal foreground depth break at 960×540. Over 25 iterations full evaluation averaged 17.08 ms. Half dimensions with bilinear reconstruction and full evaluation at depth edges took 6.85 ms. Maximum absolute transmission error was 0.00121 in this one case. This omits lighting, noise, GPU bandwidth and sparse coverage. Keep full resolution until GPU timings and moving foreground, scope and opacity tests justify a second target.

53–64. The authority handles fuel use, suppression, cooling, exposure, weather, local spread and saved scars. Vehicle sections keep their own damage state, fuel and detachment. Burning parts emit soot and heat. Eligible environmental fires can ignite nearby susceptible sections. Spread uses material flags on physical objects and exposed ground samples. Wide spread is opt-in and remains bounded. Wind and slope bias the four sample directions. Scenery without a fuel-bearing surface or object has no independent burn state. Severe vehicle fires may propagate immediately. Proximity heat has no wall insulation model.

65–72. Three moving emissive volumes, bounded embers, grouped lights and a single strongest-source heat distortion use the existing particle and resolve passes. Local thaw writes the existing snow deficit channel. This models exposed ground without inventing water in the regional reservoir. Rain cools fires. Snow and standing water inhibit stock ground spread.

73–80. Protocol 14 sends selected volume bounds, quantised extinction, visible burning state and nearby scars. Existing delta recovery carries these records. No emitter identity, private fuel amount or individual ember trajectories are needed. The checkpoint has a bounded optional versioned tail. Older matching-content archives can end before the tail. Back up saves before upgrading. Package identity checks still apply.

## Evidence

Linux x86-64, AMD EPYC 9V74 virtualised, GCC 14.2 -O1. Integration parent 154e28f. Rebased onto 148c751 for final disclosure, atmospheric and Vulkan scene checks. The pre-change probe used the earlier E04 grid. Two soft smoke particles, unit radii and opacity, 500 builds per separation. The prior build had 51,104 / 29,248 / 4,440 / 0 occupied cells at 0 / 5 / 50 / 200 m respectively. The revised build retains two instances at every spacing. The full density upload was 1,769,472 bytes. Two complete records now total 120 bytes. This excludes the existing depth copy, geometry and other frame traffic.

Run the atmosphere acceptance executable from the repository root. Each of 300 samples times one transport step against empty flat geometry plus presentation preparation and instance sorting. State setup is outside the timer. Representative shared-host run in microseconds follows.

| Clouds | Full record bytes | Median | P95 | P99 |
|---:|---:|---:|---:|---:|
| 0 | 0 | 0.04 | 0.04 | 0.041 |
| 2 | 120 | 0.541 | 0.551 | 0.561 |
| 32 | 1,920 | 8.382 | 8.443 | 24.937 |
| 128 | 7,680 | 33.51 | 83.075 | 223.474 |
| 256 | 15,360 | 71.637 | 226.098 | 803.942 |

Shared-host tails varied substantially. This isolates the empty-world CPU path. Vehicle and obstacle tracing, disclosure per peer, scar traversal, scripting, GPU fill, transfer waits and long-session memory require separate representative measurements. No Windows frame-rate improvement is claimed.

Automated checks cover profile inheritance, Creator exports, package staging, transport, extinction, script commands, packet selection, archive fields, seasonal thaw, one-generation spread, exhausted fuel, suppression, retirement, range replay and campaign recovery. Mesa llvmpipe exercised both graphics backends. The offscreen Meridia check used a staged map with the optional NightSignals package, a stationary camera and controlled lighting.

At the next combined Windows run use identical builds on all peers. Check smoke from inside, through the optic, around an opening and across a moving foreground. Compare visible density and laser obstruction. Rejoin during a fire, verify the surviving smoke and compare the same view after campaign reload. Record GPU time, peak memory, transfer waits and frame tails with isolated and overlapping plumes. Dedicated late join with an active large fire, wide forest propagation and native hardware performance remain open.
