# Meridia · first island

Map datum is mean sea level. X runs east, negative Z north. The 32,768 m
square contains 128 × 128 cells. Aim for 540 km² of land. The names and
locations are provisional. The layout is a planning layer, with playable
detail first at Koivu, 10,240 m north of centre.

| Latitude band (local Z) | West | Interior | East |
| --- | --- | --- | --- |
| −16 to −8 km | Skar inlets | Koivu spruce and frozen lake district | Narva taiga |
| −8 to −3 km | Glen heath | Cairn pass | Bay and the eastern slopes |
| −3 to +3 km | Harrow fields and estuary | Alpine divide | Vale plains and Vela coast |
| +3 to +8 km | Arbor rainforest | River valley and savannah | Salt basin |
| +8 to +16 km | Ayuna delta | Luma lagoon | Wadi dunes |

The coastal circuit connects the three cities. Two inland crossings serve
the central airfield and the southern valley. Road chains reference named
junctions. Rivers use successive east/south pairs from mountain to sea.
Lakes specify centre and radii. Focus sets the local origin on a cell corner.
Use one coordinate frame for every occupant and vehicle in the sector.

![Topographic survey](meridia.svg)

## Original sector test

This section records the original test. The [streaming update](streaming.md)
removed the 510 m travel limit. See the [current roadmap](../MERIDIA.md).

Launch with `./Windows-Test.bat island` in PowerShell. The 1,024 m square
has a 510 m movement limit on either side of the local origin. This is a
bounded test sector. The outline, 13 land regions, sea floor, lakes, river
lines, three cities, twelve towns, four ports and three airfields belong
to the island survey. The other settlements and routes are planning data.
The survey measured 539.97 km² of positive elevation at 16 m spacing before
subtracting inland water. Regenerate the 128 m planning view from the root:

```sh
g++ -std=c++20 -O2 tools/survey.cpp -o build/survey
build/survey > docs/results/meridia.svg
```

## Construction and checks

| Stages | Current implementation | Remaining work |
| --- | --- | --- |
| 1–3 | Versioned text plan, labelled contour survey and named route graph | Editable settlement footprints and secondary roads |
| 4–6 | Signed cell decomposition, metre offsets and asynchronous height jobs with explicit retained reads | Move the live physics and graphics window across the island. The current scene pins 16 cells before play. |
| 7–9 | Vulkan 64 m batches, 2 m and 4 m terrain, shared 2 m edges and static collision. Sparse soil edits use the existing snapshot format. | Stream revisions for unloaded cells. The 32 × 960 m corridor takes deformation. The surrounding hills remain fixed. |
| 10–15 | Island, islets, sea floor, relief, biome classification and sampled line profiles | Grade crossings and connect the streams to the regional watershed. The stream has a physical bed and visual surface. |
| 16–20 | Instanced winter stands, trunk collision, authored site locations, on-foot and BTR exercise, survey traversal | Build usable towns, other regional vegetation and live multi-actor residency tests. |
| 21–24 | Slope grooves, rainfall transport and deposition on a joined grid, 1 m track shaping and 10 cm active soil | Rain runs at preparation time. No weather-driven erosion in play. |
| 25–28 | Wrapped normal gradients and height estimates from CC0 colour, bounded parallax, material blending, unchanged physical rut samples | Replace estimated relief with measured height textures when available. |
| 29–30 | Automated camera return, terrain joins and soil tests, inspected shore, spawn and prone views | Measure cost on native Windows and review motion at grazing angles. |

The survey embeds the local height lattice at the elevation of the focus
marker and blends it to the island over a 256 m apron. Gameplay uses metres
relative to the road. The two elevation frames have a tested conversion. Moving the
focus marker alone does not recreate another region.

Compile the streaming test with C++20 and threads. It sweeps 128 survey
cells east through Koivu and then west along the island centre with a two-cell prefetch and retains the previous
page until checking all 129 common samples. It runs without drawing or
advancing Jolt. A pending read waits before use. Its elapsed time is a
throughput measurement, not a forecast of in-game latency.

```sh
python tests/build.py --island
```

The scenario starts beside the rear of the stationary BTR. The mobility
fixture uses the same side-door boarding inputs as Finland 01, steers at
the Koivu centre line and stops at local Z +456 m. The existing Finland
benchmark remains on its original track, with its original materials and
reference shader path.

## Decisions and references

- [World contract](../architecture/WORLD.md) and master §2 govern authority,
  physical terrain and seamless travel. The scene selects content, the
  simulation owns deformation and rendering consumes the result.
- [Epic streaming and HLOD](https://dev.epicgames.com/documentation/fortnite/streaming-and-hlods-in-unreal-editor-for-fortnite)
  informed the cell experiment. Use existing meshes and retain border
  samples before considering [nested clipmaps](https://developer.nvidia.com/gpugems/gpugems2/part-i-geometric-complexity/chapter-2-terrain-rendering-using-gpu-based-geometry).
- [Mei, Decaudin and Hu](https://evasion.inrialpes.fr/Publications/2007/MDH07/)
  discuss water and sediment transport. This prototype uses a simpler CPU
  downhill pass across joined terrain with deposition on drying.
- [Tatarchuk on parallax occlusion mapping](https://www.realtimerendering.com/advances/s2006/Tatarchuk-POM.pdf)
  informed the distance fade and angle-dependent sampling. The shader
  moves texture coordinates only. Visual offsets are capped at grazing
  angles. SFS 2 was a visual reference. Its erosion algorithm is unverified.

## Launcher 32 measurements

| 622 m Koivu run | Simulated time | Minimum speed after launch | All wheels touching |
| --- | ---: | ---: | ---: |
| Standard | 106.91 s | 5.90 m/s | 91.5% |
| Low range, lower tyre pressure and lock | 106.28 s | 5.89 m/s | 90.1% |

Both arrived without bogging. The controller targets 6 m/s, which limits
what these times can tell us about traction. Exercise deep soil separately.
The survey test compared 32,766 shared heights across 256 page loads.
Its four height arrays occupy 266,256 bytes, excluding jobs, meshes,
soil and all other simulation data. An unpaced run encountered 174 pending
first reads, so streaming ahead of moving entities needs its own test.

The Linux automated suite passed on software Vulkan and OpenGL, including
a prone camera turn and exact repeat capture. No Vulkan validation errors
were logged. The Windows client cross-compiled for both renderers with
MinGW. Native MSVC, 1080p GPU cost and subjective quality remain unverified.
