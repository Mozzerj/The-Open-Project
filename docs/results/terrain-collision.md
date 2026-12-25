# Terrain collision updates

The Windows capture had 2,250 active frames and 10,527 simulation ticks.
Collision averaged 5.72 ms per tick and 53,165 existing patches were
updated. The frame timer also covers streamed bodies. To isolate the
cost, Frames.csv now appends height_sampling_ms, height_upload_ms,
shape_notify_ms and height_samples. The first timer includes preparing
new patches. The second measures SetHeights alone. Shape creation,
streaming and bookkeeping remain in collision. All times accumulate
over the frame's ticks. Divide summed times by summed ticks.

## Ownership and precision

Soil still receives all wheel, foot and object contacts. Each changed
bed has a small extra bounds record, including any shared edges. Packing,
snow and churn alone still update traction, visual wear, saves and LAN
replication. The collision cache is derived locally and is never sent
or saved. The current collider represents mineral bed height. Loose snow
continues to affect surface response separately.

The existing fixed sector updater demonstrated subregion uploads. The
shared updater now uses the field's actual block size. The bundled Jolt
5.3.0 HeightFieldShape.h and SetHeights implementation explain why the
negative border gets recompressed. The first tight rectangle failed the
1 mm repeated-edit check at 1.086 mm. Adding one block of authoritative
samples around the changed rectangle reduced peak error to 0.253 mm
on that slope over 1,000 alternating edits. This is a fixture measurement,
not a universal precision bound. Only the active streamed patch caches
its 25 source elevations. New patches, missed depth edits and checkpoint
replacement use full samples. Jolt updates finish before the solver runs.

## Reproduction

Run tests/build.py for the standalone heightfield probe, gameplay and
package parity tests. Compile tests/ground.cpp and tests/weather.cpp
with the same libraries as tests/range.cpp. Run each with the public
export folder and bothnia.explore, then with an empty folder argument
from the staged game. The terrain export instructions are in
[Packages](../PACKAGES.md). The headless ground probe settles each vehicle
for 120 ticks, drives for 300 ticks and continues the mission vehicle
for 1,200 more ticks. All trials start with fresh soil.

## Linux results

Shared AMD EPYC 9V74 host, GCC 14.2 -O2, bundled Jolt 5.3.0,
100 Hz, four solver substeps, 10 cm spacing, no rendering. Compared
d2938e1 with timing probes against the same Bothnia export and inputs.
Each row is one run. Timings vary on this host. The number of sampled
heights includes new patches. Upload counts exclude initial creation.

| Trial | Old collision ms/tick | New collision ms/tick | Old samples | New samples |
| --- | ---: | ---: | ---: | ---: |
| Utility, firm, 300 ticks | 7.221 | 0.134 | 14,558,859 | 206,756 |
| Utility, peat, 300 ticks | 3.589 | 0.029 | 7,873,200 | 29,312 |
| Mission 8×8, 1,500 ticks | 7.389 | 0.383 | 65,938,050 | 2,128,907 |

The mission drive used 3,806 updates instead of 10,003. Height
preparation fell from 2.257 to 0.092 ms/tick, SetHeights from 4.999
to 0.189 and notification from 0.036 to 0.018. The remaining solver,
wheel and readback timer averaged 3.342 ms/tick. Review that cost and
GPU timings in the next hardware capture. These are CPU measurements
for equal tick counts. The vehicles took different paths.

Jolt uses different rounding at creation and update. The first
partial-update trial displaced the BTR 1.32 m after three seconds
versus 2.59 m originally. Establishing a full field on its first depth
edit brought that to 2.67 m with the same 52 mm maximum rut. A wider
border made the peat trial less representative (602 mm versus the
original 537 mm). The selected single-block border gave 531 mm.
After 15 seconds the BTR advanced 96.0 m along Z versus 103.1 m
originally. Final speed was 7.07 versus 10.80 m/s. A diagnostic build
using full uploads on every changed field advanced 103.2 m at a
collision cost of 2.49 ms/tick. Partial updates affect the resulting
trajectory. Keep builds matched for replay and multiplayer comparisons.
No traction, weather or powertrain settings were tuned.

The release asset layout and separate mod export produced identical
survey and manifest files, reported trajectories, sample counts and
upload counts. Both checked 4,198,401 survey nodes. An initial staging
attempt placed the survey outside assets/Packages and failed lookup.
Reproducing the portable manifest and directory layout resolved it.

For hardware validation run Build-Game.bat, start TheOpenProject.exe
and select Meridia / Free Roam. Record 10 seconds on foot, 10 seconds
with the vehicle running at rest, then drive the same track for at least
30 seconds. Quit normally and preserve Frames.csv, Performance.csv and
Traction.csv before launching again. Check backlog, frame percentiles,
wheel travel and speed alongside the new counters. The historical
diagnostic benchmark uses another scene.
