# Doors and physical handling · 24 December 2026

The owner approved both door modes, two-handed carrying and a conditional
Jolt evaluation. The master design sections on interaction, shared physics,
weapons and AI apply to every character. The [Windows drill](../WINDOWS.md#doors-and-cargo)
covers the player experience.

## Backend check

The [Jolt motion quality contract](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Body/MotionQuality.h)
identifies the starting orientation used by LinearCast. Its
[hinge settings](https://jrouwe.github.io/JoltPhysicsDocs/5.6.0/class_hinge_constraint_settings.html)
support angular limits. A constraint alone does not guarantee coverage
between two orientations. The first gate tested that coverage in isolation.

Build the optional Linux probe from a clean build/props directory. It
uses the upstream HelloWorld setup and compiles the library locally.
The first run builds the archive. Remove the archive before changing versions.

```sh
git clone --depth 1 --branch v5.3.0 https://github.com/jrouwe/JoltPhysics.git build/props/jolt
sh tests/hinge-probe.sh build/props/jolt 1 8
sh tests/hinge-probe.sh build/props/jolt 1 16
sh tests/hinge-probe.sh build/props/jolt 4 16
sh tests/hinge-probe.sh build/props/jolt 8 16
sh tests/hinge-probe.sh build/props/jolt 4 47
sh tests/hinge-probe.sh build/props/jolt 8 47
```

GCC 14.2, Linux, 10 ms ticks, zero gravity. A freely rotating 2 m long,
32 mm thick box swings across a 20 mm square post, 0.94 m from its centre.
The initial yaw is −0.04, −0.08 and −0.05875 radians for the three rates.
The last starts half a four-substep interval before centre crossing.
A missed contact or centreline crossing returns 1. The probe tracks a
material point in world space including translation. Measuring only
rotation gave a false crossing when the contact pushed the body sideways.

| Speed (rad/s) | Substeps | First tick Z at 0.94 m | Result over two ticks |
| ---: | ---: | ---: | --- |
| 8 | 1 | 26.1 mm | Contact |
| 16 | 1 | −75.1 mm | Passed through |
| 16 | 4 | 26.0 mm | Contact |
| 16 | 8 | 26.0 mm | Contact |
| 47 | 4 | −375.8 mm | Passed through |
| 47 | 8 | 4.1 mm | Contact with deep overlap |

The unmodified backend missed the 100 Hz angular test. The focused
sweep in checkObjects stopped before crossing on the 16 rad/s case.
These are stress rates above manual door speed. This narrow test says
nothing about a tuned Jolt hinge, its general performance, or later
versions. Windows integration, Jolt repeatability and performance
qualification remain open. Keep the focused solver for the current bay.
Revisit an adapter with explicit rotational sweeps before general 3D
rigid bodies or larger worlds.

## Stages and ownership

1. The backend gate above runs separately from the ordinary build.
2. **physical_objects.hpp** owns the upright box, hinge geometry, host,
   mass and flags. The scene opts objects into movement, grip, carrying,
   dropping, throwing, pushing, pulling or storage. The grid supply case
   keeps the original inventory host. IDs are stable within the range.
3. **object_control.hpp** checks the directed ray, revision, ownership,
   reach, injury and strength. It picks the usable hand or reserves both.
   Interrupted actions release the grip. A fallen character cannot keep it.
4. A tap drives towards an end stop. A hold takes manual control.
   Opening releases the latch. Closing fully engages it. Locked panels
   reject operation. Walking pressure acts only on unlatched panels.
5. **object_physics.hpp** limits travel per subdivision to 8 mm including
   tip motion and bisects blocked steps. Upright boxes use projected axes.
   Bodies block the swing. Opposite pressures combine before integration.
6. Grabbing and carrying use a mass-dependent velocity response.
   Dragging acts horizontally. Holding RMB directs yaw input to the case.
7. Placement lowers to support. Dropping retains velocity. A throw adds
   a mass-dependent launch velocity. Movable neighbours exchange normal
   momentum. Resting stacks check their supporting object and wake on loss.
8. Container load includes nested stock. The shared pose reaches for grip
   points and moves the rifle off the hands. Load reduces pace. Held cases
   use normal depth testing in front of the character.
9. **queries.hpp** serves interaction, sight lines, rifle clearance and
   projectile contact. Existing spatial cues start at reduced gain through
   a physical object. The local controller and soldier MotionOrder both
   call the same manipulation and collision logic. The renderer consumes
   the resulting transforms. Replay checks the objects at input boundaries.
10. **scene.hpp** builds the grid bay. **tests/range.cpp** covers taps,
    gradual control, locks, blocked swing, stale input, opposing pressure,
    support loss, placement, drag, throw, injury limits, real guard
    commands, projectile interception, reset and replay.

The interaction design draws on the
[Reforger door component](https://community.bistudio.com/wiki/Arma_Reforger%3ABaseDoorComponent)
and the separation of grab targets from body motion in
[Epic's physics handle](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UPhysicsHandleComponent/GrabComponentAtLocation).
The retained approach fits the existing fixed step and inventory ownership.
An authored swing would lack intermediate obstruction checks.

## Cost and limits

Three local GCC -O2 runs of 10,000 RangeState ticks on the grid with two
scripted soldiers, no rendering or replay recording. Median microseconds
per tick were 5.71 with the object list cleared, 5.01 with nine idle objects
and 11.68 with a door driven and a small case relaunched every 80 ticks.
Idle measurements overlap. These are small-scene diagnostics. A live tick
copies the world bounds and object definitions. Replay stores object state
per input run. Benchmark both before scaling up.

The solver supports upright boxes and yaw only. The 8 mm sampling rule
assumes the current minimum collider thickness. Stacks do not tip and
contact response is approximate. No crushing, destruction, breaching,
casualty carrying, autonomous task planning or new sound assets are included.
Occlusion is sampled at cue start. Hand reach is capped and distant grips
may show a gap. The authored range patrol and guard retain their scripts.
Windows, physical mouse feel and hardware audio remain unverified.

Verification on 24 December 2026: `python3 tests/build.py --render` passed
on GCC 14.2 and Mesa llvmpipe. The first run exposed a frame obstructing
the existing guard shot. Moving the bay beyond the stairs restored it.
The opening regression also exposed insufficient jamb clearance. The
revised frame reaches 90 degrees. The Windows launcher runs the same
headless range tests before play.
