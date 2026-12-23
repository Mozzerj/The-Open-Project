# Ridge 01 · first 3D engine slice

The scene is an original movement fixture. All geometry, colours and GLSL
are generated from repository code. OpenGL 3.3 was chosen for this build
because Windows exposes a driver context through WGL, the existing SDK
can link it, and the same shaders can be tested with EGL on Linux.
It remains a replaceable backend. No permanent graphics API decision,
third-party assets or additional Windows packages are required.

## Ownership

- **world.hpp** owns the metre-scale coordinate system with Y up, the
  player and movement. **rifle.hpp** owns the fixed 10 ms simulation. Looking forward starts along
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
  and fades at its edges. Infantry shadows project onto the flat road separately.
- **windows.cpp** owns raw relative mouse input, keyboard focus, the
  resizable client, WGL context, presentation and telemetry. Losing focus
  releases the cursor. Click to resume. The test requests 1280 by 720
  and limits the loop to approximately 120 frames per second. Recorded
  intervals include presentation and pacing, excluding pause gaps.

## Rifle prototype

The simulation owns a 20-round magazine and 60 reserve rounds. R starts
a 150-tick top-up. Switching to optics cancels it without transferring
ammunition. A left-button edge requests one shot. A 12-tick cooldown,
an empty magazine, reloading and active sprinting prevent firing. Reset
clears the rifle, all shots in flight and all contacts.

The rifle checks the requested raised pose every armed tick. Two rays
test scenery and posed soldiers along the eye-to-muzzle line and the barrel axis.
Expanded collision boxes approximate the width of the weapon. The check
extends 2 cm beyond the muzzle on approach and 8 cm while blocked so
small movements do not cause repeated raising and lowering. The rifle
also lowers on a sprint. Blocked clicks are discarded, including during
the return to ready. Holding aim restores the sight when clear.

The sight and projectiles share the static triangle index and soldier contact tests. A fired
round advances under gravity using segment tests each tick. A surface
stops the round.
Rounds expire after 80 ticks. The latest scenery hit is highlighted in world
space for 0.9 seconds. Input replay compares the entire rifle state,
including active rounds. The simulation has no graphics dependency.

**viewmodel.hpp** generates the carbine and detachable magazine.
**first_person.hpp** places the weapon, magazine and gloved hands in
one moving frame. The 150-tick reload uses the rifle timer. The rifle
dips slightly from the hip and stays down if already at low ready. A single
magazine mesh leaves the frame and returns as the replacement. The
existing insertion cue and ammunition transfer occur at reload completion.
The armed sleeves and rifle use separate depth from the environment
and can overlap scenery during lowering. The firing interlock remains
active. There is no penetration, damage or rigid-body weapon physics. The red dot follows
the view direction. Close impacts can fall below the dot because the
muzzle is lower. Values are provisional game settings.

## Range card

**score.hpp** locates the four panel centres and scores impacts on the
front or back face. They are plotted from the spawn viewpoint even
when shooting from behind. Distance from the centre determines points.

| Radius from centre | Points |
| --- | ---: |
| Up to 9.5 cm | 10 |
| Over 9.5 through 22 cm | 7 |
| Over 22 through 32 cm | 4 |
| Rest of the square face | 1 |

Edges, support posts and other surfaces do not score. Accuracy divides
face hits by rounds fired, rounded to the nearest percent. A round still
in flight counts as fired. Empty or blocked clicks never enter the count.
All 80 possible face hits fit in a fixed array. Simulation owns this
array and checks the final result against a fresh replay. Each hit is
recorded at contact, independently of the temporary impact effects.

The renderer marks faces in world space. **card.hpp** draws a 1024 by
512 review sheet when requested and caches it until the result changes.
Holding T suppresses new trigger clicks while time continues. F9 clears
the card and restores ammunition. Closing the window logs the final
totals. Scores do not persist across sessions.

## Sound and effects

**sound.hpp** synthesises eight deterministic 48 kHz mono clips. Live
simulation transitions trigger the shot, magazine release and insertion,
empty click, footstep, panel ring, blast or generic impact. The mixer places each clip
at a world position, delays onset by travel distance and updates the
direction relative to the listener every 10 ms of mixed audio. Stereo
cues use ear delays, gain and high-frequency filtering. Four short rays
approximate early reflections from nearby geometry. M silences playback.

**audio_windows.hpp** streams up to 32 mixed sounds to one stereo XAudio2
voice with four 10 ms buffers. A long frame can starve the queue. This
is an approximate stereo simulation without a measured head-related
transfer function, surround output or sound transmission through walls.
It skips playback when no output device is available.
Replay verification never calls the audio backend.

**effects.hpp** stores a world position, type, soldier ID and birth tick
per impact. The capacity matches the 80 available rounds. The simulation
checks this history on replay. The mixer consumes every new entry since
the previous frame. Only the muzzle flash uses the rifle cooldown.
The renderer ages each contact independently in the main view and PiP.
Dust and sparks use a 1.2 second window and respect scene depth.

The Windows client starts in the open range. Pass `depot` to load the
original fixture. Only the four bullseyes count towards the score. Steel
silhouettes ring without scoring. The yellow X triggers a six-second
visual sequence with a brief local light, soil jets, airborne debris,
a dust front and drifting smoke. The mixer delays the two-second blast
clip by distance. These are procedural sprites and synthesised audio.
There is no blast damage, fragmentation simulation or structural response.

## Lean and prone

Q and E move the viewpoint up to 43 cm along the player's local right
axis in either direction. Both keys together centre the view. Sprint or
loss of footing returns the camera towards centre. Full lean rolls the
camera 15 degrees and lowers it about 9 cm along a circular arc. The
rifle, camera and listener share a rotated frame. The look direction
and foot position are unchanged by the lean.
The simulation sweeps the eye from the centre to the requested offset
against expanded solid boxes every tick, including while turning. The
renderer and rangefinder use that same eye position. Decorative hardware
outside collision boxes can still intersect the view.

Holding Z targets a 42 cm eye height and 0.85 m/s movement speed.
Prone takes precedence over crouch and limits lean to 16 cm. Releasing
Z under a low obstruction keeps the player down until crouch height
fits. The controller still uses a vertical cylinder with the same radius
in every stance. It does not simulate legs, a backpack or a weapon.
The loading bench at X −12, Z 7 has a 75 cm opening.

## Sheds and footing

Both sheds have a raised front shutter, a rear mezzanine and 15 steps.
The back wall is solid. Windows are decorative. Lighting approximates
spill from the nearest fixture and uses the two fixed shed locations.
The walls, stairs, rails, support posts and stored crates use
simple collision shapes. Guardrails block the full space between posts.

The controller checks the highest support under its circular footprint.
While grounded it can change height by up to 22 cm per tick if the body
fits. Larger drops use gravity. The camera smooths height changes over
solid steps. Stair treads are 18 cm high. Inclined roofs and decorative
overhead fittings have no exact collision surface.

## Observation

By default, right mouse draws the normal scene, clears depth, then
draws the sky and world again at 4× inside a circular mask. Both views
share a camera position, direction, static shadow map and simulation tick.
The second pass submits the whole mesh again. P swaps to a single
magnified view with a black surround. P is a display setting only. The fixed-step simulation records the button and
scales mouse rotation by 1/4. Releasing capture clears the held input.
North is negative Z. The bearing increases clockwise and wraps at 360°.

**sight.hpp** retains about 4 MiB of vertex positions plus bounds for
groups of 32 triangles. While observing, each frame casts one ray from
the eye through the open centre of the reticle. It rejects missed bounds
and tests the remaining triangles on both sides. Range is the nearest
visible surface along the ray, rounded to metres. The display shows
dashes for a miss. Glass, foliage and distant scenery count as opaque.
The reading uses the nearest scenery or soldier contact. There is no GPU
readback or change to movement collision. The marks are visual guides.

To reproduce the tower screenshot after the Linux graphics test, run
`EGL_PLATFORM=surfaceless build/range_gl build/start.ppm build/tower.ppm build/pip.ppm build/shed.ppm build/bench.ppm build/peek.ppm build/hip.ppm build/ads.ppm build/lowered.ppm build/raised.ppm build/flash.ppm build/sparks.ppm build/card.ppm build/depot.ppm build/guard.ppm build/crouch.ppm build/walk.ppm build/feet.ppm build/knees.ppm build/release.ppm build/removed.ppm build/floor.ppm build/step.ppm build/armed.ppm build/change.ppm build/lane.ppm build/fire.ppm build/plume.ppm build/cloud.ppm build/late.ppm`.
The second and third images use a test camera at yaw 0.296 and pitch 0.237 radians.

## Player body

Movement advances a stride phase from horizontal distance travelled
after collision resolution. The replay compares that phase and smoothed
local movement with the recorded player state. Body animation reads these
values without changing the camera or movement. The boots, legs, vest
and relaxed arms use the infantry model in eye space. The camouflage
uses unposed coordinates so the pattern stays attached during movement.

The body is hidden during rangefinder magnification. This rig is for
first-person viewing only. Each grounded boot samples the heel, middle
and toe against terrain and solid boxes. The vertical correction is
limited to 20 cm down and 22 cm up. Visible gaps can remain on steep
slopes and at drops. Hands use fixed finger
poses. Equipment switching is instant.

## Physical infantry

**soldier.hpp** owns two fixed identities, each with a kit, script phase,
wait flag, impact history and short reaction timer. The common 100 Hz
simulation advances these records and checks them during replay. The
Windows client plays spatial footfalls at patrol foot contacts. The
renderer uses the same poses for normal and magnified views.

The player moves against the previous soldier positions. Each movement
box spans 62 cm horizontally and 1.86 m vertically even when crouching.
It blocks horizontal travel and limits lean without becoming a step.
The patrol checks the next footfall before setting off and checks each
tick in case the player moves into its path. An abrupt interruption can
still pause a step in midair. There is no route planning.

Projectiles, muzzle checks and ranging use oriented boxes
attached to the current body and equipment pose. These approximate the
mesh. A nearer static surface takes precedence. A soldier contact ends
the round and records a reaction in the local chest frame. The contact
height, side, offset, velocity and region drive separate limb, trunk and
head motions before the elbow and knee solves. The current rifle fires
at a fixed speed so most shots have similar strength. The latest hit on
each soldier replaces that soldier’s response. Recovery takes 450 ms.
Body contacts never score. Kit is fixed and has no armour or inventory simulation.

F6 freezes the scripts and reaction timers while leaving collisions
active. F7 suspends both soldiers including their collision and trace
queries. Restoring waits until the player clears both positions. F9
restores the initial state. Replay includes all three controls.

Each model has 16 rigid sections. The walker alternates planted feet
every half second and turns in four steps at each end of a 16-second
loop. The head and shoulders lead the turns. The guard pauses between
glances during an eight-second scan and crouch cycle. The rifle
defines both hand positions. Two-link inverse kinematics place elbows
and knees between the body and those hand and foot anchors. The renderer
uploads each new pose once and reuses it in the main view and optic.

## Evidence and limits

Run `python3 tests/build.py` for headless checks. The terrain test samples
every mesh triangle of the ground at its centroid and checks collision,
normalised movement, pitch limits, crouch, jump, bounds and replay.
On a Linux host supporting surfaceless EGL, run
`python3 tests/build.py --render` for the additional GPU API test. It links
libEGL.so.1, loads OpenGL functions at runtime, saves `build/ridge.ppm`
and compares pixels after movement, rotation and restoration of the
initial view. The README previews use the additional infantry captures above.

The initial implementation renders the entire static mesh and uses a
linear obstacle scan. The scene has no gameplay AI, vehicle
simulation, mission scripts, multiplayer, terrain streaming or production
character controller. No hardware performance target has been certified.
