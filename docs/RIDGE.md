# Ridge 01 · first 3D engine slice

Ridge is the original 3D movement fixture. Its range, depot and grid
exercises below describe that fixture. The [Windows preview](WINDOWS.md#developer-diagnostics)
now opens Meridia. The player, diagnostic window and Linux offscreen checks
use the same Vulkan 1.3 renderer and compiled shaders. Headless simulation
does not require a graphics device.

## Ground surfaces

See [soft ground](results/ridge-soil.md) for the grid course, mutable
heightfields, automatic controls and the new dynamic sunlight pass.
[Eight local colour maps](../assets/README.md) supply terrain detail.
These changes supersede older references to projected shadows, entirely
generated surfaces and manual direction selection.

## Casualty transport

[Transport and grid lighting](results/ridge-rescue.md) covers the shared
attachment, anatomical pose, patient continuity and supported release.
The [Windows exercise](WINDOWS.md#casualty-transport) uses F5 on the grid.

## Physical interactions

[Doors and cargo](results/ridge-objects.md) use the same character
controller for local input and soldier orders. See the
[Windows drill](WINDOWS.md#doors-and-cargo) for controls and case locations.

## Ownership

- **math.hpp** provides metre-scale geometry with Y up. **player.hpp**
  defines input and player state. **world.hpp** handles movement, support
  and collision using the terrain sampler and bounds from **scene.hpp**.
  **session.hpp** owns the 10 ms clock and input consumption.
  **replay.hpp** owns the diagnostic tape. Looking forward starts along
  negative Z. Mouse deltas and jump/reset edges are consumed once on the
  next tick. A pump can process up to eight ticks, retaining any backlog.
  The replay compares end states for each run of identical inputs within
  the same executable and checks ordered impacts before each reset.
  Cross-platform bitwise determinism is unproven.
- **simulation.hpp** owns range state and the order of a single tick.
  It updates the player and infantry, processes a discharge, then advances
  every active projectile. A nearer soldier intercepts a round before
  scoring. A static surface wins ties. Reset clears all run state.
- **scene.hpp** emits both collision and optional graphics data using
  **shapes.hpp**. Physical tags are independent of shader numbers. The
  headless layout can omit every render vertex. **queries.hpp** combines
  the static triangle index with the current soldier poses.
  The default test range uses a flat plane and a zero height sampler.
  The filtered grid marks metres, with heavier lines every five metres.
  The outdoor layouts retain the ridges and trees. Their 288 m terrain mesh uses two triangles per 2 m cell. Ground height
  uses the same diagonal. The player is confined to a 228 m square inside
  this tile. Distant peaks are scenery. Thin hardware and foliage are
  visual details. Collision uses tree trunks, boxes and perimeter rails.
- **client.hpp** runs the local session, audio update and draw in order.
- **presentation.hpp** prepares posed geometry, rifle presentation,
  the range reading and effects once for both views. **frame.hpp**
  describes the borrowed draw data. The renderer consumes the frame
  synchronously before any source storage changes.
- [vulkan_renderer.hpp](../src/range/vulkan_renderer.hpp) draws the sky,
  terrain, vegetation, actors and effects. It reuses resident meshes and
  refreshes shadow maps when their light, coverage or casters change.
  [vulkan_device.hpp](../src/range/vulkan_device.hpp) selects the device
  and manages presentation. Offscreen captures need no window.
- **windows.cpp** owns raw relative mouse input, keyboard focus, the
  resizable client and telemetry. Losing focus releases the cursor.
  Click to resume. The preview starts at 1920 × 1080 in borderless mode.
  See [display and telemetry](WINDOWS.md#display-and-telemetry). Recorded
  intervals include presentation and pacing, excluding pause gaps.

### Shader build

[The shader compiler](../tests/vulkan_shaders.py) uses glslang to build
four SPIR-V files from GLSL in [src/range](../src/range). The world shaders
are `ridge.vert` and `ridge.frag`. They share `uniforms.glsl`. The fragment
stage includes `smoke.glsl` and `volume.glsl`. The shadow pass uses
`branches.frag` for foliage cutouts. `crowns.comp` handles distant tree
projection on compatible devices. The Windows package ships the resulting
`ridge.vert.spv`, `ridge.frag.spv`, `branches.frag.spv` and `crowns.comp.spv`.

## Inventory

The full-height left pane shows the equipped player in an inspection
pose. The external inventory and ground share the next column. The
three worn storage columns retain their destinations. The gear sheet
and character share a 1600 by 900 reference viewport. Inventory icons
are approximately 75% of their earlier displayed size on a 16:9 screen.
The sheet uses the full reference height. Seven 66-unit rows fit under
two-line garment headers. Picking and drawing use the same centred
scale, including when the window has black margins.
See [inventory layout checks](results/ridge-layout.md).
See [self-care evidence](results/ridge-self-care.md).

The simulation owns one set of physical items. [Equipment components](../src/range/equipment.hpp)
describe what an owner can hold, the slot or storage containing each item,
ordered ammunition stores and each weapon’s chamber. [Range stock](../src/range/range_stock.hpp)
declares the starting kit. [Inventory](../src/range/inventory.hpp) validates and commits
changes. Rifle handles the timing of a reload or discharge.

A panel request names an item, expected source, destination and inventory
revision. The simulation checks the revision, socket compatibility, volume
and availability. The case must be the nearest hit within 2.15 m. The same
mesh blocks sight, movement and projectiles. A reload blocks manual transfers.
Input clears after one tick. Reset restores the fixture and advances the
revision. Replay saves consecutive unchanged equipment once and compares
the equipment, revision, pending work and result for each input run.
See the [design comparison and checks](results/ridge-components.md).

The panel reads snapshots. Inventory and score share a cached texture.
Each magazine and ammo box has its own row, including identical loads. The crate filter affects presentation only.
The screen captures local controls while simulation keeps running.
The initial uniform, vest and backpack weigh 2.6 kg together. Each
owns a stable pocket and has a separate worn slot. Changing garments
moves the two garment locations in one validated transfer. Child
locations stay unchanged, so dropped or stored pockets retain contents.
Transfers can use worn pockets and gear on the ground or in a reachable case.
Reserve counts and reload selection use only magazines in worn pockets.
Repacking accepts any two accessible compatible ammunition stores except
seated magazines. The simulation checks both ends every tick. The item
under the pointer receives rounds. Empty storage space moves the whole item.
See [ammunition tests](results/ridge-ammunition.md).
Access costs follow the
storage type. See [wearable tests](results/ridge-wearables.md). The rifle, mounted
parts, chamber, seated magazine and rangefinder count only while carried. Pack contents contribute 25% extra
to effective jump, traversal and landing load. Walking speed remains fixed. Settings are
provisional. See [inventory results](results/ridge-inventory.md).

### Weapon work

Inventory owns the active change and reserves the items until completion
or interruption. The simulation checks source, destination, compatibility
and capacity at request and transfer. Closing or cancelling stops work,
as does a weapon selection, reload or fire request. No inventory work
runs during a reload. A fitting change takes 70 ticks plus storage access.
The muzzle brake extends the clearance probe and shot origin by 75 mm.
The reflex sight controls the mesh and dot. The vertical grip changes
the support hand. Brake and grip scale kick by 0.78 and 0.88 respectively.
These fixture settings are provisional.

Ammunition stores hold 16-bit cartridge identifiers in order. Repacking
moves the top round to the top of the receiver every 25 ticks. Range boxes
hold 60 cartridges, weigh 95 g empty and take up 0.8 L. Each round adds 12 g.
The case starts with 60 ball and 20 tracer rounds in separate boxes.
Storage access is charged once for each endpoint. Reset restores the
original ordered contents. Replay compares round identity and action
progress. See [weapon work results](results/ridge-fittings.md).

**gear_models.hpp** supplies the same local-space triangles to ground
rendering and inventory. **kit_art.hpp** renders them orthographically
with a depth buffer and 3× supersampling per axis. The cache key uses
the immutable mesh and view size. A changed carbine assembly selects a
different mesh. The renderer owns the cache.
It caches text coverage from Windows GDI or the Linux test's Cairo
runtime. Text uses host fonts. No external font files ship with the game.

## Rifle prototype

The player starts with four 20-round magazines. Each has an independent
component keyed by its item ID.
The starting load has 19 rounds seated and one in the chamber. The
counter shows seated rounds plus the chamber, then all stowed rounds on the player.
A shot consumes the chamber and feeds one round if available. The
12-tick cooldown, active reload, sprint and obstruction checks remain.

R starts a 150-tick exchange when a fuller carried spare exists and
there is room to retain the old one. Equal spares prefer faster access,
then lower slot numbers. The return order is vest, uniform, backpack. The old magazine returns to storage 39
ticks after starting. At the midpoint the hands wait 25 extra ticks for a uniform or 100
for a backpack. At base tick 111 the rifle seats the reserved spare
and feeds only an empty chamber. Switching to optics stops the action
and preserves completed transfers. With an empty well, R starts at
the midpoint and takes 75 ticks plus access time. A chambered round can still fire once
without a magazine. Reset restores the player’s 80 rounds and 40 per soldier. The first two lots are ball. The third starts
with a tracer every fifth round and the fourth is all tracer. The token
selects the lot, so a round keeps its type when repacked. Shift-drag
stops after one transfer. Dragging a carried magazine onto the rifle
bypasses automatic selection. Both loads use the same trajectory. Only
a live tracer produces a luminous trail in the main and optic views.

### Ground and crate storage

The source column opens an individual garment and returns to its parent.
The menu clears the view and selection when access is lost or the
garment moves. The simulation resolves both pocket owners independently.
A garment in the case requires the same unobstructed case hit as loose
stock. A dropped garment requires its own visibility check. Timed
attachment work rechecks the parent at completion. The transfer still
identifies the item and two locations. Garments cannot contain garments.
See [ground checks](results/ridge-ground-storage.md) and
[crate checks](results/ridge-crate-storage.md).

Ground is a location on the original item. **ground_items.hpp** tests
support, clearance and visibility before placing it near the player's
feet. Retrieval checks a cone around the view direction and an unobstructed
ray within 2.15 m. Timed attachment transfers repeat the check at commit.
The application never submits a world coordinate. Shift+R attempts to
leave the removed magazine on the ground. If placement fails it retains
the magazine, or stops the exchange if there is no space. The case
and nearby items share the source column. See [checks](results/ridge-gear.md).

The rifle checks the requested raised pose every armed tick. Two rays
test scenery and posed soldiers along the eye-to-muzzle line and the barrel axis.
Expanded collision boxes approximate the width of the weapon. The check
extends 2 cm beyond the muzzle on approach and 8 cm while blocked so
small movements do not cause repeated raising and lowering. The rifle
also lowers on a sprint. Blocked clicks are discarded, including during
the return to ready. Holding aim restores the sight when clear.

**rifle.hpp** handles readiness, cooldown, ammunition, recoil and the
initial discharge. **projectiles.hpp** stores rounds independently of
the rifle. It uses the shared queries to sweep each movement under
gravity until contact or expiry at 80 ticks. The seven flight slots
cover the existing single rifle at its shortest interval. Trying to
replace an occupied slot raises an error. Each ordinary scenery hit has
a 0.9 second mark. Replay compares the weapon, active rounds, actors,
score and contact history. The simulation has no graphics dependency.

**viewmodel.hpp** generates the carbine and detachable magazine.
**first_person.hpp** places the weapon, magazine and gloved hands in
one moving frame. The 150-tick reload uses the rifle timer. The rifle
dips slightly from the hip and stays down if already at low ready. A single
magazine mesh leaves the frame and returns as the replacement. The
audio cues follow removal and insertion even when the reload is interrupted.
The armed sleeves and rifle use separate depth from the environment
and can overlap scenery during lowering. The firing interlock remains
active. The range resolves travel inside the first struck soldier. Penetration through scenery and rigid-body weapon physics are pending. The red dot follows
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
The card records only the first 80 face hits, even with extra ammunition from soldiers. Simulation owns this
array and checks the final result against a fresh replay. Each hit is
recorded at contact, independently of the temporary impact effects.

The renderer marks faces in world space. **card.hpp** draws a 1024 by
512 review sheet when requested and caches it until the result changes.
Holding T suppresses new trigger clicks while time continues. F9 clears
the card and restores ammunition. Closing the window logs the final
totals. Scores do not persist across sessions.

## Sound and effects

**sound.hpp** synthesises eight deterministic 48 kHz mono clips.
**audio_events.hpp** translates live transitions into the shot, magazine release and insertion,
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

**contacts.hpp** records point, incident velocity, surface, soldier ID and tick for the
current run. **contact_view.hpp** exposes a read-only span that expires
on mutation. The stream ID and record index identify a contact. Reset
and session replacement both invalidate client cursors. Replay retains
the ordered payloads across resets and ignores runtime IDs. The live
history starts empty after each reset. It has no fixed 80-event cutoff.
A long-running mission with resupply would need bounded retention and per-consumer acknowledgement.

**weapon_view.hpp** projects the rifle into separate visual and audio
values. **range_cues.hpp** maps physical contacts to fixture responses. Audio
and effects have separate cursors. Muted playback advances its cursor.
Reset invalidates active effects and clears the pending software mix.
**effects.hpp** owns the live particles from each contact. **particles.hpp**
samples initial conditions once and advances velocity, position and size
in 10 ms steps. Drag pulls particles towards local air velocity. Each
particle has its own remaining lifetime. Late updates catch up to the
current tick. Repeated draws at the same tick leave motion unchanged.
The renderer splits the live particles into a volume and an instance
buffer for debris, spray, flash and ordinary impacts.
Its vertex shader projects and orients the sprites for each camera.
The shader neither emits particles nor calculates their trajectories.
The renderer selects the four strongest transient lights per frame.
It counts frames with omitted lights and the mixer counts rejected
requests in its 32-voice bank. Neither changes simulation behaviour.

The original fixtures include a flat grid, an outdoor range and a depot.
Only the four bullseyes count towards the score. Steel
silhouettes ring without scoring. Dirt and steel each emit 27 particles.
The yellow X emits 284 particles across six groups. Tick and contact
order seed each burst. The flash leans towards the incoming side.
Soil sprays share initial directions, then disperse independently.
Clods and sparks can bounce once against terrain. Low dust spreads
while hotter smoke rises and drifts in the range's fixed breeze.
The last smoke particles retire after six seconds.
The mixer delays the existing two-second blast clip by distance.

**smoke.hpp** deposits blast smoke, low dust and heavy soil into
separate channels of a 48³ grid around the active particles. Repeated
blasts at the plate add density in the same cells. Both views use one
upload. [smoke.glsl](../src/range/smoke.glsl) traces rays through that grid up to the
nearest opaque surface in each view. Wind carries the 3D noise pattern.
Dense regions attenuate sunlight and the flash lights the cloud briefly.
The renderer draws remaining particles afterwards, so fine spray can
appear in front of smoke even if it originated behind it.

The effect assumes a level, dry floor. Debris is cosmetic, smoke has no
gameplay visibility field and the light does not cast new shadows.
There is no blast damage, fragmentation simulation or structural response.
See [particle checks](results/ridge-particles.md) and [volume checks and timing](results/ridge-volume.md).

## Advanced movement

The 100 Hz character controller accepts stance changes, free look,
jump and traversal intent. **locomotion.hpp** describes the clearance
volumes and movement path. **traversal.hpp** checks a potential crossing
against static solids and the current character hulls. **world.hpp**
advances a validated path, handles slopes and records landing severity.
**player_pose.hpp** aligns hand and boot contacts for the first-person
and world rigs. See [design, tests and limits](results/ridge-movement.md).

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
fits. The walking cylinder has additional clearance checks for the
pack and prone body. Rifle obstruction is evaluated separately.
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
share a camera position, direction, shadow maps and simulation tick.
The lens draws its own visible geometry. P swaps to a single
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

To capture the initial, magnified tower and picture-in-picture views after
the Linux graphics test, run from the repository root

```sh
build/range_vk build/start.ppm build/tower.ppm build/pip.ppm
```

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

## Soldier equipment

The grid adds a supine casualty to the right of spawn. Its role controls
the pose. The patrol remains friendly and the guard hostile throughout.
The published subject changes with consciousness and death. Waking
restores the original access policy. Cardiac arrest grants the same
access as unconsciousness. Loss of mobility alone does not change access.

| Subject | Default access |
| --- | --- |
| Conscious friendly | Backpack contents only |
| Conscious hostile | None |
| Surrendered, unconscious or dead | Full equipment |

The mission can override these defaults in **World::equipment**. A
2.15 m camera trace selects the first visible body. Cover blocks selection.
The bag marker follows the visible body section, the supply case lid
or the visible loose item nearest the viewing axis. Ground inventory
still includes all nearby accessible items. Aiming, observation, reloading, score review and the open
inventory suppress the hint. **Space** uses this prompt. Tap **V** to jump or hold it for traversal. **I** continues to open personal kit anywhere.

**RangeStock** issues each soldier a host in the same equipment store
as the player. The source column exposes the selected host or a single
backpack interior. Commands recheck access in simulation. Losing access
during timed work cancels the move. Matching occupied slots can exchange
gear. Garments keep their contents and weapons keep the chamber, magazine
and fittings. Pose and rendering consume the resulting equipment references.
See the [checks and limitations](results/ridge-soldier-equipment.md).

## Physical infantry

**actors.hpp** owns the patrol, guard and optional grid casualty placements and the live entity store.
Each **soldier.hpp** record holds its role, kit, phase, wait state and
contact response. Persistent IDs identify each soldier in replay
and impact history. Reset recreates the same placements with new handles.
A stale handle or one from another world cannot deliver a hit.

**ridge_motion.hpp** provides the authored patrol and guard motion.
**player_pose.hpp** computes camera-relative targets. Both paths use
the skeleton and arm and leg solvers in **animation.hpp**.
The default simulation derives changed world poses inline. An optional
host batch can do the same work in parallel. The owner publishes the
results together before tracing and republishes a struck body before
the next projectile. A borrowed view lasts until the next mutation.
Both rendering passes and collision read those joints. The audio
adapter takes the patrol phase for spatial footfalls.

The player moves against the previous soldier positions. Each mobile soldier’s movement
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
each soldier replaces that soldier’s short response. It lasts 450 ms.
Body contacts never score. Persistent wounds are separate from these responses.

### Player injuries and self-care

Explicit incoming projectiles test the current player body before the
nearest pre-existing contact. Local rounds skip the shooter. On the grid,
F8 exercises the same intersection and wound code on a short segment.
F6 pauses automatic progression. F9 resets the drill, wounds and equipment.

The player's **Patient** shares anatomical sites, physiology and treatment
with the roster. The inventory camera rotates separately from the actual
player. Its hover ray queries the inspection pose. The view sends one
versioned action on click release. Simulation checks consciousness,
remaining arm function, supplies and mission permission each tick.
Moving the cursor does not change an active self-treatment. World care
still requires the helper to keep looking at the other person.

### Treatment selection

The client combines the current body's available care actions with
permitted equipment access. **interaction.hpp** retains the chosen action
by host, site and action identity. The wheel stays local. The marker follows the posed section and shows
the previous and next actions above and below the active one. The
[world prompt checks](results/ridge-anchors.md) cover visibility,
projection and scrolling. **Space** submits
one request with the current equipment revision. Aiming at another site
or losing the target cancels work. The inventory keeps its own scrolling.

**care.hpp** resolves supplies from the patient's worn containers first,
then the helper's. Pouches use the existing parent chain and transfer
checks. **simulation.hpp** rechecks the trace and permissions during the
action. The roster applies the effect and consumes one supply on completion.
The independent **basicCare** switch grants no looting rights. See
[design and measurements](results/ridge-care.md) and the
[Windows check](WINDOWS.md#treatment-selection).

### Physical capabilities

Every patient derives the same grip, exertion and movement limits from
**physiology.hpp** and **capabilities.hpp**. The player controller,
scripted route, rifle and medical interactions use those limits. Support
is checked under the fore-end while stationary. Restoring a limb's support
does not remove the wound. See [implementation and checks](results/ridge-capabilities.md).

### Injury and recovery

**anatomy.hpp** defines the joint-relative volumes and wound paths.
**soldier.hpp** adds the actual worn coverage and uses the same outer
sections for interaction and impacts. **physiology.hpp** tracks persistent
wounds, function and life state. **actors.hpp** owns a medical component
for each roster slot, validates live handles before applying hits and
publishes the resulting pose and access together. **collapse.hpp** uses
gravity and constrained body points during falls. Once settled the body
stops integrating. A conscious patrol can then pull along its route. The main view, optic and collision
queries use the same pose. See [tests and limits](results/ridge-medical.md).

F6 freezes the scripts, medical progression and reaction timers while leaving collisions
active. F7 suspends all soldiers including their collision and trace
queries. Restoring waits until the player clears all occupied positions. F9
restores the initial state. Replay includes all three controls.

The walker alternates planted feet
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

For the optional Linux graphics suite install Vulkan headers, the loader,
a Vulkan 1.3 driver supporting dynamic rendering, glslang and Cairo.
Run `python3 tests/build.py --vulkan` from the repository root.
`--render` is an alias for the same suite. The [range test](../tests/range_vk.cpp)
saves `build/ridge-vk.ppm` and compares pixels after movement, rotation
and restoration of the initial view. Add `--island` for landscape, forest
and staged Kuusela scene checks.

The suite also builds [scenic](../tests/scenic.cpp) for captures of a
specific mission. Supply the staged package manifest, extra packages
directory, mission ID, output path and width in pixels (256–4096).
Set the eye position in metres, yaw and pitch in radians, then the zoom
factor. With the packaged game under `build/Game`, this command captures
the Kuusela view on Meridia at 1920 × 1080.

```sh
build/scenic build/Game/assets/package.json build/Game/Mods bothnia.explore \
    build/kuusela.ppm 1920 -8199 -41.12 820 -2.72 -0.075 1
```

The initial implementation renders the entire static mesh and uses a
linear obstacle scan. The [grid 4×4](results/ridge-vehicle.md) uses Jolt behind the vehicle adapter.
The scene has no autonomous driving planner, mission scripts, multiplayer, terrain streaming or production
character controller. No hardware performance target has been certified.
