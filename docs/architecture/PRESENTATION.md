# Presentation and effects

[Design index](README.md) · Proposed contract · §§2–7, 10–12, 15, 20

**Effects is a first-class client system.** It owns the visual lifetime of instances, their binding to a surface or source, their local quality and their contributions to render passes. It has no authority to injure actors, spread fire, open doors or decide whether someone can see. Rendering owns device resources and draws submitted batches. Audio owns sound instances. Animation consumes pose state and contact facts independently.

## Records across the boundary

| Record | Producer and contents | Lifetime |
| --- | --- | --- |
| Contact fact | Solver supplies event key, time fraction, world position, normal, incident vector, surface, magnitude class and permitted feature reference | Immutable, once per resolved contact |
| Discharge or explosion fact | Authority supplies key, cause, time, origin, orientation, definition and presentation seed | Short-lived, with separate visual and acoustic expiry |
| Persistent field | Environment supplies stable ID, revision, shape, samples, start time, evolution and affected channels | Updated until explicitly removed. Included in baseline and save |
| Pose input | Character supplies time, action phase, anchors, joint constraints, injury limits and local contact response | Interpolated snapshots with authoritative gameplay joints |
| Visual instance | Effects owns instance key, definition version, birth, expiry, binding, seed and local integrator state | Released on expiry, cancellation or epoch change |
| Draw packet | Effects submits camera-independent bounds, transforms, material handles, particle parameters, light and decal requests | Read-only until frame fence |
| Sound arrival | Acoustic service supplies permitted path, source position or direction, emission time, travel time, band gains and environment | Scheduled once per valid path and listener |

These are logical fields. Remove sensitive references before replication. Give permitted facts their own client-safe identifiers where exposing a global sequence would reveal unrelated activity. Resolve versioned definitions into compact handles. Avoid coupling event type ordinals to shader constants.

## The explosion path

```mermaid
flowchart TD
    Cause[Validated cause] --> Solve[Resolve gameplay]
    Solve --> Changes[Pressure, fragments and damage]
    Solve --> Medium[Fire, smoke and obstruction]
    Solve --> Fact[Explosion occurrence]
    Fact --> Filter[Commit and filter]
    Filter --> FX[Client effects]
    Fact --> Sound[Acoustic propagation]
    Medium --> Visible[Shared visibility queries]
    Visible --> View[Player and sensor views]
    Visible --> AI[AI perception]
    FX --> View
    Sound --> AI
    Sound --> Routed[Permitted arrival]
    Routed --> Mix[Listener mix]
```

Physical results and acoustic stimuli are computed by the authority before disclosure. The diagram groups the shared occurrence by purpose. Only the permitted client projection reaches effects and playback. A scripted cosmetic test may request a presentation cue without entering the damage or AI stimulus path. The range plate uses that exception through a fixture rule. No shader, surface number or incoming client cue can manufacture gameplay damage.

A definition selects curves and emitters from event family, surface and environment. A dry ground blast can produce a brief irregular flash, local illumination, expanding soil jets, falling fragments, low drifting dust and a rising smoke column. Wet ground, a hard wall and an enclosed space use appropriate different responses. Orient ejecta to the surface and incident vector. Use gravity and depth-aware contact for small visual debris. Sample local wind, vehicle wakes and rotor wash over time. Vary the detail by stable seed. Avoid a fixed spherical fireball, a permanent orange glow or a uniform expanding ring. Evaluate reference frames at ignition, early decay, peak dust and dissipation.

**Physical ownership.** Large fragments with collisions are normal world bodies. Fire propagation has explicit fuel, space and update limits under simulation policy. A gameplay obscurant uses a world-space field, initially trialling sparse cells local to active plumes. Store a revisioned density and motion field. Integrate attenuation through each line of sight with channel-specific responses. Use the same field for AI, day optics, PiP, night vision and applicable sensors. Replicate sufficient density and bounds before dependent views become valid. Keep committed obscuration or conservatively mask missing regions until refreshed. Never reveal a hidden actor while awaiting an update. Compare sampled transmittance and detection outcomes across settings. The exact field resolution and tolerances require evidence.

## Instance processing

```text
on committed batch
    discard stale epochs and duplicate keys
    apply field revisions and removals before dependent cues
    for each permitted cue, resolve definition and calculate age
        reconcile any predicted instance by action sequence
        start each surviving emitter at its actual age
        enqueue sound independently of visual visibility
once per presentation step
    update bindings, sample environment and retire expired instances
    collect bounded immutable draw packets and independent light requests
for each view
    cull and batch visible packets, evaluate depth and composite
```

A world hit stays fixed after its source despawns. A moving-surface decal stores local coordinates and generation. On invalidation retire it or freeze the last position according to its definition. An attached trail detaches and decays when its source disappears. Reset invalidates all bindings, scheduled sounds, predictions and light requests. A late packet may have a fully expired flash and a still-pending sound. Use elapsed simulation time, not frames since receipt. A paused world freezes effect age. Jumps to a new world rebuild from its baseline.

Keep a per-consumer cursor or independent queue for each committed batch. Expiry, acknowledgement and bounded retention govern reclamation. Do not scan every shot since spawn. Size pools from peak arrivals over the longest live interval, emitter fan-out, projected pixel coverage and measured cost. For example, 40 cosmetic contacts per second lasting 1.2 seconds need 48 simultaneous source slots under steady arrival before burst headroom. This example sets no weapon or shipping limit. A pool under pressure can reduce minor sparks, merge coincident cosmetic dust and prioritise nearby visible transient lights. Count each reduction. Never evict the underlying gameplay field or discard a pending transfer, hit or state revision.

## Frame construction

Sample a pair of permitted snapshots, predict the controlled body, interpolate remote motion, evaluate the shared skeleton and build view-specific visibility lists. Discontinuities, teleports and ownership changes reset interpolation. Anchor first-person eyes to the same physical body as other views with stable camera control. Mission policy controls third person. Resolve masks for camera clipping without deleting collision or creating a second combat pose.

Candidate raster sequence on native resolution hardware

1. Gather terrain and object detail using view error, frustum and conservative occlusion. Keep a valid terrain fallback and gameplay-relevant silhouettes. Upload changed instance ranges. Reuse scene data for the optic and main view.
2. Build shadow lists and bounded screen-region light lists. Include building lights, headlights, flashlights and concurrent blast illumination. Apply quality settings to shadow detail and secondary reflections on water, glass and metal.
3. Draw opaque depth, low-poly materials, surface detail and decals. Shade with time-of-day light. Composite sky, haze, weather, volumetric clouds and fog with the applicable visibility field.
4. Composite transparent particles against scene depth, including soft intersection fades. Bound overdraw by coverage and importance. Apply sensor response to relevant surfaces and effects. Night vision uses available illumination. Thermal views use appropriate emission and occlusion inputs. Neither may bypass sensor limitations.
5. Render the magnified view with its own projection, depth and visibility. Composite the lens and permitted instruments, then UI. Never advance a particle twice because two cameras saw it.

Use the same [Vulkan 1.3 renderer](../../src/range/vulkan_renderer.hpp) for the game, live menus and [offscreen tests](../../tests/range_vk.cpp). Keep graphics API types out of simulation. For visual comparisons, hold the mission, camera, time, weather, settings and frame contents fixed. Check motion and camera return as well as still frames. Keep target hardware timing separate from software rendering results.

Separate resource creation, upload, per-view submission and retirement fences. A lost device rebuilds from immutable assets and the latest permitted snapshot. No ray tracing or reliance on upscaling for targets.

## Motion and pose

Start with authored locomotion and action clips on a semantic skeleton. Solve root and stance, terrain contact, foot locking, low-clearance posture, bracing, weapon or tool anchors, hand and ladder IK, localized response, gaze and expression. Reconcile competing constraints by physical reach, hand occupancy and action priority. An unreachable grip returns an action failure or adjusted posture. Avoid stretching a bone to conceal an invalid pose.

Evaluate all gameplay-relevant joints on the authority before queries. Present the same anchors in every view. Decorative eye motion, pouches, sling motion and facial detail may scale independently. Blend overlapping hit envelopes by joint and decay with a bounded displacement. Preserve planted contacts where physically supported. Injury changes long-term motion separately from a short response. Support limping, occasional free-hand protection, crew acceleration, gestures, speech and procedural recovery. Transition to physical ragdoll only in applicable falls or incapacity. Settle, find clearance, match a recovery clip and resume controlled motion. Retarget by validated skeleton roles and grip frames. Check custom proportions.

## Sound and voice

The simulation schedules audible stimuli from emissions and traversable paths. Sample geometry, doors, room portals, terrain, forests, vehicle interiors and weather. Separate muzzle report, passing crack, impact, boom and environmental tail. Derive listener arrival from emission time plus travel time. Subtract elapsed network time once. Re-evaluate routing for continuous sources. Use material filtering, spatial direction, early reflections and environment tails. Continuous vehicle loops follow load, damage, RPM, rotor and airflow. Footsteps use actual foot contacts, footwear, surface, pace and carried load. Ambience consumes weather and activity data.

Route proximity speech using whisper, normal or shout range and physical audibility, including nearby enemies. AI receives a permitted sound stimulus independent of playback volume. Voice activity drives lip motion. AI speech uses faction-appropriate content. Native radio controls select equipment, channels, simultaneous networks, relays and mission complexity. Validate range, terrain, interference, configured access and in-game encryption settings, prevent relay loops and apply degradation. Intercom requires installed capability. Map marker distribution follows the selected network. Hearing damage, headsets and ear protection alter relevant exposure and output. User mute affects playback only.

Reserve voices by importance, virtualise low-priority loops with their playback cursor and record saturation. A missing output device cannot change AI hearing. Exercise two simultaneous blasts, rapid ground hits, a moving listener, occlusion changes, late delivery, reset during a delayed sound, mute and zero optional particles. Check each live light and instance independently, with PiP on and off.
