# Finland 01 · Physical boarding and performance · Launcher 29

See the [Windows check](../WINDOWS.md#finland-winter-drive) and the
[editable asset source](../../assets/README.md#rigid-vehicles).

## Decisions and references

The owner approved the BTR as the first walkable cabin, plus a 1080p
baseline before replacing its model. Master v0.3 §§1.1 and 4 and the
crew requirements allow physical entry or reachable seats per vehicle.
The [simulation](../architecture/SIMULATION.md) owns roles, door state and
committed occupancy. [World](../architecture/WORLD.md) keeps one spatial
frame with local attachments. Rendering reads those results.

- [FM 100-2-3, BTR-80](https://www.trngcmd.marines.mil/Portals/207/Docs/MCIS/ITEP/RITC-East/FM%20100-2-3.pdf#page=218)
  shows the forward-swinging upper panel and lower step. The
  [crew photograph](https://commons.wikimedia.org/wiki/File:BTR-80_interior.jpg)
  and [vehicle overview](https://weaponsystems.net/system/121-BTR-80)
  informed front seating, the central turret, troop space and rear engine.
  Geometry and clearances are approximations. The model is original.
- [Blender glTF](https://docs.blender.org/manual/en/latest/addons/scene_gltf2.html)
  exports named rigid parts. Packing offline keeps the client free of
  an editor and another runtime dependency. The previous hull assembled
  closed plates in C++ and had four directly accessible slots.
- [Movement bases](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/GameFramework/UCharacterMovementComponent/SaveBaseLocation)
  illustrate relative movement. Character motion owns deck position and
  assisted crossing progress. The vehicle reserves a portal or station,
  arbitrates input each tick and retains rider mass. The body transform
  supplies world positions and velocity. A single Jolt chassis with
  compound hull sections supports both the ground test and crew use.
- [Win32 monitor bounds](https://learn.microsoft.com/windows/win32/api/winuser/nf-winuser-getmonitorinfow)
  allow a borderless window without changing desktop mode.
  [Vulkan timestamp queries](https://docs.vulkan.org/samples/latest/samples/api/timestamp_queries/README.html)
  run across the command buffer. Read completed queries after the existing
  fence, account for valid bits and convert ticks with the device period.

## Scope

The grid 4×4 has four directly reachable seats. Finland has a single
eight-wheel carrier, two split entries, two front hatches, independent
visors and ten stations. The crew share the same action and occupancy
checks. The range controllers can send character orders. Finland starts
without AI crew. Autonomous boarding decisions, live networking and
disconnect recovery are separate work.

The internal floor uses constrained crouched movement with seat and
occupant clearance. Climbing has interpolated waypoints and procedural
hand and foot contacts. Hinges check moving edges and block sight rays.
Moving panels are not separate Jolt rigid bodies. Clearance is approximate,
particularly for backpacks, inclined ground and multiple people in the
same opening. The driver's controls retain automatic ignition and gears.
The commander can observe, the gunner rotates the turret and riders have
side views. Intercom, full instruments, firing, component damage changes
and casualty extraction remain outside this pass. The distant mesh drops
the cabin and simplifies the body and tyres beyond 56 m, returning to
full detail within 48 m or when aiming through optics.

## Reading Performance.csv

Each row covers about one active second. FPS uses actual frame intervals.
The 1% low is the reciprocal of the average slowest one percent, rounded
up to at least one frame. P95 and P99 use nearest ranks. The session
median, P95, P99 and peak process memory remain in Windows-Test.log.
The following intervals overlap. Do not sum them.

- cpu_thread_ms uses kernel plus user time for the main thread divided
  by the sample count. client_ms is pre-present elapsed time including
  prior GPU waits. present_ms includes acquisition and presentation on
  Vulkan. The limiter delay appears in overall frame intervals.
- simulation_ms is the fixed-step pump. vehicle_physics_ms measures the
  vehicle update inside it, including Jolt. Neither is a separate CPU core.
- gpu_ms uses the previous completed Vulkan submission. local_heap_mib
  is the device-local heap usage estimate from VK_EXT_memory_budget when
  reported. On integrated devices it can include shared memory. ram_mib
  is process working set. Unavailable readings are -1 or n/a.
- Draw calls and triangles cover submitted passes including shadow work.
  Trees count visible main-view instances. Objects count submitted dynamic
  objects, including any outside the view. Counts are snapshots at the
  end of each interval. OpenGL uses native client resolution and omits
  Vulkan GPU timing and heap estimates.

## Checks and baseline

The Linux range and additional regression suites passed. Tests cover
entry rejection, cancellation, clear and obstructed dismounts, all ten
seats, turret input, a contested seat, an AI occupant moving with the hull,
reset, the 4×4 in both driver configurations and soil persistence. A
commander who could not stand up between adjacent seats now tries their
previous aisle position first. The door sweep also reproduced a blocked
opening when standing too close. Clear its swing before climbing.

Mesa llvmpipe, Vulkan 1.3, four software workers, 1920×1080, one warm-up
and four timed draws including readback at each sample. The same scripted
steering, reduced pressure, locked differentials and low gear drove the
route from z = −166 to z > 170. The camera followed the vehicle at an
offset of (0, 5, −9) m. The baseline included fullscreen and telemetry
changes and the previous BTR.

| Diagnostic | Previous carrier | Walkable carrier |
| --- | ---: | ---: |
| Spawn draw and readback | 891.6 ms | 937.5 ms |
| Tick 6,500 draw and readback | 967.4 ms | 915.3 ms |
| Finish tick at 100 Hz | 6,632 | 6,844 |

The revised collision geometry changes chassis inertia. The later sample
is at a different road position (z = 156.2 vs 162.9 m). Soil parameters
were unchanged. These short software samples cannot establish a hardware
frame rate or a speedup.

OpenGL and Vulkan graphics checks passed with the meter and Finland sunset.
Vulkan validation included headless resizing and a scaled 1080p blit.
The Windows translation unit cross-compiled with MinGW for both backends.
Native MSVC execution, input, Alt+Enter, monitor scaling and GPU performance
still need the Windows check.
