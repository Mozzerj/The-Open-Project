# Ridge follow-up tasks

Open work after the [lighting trial](results/ridge-lighting.md).
These tasks record gaps and ideas for discussion. Research and agree each
change with the owner before implementation.

## Terrain and rendering

See the [integrated 58-stage Koivu plan](KOIVU.md), [weather design](WEATHER.md) and [menu and content proposal](CONTENT.md).

- [x] Owner confirmed the launcher 25 lighting fix.
- [ ] Verify Vulkan presentation, resize, ground stability and lighting against OpenGL. Record native CPU and GPU times and memory on target hardware.
- [x] Owner confirmed Vulkan starts on Windows and approved the first Finland scene.
- [ ] Compare the [Finland drive](WINDOWS.md#finland-winter-drive) with the range
  [noon and dusk checks](WINDOWS.md#lighting-and-motion) on Windows at native resolution.
  Profile edited soil uploads and check tree detail transitions over the full drive.
- [ ] Tune soil response against reference loads and cross-slope tests. Measure repeated
  tile edits and long sessions before extending the trial to streamed maps.
- [ ] Integrate the soil codec with future mission saves and replication. Review
  water, freeze/thaw and terrain editing separately.

## Finland follow-up

- [ ] Check the launcher 28 tree transitions and shadow stability on Windows.
- [ ] Review bogging and recovery with the owner. The BTR currently gets stuck too easily.
- [x] Replace the placeholder BTR and add physical access and ten stations.
- [ ] Review the new proportions, interior clearance, climbing poses and port views on Windows.
- [ ] Collect native 1080p performance logs on the minimum and reference systems.
- [ ] Validate independent network clients and disconnect recovery when sessions are available.
- [ ] Review detailed instruments, intercom, mounted weapons, damage and casualty extraction separately.

## Ground vehicles

- [ ] Run the [Windows course](WINDOWS.md#driving-the-44), including the
  ground check on the affected GPU, and compare timing with Linux.
- [ ] Profile multiple vehicles in one shared world, sleeping and waking,
  collision feedback to pedestrians and cargo, and long replays.
- [ ] Validate differential locking, tyre pressure curves, crash loads and
  safe extraction of an unconscious occupant. Review cabin visibility,
  physical controls, device bindings and sound.
- [ ] Discuss autonomous route choice, tracks, winches, terrain weathering
  and amphibious operation before extending the fixture.

## Verify the current build

- [ ] Check [movement on Windows](WINDOWS.md#advanced-movement), especially
  Ctrl + wheel, free look, grip reach and landing feel.
- [ ] Refine close-up hand and boot contacts and test additional collision
  shapes and moving anchors when those shapes and vehicles are available.
- [ ] Run [doors and cargo](WINDOWS.md#doors-and-cargo) on Windows.
- [ ] Before extending physics beyond the range, compare supported Jolt
  builds with angular sweep protection, test piles and measure longer
  replay sessions. Check moving supports, independent hand contacts and
  reachable handle selection around tight corners.

- [ ] Run the [Windows drill](WINDOWS.md#physical-consequences). Check ledge
  support, interrupted reloads, both arms, crawling, recovery and replay.
  Check [inventory spacing](WINDOWS.md#inventory-layout) at native resolution.

## Casualty movement and treatment

- [ ] Run the [Windows transport drill](WINDOWS.md#casualty-transport).
  Check grid brightness, contact shadows, tight doorways, pose alignment,
  interrupted lifts and waking up during movement.
- [ ] Deferred — research and discuss assisted walking for a conscious
  casualty who can bear some weight. Use one helper and the same rules for
  players and AI in either role. Agree how either character can disengage
  and what happens if the casualty loses consciousness.
- [ ] Revisit one-handed dragging when sidearms are available.
- [ ] Improve crawl direction and hand contact. The patrol can currently
  pull backwards along its fixed route. Verify turns and tight spaces.
- [ ] Improve fracture bending at the actual wound and first-person
  collapse and recovery. Keep visible joints and hit volumes aligned.
- [ ] Connect blast exposure to internal injuries and hearing effects.
  Keep simulation independent of particle count and graphics settings.
- [ ] Define medic permissions, optional facilities and advanced treatment.
  Agree the in-game drug list and effects before adding supplies.

## Equipment, movement and characters

- [ ] Add a sidearm and holster. Test one-handed use, switching, carried
  magazines and retention with either arm unavailable.
- [ ] Extend the current stationary rifle support check to deliberate
  bracing on edges and moving surfaces. Recheck support as either moves.
- [ ] Separate general exertion and long-term fatigue from injury strain.
  Account for load distribution and fitness while preserving chosen
  walking speed. Check breathing feedback and recovery.
- [ ] Replace scripted movement with perception, navigation and decisions
  for combatants and civilians. Test the same wounds on every controller,
  including movement, weapon handling, equipment and treatment permissions.
- [ ] Verify treatment, equipment ownership and recovery from a second
  client when hosted play is available, including joining mid-treatment.

## Visual work deferred by the owner

- [ ] Revisit explosion smoke, debris and terrain materials after gameplay
  work. Keep the particle approach and compare against real reference footage.
- [ ] Add visible wound and bleeding feedback with independent graphic
  detail settings. Confirm identical outcomes with effects disabled.
