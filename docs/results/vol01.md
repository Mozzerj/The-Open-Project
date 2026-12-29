# VOL01 · Shared atmosphere · 29 December 2026

Implementation and Linux checks against 9950ce8. The Windows hardware
target is open. See [authoring and rollback](../PACKAGES.md#volumetric-weather)
and [performance goals](../MASTER_DESIGN.md#112-volumetrics-weathering-and-fairness).

## Work in order

1. Capture the old lake, smoke transport and perception. Publish late
   particle writes before drawing in Vulkan. Restrict depth copies to the
   padded optic rectangle when safe. Keep full copies for full-screen heat.
2. Resolve a validated volume_profile through the environment provider.
   The public Creator exports a linked preview. No field is built during
   discovery. Legacy missions retain their existing sky. Winter Skarv
   opts in by inheritance. The public compiler reused the G11 terrain
   cache and emitted byte-identical map data.
3. Sample clear air, mist, cloud and local parcels in optical depth. For
   each sensor, transmission is exp(−response × total depth). AI, gestures,
   the rangefinder, scripts and network disclosure use the observer's
   weather and mission time. Collision remains a separate prerequisite.
   Voice and radio remain available through fog.
4. Use the existing wind and obstacle transport and analytic local plume
   chords. Reject off-screen cells before sorting and uploading. Share the
   survivors between lenses. Estimate foreground air at each plume centre
   and tint its light without changing parcel extinction. Empty local
   effects skip their draw. Heat and soft sprites still request depth.
5. Integrate exponential haze and valley mist analytically, splitting
   crossings of the mist plane. A 12-slice view grid covers the nearest
   96 m for local lights and low-angle shadowing.
6. Bake one seamless 128 × 128 × 32 RGBA8 field per active cloud profile
   on session resolution. Upload once and move sample coordinates.
   Clip against the altitude interval, range and terrain. Skarv uses
   620–1,130 m, a 4.5 km repeat, 5 km integration range and at most 24
   samples per primary ray. Stop rendering below 0.002 transmission.
7. Cache per-height light transmission and the vertical shadow column.
   Project the column along the sun or moon. Fine turbulence changes
   radiance only. A diffuse fill approximates multiple scattering.
   Existing lamps, flashes and flare lighting illuminate nearby fog.
8. Reconstruct half-resolution weather at full resolution, rejecting
   conflicting depths. Evaluate an original ray if no tap matches. Only
   stationary sky samples can alternate use of history. Reject camera
   changes, optics, dynamic lighting, large time or wind changes and
   previously opaque pixels. No automatic quality adjustment. Vulkan
   specialises weather draws separately. The optic reuses the same targets.

## Validation

- Strict C++20 builds, the volumetrics and atmosphere suites, perception,
  decisions, campaign, disclosure, Creator preset and World editor tests
  passed. Checks include a temporary mod matching the core field byte for
  byte, rejected bad settings, disabled weather, a 4,096-step reference
  column, sensors, inside views, plume depth, drift and history reset.
  Encoded guest disclosure and revocation were checked. Live network
  transport was unavailable. No new save or packet fields.
- Four Vulkan 1.3 shader modules passed SPIR-V validation. 56 C++ offsets
  matched. SwiftShader and llvmpipe rendered repeated fixed poses. At
  384 × 216, mean absolute RGB differences between backends were
  0.76, 0.79, 0.63 and 0.77 levels out of 255 across lake, PiP, 824 m and
  1,221.8 m. Each backend repeated its own poses exactly. An odd-sized
  Vulkan view also repeated exactly. The disabled Vulkan lake matched
  9950ce8. The four earlier 1080p GL views matched with the link absent.
- Bounded and full-depth GL copies matched at 641 × 361, 361 × 641 and
  1920 × 1080 with particles, smoke, heat and a moving lens.
  The Vulkan lake used 149 draws and 104,251 triangles versus 146 and
  104,248 on the first 384 × 216 frame. The 1080p GL lake used 577
  draws and 369,913 triangles versus 574 and 369,910. These counts do
  not measure the cost of fragment shading.

Vulkan reconstruction compared with directly evaluating the same 24-step
weather at each output pixel, 384 × 216. Absolute RGB error per channel
in levels out of 255. The lens row measures only the lens interior.

| View | Mean | P99 | Maximum |
|---|---:|---:|---:|
| Lake | 0.268 | 3 | 31 |
| PiP frame | 0.175 | 2 | 16 |
| Lens | 0.026 | 1 | 4 |
| 824 m | 0.238 | 3 | 33 |
| 1,221.8 m | 0.274 | 4 | 68 |

Seven pixels in the last view exceeded 32 in any channel, concentrated
where the cloud crossed a ridge. Shallow angles can show bands. Check
edges in motion and against helicopter rotors on hardware. This comparison
isolates reconstruction error. It cannot validate the cloud lighting model.

## Costs measured on Linux

Shared EPYC 9V74 VM, GCC 14.2, CPU tests at -O2. Three runs. Mission
resolution with cloud bake took 49.8–88.6 ms. 100,000 sight queries took
2.64–3.43 ms below cloud and 66.3–79.6 ms in dense cloud. For 256 local
plumes the existing isolated transport, preparation and sort test had
64.4–65.1 µs medians versus 63.6–64.9 µs before. P99 varied from 293 to
1,105 µs. This test excludes final view culling and GPU work.

Perception cost in microseconds per tick. Each entry gives median p50 /
p95 / p99 across three alternating runs of 200 measured ticks. Subjects
at 40 m, identical 154 / 474 / 3,034 rays per tick respectively, detection
at tick 16. The stress case lowers the cloud band to 0–80 m.

| Test | 100 characters | 200 characters | 1,000 characters |
|---|---:|---:|---:|
| Baseline | 30 / 60 / 155 | 119 / 254 / 820 | 3,300 / 5,351 / 6,996 |
| Profile absent | 28 / 54 / 377 | 115 / 251 / 749 | 3,539 / 6,398 / 8,973 |
| Below cloud | 36 / 135 / 532 | 137 / 428 / 959 | 3,476 / 5,423 / 6,952 |
| In cloud | 75 / 200 / 706 | 312 / 885 / 2,159 | 5,957 / 8,772 / 18,030 |

The median increment with 100 observers below cloud is about 6 µs.
Extreme all-in-cloud loads exceed the ordinary CPU budget. Tail latencies
are noisy even with weather disabled. This is an isolated perception test.

For a fixed 960 × 540 lake camera on four llvmpipe workers, three runs
of ten draws with readback after two warm-ups gave the following numbers.
The probe uses the weather shader before the final foreground plume tint.
No local plumes were present. Times are software rendering and synchronous
test readback on the VM. They cannot establish real GPU cost.

| Lake case | Median of run medians | Slowest draw | Peak process RSS |
|---|---:|---:|---:|
| 9950ce8 | 156.7 ms | 265.2 ms | 341 MiB |
| Profile absent | 174.1 ms | 283.1 ms | 344 MiB |
| Skarv winter | 181.4 ms | 230.0 ms | 392 MiB |

The absent case was 11% slower at the median with identical pixels and
draw counts. A separate GL build omitting the unused weather shader body
gave 187.7 ms across three runs and did not justify another variant.
Keep this regression open for a controlled hardware comparison. A
six-view 1080p software capture peaked at 645 MiB versus 605 MiB with
the link absent. Those totals include render targets backed by host RAM.

At 1080p, two 960 × 540 RGBA16F buffers plus 80 × 45 × 12 RGBA16F light
cells require 8.24 MiB per active renderer with history. The 2 MiB field
is shared across Vulkan frames. For three such renderers the raw GPU image
payload is 26.72 MiB, excluding driver allocations, uniforms and staging.
The main half pass has at most 12,441,600 primary cloud samples before
clipping and early exits. Detail taps, edge retries and the lens are extra.

## Qualification still open

Use the next batched Windows benchmark and a matching Skarv diagnostic
flight with the standard 1080p preset and an active scope. Compare against
the same mission without its volumetrics link. Meridia alone does not opt
in. Compare the whole frame as well as depth_copy_gpu_ms, weather_gpu_ms,
smoke_gpu_ms and their lens_ counterparts in Frames.csv. The six timers
exclude opaque shadow sampling. Zero means skipped and −1 means unavailable
or missing view. Read them after existing frame completion. No recording
for ordinary play. Timing and benchmark parser checks passed.

Measure steady and moving views, dense smoke, low sun, moonlight, nearby
lights, hardware memory high water, diagnostic overhead and sustained host
plus client load. The 2 ms GPU, 0.25 ms CPU overhead, 48 MiB incremental
working memory and 60 FPS on the GTX 1660 / Ryzen 7 2700X / 8 GB target
remain unverified. Live GameNetworkingSockets loopback needs its missing
build dependencies. Plume disclosure still uses the centre, so a client
can miss a visible fringe when the centre is hidden. This first weather
layer translates with wind and uses approximate shadows. Terrain material
detail, multiple cloud decks and evolving cloud shapes remain separate.
