# E03 and E04 · Material impacts and debris

27 December 2026 · [Authoring](../PACKAGES.md#impact-materials) · [Engine contract](../MASTER_DESIGN.md#86-environmental-effects)

## Decisions and stage record

1–4. Traced the contact stream through simulation, presentation, audio, replication, saves and both projections. Compared the existing CPU dirt loop against the analytic spark path. Four hits per tick generated about 519 KB of dirt instances per frame. Individual Jolt bodies would also add broad phase work. The existing burst record offered a smaller solution for predictable motion.

5–8. Defined 20 surface roles with per-session compiled responses. Kept the original hit and gameplay surface for scoring, damage and access checks. There is no additional ballistic solver.

9–12. Connected the stock catalogue, inherited definitions and package links. Validate ranges and references at mission load. The same compiled table serves vehicle parts, physical objects and terrain. A role is a fixed contact category. Modders can create variants and select the response for each category per mission.

13–16. Use the actual object box face, vehicle collision section, tyre or detached root. Capture local point and normal before applying damage. Tagged stand trunks and fallen timber use wood. Untagged ordinary solid faces default to concrete away from the ground. Decorative plants without collision remain decorative.

17–20. Request an optional layer report from the existing soil profile. Respect snow removal and banks, surface water, ice, wear and exposed subsoil. No extra weather simulation or wheel resampling. Ground without a soil map falls back to soil.

21–24. Read the exposed role once per hit. Expire bursts by mission age, discard stale arrivals, and clear retention at stream boundaries. A second projection reuses the same resolved data.

25–28. Replace CPU dirt integration with a 60-byte instance carrying the seed, birth tick, position, floor, normal, tint and quantised shape. A cloud and a chip pass share it. Vulkan only writes the changed range, which can include a compacted suffix. OpenGL streams the active array. The blast smoke integration remains separate.

29–32. Render a tangent-plane puncture with a chipped edge. Retention is bounded by age, spatial bucket and total capacity. Hash collisions can retire a mark early. Marks use the existing sprite upload. They do not cut geometry and can extend past a thin edge.

33–36. Resolve local marks in the current object, wheel, panel or detached component frame. Skip absent targets. The cell limit uses the original impact location. Rebuilding a panel during repair does not yet clear individual marks.

37–40. Reuse the reflected incident velocity, speed response, cooling curve and spark light. Allow a second damped rebound. Grazing hits retain more tangential motion. There is no new continuous scraping event or independent ricochet damage.

41–44. Render rotating depth-writing tetrahedra with per-face sunlight and a material stretch factor. One mesh draw and one translucent cloud draw per affected view, independent of burst count. Use shared shader code for Vulkan and OpenGL.

45–48. Approximate cosmetic motion from a floor sample and gravity, with up to two rebounds and wind drift for airborne dust. Chips can cross nearby walls, steep slopes and moving obstacles. No per-chip scene query, GPU readback or new shadow pass.

49–52. Actual detached sections continue using the existing authoritative Jolt bodies. Publish the final sleeping transform once and resume on wake. Cosmetic chips do not create physical obstacles or become salvage.

53–54. Map material to ringing or dull onset, gain and playback pitch in the existing spatial mixer. Delay uses distance before pitch scaling. These are variations on synthesised clips, not separate field recordings.

55–56. LAN 13 sends the role through the existing visible, expiring contact channel. Only provide local attachment coordinates after successful publication with an exterior grant. The guest receives no shot velocity, global hit sequence or shooter identity. Remote sprays can differ. The campaign contact window has an optional face extension. The rendered pools are transient and only still-recent contacts can reconstruct marks.

57–58. Check the actual Creator preset script and exported mission effects link, inherited snow override, twenty role responses, moving marks, local eviction, retention, weather precedence and staged package. The editor test previously selected the first unrelated script block.

59–60. Compare repeated frames and the same camera with different materials. Inspect a staged Meridia scene with synthetic simultaneous snow, mud and gravel events. This isolates presentation from shot placement. Compare CPU workload separately below.

## Qualification

Linux tests cover range and replay, damage and detached bodies, campaign restore, disclosure, guest combat, LAN recovery and reciprocal handover, package parity and Creator exports. The LAN loopback exercises actual connections but does not prove exact mark placement across packet loss. Inspect moving panels from a second client in the next Windows batch. The shared render tests use Mesa llvmpipe. Windows GPU time, physical upload traffic, native frame tails, long-session memory and listening quality remain open.

## CPU comparison

The [microbenchmark](../../tests/effects_cost.cpp) runs four 800 m/s contacts in one 8 m cell every 10 ms for 3,000 ticks. Compare the public package rows with the identical harness copied to d6957da, building each version against its own headers and catalogue. The effects build used the preceding V05 vehicle object before the concurrent reverse-selector integration. This isolated loop does not construct a vehicle, world, audio mixer or renderer. Linux x64 virtual AMD EPYC 9V74, GCC 14.2, C++20, -O1. Other software rendering and compile jobs shared the host, so tails are noisy.

| Run order | Material | Mean prepared bytes | Median µs | P95 µs | P99 µs |
| --- | --- | ---: | ---: | ---: | ---: |
| Before 1 | Soil | 518915 | 499.47 | 616.03 | 2361.55 |
| After 1 | Soil | 30146 | 2.44 | 2.63 | 5.69 |
| After 2 | Soil | 30146 | 1.59 | 2.53 | 5.67 |
| Before 2 | Soil | 518915 | 504.71 | 774.44 | 4605.36 |
| Before 1 | Steel | 28919 | 2.16 | 4.46 | 7.15 |
| After 1 | Steel | 37786 | 3.05 | 3.43 | 6.35 |
| After 2 | Steel | 37786 | 3.12 | 3.21 | 6.11 |
| Before 2 | Steel | 28919 | 2.10 | 2.20 | 5.33 |

Soil payload fell 94.2%. Steel gained 30.7% and about 1 µs median because its existing spark burst now has a second record for chips and dust. The single-cell test favours local eviction. The cheaper fixture steel response has no chips and is unsuitable as the shipped comparison. Retain the authored response pending hardware evidence. At full stock occupancy the three impact pools represent at most 122,880 bytes of prepared instances before other effects. This excludes vector capacity, logs, mark metadata, light data, GPU buffers and staging.

The timer covers Effects::update and counting prepared instances. This comparison measures equal arrivals with changed visuals. It does not measure bus traffic, overdraw, frame rate or profiling overhead. Check the extra two draws, fragment fill, moving receivers and separated spatial buckets in the next native Meridia batch. No increase to gameplay collision frequency is required for the cosmetic path.
