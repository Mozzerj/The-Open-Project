# Ground deformation · 24 December 2026

Launcher 22. See [Windows checks and controls](../WINDOWS.md#driving-the-44).
This trial replaces the fixed grip bands and manual direction controls
from [the initial vehicle experiment](ridge-vehicle.md).

## What changed

1. The grid uses fixed 72 mm strips at five-metre intervals, cut into the
   same plane as the yellow paint. The fine procedural grid is removed.
   The old yellow-only test missed the grey lines. The new test checks
   both projected centres across 17 camera turns and checks the bank.
2. The sunlight depth pass includes moving geometry and edited ground.
   One map follows the observer in 32 m increments and serves both views.
   The old planar projection assumed a receiver at zero height. First
   person and world surfaces share a sun direction and linear diffuse
   calculation with an approximate 2.2 display curve. Fog, effects, UI and
   some material responses still use display-space operations. Check
   shadow edges, cabin brightness and distant transitions on Windows.
3. All drivers start the engine on taking the seat, subject to fuel and
   damage. Opposite input brakes first, then reverses after 32 ticks
   below 0.25 m/s. Shift holds the handbrake. Leaving applies the parking
   brake. The mechanical gearbox and fuel consumption still run.
4. The comparison below selected mutable Jolt heightfields for soil.
   Static triangle meshes remain elsewhere.
5. Ground support, wheel contact, visible terrain and range queries use
   the same 10 cm samples and diagonals on the course.
6. The range owns mutable 8 m tiles. Unedited tiles have no persistent
   node arrays. One tile owns each edge sample. A change on a shared edge
   dirties both sides. Each allocated tile uses 76,800 bytes for nodes.
   Jolt allocates collision fields up front for the authored course.
7. Twelve materials use a common profile table in soil.hpp. The mission
   selects the layout in scene.hpp. Hard surfaces have zero deformable depth.
8. Contact pressure uses wheel load inferred from the last suspension
   impulse, a bounded contact area and the selected inflation setting.
   The contact area grows sublinearly with load.
9. The empirical soil response tracks sinkage, packing and shear damage.
   Drier ground gains strength with packing. Churn weakens wet ground.
   Neighbouring shoulders receive a fraction of the displaced soil.
10. Grip and rolling resistance read that state. Low pressure can help
    flotation. Spinning wheels continue to shear the surface.
11. Ground clearance adds belly resistance and the collision shell can
    bear against the rut. No scripted stop, recovery boost or auto-righting.
12. Controlled characters share the movement and step-contact code.
    Load, carrying, posture and running influence prints. Surface grip
    changes acceleration. Soft ground adds effort and reduces walking
    speed. Movable objects apply their weight on settling and can wake
    when their support drops. Existing rigid props use a centre support
    sample. The uncommanded patrol stays on its authored hard-ground route.
13. The renderer refines changed one-metre squares to the physics spacing.
    [Eight CC0 colour maps](../../assets/README.md) replace generated ground
    detail. The 384 KiB RGB array uses mipmaps and works offline. Existing
    character fabric, sky and effects retain their own shaders.
14. The 24 × 40 m test area starts beyond the bumps. In the driving
    direction, the two extra lanes are on the left. Only this area has
    editable ground. Mission reset clears it. Older scenes keep their
    existing collision and height functions.
15. Soil::save and restore encode changed nodes in little-endian order
    against the authored layout. Failed reads leave the destination intact.
    Replay checks revisions and final node state. This tests an in-memory
    codec. Mission save files, disk streaming and network replication are
    separate work.
16. The tests cover edge continuity, pressure, different pedestrian
    controllers, objects, bogging, damage, input replay, texture rendering,
    reset and malformed data. The current grid has one vehicle type.
    Additional vehicle classes and large interacting fleets are unverified.

## Data flow and prior art

Physics consumes a stable surface during each 100 Hz tick. Contacts queue
load and slip. The ordered commit publishes changed samples after the
tick. Before the next solve the adapter copies the changed rectangle,
aligned to four samples, calls SetHeights and notifies Jolt. There are no
writes while Jolt is querying. High precision samples stay simulation-owned
so quantisation in the collision copy cannot accumulate in the saved soil.
Camera range has no effect on the physical work.

- [MudRunner developer interview](https://80.lv/articles/mudrunner-porting-a-successful-title-to-console)
  motivated separate authored materials and local deformation.
- [Chrono SCM](https://api.projectchrono.org/9.0.0/classchrono_1_1vehicle_1_1_s_c_m_terrain.html)
  informed pressure, shear, modified nodes and soil shoulders. The current
  model is a game approximation with provisional coefficients.
- [Jolt 5.3 heightfields](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Collision/Shape/HeightFieldShape.h)
  describe update alignment, compression and query safety.
- [Filtering](https://developer.nvidia.com/gpugems/gpugems/part-iv-image-processing/chapter-24-high-quality-filtering)
  and [shadow map artefacts](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps)
  informed the grid and dynamic shadow tests.

## Reproduction

From the root on Linux with GCC 14.2 and the bundled Jolt sources run

```sh
python3 tests/build.py --render
g++ -std=c++20 -O2 -DNDEBUG -isystem build/jolt-5.3.0 tests/soil_cost.cpp build/jolt-5.3.0/libJolt.a -pthread -o build/soil_cost
build/soil_cost
g++ -std=c++20 -O2 tests/soil_drive.cpp build/vehicle.o build/jolt-5.3.0/libJolt.a -pthread -o build/soil_drive
build/soil_drive
```

One Linux run, microseconds per operation. The two alternatives update
the same node using a complete 8 m triangle rebuild or a local 12 × 12
sample edit. All three heightfield readings were within 0.6 mm of the
requested depth at the test point. These numbers exclude the body update.

| Sample interval | Full mesh | Local edit |
| --- | ---: | ---: |
| 20 cm | 3,021 | 19.6 |
| 10 cm | 15,056 | 9.2 |
| 5 cm | 69,141 | 10.8 |

Ten centimetres gives several samples across a tyre and a quarter of
the sample count at 5 cm. Narrow boot edges remain approximate.

The driving benchmark runs 300 ticks at rest followed by 500 at full
throttle. Depth is the maximum across the entire patch. Timing includes
world creation and soil commits, with no rendering or pedestrian simulation.

| Trial | Settled depth | Final depth | Saved bytes | Mean ms/tick |
| --- | ---: | ---: | ---: | ---: |
| Through centre driving lane | 23 mm | 32 mm | 29,040 | 0.81 |
| Deep pit | 476 mm | 488 mm | 2,432 | 1.16 |
| Deep pit, reduced pressure | 432 mm | 542 mm | 2,496 | 1.09 |
| Deep pit, 550 kg extra | 525 mm | 525 mm | 2,552 | 1.17 |

The through lane truck travelled about 42 m. All three deep pit runs
ended within 3 cm of the starting longitudinal position. Lower inflation
helped at rest but produced a deeper peak rut after sustained wheelspin in
this trial. Verify with multiple approach speeds and soil strengths before
treating these as calibrated behaviour. No water flow, drying, freeze/thaw,
excavation, winch or hardware performance verdict is included.
