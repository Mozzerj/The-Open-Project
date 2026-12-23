# Simulation domains

[Design index](README.md) · Proposed contract · §§4–13, 20

Players, AI, editor previews and scripts use the same validated actions. An input source owns intent only. The following boundaries assign each mutable value one writer, even where several systems contribute forces or requests.

| Domain | Owns | Accepts and publishes |
| --- | --- | --- |
| Character | Stance, movement mode, hand use, reach and action progress | Intent and physical capacity → target motion, required contacts, interaction results |
| Physiology | Injury records, blood, consciousness, exertion, fatigue, hearing and morale | Local exposure and treatment → capability limits, symptoms and recovery |
| Equipment | Item ownership, storage, sockets, ammunition and access | Validated transfers → mass distribution, availability and equipment changes |
| Weapon | Operation, readiness, chamber and discharge | Aim, mechanism, magazine transfer and constraints → a discharge with an origin and time |
| Physics and world | Body transforms, constraints, projectiles, impacts and environment | Forces and shape changes → contacts, impulses and revised spatial queries |
| Damage | Resolution of contact, pressure and fragment exposure | Geometry and exposure → ordered inputs to the relevant character, vehicle or structural owner |
| Vehicle | Seats, component function, fuel, power, drive and flight systems | Control leases, servicing, loads and damage → forces, capability and instrument readings |
| Perception and communication | Physical stimuli, delivered observations, communication routes | Geometry, weather, equipment and signals → permitted observations |
| AI | Individual knowledge, plans, squad state and role decisions | Observations and orders → ordinary action requests |
| Mission | Script variables, timers, policy, objectives and permissions | Permitted events and creator logic → commands and permitted UI state |

## Character and interaction

Resolve rebindable actions from keys, mouse, controller, HOTAS and head tracking. Separate free look from aim. Keep the conventional aim relationship, discrete movement speed controls and acceleration. Model intermediate stances, overhead clearance, slopes, sliding, jumping, swimming, falling, knockdown, recovery, resting and collision with people and vehicles. Weight and distribution affect jump, buoyancy, fatigue, noise and handling. Preserve the selected walking speed under load. Physical incapacity can restrict capability. Morale cannot issue a player command.

A look query produces a candidate object, hit point and affordance. The authority rechecks visibility, reach, free hands, posture, permissions and target revision. Reserve required hands and sockets, start the timed action, revalidate at its transfer point and release reservations on completion, interruption or disconnect. Assign hands automatically. Author capabilities for carrying, throwing, dropping, moving and door angle or speed. Use reachable surfaces for climbing and support, including moving anchors. A casualty uses a constrained attachment and pose while held. Release finds a valid supported pose and restores independent movement. No continuous second ragdoll while attached.

Compute anatomical query volumes from the gameplay pose. Distinguish bone, organ, tissue and protective coverage. A contact supplies region, local point, incident direction and resolved severity. Physiology updates individual wounds, blood loss, respiratory and limb capacity, pain and consciousness. Integrate ongoing changes at exact due times with wake conditions. Account for blast trauma and hearing exposure. A conscious incapacitated character retains every action physically possible. Death follows physiological state. Mission logic decides respawn.

Direct body-part treatment checks available hands, supply, role, facility and access. Consume the item at the defined point, then stabilise or progress recovery. Preserve untreated injuries across a save. Distinguish short exertion from fatigue, fitness and strength. Apply environmental exposure, optional food and water, isolation, losses and suppression according to independent mission settings. No sleep requirement. Presentation can suppress graphic detail while retaining necessary functional cues. Hidden-injury feedback, unconscious experience, extra organs and exact treatments remain open.

## Equipment and continuous flight

Use capacity and accessibility for carried items. Store individual ordered magazine contents, belt segments, chamber state, compatible attachment sockets, protection volumes and sling anchors. A reload transfers the old magazine to a valid destination or drops it by choice. An interruption before removal leaves it seated. An interruption after removal leaves a real item in its new location and the well empty. Repacking conserves rounds and order. Keep the current low reload and R binding as defaults in the fixture. Mission policy controls exact HUD information, crosshairs and magazine inspection.

Compute muzzle clearance from the held geometry and current posture. Support ready positions, storage-dependent access time, sight alignment, zeroing, visible and IR attachments, supported rests and deployable bipods. Resolve handling and recoil from equipment and condition. No wear, jams, random faults, overheating, degradation of protection or damage to carried kit.

A discharge creates individually tracked flight states, including each gameplay fragment. Apply the definition's motion model, gravity, wind and drag. Sweep against time-matched geometry and route the resulting surface interaction to the relevant owner. A pass-through or deflection can continue within the remaining step. Guard repeated zero-time contacts with explicit solver progress checks. Separate pressure exposure through the world from fragment intersections. Distinguish physical debris from decorative particles. The range's yellow plate remains a cosmetic test only.

## Vehicles and aircraft

A vehicle definition binds collision and attachment frames, compartments, seat permissions, component dependencies, controls, power sources, stores, sensors and instruments. Instances own mutable state. Compile dependency graphs into stable evaluation order. Solve coupled groups together or use a documented previous-step dependency with a stability test. Equipment and occupant changes invalidate mass, distribution, inertia and required servicing access before the next force solve.

- **Crew.** Choose physical entry or seat interaction by definition. Reserve a seat atomically. Transfer authority for each permitted control group on switch, exit or loss of control. Reject inputs from a prior lease. Validate hatches, exposure, emergency exits, passenger fire, movement inside, view devices, intercom and multicrew roles. Instruments read the same limited sensors as the operator.
- **Ground.** Resolve individual wheels, suspension, automatic transmission, approximate tracks, contact surfaces, pressure, road damage, wading and amphibious behaviour. Send forces to the common solver. Collisions propagate to exposed components and occupants. Local damage can interrupt power, mobility, observation, fuel or mounted equipment. Model leaks, bounded fire spread, suppression, ammunition events, recoverable wrecks and external storage.
- **Mounted systems.** Use constrained mounts, stabilisation, loading roles, ammunition slots, fire control, warnings and protection systems. Evaluate sensor-specific visibility and compatibility. Use the common discharge, damage and supply paths. External equipment can be removable or damageable under vehicle rules.
- **Flight.** Accumulate forces per aerodynamic surface and rotor at local airflow, including wind, turbulence, density, ground interaction and rotor state. Exercise stalls, spins, vortex ring state, autorotation, changing balance, transonic effects and structural limits. Account for engine type, electrical and hydraulic dependencies, tank draw, stores and drag. Assist modes and flight controls translate accessible inputs to actuator demands. Physical operating conditions and damage cause failures.
- **Aircraft operations.** Preserve simple startup, ordinary taxiing, individual gear, brakes, moving platforms, carrier-compatible constraints, navigation, autopilot, cockpit displays, warnings, radar, optical and infrared observations, countermeasures and role-specific controls. Validate station compatibility, mass, door clearance and physical release. Jettison is excluded. Support damage separation, forced landing, equipped ejection and controllable parachutes, transport, sling loads and in-flight refuelling. Reconnaissance and attack drones use the same applicable capabilities. Naval extensions can add hulls and platforms. Base boats are excluded.

## AI, observations and communications

1. Index potential stimuli using spatial bounds and due arrival times. Test field of view, physical occlusion, atmospheric effects, camouflage or sound propagation as applicable. A renderer visibility flag cannot answer these queries.
2. Record source, timestamp, estimated observation, uncertainty and recipients. Retain last-known observations without a live pointer to the hidden actor. A contact can update through sight, hearing or a successfully delivered report. Evaluate headset, interior, equipment and radio route permissions before delivery.
3. Let rule-based individual controllers evaluate feasible actions against needs, skill, morale, orders and known threats. Use interruptible action sequences for cover, building use, casualty care, ammunition, resupply, movement, communicating, gestures and operating every supported vehicle. Event wakes and fixed decision deadlines apply regardless of observer distance. Never lower distant decision quality.
4. Plan over linked terrain and interior regions with capability-specific traversal, local obstacle avoidance, dynamic cover and invalidation after changes. Never feed hidden opponents through the path or threat service. Validate movement at execution. AI requests the same controls as a human.
5. Squad leaders maintain shared reports, assignments and formation state. Define succession when a leader is lost. Support individual and group orders, defence, patrol, attack, withdrawal, transport and assistance requests. A mission may enable a higher commander with incomplete knowledge. Human recipients retain agency. Conventional, insurgent and civilian profiles share the interface. Civilian routines can react to danger. Mods may replace decision logic behind the same observation and intent boundaries.

**Counterexample test.** Move an unseen unit behind a closed structure, disable its communications and relocate the observer camera. AI must retain only previous observations until a valid stimulus arrives. Open the door or deliver a report and record which individual learns what and when. Repeat with no human participants and with graphics disabled.

## Logistics and engineering

Resources exist as items, containers, tanks and physical stores. Fuel is a single resource across independently tracked tanks. Vehicle ammunition boxes need compatible physical slots. General cargo volume rules and heavy handling remain open. A facility grants service capabilities and connection points. It has no abstract building inventory.

Use the same reservation and transfer protocol for carried loads, crates, pallets, supply drops, AI deliveries, hoses, cans, compatible rearming and mission-permitted proximity service. Validate lifting capability and heavy aircraft service-site requirements. Repair by section with time, equipment, role and workshop policy. Spare parts exist without mandatory component-specific tools or parts. On interruption release reservations and retain exactly the quantity already transferred.

Construction previews query support, occupied space and access. Revalidate before consuming materials. Commit foundations, obstacles, trenches, bridges, field sites, powered facilities and infrastructure into normal collision, terrain, navigation and persistence. Support digging, placement, detection and clearance capabilities, dismantling and permitted material recovery. Missions define costs, supply generation, objectives, reinforcement, currencies and commander workflows through the API. No compulsory economy, capture rule or campaign.

**Invariant tests.** Race two crew changes, remove a carrier mid-action, interrupt transfers around each commit point, load a damaged aircraft, change the wind and disable every optional visual. Verify conservation, unique occupancy, stable control ownership, causally correct forces and identical injuries across host modes.
