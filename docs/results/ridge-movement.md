# Advanced movement · 24 December 2026

The owner approved stages 1–6 and their controls. See the
[simulation](../architecture/SIMULATION.md), [world](../architecture/WORLD.md)
and [presentation](../architecture/PRESENTATION.md) contracts. Relevant
master sections are §§4–7 and 11, with C08, C12 and C36. Assisted climbs
remain open under O30. There are no new libraries or assets.

## Evidence and decisions

- [Arma 3's field manual](https://community.bistudio.com/wiki/Arma_3%3A_Field_Manual_-_Infantry_Controls)
  illustrates stance adjustment and independent head movement. Ridge
  preserves Ctrl crouch, Z prone and the wheel's interaction role.
- [Reforger's environment metrics](https://community.bistudio.com/wiki/Arma_Reforger%3AEnvironment_Metrics)
  distinguish vaulting from climbing. Ridge measures the near lip, depth,
  height, remaining grip and load. The [Reforger slope fix](https://reforger.armaplatform.com/news/update-may-11)
  motivates an explicit traversal request. Tap V jumps on release. Holding
  for 18 simulation ticks requests one crossing, even when rejected.
- [Ground Branch's movement notes](https://www.groundbranch.com/2026/11/build-update-069/)
  describe camera transition problems. [Epic's motion warping](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-warping-in-unreal-engine)
  demonstrates target alignment. Here a fixed-step path and measured
  contact targets feed the existing joint solver. Rendering cannot decide
  where the character lands.

## Ownership and limits

1. CharacterMotion provides the controller for local input and roster
   orders. The walking cylinder retains stair and wall behaviour. Extra
   volumes check torso, head, prone legs and pack during traversal.
   Regular movement checks new prone and pack obstructions. These are
   approximations. Turning in tight spaces can still cause clipping.
2. Nine target heights span 0.28–1.78 m. Ctrl + wheel selects one.
   Head offsets affect the view, hearing and gaze interaction. Aim and
   travel stay in the body frame. Moving under a lintel can lower the
   character to a crouch. Entering a crawl space requires deliberate input.
3. A forward query finds static box faces in reach and rejects unsupported
   corners. The candidate path has 49 clearance samples, including start
   and landing. It checks support, remaining grip and occupancy while
   moving. Loss of support or grip releases the last valid position to
   gravity. Collision geometry must describe a usable top surface.
4. Low steps, narrow vaults, wide mounts, open windows and controlled
   descents share that path. One hand can cross the low rail. High climbs
   require both. The scripted patrol can try a crossing on a blocked
   route. The guard holds position unless ordered. The placed casualty
   remains dead. The range has no general AI planner, civilian controller,
   multiplayer or moving platform system. Tests can inject roster orders
   directly. Live replay currently records local input and scripted actors.
5. The pose solver uses the lip to aim palms and stagger foot placement.
   Weapon use and equipment work are suppressed during the crossing.
   The simple procedural transitions still have approximate finger contact,
   limb reach and slinging. Tall edges and oblique approaches need more
   visual tuning. Narrow or angled faces can be rejected conservatively.
6. Terrain gradients govern sliding. A steep bank forces a low recovery.
   Landing speed, stance and load determine impact, temporary loss of
   footing and lower-body injury through the common patient. This is a
   stance-based fall response. Incapacitated roster bodies still use the
   constrained fall rig. Landing values are provisional game tuning.

## Checks

Run `python3 tests/build.py --render`. The movement cases cover nine
heights, free look, ducking, all five crossing types, occupied landings,
a removed sill, lost grip, pack clearance, load, patrol vault, guard order,
sliding, landing injuries, blocked firing, held input and replay.
Offscreen OpenGL checks compare repeat window frames and an independent
head turn. Also reviewed first-person and observer frames on Mesa.
[Windows input and feel](../WINDOWS.md#advanced-movement) remain untested.

The initial bench regression showed automatic ducking could force prone.
It now stops at low crouch. An early descent test caught insufficient
clearance for a pack behind the character. The ledge search now spans
the support footprint. The first rail test started inside a neighbouring
bench post. The approach was moved into clear space.

Compared with 91efbc3 on Linux, GCC 14.2 -O2, EPYC 9V74, three alternating
50,000-tick headless grid runs per build with a reset every 1,000 ticks.
Median healthy tick 9.66 → 9.89 µs. With one forearm drill per reset,
9.40 → 10.36 µs. These are idle range costs on a shared host during
compilation. They exclude rendering, large rosters and traversal bursts.
