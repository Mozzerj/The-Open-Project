# Finland 01 · Winter drive

Run [the Windows drive](../WINDOWS.md#finland-winter-drive) with launcher 27.
The range remains the default. This fictional forest represents a thaw in
southern Finland. It has no surveyed location or historical scenario.

## Scene and systems

- The 500 m square playable area contains a winding 352 m long deformable
  corridor, with a gravel start and progressively wetter ruts. One surface
  definition supplies the Jolt samples, soil solver and visible ground.
  Outside the 32 m wide corridor the snowy landscape uses fixed collision.
  The range actors and drills stay out of this scene.
- The BTR-80 uses the existing driver commands, crew system, automatic
  gearbox and Jolt adapter. Four differentials share drive torque. Both
  front axles steer. Each tyre has a suspension and ground contact.
  The [vehicle reference](https://warwheels.net/images/BTR80datasheet.pdf)
  informed the layout, width between wheels and approximate loaded mass.
  Engine, brakes, soil and suspension are trial settings. The engine uses
  four crew positions. The turret is exterior geometry only.
- [Finnish snow statistics](https://en.ilmatieteenlaitos.fi/snow-statistics)
  and [Finnish forest inventory research](https://jukuri.luke.fi/server/api/core/bitstreams/a21d4ff9-31b2-410d-8e4a-1f6339beceeb/content)
  informed the environment. The scene specifies repeatable placements for
  spruce, pine and birch. Both backends instance the same original meshes.
  Launcher 27 switched detail at 52 m and culled beyond 195 m.
  See [launcher 28 foliage](foliage.md) for the updated distances. Trunk collision stays
  active regardless of the camera. Branches are visual.
- The scene reuses the [existing textures](../../assets/README.md) for
  gravel, earth, mud and tinted snow. Static snow on branches, shallow
  puddles with sky reflections and haze are visual approximations.
  There is no fluid solver, reflection of nearby objects, falling snow,
  vegetation destruction or amphibious simulation. Snow in the corridor
  responds to footsteps and tyres.
- The mission clock advances from 16.5 to 18.5 solar hours over 900
  simulated seconds, then continues. Lighting uses the shared sun,
  shadows, headlamps and exposure. The direction is chosen for the bend
  ahead, with no claim of astronomical accuracy.

## Verification

Run `python3 tests/build.py --render --vulkan` on Linux with the prerequisites
in [the Vulkan notes](ridge-vulkan.md). The native range tests cover
entry, exit, reset, eight loaded wheels, acceleration, soil edits and
restoring a soil snapshot. The graphics tests compare two solar times
and a repeat of the original view. The soil detail check moves the eye
away and back and compares the saved soil bytes.

A separate input check walked from spawn to the left side, used Drive,
drove for 550 ticks, reset and verified replay. A temporary headless
route test aimed six metres ahead along the track centre, with reduced
tyre pressure, differential lock and low range. The actual chassis
travelled from z = −166 to z > 170 in 6,632 ticks, including the climb
out of the wet stretches. It touched 61 soil tiles by tick 6,500.
This is a repeatability check for the test setup. There is no automated
driving in the playable scene.

Distant edited squares keep their perimeter samples and use a centre
fan. At 36 m full resolution returns. At 44 m it reduces again. This
keeps the physical ruts intact and avoids cracks at tile boundaries.

On Linux Mesa software Vulkan, one warm-up and four timed 640×360 draws
with readback averaged 275 ms at spawn and 372 ms at tick 6,500 before
the detail change. The repeat measured 251 and 325 ms respectively.
These short trials used GCC -O1 and four software rendering threads,
with other tests running. They are noisy and do not predict GPU FPS.
The Windows translation unit cross-compiled with MinGW. Native MSVC,
Windows presentation and 1080p hosted performance still require testing
on the target machines.
