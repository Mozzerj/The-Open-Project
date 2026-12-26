# Phase 7 · Vehicles, aircraft and mechanical systems

26 December 2026 · Research record. [Master Design v2 §7](../MASTER_DESIGN.md) includes all six recommendations, seven follow-up decisions and the owner’s clarification on independent part and section destruction. No implementation or dependency change is authorised.

## The experience to test

A crew boards an eight-wheeled carrier through a side door. Someone walks to the driving position while a passenger loads a crate. The extra mass changes how the vehicle crosses a soft verge. After damage, the engine still runs but the drive to one axle fails. A crew member checks the fault and the team recovers the carrier. A save during recovery must preserve the crew, crate, failed connection and tow. A community vehicle should pass the same test with different doors, seats and driven axles.

## Current evidence

At `4482cd4f`, [ground physics](../../src/range/vehicle.cpp) uses Jolt wheeled vehicles and updates mass properties for payload. [Crew interactions](../../src/range/crew.hpp) already distinguish walkable cabins from seat access. Keep these behaviours under test.

[Vehicle state](../../src/range/vehicle.hpp) has ten seat slots and four fixed station roles. [Cabin access](../../src/range/cabin.hpp) assumes two side portals and two front hatches. [Placement](../../src/range/content.hpp) limits a world to 64 vehicles. These are current constraints, not design limits. Review storage, collision, networking and saves together before removing them. The [helicopter preset](../PACKAGES.md#power-and-geometry) demonstrates unloaded component connections only. It cannot validate flight.

## Research applied

| Source | Useful lesson and boundary |
| --- | --- |
| [Jolt samples](https://github.com/jrouwe/JoltPhysics/blob/master/Docs/Samples.md) | Keep the existing suspension and drivetrain path as a baseline. Test contact accuracy and cost on soft terrain before changing it. |
| [Epic modular vehicles](https://dev.epicgames.com/documentation/unreal-engine/chaos-modular-vehicles-overview?lang=en-US) | Separate the function of connected parts from how they are drawn. Only explicitly breakable sections need independent motion after destruction. |
| [Bohemia vehicle configuration](https://community.bistudio.com/wiki/Arma_Reforger%3ACar_Creation/Prefab_Configuration) | Describe seats and access in content. Our walkable interiors additionally need reachable paths between them. |
| [Microsoft aircraft geometry](https://docs.flightsimulator.com/msfs2024/flighting/samples-tutorials/tutorials/tuning-the-flight-model/geometry/aircraft-geometry/) and [rotor variables](https://docs.flightsimulator.com/msfs2024/flighting/programming-apis/simvars/helicopter-variables/) | Define aerodynamic geometry separately from art. Distinguish input assistance from the forces acting on the vehicle. |
| [JSBSim model functions](https://jsbsim-team.github.io/jsbsim/classJSBSim_1_1FGModelFunctions.html) | Evaluate data-driven propulsion, mass balance and flight behaviour against familiar references. No second physics engine selected. |

## Recommendations for review

1. **Build by function.** Use the shared component editor. Start from a preset or an empty definition. Connect tanks, engines, transmissions, wheels or rotors and supporting electrical, cooling and hydraulic systems. Expose named inputs, outputs, units, operating limits and failure effects. Catch incompatible links during authoring. Preview under load and identify where power stops. Add art later by binding collision, anchors, moving parts and damage volumes. Keep one owner of motion and mass.
2. **Crew and control.** Define entrances, interior paths, hatches, stations, sight lines and controls per vehicle. A car can offer direct seat entry. In a walkable carrier, open the door, enter and reach the seat. Require a usable route for changing places and fast emergency exits. Respect injuries, occupied hands and clearance for everyone. Each control group has one current operator. Allow explicit handover, authorised copilot takeover and orders to AI crew. Reject stale input after a transfer. Keep keybinds, simple interiors, equipped intercom, optics and instrument displays.
3. **Mobility.** Use independent suspension, automatic shifting and shared surface conditions. Approximate track contact across supported lengths without simulating every link. Ground pressure, load distribution, wheel slip and terrain history matter. Test passable mud separately from a genuine bog. Support wading, amphibious capability, towing, trailers and winches by configuration. Maintain the same outcomes off camera.
4. **Damage and repair.** Use local armour coverage, component condition and dependencies. Crew injury depends on position and exposure. Leaks, fire, damaged lights, sensors and impaired controls have specific effects. Use local body deformation and allow selected major parts to detach on destruction. Avoid random failures and routine dismantling. Field work can restore limited function to damaged sections. Reserve severe reconstruction for an appropriate site by default. Allow mission overrides, generic repair resources and recovery of persistent wrecks. No mandatory component-specific spares.
5. **Cargo and servicing.** Combine ordinary capacity with typed mounts for ammunition boxes, tools, fuel cans and other dedicated items. Use physical anchors for large loads and transported vehicles. Count each item once at the correct location. Support physical and mission-permitted proximity servicing. Allow suitable sites to handle heavy loads without requiring a crane minigame. Retain universal fuel with individual tanks, compatible stations, loader roles, mounted system limits and vehicle-specific sensors.
6. **Flight and controls.** Keep start and stop simple and ordinary taxiing. Use shared flight behaviour for keyboard, controller, HOTAS and AI. Assistance adjusts control inputs. Model local airflow on individual surfaces, rotor behaviour, stalls, balance, weather, external drag, structural damage and forced landings. Retain ground effect, vortex ring state and autorotation. Keep distinct engine types, landing gear, aircraft-specific avionics, autopilot, remote stations, transport, sling loads, refuelling and equipped ejection. Include drones. Preserve moving platform support for mods. Keep external store jettison and official boats excluded.

## Choices for the owner

- Allow one person to play with AI filling authorised vacant roles by mission setting. Keep a crew requirement for tasks that physically need another person.
- Show symptoms immediately. Let inspection locate a failed section. Reserve exact internal numbers for onboard instruments that provide them or authorised Creator diagnostics.
- Let wheels and doors separate when destroyed where supported. A broken track can disable that side without simulating loose links.
- Use mounted storage for dedicated cargo and secured positions for large cargo. Keep ordinary items inside containers instead of simulating every loose item.
- Offer optional generic repair materials to improve field repairs. Missions may change costs, roles and sites. Exclude routine aircraft ground-service procedures beyond ordinary taxiing and agreed servicing.
- Prefer an assisted default with optional direct control. Keep physical limits, damage and installed onboard stabilisation consistent across modes. Let missions restrict assists.

## Evidence needed before adopting implementation choices

Compare the stock carrier to a mod equivalent and a different cabin with more than ten seats. Exercise more than 64 vehicles, an occupied station during disconnect, two people claiming one seat, obstructed exits, an injured operator, and a save while towing. Check cargo and mass conservation. Test hard ground, ordinary mud, repeated passes and deep bogs with the same inputs. Check aircraft balance with moved cargo, a powered and unpowered rotor and a damaged surface. Compare headless and hosted results. Measure tick time, memory and completed work against §2. Flight, networking and scale need their own evidence.
