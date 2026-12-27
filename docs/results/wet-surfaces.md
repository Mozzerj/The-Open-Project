# Frame pacing and wet terrain · 27 December 2026

The starting point is [the version 9 review](optics-and-forest.md).
Bothnia 10 uses the [public controls](../PACKAGES.md#surface-settings).
Keep older saved missions with their original packages and executables.
The authoring changes alter physical contact and the climate fingerprint.
There is no in-place save migration. Use a fresh mission.

## Implementation and checks in approval order

| Phase | Work and decisions |
| --- | --- |
| A · 1–10 | Fix the reference, repeat nine views, retain the raw frame history, rank independent spikes, preserve neighbouring rows, match delayed GPU samples by submission ID, report waits, report uploads, count pipeline builds and test the analyser. |
| B · 11–20 | Review fence ownership, isolate terrain buffers, recycle on retirement, match capacity, bound count and bytes, charge retained memory, count reuse, warm missing interactive pipelines, narrow mip transfer dependencies and preserve attachment barriers. |
| C · 21–30 | Prioritise the first 16 requests, reuse the existing outstanding limit, group siblings, cap new refinements, retain fallback coverage, honour terrain edits, retain separate lens selections, check stationary vegetation reuse, compare pixels and time the checkpoint. |
| D · 31–40 | Bind climate retention, world wetness, roughness, canopy strength, relief range, grain, stone and leaf controls. Validate values and document defaults. |
| E · 41–50 | Reuse regional liquid and ice, route drainage, sparse contact depth and authored grooves. Resolve the local film, update drag and grip, preserve snow cover, exercise freeze and thaw, check water balance and restore a checkpoint. |
| F · 51–60 | Extend route authoring, validate tread amplitude, keep legacy records, perturb the physical bed, reuse coarse samples, refine nearby grooves, snap focus to 4 m, stitch midpoint heights, retain disturbed 10 cm samples and check wheel contacts. |
| G · 61–70 | Reuse the photo atlas, allow packed snow, mud and gravel relief, validate dimensions, preserve wrapped slopes, retain angle-sensitive parallax, add local grain, use physical slope for pooling and separate the relief and wetness controls. |
| H · 71–80 | Derive wetness from the reservoir, isolate liquid and ice, vary roughness, flatten liquid normals, retain Fresnel sky and sun, cache four local horizons, interpolate eight directions, reuse across projections, exclude moving entities and defer screen-space tracing. |
| I · 81–90 | Reuse seeded habitat clusters, route wear, granite, roots and litter. Adjust leaf width, scale stones, break up their silhouette, clear deep lanes and inspect the result at multiple heights. |
| J · 91–100 | Rebuild the survey, exercise the editor, sweep cells, check contacts, verify weather, test two guests, check Windows syntax, compare official and mod renders, measure latency and record outstanding acceptance. |

## What changed

The game's diagnostic CSV already contains the complete measured frames.
The comparison now extracts the three worst separated misses over the
60 Hz budget with two frames on either side. GPU timings belong to the
submission ID, which can precede the reporting row. No extra synchronous
GPU readback or in-game history buffer is required. Use the normal
benchmark ZIP comparison. Diagnostic capture remains opt-in.

The Vulkan terrain pool retains at most 64 buffers per renderer and
one sixteenth of the configured terrain cache in bytes. It recycles only
after the owning fence. It is an exact-size reuse cache, without a new
allocator dependency. Cold allocations and larger meshes can still cost
time. The four promotions per update limit applies to newly refined
terrain families. A returning view with already resident finer data may
still publish more pages. Terrain upload bytes are measured separately.

Local puddle depth is a reconstruction from persisted weather, drainage
and depression depth. It cannot add water to the simulation or become a
second water budget. Liquid and ice use the same concentration factor.
The shader uses the existing compressed weather field and interpolated
depression depth. It approximates partial freezes and clips detailed
depth at 255 mm. Contact queries retain the full precision. Neither
turning away nor changing graphics settings changes the contact response.

The forest reflection approximates the height of the tree line in eight
directions. Cached samples on a 24 m grid blend at the viewer. Only static
trees within 40 m of each probe contribute. This does not reflect individual
branches, vehicles, buildings or characters. There is no extra scene pass.
Screen-space tracing stays deferred without a native GPU budget measurement.

## Verification

- The island sweep visited 262,144 cells, counted 11,570,270 trees and
  checked 34,816 edge pairs. The sampled bed discrepancy was zero.
  Four edited tiles required 1,232 bytes. Peak sweep memory was 78 MiB.
- The BTR completed 1,500 ticks and 12,000 wheel contacts. It switched
  from reverse to forward in 58 ticks. This is one route and loadout.
- The 144-cell weather test reported relative water balance error of
  0.000000790299. Drainage, freezing, thaw, checkpoints and LAN passed.
  Two guests moved and fired on loopback with and without simulated loss,
  delay and reordering. This does not qualify an internet session.
- Terrain compiler, package and benchmark analyser tests passed. Both
  Windows renderer targets passed cross-platform syntax checks before
  the final visual tuning. Native MSVC and driver testing is outstanding.
- To check mod equivalence, pass the staged assets directory and an empty
  Mods directory to [terrain_mod.py](../../tests/terrain_mod.py). Capture
  the published views with [forest.cpp](../../tests/forest.cpp), repeat
  with that Mods directory and verification.explore, then run
  [compare_world.py](../../tests/compare_world.py) with both prefixes.

## Timing method

The offscreen Vulkan comparison used Linux, EPYC 9V74, six logical CPUs,
llvmpipe LLVM 19.1.7 with four workers, GCC C++20 at O1 with assertions
disabled, 1280 × 720 and a 10 km view. Each view had a warm-up followed
by five completed draws. The table aggregates 45 draws per run.
PiP is the median of five draws of the optic fixture. The timings
include waiting for completion. They exclude game simulation, presentation
and most streaming preparation. They cannot predict Windows gameplay FPS.

| Run | Median ms | P95 ms | Worst ms | PiP median ms | Peak RSS MiB |
| --- | ---: | ---: | ---: | ---: | ---: |
| b8ecf4c, Bothnia 9 | 384.81 | 754.16 | 1221.49 | 683.21 | 523.8 |
| Initial streaming checkpoint, Bothnia 9 | 355.34 | 765.14 | 1299.50 | 765.14 | 590.8 |
| Bothnia 10 before limiting distant page rebuilds | 298.59 | 591.03 | 802.14 | 591.03 | 549.7 |
| Bothnia 10 final | 335.28 | 618.87 | 770.61 | 575.98 | 529.1 |

The first checkpoint preserved all 12 images but worsened the slowest
draw. Interactive pipeline warm-up is now excluded from offscreen runs.
The final run took 12.9% less median time and 17.9% less P95 time than
the original. PiP median fell 15.7%. Host variability is substantial.
The two Bothnia 10 runs produced identical pixels in every comparison
including the packed relief mod. The second was slower at the median.
The distant page guard avoids rebuilding unchanged road meshes as the
camera moves. These stationary timings cannot establish a gain from it.

The PiP view increased from 41,086,976 to 42,045,440 tracked page bytes
and from 16,406,624 to 18,153,616 upload bytes. The extra close geometry
has a cost. Monitor these counters alongside waits and pipeline creation.
Do not close the spike issue until repeated native captures identify
the causes of missed frames. Include a cold start, a warm repeat, moving
between road pages and repeated scope entry and exit at fixed settings.

## Visual review

![Winter reference, previous island, revised island and elevated road view](wet-surfaces.jpg)

Top left is the separate winter menu. Top right is the previous playable
road. Bottom left is the revised road from that same camera. Bottom right
shows it from higher up. A separate diagnostic confirmed liquid coverage
inside both grooves. The shaded grooves still look dark and continuous.
The menu has more broken banks and a stronger low sun reflection.
Keep that difference open for visual review in motion. Do not add a
permanent highlight or change the world sun direction to match one frame.
