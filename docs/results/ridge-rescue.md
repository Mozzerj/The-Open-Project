# Casualty transport and grid lighting · 24 December 2026

The owner approved the ten stages and X for emergency release. Master
v0.3 §§5–6, §11 and C12 require shared rules and an attached patient.
[Simulation](../architecture/SIMULATION.md) requires permission checks,
automatic hands and a supported release.

## Decisions and evidence

- The screenshot showed a dark floor and conspicuous light rectangles.
  The projected mobile shadow pass selected the depot surface on the
  grid. It now evaluates the same grid material in both passes. The
  grey floor has reduced contrast, fading metre marks, stronger five-metre
  lines and a separate ambient setting. Keep the existing depth test
  with a real occluder. The new colour comparison checks the patch
  underneath a case and exact restoration after removal. See
  [Microsoft on shadow artefacts](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps).
  The full darkness in the Windows image did not reproduce on Mesa.
- [ACE3 dragging](https://ace3.acemod.org/wiki/feature/dragging) and
  [its configuration](https://ace3.acemod.org/wiki/framework/dragging-framework)
  separate dragging, lifting, reach and actor eligibility. The
  [Carry Wounded Reforger mod](https://reforger.armaplatform.com/workshop/6A9EBB9A55C48A1D)
  provides a comparable shoulder carry. This project also allows conscious
  injured participants to agree or decline. Their life state stays live.
- [Epic's motion warping](https://dev.epicgames.com/documentation/unreal-engine/motion-warping-in-unreal-engine)
  illustrates aligning movement to a changing target. Ridge already has
  limb solvers, collapse samples and shared anatomical frames. Using those
  keeps the pose queryable on a headless host. Treating the casualty as a
  cargo box would lose limb contacts. Simulating a second free ragdoll
  throughout would conflict with C12.

## Runtime

1. The grid fix lives entirely in the shader. The authored colour,
   line filtering and attenuation now match under projected shadows.
2. RangeState owns Rescues. Each pair reserves two existing hosts.
   Roster commands also match the live entity handle. Reset clears links.
3. Aim, distance, health, hands, stance and inventory revision are checked.
   A torso, shoulder or covering gear can be targeted. Dead and unconscious
   patients of either side need no response. A conscious injured local
   character can accept or refuse via the existing selector. A friendly
   scripted soldier cooperates by default. Other conscious soldiers require
   a positive order. Requests expire after five seconds.
4. A drag takes 140 ticks to establish. The helper crouches, holds the
   upper torso and backs away. Feet sample the ground.
5. A shoulder lift takes 460 ticks. The rifle slings automatically. Both
   modes reserve both hands. The initial load model assumes a 78 kg body
   plus the existing mass of both equipment sets. Load and capability
   affect speed and exertion. No sidearm exists yet.
6. The pose interpolates from the actual hit rig, follows the carrier,
   and feeds rendering, hits and treatment. The passenger retains the
   inventory host, patient and ongoing physiology. Waking never silently
   breaks a grip. X requests lowering for a conscious passenger.
7. Validate the combined step including yaw against terrain, scenery,
   moving cases, panels and other bodies. Reject blocked motion. Check
   alternate landing directions. Lower over 60 or 145 ticks. Emergency X
   or lost grip releases immediately and restores collapse simulation.
8. Injuries and bleeding continue. A third character can treat a visible
   limb during transport. Recheck sight, supply, wound and reach until
   the final transfer. Losing reach cancels the work.
9. MotionOrder and the player selector enter the same rescue step. A
   controller can issue both kinds of request and consent. AI planning,
   evacuation destinations and assisted walking remain separate work.
   The owner excluded two-person carrying and stretchers.
10. [Launcher 20](../WINDOWS.md#casualty-transport) reuses the existing
    corpse and adds F5 on the grid for a wounded guard west of spawn.
    F9 restores the scene. The drill does not duplicate the soldier.

## Checks and limits

Range regressions cover drag, lift, obstruction, an interrupted pickup,
both directions of player and guard interaction, guard and patrol, consent,
wake-up while attached, continued blood loss, third-party treatment,
interrupted treatment, release, equipment identity, stale selection,
reset and replay. Visual checks used offscreen Mesa in first and third
person. Windows controls and GPU output still need the hardware drill.

GCC 14.2, Linux, -O2, no presentation or replay recording. Three runs of
10,000 grid ticks after 500 warm-up ticks, standing still beside the same
casualty. Median cost was 5.17 microseconds idle, 26.06 while holding a
drag and 23.86 during a shoulder carry. These are small range measurements.
Larger populations and multiplayer remain unmeasured.

Collision checks use sampled anatomical points. Close hand contacts, bulky
equipment, extreme turns and uneven landings can still clip. Release checks
a finite set of directions. Very confined spaces can prevent a lift. The
existing local controller and roster still have different rendering and
free movement paths. While attached they use the same transport, contact
and release logic. The scripted guard and patrol do not initiate rescues
on their own.
