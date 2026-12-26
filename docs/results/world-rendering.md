# Terrain and vegetation review · 26 December 2026

Baseline 85e320b, with the measurement harness added before optimisation.
Bothnia 6, the same seed, forest density, sky, 10 km distance, three-pixel
terrain error and 1280 × 720 Vulkan offscreen target throughout. Bothnia and
inherited mods use the public [habitat settings](../PACKAGES.md#regional-vegetation-and-terrain).
The renderer owns caching and visibility. Package authors retain control of
species, scale, cover, material and relief inputs. There is no special case
for the island or official content.

## Work in approval order

| Stages | Work and decisions |
| --- | --- |
| 1–2 | Preserve the reference and repeat flight, standing, scope, prone, vehicle, traffic, verge, picture-in-picture and return poses. |
| 3–6 | Time tree and cover preparation separately. Add optional Vulkan timestamps and shader invocation queries for ground and plants in each view. Record instance bytes alongside landscape uploads. |
| 7–8 | Compare raw captures, including the three species comparison shots. Record baseline costs before changing the renderer. |
| 9–11 | Retain placements while camera, projection, light and package stay fixed. Track streamed 8 m cells, restore epoch, local soil revisions and recovery time independently. Skip remote changes. Local edits rebuild the nearby cover batches, leaving tree buffers intact. |
| 12–13 | Replace the 60-byte particle record with a 36-byte plant record. Preserve full precision for tilt, angle and scale. Reuse placement, shadow and depth-band storage. |
| 14–16 | Reuse Vulkan descriptor slots after the owning fence. Check image generations and sampler selection, update uniform contents independently and bind once per compatible batch. Test moving between poses and repeating each one. |
| 17–20 | Specialise regional ground and vegetation in Vulkan. Share road and habitat weights, omit texture samples with zero contribution and reuse the weights for the existing bounded parallax search. Retain its step count and gradients. |
| 21–24 | Skip dry seasonal relief lookups. Draw regional terrain in eight approximate front-to-back bands. Reject shadow pages by projected box extent while preserving silhouette geometry. Check lighting, material boundaries and contact deformation. |
| 25–26 | Bound stands using actual elevation and species scale, then test individual trees. Avoid the distance square root and random sample outside crown transition bands. |
| 27–28 | Reject transparent pixels before tangent construction and lighting. Keep implicit normal filtering. Moving the lookup behind discard with explicit gradients caused small differences. Padded alpha hulls at the 4 × 4 mip occupied about 97% of spruce and 100% of pine cards, so keep the rectangles. |
| 29–32 | Test shadow membership separately for each cascade. Retain off-camera casters, nearby clutter, stable seeded transitions and all simulation visibility and collision data. |
| 33–36 | Give the wide and magnified views separate placement ranges in shared buffers. Keep full lens magnification. Restrict the second draw to the padded lens rectangle and retain the circular mask. Share terrain residency and sunlight. |
| 37–40 | Check package inheritance, compare completed draws, review differences and document the results and limitations. |

## Reproduction

Use the existing Vulkan forest test with a packaged manifest and a writable
capture prefix. Supply `diagnostic` as the third argument for optional queries. Repeat without
it for elapsed times. Compare prefixes with
`python tests/compare_world.py OLD NEW`. The default requires exact matches.
For the transition from shared to independent optical detail, use
`--report-surround` to check the lens exactly and review the surroundings
separately. Do not use that exception for ordinary same-version comparisons.

Each pose waits for streaming, draws once for capture and then measures five
completed draws including the fence wait. The 45 draws exclude travel between
poses, capture, presentation, loading and game ticks. A diagnostic run also
checks a world revision with no local changes. The traffic pose adds 90 tyre
contacts and 15 foot contacts. Steady poses assert zero instance uploads.

Windows benchmark Frames.csv appends tree and cover CPU milliseconds and
plant upload bytes for the current submission. Match GPU columns to gpuFrame.
Ground includes fixed scenery. The second pair is the additional optical view.
Unavailable queried times use -1 and missing invocation counts use zero.
Use benchmark mode for these columns. GPU timestamp intervals may overlap
other pipeline work. Invocation counts include work that never reaches a
visible pixel.

## Work counts

| Metric | Reference | Candidate | Reduction |
| --- | ---: | ---: | ---: |
| Standing vegetation upload per unchanged draw | 1,399,440 B | 0 B | 100% |
| Standing vegetation data on first upload | 1,399,440 B | 839,664 B | 40% |
| Standing ground fragment invocations | 732,577 | 557,267 | 23.9% |
| Full-screen scope ground fragment invocations | 946,843 | 578,413 | 38.9% |
| Full-screen scope vegetation vertex invocations | 2,421,957 | 911,808 | 62.4% |
| Full-screen scope total triangles | 939,533 | 436,150 | 53.6% |
| Picture-in-picture vegetation vertex invocations | 4,843,914 | 1,229,433 | 74.6% |
| Picture-in-picture total triangles | 1,963,186 | 758,359 | 61.4% |

The seven other poses retained their original total triangles. The vehicle
view after traffic uploaded 19,296 bytes of cover with no tree rebuild.
The first PiP upload was 1,207,332 bytes. Both views share caster data.
All 45 stationary draws skipped vegetation uploads. The old standing pose
spent around 4 ms per draw preparing vegetation in the diagnostic run.
Cache hits bypass this section. The zero timer on a hit omits the cost of
checking the key.

Eleven of twelve captures matched byte for byte. All pixels inside the
288-pixel-radius lens matched. The PiP surround changed at 141,763 pixels
because the previous renderer applied 4× tree detail across the entire wide
view. The comparison showed the same forest layout, with changes to branch
detail. Confirm the transition in motion on hardware. No foliage density,
range, terrain accuracy or user quality setting was reduced.

## Package checks and limits

The probe accepts a Mods directory and mission ID after the diagnostic
argument. With assets/package.json and verification.explore inheriting the
same settings, all 12 captures matched the packaged mission exactly. The
regional test passed 34,816 edge pairs, four edited tiles, recovery and
streaming. A second temporary mod set clumps to 1.5 and clutter_m to 16
instead of 3.9 and 24. Standing ground-cover triangles changed from 2,845
to 478 with unchanged terrain submissions. No test override ships.

A camera or sun change can still rebuild all visible instance lists.
A changed local cell refreshes nearby cover groups as a unit. The renderer
does not maintain a separate GPU allocation for every cell. Avoid assuming
stationary savings during continuous motion. The chosen approach trades
that remaining CPU work for simple batched draws and bounded ownership.
There is no new simulation, asset format, save format or network state.
Rollback requires restoring the prior executable and matching shaders.

## Elapsed measurements

GCC C++20 at O1 with NDEBUG on Linux, Vulkan llvmpipe LLVM 19.1.7, four
raster workers with affinity to CPUs 0–5. Repeated in reverse order. Warm
filesystem, no major page faults in the first pair. RSS includes the
software driver. Results measure the test process and cannot establish
Windows FPS, GPU memory consumption or a 60 Hz qualification.

| Run | Median ms | p95 ms | Worst ms | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: |
| Reference first | 302.46 | 1,371.33 | 1,732.33 | 798.9 |
| Candidate second | 249.14 | 518.11 | 540.46 | 566.2 |
| Candidate with extra queries | 286.42 | 604.44 | 808.53 | 617.6 |
| Candidate first on repeat | 246.61 | 482.45 | 613.84 | 566.0 |
| Reference second on repeat | 321.87 | 1,527.54 | 1,626.16 | 779.8 |

Across 90 ordinary completed draws per version the median fell from 308.34
to 248.49 ms (19.4%) and p95 from 1,527.54 to 518.11 ms. The slowest
poses were dominated by PiP. Its median fell from 1,517.12 to 473.00 ms.
The full-screen scope fell from 467.59 to 352.10 ms and standing from
302.73 to 247.23 ms. The first prone comparison regressed from 297.82
to 391.79 ms. The repeat went from 356.93 to 222.53 ms with the same
pixels, submissions and zero repeated uploads on the candidate. Keep a
moving prone view in hardware checks. The additional query run measured
about 15% higher median than the first ordinary candidate run. Scheduling
noise prevents isolating the exact overhead. Compare like capture modes.

Vulkan and OpenGL regression suites passed, including optical rendering,
headlights, camera return and off-camera shadows. The live and cached
1080p menu passed and matched the previous terrain build. Game packaging
and benchmark result tests passed. Windows player syntax passed with a
cross compiler and temporary compatibility header. Native MSVC, GPU driver
costs, optical motion, long-session memory and multiplayer frame pacing
remain for the scheduled hardware run.
