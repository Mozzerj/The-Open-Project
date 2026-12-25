# Meridia streaming and rendering

25 December 2026. The reference revision is `9b9e76a`. Read the
[public authoring example](../PACKAGES.md#streaming-worlds) and
[original survey](meridia.md) together. The earlier 510 m boundary
describes the previous build.

## What changes in play

The shared world now provides ground beyond the forestry sector. The
pinned kilometre retains the detailed road, Jolt mesh, vegetation and
soil. The rest of the square supplies base relief, including seabed.
The survey names mark planned places. They do not create buildings,
water simulation, roads with artwork or forest populations across Meridia.

Settings → Landscape chooses Map default, 5, 10, 15 or 25 km, or
Unlimited. The shipped world requests 10 km. Unlimited removes distance
rejection inside the finite map. Frustum, detail budget and atmospheric
attenuation still apply. A coarse patch crossing a distance threshold
can extend beyond it. The setting does not increase weapon or AI ranges.

## Review of the approved sequence

| Stages | Implemented | Still to prove or finish |
| --- | --- | --- |
| 1–3 | Existing BTR control, route samples, elevation checks, terrain counts, pending requests and upload telemetry | Native frame percentiles on minimum hardware, a piloted flight workload |
| 4–6 | Signed 64-bit cell splitting, local offsets, relative patch selection, camera-relative projection, infinite far plane and Vulkan D32 reversed depth | Durable actor and network positions still use session-local floats. Test precision at the largest accepted extent. OpenGL uses forward depth. |
| 7–13 | Public World 2 surveys, adjustable extents, relief, islets, optional forestry, editable height grid, shared sampling, measured midpoint error and versioned coarse cache | Generated biome bands and forestry algorithms still contain constants. The fixed detail sector cannot yet be placed multiple times. |
| 14–17 | Two asynchronous workers, bounded visual refinement, camera look-ahead, separate gameplay queries and Jolt collision per vehicle | Collision patches are constructed synchronously on demand. Profile transition spikes before moving this work off the solver thread. |
| 18–20 | Visual eviction cannot remove the pinned soil. Shared boundary samples, skirts, tests for disjoint vehicles and ray hits outside the original area | Arbitrary editable cells and destruction need durable revision storage and eviction tests. |
| 21–24 | Hierarchical terrain, pixel error estimate, retain parent until children are ready, hysteresis, per-frame incremental uploads | Skirts mask cracks. No geometric morph yet. A turn can request many already cached patches for upload. Verification of hitch limits is outstanding. |
| 25–29 | Spatial stand index, optical zoom detail, grouped distant crowns, static box batching, two shadow ranges with a moving depth origin | Author populated towns. Validate merged settlement geometry, destruction invalidation, tree transitions and low sun shadows in motion. |
| 30–32 | Map visibility, wide and magnified views sharing refinement, player range settings and package budgets | Independent cameras at separate positions and automatic GPU budget adaptation remain open. |
| 33–35 | Physical trunks and collision stay authoritative, soil replay and official/mod comparisons | Gameplay concealment equivalence through distant foliage and broad destruction persistence have not been demonstrated. |
| 36–38 | All cell centres sampled, one north–south camera traverse per range, live character and vehicle crossings, distance sweep | Full end-to-end road travel, tuned worst-case frame times, native GPU and player review remain open. |

## Reproducible checks

From the repository root on Linux with the project's dependencies installed
run `python tests/build.py --island --render --vulkan`. The graphics tests
use the static sector and repeated lens and camera captures. Combining
`--island` and `--vulkan` runs the 1080p sweep. The normal island run
works without a GPU.

* The reference BTR reached Z 456.053 after 10,691 drive ticks. The candidate
  reached the same Z after 10,692 ticks. Neither bogged. This is a mobility
  check, not a speedup measurement or a claim of bit-identical vehicle replay
  across builds.
* The 256-cell survey compared 32,766 edge samples. The centre test checks
  16,384 cells. The traversal requests coverage at 128 positions per range,
  850 m above the current terrain. A separate walk crosses X 512 and the
  headless two-vehicle test crosses a 64 m Jolt boundary with the second
  vehicle 4,096 m away.
* The first camera-return comparison mixed cold and refined frames. Capture
  after refinement and require a subsequent identical image with zero new
  landscape uploads. Test cold coverage separately. The traversal test uses
  half-open bounds, including the pinned sector's minimum edge at Z −512.
* The stock and mod drive comparisons both produced 1,631,646 original
  mesh vertices, 2,968.26 rpm, 73.9886 litres and 17.1177 °C. These counts
  exclude dynamically requested patches. The authoring regression also
  loads a standalone grid through a renamed base package.
* The Windows diagnostic command is `.\Windows-Test.bat benchmark`.
  Compare the timestamped ZIP with the same build, scene, camera and
  graphics settings. In Frames.csv the landscape counters measure the
  current renderer's requested mesh buffers, excluding pinned geometry,
  textures and other frames in flight.

## Terrain demand

One view from the focus at 850 m, looking south and down with a 16:9
projection and 1,080 vertical pixels. These are outer terrain triangles
including skirts, before individual triangles are clipped. CPU selection
can differ slightly near the cache ceiling as workers finish.

| Request | Selected patches | Triangles | Vulkan buffer capacity |
| --- | ---: | ---: | ---: |
| 5 km | 44 | 28,160 | 4.30 MiB |
| 10 km | 52 | 33,280 | 5.08 MiB |
| 15 km | 62 | 39,680 | 6.05 MiB |
| 25 km | 786 | 503,040 | 76.76 MiB |
| Unlimited | 876 | 560,640 | 85.55 MiB |

The largest jump in this particular view occurs beyond 15 km. Profile
those distant refinements and the cost of rotating back towards evicted
GPU pages before increasing the default. A software rasterizer cannot
certify the GTX 1660 target.


The Linux Vulkan 1.3 run used llvmpipe. At each range the second 1080p
capture matched the first and uploaded zero additional landscape bytes.
The isolated pass renders the static scene without actors or vehicle
simulation. It measures the new buffers for one frame in flight. A
Windows player may have two sets. No native FPS result is available yet.
