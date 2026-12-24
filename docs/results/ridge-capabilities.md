# Shared physical injury consequences · 24 December 2026

The owner approved six stages against master §§4–7, corrections C08–11
and C35, and the [simulation contract](../architecture/SIMULATION.md).
The numbers here are game tuning. The scene currently has the player,
a scripted patrol, a guard and a pre-placed dead soldier.

## Evidence and design

[ACE3](https://ace3.acemod.org/wiki/feature/medical-system) separates
limping, fracture effects and restrictions after treatment. Ridge uses
continuous remaining limb function so a glancing hit and a disabling hit
can differ. [Reforger's damage system](https://community.bistudio.com/wiki/Arma_Reforger:Damage_System)
distinguishes local hit zones and damage handling. Our existing wound
paths and patient are already the authority for location and severity.
A separate player debuff table would duplicate the roster's thresholds.
[Epic's stride warping reference](https://dev.epicgames.com/documentation/unreal-engine/pose-warping-in-unreal-engine)
illustrates matching feet to displacement. Here the player advances gait
by travelled distance and the patrol advances its existing planted
footsteps by a fractional phase. No animation library or new dependency.

## Six stages

1. **Capabilities.** Physiology derives PhysicalCapabilities from each
   patient. The simulation takes a snapshot for the player before movement.
   Roster motion and pose use the same calculation. Grip, reach, standing,
   speed and effort have no faction or input-device branch. Impact and care
   change the patient. The next movement step uses the result.
2. **Mobility.** A weak stance leg shortens and slows the player's stride.
   A patrol spends longer on its injured side. Lost support or severe
   weakness prevents standing. Conscious characters can still turn and
   pull themselves along with usable arms. While pulling, the player frees
   the arms and cannot fire or treat. The patrol resumes its route on the
   ground after settling. The guard's orders remain stationary.
3. **Handling.** The existing carbine transfers to the left if the right
   hand cannot grip. One hand increases recoil and requires support for
   reloads, repacking and fitting changes. A stationary probe below the
   fore-end checks terrain and solid tops. Reload time doubles by advancing
   alternate ticks, retaining the original magazine hand-offs. Moving off
   support cancels the task. An already removed magazine stays removed.
   Loss of both grips prevents transfers, firing and manual care. Equipment
   stays owned and the carbine stays slung.
4. **Pain and endurance.** Injury-related exertion accumulates with activity,
   impaired oxygen delivery and pain. Rest lowers it. Separate onset and
   recovery thresholds avoid toggling sprint on alternate ticks. Sway
   affects the bore, sight and first-person rifle together. No camera
   steering or random spread. This is limited to injury-related exertion.
5. **Poses.** The common rig bends the elbow or knee about the link axis
   and rotates injured hands or feet. Rendering and hits use the changed
   frames. This approximates deformation with rigid segments. The player
   lowers into prone and rises through clearance checks. Soldiers use
   constrained falls and a blended recovery. Inspection retains its stable
   pose for selecting a limb.
6. **Treatment.** A splint stabilises a fracture and may restore limited
   grip or load bearing. Damage remains recorded. Nerve damage and spinal
   loss cannot be bypassed by splinting. Further damage can compromise
   support. Dressings control loss without replacing blood. Seals partially
   improve breathing. Timing, supply consumption and cancellation remain
   in the existing care system.

## Checks and limits

Run `python3 tests/build.py --render` on Linux. The range test mirrors
arm and shin wounds, compares player and roster capabilities, follows a
patrol on the ground, checks grip switching, both reload inputs, interrupted
magazine accounting, conscious immobility, exertion, treatment, the F8 drill
and replay. The GL check samples the displaced dot at the projected bore.
The first interrupted reload test used automatic replacement with a full
magazine. That correctly selected nothing. The test now explicitly chooses
a stored magazine for that interruption. See [Windows checks](../WINDOWS.md#physical-consequences).

For a local comparison against d000556, GCC 14.2 -O2 on Linux EPYC 9V74,
three runs per build, 50,000 headless grid ticks per case, reset every
1,000 ticks and select the rifle on the following tick. Median healthy
step 10.42 → 10.98 µs, with one F8 forearm hit per reset 10.35 → 10.74 µs.
Small shared-host sample during compilation, excluding graphics and replay.
This does not measure a large crowd.

No combat AI, civilian controller, sidearm, assisted walking or general
fatigue system exists in this range. Future controllers must use these
permissions. The patrol uses a fixed route and can pull backwards. The
support probe approximates surfaces and does not solve bracing against
moving vehicles. First-person collapse uses the stance controller to keep
the camera under control. Windows and controller feel remain unverified.
