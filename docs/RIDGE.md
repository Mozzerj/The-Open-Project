# Ridge 01 · first 3D engine slice

The scene is an original movement fixture. All geometry, colours and GLSL
are generated from repository code. OpenGL 3.3 was chosen for this build
because Windows exposes a driver context through WGL, the existing SDK
can link it, and the same shaders can be tested with EGL on Linux.
It remains a replaceable backend. No permanent graphics API decision,
third-party assets or additional Windows packages are required.

## Ownership

- **world.hpp** owns the metre-scale coordinate system with Y up, the
  player and the fixed 10 ms simulation. Looking forward starts along
  negative Z. Mouse deltas and jump/reset edges are consumed once on the
  next tick. A pump can process up to eight ticks, retaining any backlog.
  The replay compares end states for each run of identical inputs within
  the same executable. Cross-platform bitwise determinism is unproven.
- **scene.hpp** produces static triangles and collision boxes together.
  The 288 m terrain mesh uses two triangles per 2 m cell. Ground height
  uses the same diagonal. The player is confined to a 228 m square inside
  this tile. Distant peaks are scenery. Thin hardware and foliage are
  visual details. Collision uses tree trunks, boxes and perimeter rails.
- **renderer.hpp** uploads the scene once, renders an orthographic depth
  map for static sunlight and draws a procedural sky and perspective scene
  using a depth buffer. **shaders.hpp** implements material shading,
  atmospheric haze and filtered shadows. The map covers the central area
  and fades at its edges. No moving shadow casters yet.
- **windows.cpp** owns raw relative mouse input, keyboard focus, the
  resizable client, WGL context, presentation and telemetry. Losing focus
  releases the cursor. Click to resume. The test requests 1280 by 720
  and limits the loop to approximately 120 frames per second. Recorded
  intervals include presentation and pacing, excluding pause gaps.

## Evidence and limits

Run `python3 tests/build.py` for headless checks. The terrain test samples
every mesh triangle of the ground at its centroid and checks collision,
normalised movement, pitch limits, crouch, jump, bounds and replay.
On a Linux host supporting surfaceless EGL, run
`python3 tests/build.py --render` for the additional GPU API test. It links
libEGL.so.1, loads OpenGL functions at runtime, saves `build/ridge.ppm`
and compares pixels after movement, rotation and restoration of the
initial view. The README image is a JPEG export of that frame.

The initial implementation renders the entire static mesh and uses a
linear obstacle scan. The scene has no gameplay AI, weapons, vehicle
simulation, mission scripts, multiplayer, terrain streaming or production
character controller. The display is first-person without an avatar or
weapon model. No hardware performance target has been certified.
