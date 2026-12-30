# Meridia · ground materials · stages 21–30

Engine developers and map authors use this record to reproduce the
[Phase B survey](meridia-phase-b.md) with [public soil columns](../PACKAGES.md#layered-ground).
The owner approved the heightmap. Road lines remain sketches until stage 41.

## 21–22 · Shared surfaces

Previously the island mesh used cover IDs, while contacts outside the
detailed strip fell back to concrete. Both now sample an optional World 2
material grid. The immutable plan owns its cells. Soil owns mutable contact
history. Authoring selects existing surface presets by name. No new engine
branch names this map. Old surveys remain available for comparison.

We compared per-location parameter sampling in [Chrono SCM](https://api.projectchrono.org/10.0.0/classchrono_1_1vehicle_1_1_s_c_m_terrain.html)
with assigning one friction value to each entire rigid terrain body. One
streamed body spans many soil types and may contain buildings. Keep Jolt
and evaluate surface properties at each terrain contact. No new library.
The model below is an approximation without measured soil calibration.

## 23–28 · Layered contact

The [authoring rules](../../assets/maps/bothnia/ground.json) start with a default
column and apply overrides in order. Grade is rise over run. Height and rise
above the nearest water sample are in metres. The last match wins. Grass,
thin dirt, outcrop, shore sand, wet margin, mud, deep soft ground, snow and
submerged gravel demonstrate nine columns. The snow is a static test cover.

Each point has cover and underlying material down to solid rock. Thickness
limits how much of each preset can compress. Additional moisture increases
drag and reduces strength and grip. Pressure weights underlying compliance
using a trial 1 mm reach per kPa, capped at subsoil thickness. A compressed
cover can expose the lower layer to friction. Packing strengthens soil.
Sliding disturbs it. These reuse the pressure and slip rules in Soil for
feet, rigid objects and wheel contacts.

Here the grid costs 4,198,401 bytes plus its palette. Outside the existing
32 × 960 m fine strip, one contact history sample covers 2 m per side.
The first change in a 160 m tile allocates 6,400 nodes (75 KiB of payload).
No history allocation occurs during reads. Existing sparse save records
and LAN patches carry modified values. Survey saves include the map revision.
There is no campaign autosave, tile eviction or claim of a bounded working
set for long campaigns. Large-scale persistence is still stage 57.

## 29–30 · Presentation and checks

Both renderers use the same cover atlas and moisture brightness from mesh
construction. Coarse mesh faces sample at their centres. The original Koivu
strip keeps its 10 cm contacts and visible geometry edits. Elsewhere stored
compression changes handling only. Visible and collision ruts across the
island are later deformation work. Offshore sea level is drawn. Inland
water heights from Phase B guide classification only. This review does
not build lake surfaces, roads, airfields or the island-wide forest.

Run the following at the repository root. The first command can be skipped
when out/bothnia already contains the Phase B bake.

```sh
python tools/terrain/author.py assets/maps/bothnia out/bothnia
python tools/terrain/materials.py assets/maps/bothnia out/bothnia out/Mods/Bothnia
```

The [manifest](../../assets/maps/bothnia/package.json) derives its world and
mission from core. Copy the resulting Bothnia folder to the player's Mods
folder and select With mods, then Meridia / Ground review. The active
profile stays separate from the V1 comparison. No runtime authoring tools.

After a Linux build with tests/build.py, run the full survey probe.

```sh
g++ -std=c++20 -O2 -pthread tests/ground.cpp build/mission_script.o build/quickjs-ng-0.19.0/libqjs.a build/vehicle.o build/jolt-5.3.0/libJolt.a -o build/ground
build/ground out/Mods bothnia.explore
```

* Verified all 4,198,281 survey nodes outside the strip against contact
  classification, rock depth, moisture bounds and visual finish. The other
  120 nodes overlap the finer classifier. Read-only sweep allocated no tiles.
* Verified a streamed mesh, remote footsteps and an unparked Jolt chassis
  away from the starting sector, LAN baseline encode/decode, save round trip
  and rejection after a survey revision change.
* Linux range, landscape, package, participant and matching stock/mod drive
  checks passed. The Windows Vulkan client cross-compiled. Native Windows
  play, graphics quality and full live network sessions remain unverified.
