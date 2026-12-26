# Phase 8 · Physics, destruction and terrain

26 December 2026 · Discussion draft. [Master Design v2](../MASTER_DESIGN.md) governs Phases 1–7. Individual parts and sections can already separate under the approved design. The methods and gameplay defaults below await review. No dependency or implementation change is authorised.

## What should happen

A carrier loses a wheel, breaks a fence and comes to rest against a damaged building. One portion of the roof falls. The rubble blocks the road, so AI reroutes. A recovery crew moves the obstruction. A late joiner or resumed campaign sees the same open route, wheel, wreck and ground marks. This must work with a community map and vehicle.

## Existing evidence

At `8c66957a`, [object handling](../../src/range/object_physics.hpp) and [Jolt vehicles](../../src/range/vehicle.cpp) already solve different parts of physical interaction. Vehicle condition influences drive and grip. [Structure placement](../../src/range/structure.hpp) supplies boxes for rendering and collision. The existing [collapse code](../../src/range/collapse.hpp) concerns characters. I found no general building support or aircraft section separation system in these paths.

[Soil](../../src/range/soil.hpp) already stores sparse changes and separates collision edits from other revisions. [Material lookup](../../src/range/soil_map.hpp) currently names twelve surface types. Test a new creator-defined material through the public catalogue before treating extensibility as complete. [Effects](../../src/range/effects.hpp) owns client particles. Gameplay visibility and fire state must survive changes to particle settings.

## Research and recommendations

### 1. Shared physical behaviour

[Jolt's architecture](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Architecture.md) supports active and sleeping bodies. Keep Jolt as the baseline. Give movable bodies mass, inertia, friction and stable collision shapes. Sweep fast objects against thin obstacles, account for rotation, support stacking and preserve motion during transfer. Use constraints for hinges, springs, ropes, winches and sling loads. Wake objects when a support, terrain, attachment or force changes. Share query results across characters, AI, vehicles and construction. Require physical equivalence at any viewing distance.

### 2. Damage by section

[Epic's fracture authoring](https://dev.epicgames.com/community/learning/tutorials/yrXz/unreal-engine-chaos-destruction-geometry-collections) and [Chaos performance guidance](https://dev.epicgames.com/community/learning/tutorials/KWeX/unreal-engine-a-tech-artist-s-playbook-for-chaos-performance?source=ZG3) describe grouped pieces and breakable connections. Let creators mark meaningful sections or generate editable divisions during content preparation. Keep intact sections together until they separate. Permit local deformation before a break. Reserve free-form cutting for a demonstrated need.

Keep physical attachment distinct from a functional link. A damaged cable can stop an actuator while the part stays attached. If an outer wing separates, any attached control surface follows it unless previously lost. Transfer the appropriate mass and motion once, update collision and surviving flight forces together, and avoid duplicating child parts. Reuse the same separation rules for doors, wheels, trees, bridges and structures. Each affected system owns its consequences.

### 3. Local damage and collapse

[NVIDIA's Blast stress solver](https://nvidia-omniverse.github.io/PhysX/blast/docs/api/extensions/ext_stress.html) illustrates a more detailed option for stress across connected pieces. Start with authored supports and local failure rules. Recheck affected connections after damage, construction or excavation. A breached wall can leave a usable opening. A floor may lose support while the next room survives. Allow complete collapse if support is lost throughout. Validate spans, alternate supports, partial overhangs and foundations. Connectivity alone cannot determine whether a remaining support can carry the load. Only trial a more expensive solver if representative cases fail.

### 4. Rubble that still matters

Simulate consequential debris while moving. Keep settled pieces as sleeping collision shapes. Combine them only after measurements show a benefit and tests preserve gaps, footing, obstruction, cover and later movement. Let cosmetic chips and glass particles expire. Preserve moving and settled pieces across saves, including detached cargo. Avoid creating a physics body for every visual fragment.

[Epic's navigation guidance](https://dev.epicgames.com/documentation/unreal-engine/overview-of-how-to-modify-the-navigation-mesh-in-unreal-engine?lang=en-US) distinguishes blocking an old route from creating a new walkable surface. Invalidate affected routes immediately. Rebuild only changed navigation areas. Recheck physical clearance before using a new opening. Restore access when rubble is moved.

### 5. Materials and deformable terrain

[Project Chrono's terrain models](https://api.projectchrono.org/development/vehicle_terrain.html) demonstrate local soil deformation and incremental updates. Keep our sparse terrain path and compare outcomes before considering another library. Let authors derive materials from editable presets. Use only relevant properties such as grip, compaction, drainage, break response and buoyancy. Avoid a universal material solver.

Store physical height edits for ditches, trenches, craters and damaged roads. Temporary cover and moisture evolve independently under §5. Use separate solid geometry for tunnels, bunkers and overlapping levels. Preserve separate visual and physical crater controls. Decorative depth must never create invisible cover. Publish consistent changes to contact, AI and rendering including tile seams. Allow deep water, submersion and water resistance without requiring detailed waves.

### 6. Environmental effects and persistence

Keep pressure, individual gameplay fragments and cosmetic particles separate. Account for obstruction and enclosed spaces. Limit fire spread by material, local conditions and mission settings. Use shared smoke density and wind for gameplay visibility with sensor-specific responses. Graphics settings control presentation only. Save active hazards and support changes, and replicate authoritative outcomes. Scale cosmetic detail first. Expose explicit mission policies for debris retention without silently deleting important obstacles.

## Open decisions and suggested defaults

1. Offer automatic editable break sections plus manual authoring. Use smaller sections around openings and control surfaces.
2. Permit local breaches large enough to see or move through according to actual clearance.
3. Allow excavation to undermine structures only where their defined supports lose contact.
4. Allow vehicles and suitable equipment to push or clear movable rubble, trees and detached components according to mass and available force.
5. Give materials a defined diggable depth. Require suitable equipment for hard ground. Keep tunnels and overhangs as authored geometry initially.
6. Allow limited local fire spread by default. Let missions disable spread or enable wider vegetation fires with explicit performance budgets.

## Checks before implementation approval

Compare a control surface lost alone, an outer wing lost first and the same losses in reverse order. Check remaining mass, inertia, controls and attached contents. Repeat during a save and across a network handoff. Test a fast moving object against a thin moving door, a stack losing support, and a passenger walking during a turn. Compare partial and complete building collapse, blocked and reopened routes, soil edits on tile edges, water entry and fire in dormant areas. Run with a distant camera and a late joiner.

Measure peak active bodies, contacts, sleeping and waking cost, navigation rebuilds, tick spikes, memory, save growth and network traffic at equal completed work. Compare official and mod fixtures and a headless run. Existing regression passes do not certify these scenarios.
