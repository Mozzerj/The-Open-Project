# M08 · Hybrid vehicle experiment

Historical benchmark. Use revision `1559307` to reproduce the retired cylinder and hybrid tools. See the [raycast comparison](vehicle-rays.md) for the current model.

26 December 2026 · [Approved test plan](../architecture/M08_HYBRID_REVIEW.md) against `715d1ca`. The production build keeps Jolt vehicle constraints and full cylinder contacts. The owner reviews measured behaviour and costs before promotion. Keep M08 stage 17 on hold.

## Experiments in order

1. **Cost floor.** A temporary 150-chassis control retained the world and hulls with gravity disabled and 3 m/s prescribed forward motion. With suspension listeners and constraints removed, median tick time was 0.522 ms. This measures a diagnostic floor under different work. In a separate timed reference run, 150 driving vehicles spent 4.15 ms per tick in wheel casts and 5.35 ms elsewhere in the physics update. Instrumenting Jolt across the full 150 sweep and three short fixtures recorded 2.34 s in velocity solving including 1.50 s in the tyre controller, 0.50 s in constraint setup, 0.13 s in warm starting and 0.14 s in position solving. The remaining velocity time includes suspension, pitch and loop overhead. Nested timers affect absolute cost. The experiments used local copies of Jolt and the adapter. No vendor edits ship.
2. **Support.** Unconditional Jolt rays and half-width sphere casts both changed the rough and mud signatures. The [contact experiment](https://github.com/Mozzerj/The-Open-Project/blob/1559307/src/range/wheel_plane.hpp) inspects cooked static triangles around the complete swept wheel group. It rejects dense regions, exposed edges, non-planar triangles and steep faces. A short confirmation ray supplies the actual supporting subshape at the calculated tyre contact. Geometry selection uses world coordinates and current body identity. Fixed cell rounding makes an empty cache after restore select the same bounds.
3. **Fallback.** Multiple bodies, dynamic platforms, uncertain geometry, deep compression, field edits and edges keep Jolt support and reaction handling. A static mesh alone cannot qualify without the local geometry check. Mutable heightfields including Meridia's regional soil always use full sweeps. The moving box fixture used 4,788 planar calculations in 6,720 casts. Rough and mud both used zero. The full hybrid ended at z = −1.102 m against −0.778 m in the box fixture. Investigate the 0.324 m difference before promotion. The contact-only version ended at −0.782 m.
4. **Forces.** The first single-pass experiment increased damaged 4×4 stopping distance from 2.537 to 3.356 m. Reject that behaviour. The [revised implementation](../../src/range/vehicle.cpp) uses the standard constraint pass for braking, parking, speeds up to 1 m/s, partial support, travel stops and complex contacts. On fully supported, moving vehicles it applies one spring, damper, anti-roll and combined tyre impulse per wheel per substep. Wheel reaction torque affects spin. Jolt still manages the drivetrain, chassis, inertia, body impacts and rollover. Only stationary surfaces qualify for the simplified reaction. No new threads, renderer dependency or adaptive tick rates.
5. **Shared data and continuity.** All existing wheeled rigs use the same definitions, controls, gear ratios, friction, damage and soil path. No class, author, controller or player special cases. The prototype keeps the current maximum of eight wheel slots. Tracked and articulated rigs still need their planned M08 fixtures. Existing saves and LAN fingerprints remain unchanged for stock. Active experimental suspension archives carry a model prefix and preserve per-wheel load for the next tick. LAN admission includes the adapter identity. Use isolated profiles, matching builds and fresh slots. Never migrate production saves in place.
6. **Verification.** Run [measure_hybrid.py](https://github.com/Mozzerj/The-Open-Project/blob/1559307/tests/measure_hybrid.py) after the normal Jolt build. It builds separate stock, contact-only and force prototypes in `build/hybrid`, runs handling and moving restore checks, then measures the fleet in forward and reverse order. Each model must repeat its own suspension and terrain signatures. Cross-model archives intentionally differ. Use `python tests/measure_hybrid.py > build/hybrid-results.csv` from the repository root with a native toolchain. No change to the Windows launcher.

## Handling

[Handling checks](../../tests/acceptance/handling.cpp) use identical controls. Acceleration measures ticks to 6 m/s, braking measures metres to 0.1 m/s and turning radius uses distance divided by accumulated yaw at approximately 4 m/s. The loaded case adds 500 kg using the mass and centre of gravity update. The damaged case disables one wheel's condition. Values are stock → hybrid.

| Vehicle | Condition | Acceleration ticks | Braking m | Radius m |
|---|---|---:|---:|---:|
| 4×4 | Standard | 156 → 161 | 1.871 → 1.877 | 9.522 → 9.392 |
| 4×4 | Loaded | 192 → 199 | 1.921 → 1.940 | 9.417 → 9.262 |
| 4×4 | Damaged | 166 → 171 | 2.537 → 2.562 | 10.118 → 10.250 |
| 8×8 | Standard | 282 → 282 | 2.104 → 2.113 | 14.180 → 14.289 |
| 8×8 | Loaded | 292 → 292 | 2.125 → 2.130 | 14.266 → 14.402 |
| 8×8 | Damaged | 283 → 283 | 2.308 → 2.317 | 15.127 → 15.400 |

All 18 differences stayed within 5%. Each adapter passed the parked 4% grade, unsupported road edge and moving save replay tests. The hybrid passed the model-mismatch check. Ordinary, mixed, low-range and island routes reproduced the earlier mobility summaries at 5,822, 5,825, 5,761 and 10,692 ticks, without bogging. This does not establish identical trajectories for all routes.

## Performance and release decision

[Raw Linux fleet measurements](m08-hybrid.csv) use microseconds. Shared EPYC host, GCC 14.2, Jolt 5.3 and harness at -O1, adapter at -O2, no detailed timing probes. Early runs alternated stock, hybrid, hybrid, stock on logical CPU 2 during concurrent builds. The repeat used CPU 5 with stock, contacts, hybrid and then reverse order. Four stock and four hybrid sweeps, two contact-only. All 38 workload signatures repeated within each model. Stock matched the earlier reference. Model-specific save data is included in signatures.

Median of run statistics in milliseconds per full fleet tick with every vehicle driving on flat ground. Each interval includes 200 ticks. Percentages describe time saved against stock. These are synthetic active fleets, including the stress case above the public placement limit.

| Vehicles | Stock p50 | Contact only p50 | Hybrid p50 | Saved | Hybrid p95 | Hybrid p99 |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 0.060 | 0.037 | 0.027 | 55% | 0.032 | 0.070 |
| 5 | 0.279 | 0.137 | 0.091 | 67% | 0.159 | 0.388 |
| 20 | 1.080 | 0.538 | 0.356 | 67% | 0.583 | 0.679 |
| 50 | 2.669 | 1.373 | 0.913 | 66% | 1.500 | 1.659 |
| 150 | 8.448 | 4.724 | 3.035 | 64% | 6.638 | 19.549 |

At 150 driving, stock p99 was 43.919 ms. The longest driving miss streak fell from 32 to five. Mean thread CPU per driving tick fell from 9.518 to 3.917 ms. Resting p50 improved from 1.815 to 1.742 ms but resting p99 worsened from 3.009 to 4.535 ms. One early hybrid rest interval reached 173 ms p99. During restart, one hybrid run missed 17 consecutive ticks. Early whole-process peak RSS was 8,064 KiB in both variants. A separate instrumented run recorded 600 shared searches and 2,400 planar wheel evaluations per active stress tick. No claims about frame rate, long-term memory or host plus client cost.

Keep the prototype isolated. The 1.5 ms aspiration, sustained 10 ms deadline and full validation matrix remain open. Investigate the obstacle difference and repeat the parked and restart spikes on reserved hardware. Verify mixed traffic, moving supports, split grip, rollovers, streamed surfaces, deep bogs, mixed-model admission and long-lived campaigns before proposing a default switch. No Windows qualification yet. Keep the planned owner benchmark pair after M08. Roll back by using the stock adapter and matching peers with untouched stock saves.

The experimental force build passed Linux range, components (including three and six wheels), parked soil edit, campaign recovery and moving restore, and package parity checks. The inherited Koivu mission matched the stock mission's vehicle trajectory. Its cold variant changed fuel and temperature. Both normal and impaired GameNetworkingSockets runs passed with matching experimental peers, including reconnect, modded handover, baseline recovery and dedicated restart. Regression and network executables used -O0 with the optimised adapter. The final harness rerun after ownership and readability cleanup repeated handling and fleet signatures.
