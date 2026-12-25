# Meridia · island streaming · stages 51–60

This is the test record for Bothnia package 4. See the [public authoring
fields](../PACKAGES.md#regional-vegetation-and-terrain). Build-Game.bat
includes the survey. Keep local Mods and Missions in place.

## 51–55 · Detail where you travel

1. Terrain pages now use the same local 2 m lattice and habitat relief
   across the island. The authored Koivu road, stream and surrounding
   contours remain local features. Relief fades near water and routes.
2. The forest uses the same models and seeded 64 m stands across the map.
   Distant crowns sample real stem positions. Headless collision and the
   client query the same placements. Geometry caches can discard a stand.
3. The survey supplies six habitats. Ground type sets the initial label.
   Authored field plots and four airfield clearings override it on land.
4. Nearby grass and twigs stream in rings with a 12-page build limit per
   update. They are decorative. Tree species, density, scale and detail
   ranges come from the mission's selected package.
5. Rocks and fallen timber use their own placement sequence and simple
   collision bounds. Changing grass density cannot move a tree.

The design draws on [seeded foliage tiles](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Foliage/UProceduralFoliageTile)
and [active contact regions](https://api.projectchrono.org/development/classchrono_1_1vehicle_1_1_s_c_m_terrain.html).
It uses the existing terrain workers, meshes, soil model and Jolt.

## 56–58 · Physical detail and persistence

Foot and wheel contacts edit 10 cm samples in 8 m tiles. Vehicle terrain
collision follows physical activity independently of the camera. Close
terrain pages subdivide touched quads. Regional saves use SOL4 with
separate tile and sample addresses, sorted sparse values and a survey
revision check. All peers must upgrade together. Start fresh on this
revision. Automatic campaign saving and migration remain outside this work.

On Linux the probe matched 34,816 pairs of adjacent edge heights sampled
at kilometre intervals. Twelve repeated contacts straddled four remote
tiles, added 1,232 bytes to the saved state and restored byte for byte.
The separate ground test checked 4,198,281 survey nodes, remote footsteps,
suspension, mesh updates, late join and restore. The weather test passed
moving fronts, snow prints, thaw, LAN and checkpoints.

## 59 · CPU measurements

A release-style GCC -O2 run enumerated 262,144 cells in 5.07 s. It found
5,423,980 trees, 600,426 boulders and 181,036 fallen logs. These counts
describe the survey. Only nearby stands need full geometry. The headless
probe peaked at 114 MiB RSS. This excludes graphics resources and does
not establish a memory bound for a long-running campaign.

| Area | Local X, Z in metres | Grass and debris generation, µs per 64 m cell |
| --- | --- | ---: |
| Taiga | −544, 7584 | 260 |
| Ridge | −416, 5216 | 261 |
| Coast | −10144, 16544 | 280 |
| Fen | −10784, 21600 | 143 |
| Field | −3808, 15968 | 263 |
| Clearing | 3936, 12896 | 179 |

Each time averages a 7 × 7 neighbourhood. Advancing the weather to hours
1, 7 and 3004 took 0.14, 0.36 and 177 ms respectively for the successive
intervals. Snow at the forest sample fell from 5.92 to 1.39 to 0 mm.
The last interval is a months-long catch-up test.

## 60 · Noclip review

Compile tests/regions.cpp with the same libraries as tests/ground.cpp.
Run it from the packaged game directory with arguments `"" bothnia.explore`,
or pass the parent of the exported package in the first argument from a
development checkout. The flight probe sweeps 16,384 blocks at 5000×,
sampling one 256 m terrain page per block. It took 1.21 s on CPU without
drawing. It checks coverage, not GPU frame times.

Offscreen Vulkan review used eight 800 × 450 views spanning Koivu and
all six habitats at three weather times. Square soil boundaries in
coastal views prompted blending colour and roughness between survey samples in the
shared shader. The physical column stays authoritative for contacts.

On Windows choose Play → Meridia / Free Roam, press F2 and use the wheel
to change speed. Slow down and pause after crossing the island to let
the queued pages settle. Check tree transitions, water margins and road
edges at walking height. At maximum speed the camera moves over a
kilometre per frame at 60 FPS. Detail can arrive after the camera.
Shorelines still follow the survey resolution. The airfield strips
reserve space for future construction. This pass does not add settlements
or hand-place unique landmarks in every square kilometre.

Loading the exported package from an extra content directory in the
development checkout yielded the same counts for trees, rocks, logs,
seams and save bytes as the base package in the staged game. These tests
used Linux probes against the archive data and Mesa software Vulkan.
Native Windows performance and subjective parity at every site still
need a playthrough.
