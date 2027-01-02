# Portable player and content creator

## Local ground tests

Use [flightstudy](../assets/studies/f16) for the vehicle and
[flighttest](../assets/Packages/flighttest) for the mission. Both use the
usual public collection builder. Give a copy its own package IDs and
update the references and dependency versions. Use the underlying map
package for the [graded strip](results/fw01-runway.md).

- The [vehicle](../assets/studies/f16/vehicles/f16c/definition.json) uses
  `motion` set to `thrust`. Set the dry centre in metres, one fuelled engine
  with `thrust_n`, and a `landing_gear` group with at least three wheel
  records. Put paired wheels first. Each wheel supplies `radius_m`,
  `spring_mass_kg` for tuning sag and `brake_nm` for service braking.
  Steering and parking brakes are separate. The wheels roll freely.
  Omit a powered transmission and wheel drive weights. This provider applies
  forward force at the centre of mass. Add the optional flight profile below for aerodynamics.
- With `model_rig` set to `wheeled`, reference the rotating wheel nodes
  by mesh name. Give each its own moving strut parent. Bind the wheel
  centre to the socket in the model and keep physics dimensions in the
  vehicle record. The mesh is optional for simulation.
- Set `observer` to true on a scripted local mission. Omit network slots,
  campaign slots and progress versions. Use the [sample script](../assets/Packages/flighttest/missions/brakes/main.js)
  to seat a pilot and issue ordinary AI route orders. Use
  `mission.camera(x,y,z,yaw,pitch)` with metres and radians for the view.
  `mission.vehicleMotion(placement,wheel)` reads zero-based placement and
  wheel indices. It returns position `x,y,z`, forward components `forwardX,forwardZ`,
  pitch in radians, signed forward speed in m/s, leg length in metres,
  contact and crew status. Bad indices fail the script. Use
  `mission.objective` for short status lines. The performance panel and
  perception inspector take precedence when enabled.

## Aircraft profiles

Use the [A-10](../assets/studies/a10) or [transport](../assets/studies/c130)
as a template. The [transport mission](../assets/Packages/flighttest/missions/c130/definition.json)
inherits the observer, crew, route and controls from `flighttest.brakes`.

1. Give your package its own ID. Declare the required aircraft and mission
   packages. Inherit the [apron](../assets/Packages/flighttest/worlds/apron/definition.json)
   and select the vehicle by ID. Space the posts, taxi route and spectator
   spawn outside the swept wings. Keep the runway clear.
2. Set the mission's `world` and `module.profile`. The latter names a
   resource exporting `profile` like [this example](../assets/Packages/flighttest/missions/c130/profile.js).
   Speeds are m/s, times seconds and angles radians. The optional apron
   pairs are metres along and across the runway. Camera scale changes
   the observation distance. It has no effect on guidance.
3. Set rotation and climb targets for the aircraft. For a slower cruise,
   set `cruise`, `final`, `maxBank` and `minSpeed`. Optional `climbGrade`
   gives metres of rise per horizontal metre. The route planner works
   backwards from each crest to raise earlier gates where needed. The
   map coordinates, order and minimum clearance stay fixed.
4. Supply landing overrides for this gear and approach. Use
   `gearHalfWidth` to bound the widest loaded tyres and `clearHalfWidth`
   for the obstacle-free wing corridor (up to 24 m either side).
   Omitting them checks the whole aircraft against the pavement.
   Both checks include the projected length when yawed. The paired
   survey squares enclose the angled corridor between stations.
5. Test the packaged mission and repeat with Reset. The [comparison](results/fw06.md)
   includes the headless checks and example measurements.

## Fixed-wing departure

The public [Fjell departure](../assets/Packages/flighttest/missions/brakes/main.js)
continues the local ground example. Use the same record and script format
for an installed mod. Omit `model` and `model_rig` together to test against
the authored collision boxes. All quantities are in metres, seconds, kg,
newtons and radians. Local +Z is forward, +X is pilot left, +Y is up.

| Record | Authoring fields |
| --- | --- |
| Vehicle | Set `flight.fixed_wing` to true. The loader allows up to 24 m half-width and a 30 m horizontal half-diagonal for fixed wings. Other vehicles retain the 10 m half-width limit. `flight.taxi_thrust_n` caps AI ground-route thrust. The engine's `thrust_n` supplies full power. |
| Airframe | `flight.drag_m2` is equivalent drag area. `flight.gear_drag_m2` adds drag area in proportion to extension. `flight.actuator_rate` is normalized travel per second. `flight.gear_seconds` sets full gear travel time. |
| Each `surface` part | Supply a centre `x,y,z`, `area_m2`, lift `slope` per radian, `incidence_rad`, `stall_rad` and induced drag factor `induced`. Set `vertical` true for a side force. Optional signed `pitch_rad`, `roll_rad` and `yaw_rad` mix the actuator positions. Provide authority on all three axes across the assembly. |
| Wheel parts | Supply `hinge_x`, `hinge_y`, `hinge_z`, `retract_pitch_rad`, `retract_roll_rad`. Fit a moving strut parent at the hinge. Optional `door_mesh` names the rigid door pivot and uses `door_roll_rad`. |
| Rig | A surface's optional `mesh` is its moving node. Art names are arbitrary. This study's positive-X geometry has the suffix `_right`. Use signed local coordinates when assigning forces. |

The shared lift provider can map normalized incidence magnitude to lift
magnitude before stall. It must return zero at zero. The solver applies
direction, local pressure, post-stall loss, drag and moments. A steering
order cannot substitute for missing lift. Ground routes use taxi power.

- Call `mission.flightControls(actor,power,steering,elevator,aileron,rudder,gearUp)`
  for a seated AI pilot. Each axis is in [−1,1]. Negative power applies wheel
  braking. Positive elevator commands nose up, positive roll and yaw command
  right. The final argument is boolean. This replaces that actor's route
  order. A later route replaces these controls. Explicit player input wins.
- The local observer's `mission.vehicleMotion` also returns `airspeed`,
  `climb`, `alpha`, `bank`, `pitchRate`, `rollRate`, `yawRate`, the number
  of wheel `contacts` and actual `gear` travel (0 down, 1 stowed).
  The pilot in the example waits for all wheels to clear and sustained
  positive climb. The physical interlock independently rejects a loaded
  gear. A leg only supports the vehicle when fully deployed.
- Write a short result with `mission.objective` (64 characters maximum).
  `mission.finishObservation()` holds a completed local observer mission
  for review until reset or exit. Ordinary missions cannot do this.

## Fixed-wing circuit

Use [flighttest](../assets/Packages/flighttest) as a public mission example.
The [record](../assets/Packages/flighttest/missions/brakes/definition.json)
registers two JS resources with `module.route` and `module.circuit`.
Copy the package, rename its ID and references, then edit the
[route](../assets/Packages/flighttest/missions/brakes/route.js).
Compile with the same collection or mod tools as any other mission.

- Gates contain local east, south, altitude, target airspeed and label.
  Altitude is Y in mission coordinates. To follow a valley, add the desired
  clearance to the local surface elevation. The first gate anchors the
  incoming leg. A crossing of each following plane must be within the
  horizontal and vertical half sizes (`gateWidth`, `gateHeight`).
- Author the climbs before the ridges. Set speed, bank, climb, descent,
  gate tolerances, look-ahead seconds and control gains in the route.
  Tune these for the aircraft. Physical characteristics still come from
  the vehicle package. The [pilot](../assets/Packages/flighttest/missions/brakes/circuit.js)
  sends ordinary flight controls. Its route points never set the aircraft pose.
- `mission.mapHeight(x,z)` returns the terrain or water height, whichever is
  higher. A positive third argument requests a square half size in metres
  (up to 24). This also checks the surrounding 2 m grid, raised midpoints,
  solid landmarks including trees, static boxes, rock bounds and cliff rims.
  Treat this square as a conservative estimate for static surveys. Hidden
  units, loose objects and decorative foliage are excluded. It cannot
  replace collision detection. Each dispatch allows eight calls. Invalid
  numbers, missing map context, excessive counts and out-of-map requests
  raise errors. Call inside a mission callback after module loading.
- The observer's `vehicleMotion` includes the aircraft's `halfWidth` and
  `halfLength`. The example encloses the airframe using their diagonal
  plus `envelopeMargin`. The pilot caches the surrounding square
  until the swept footprint leaves it. For half sizes above 24 m it
  uses four quadrants. A forecast can use the other four calls. On
  those ticks the altitude display waits for a free call. Keep camera offsets
  independent of guidance. For a chase-only replay remove `lookout`.

## Fixed-wing return and touch-and-go

The [Flight Test example](../assets/Packages/flighttest/missions/brakes)
uses five public module bindings. Declare each under `module.<name>` in the mission
definition and give it an ordinary resource record. The compiler resolves
local imports within the package. No native extension is required.

1. In [route.js](../assets/Packages/flighttest/missions/brakes/route.js),
   connect the last outbound gate to `inbound.gates`. Give the base turn
   space to settle before handing off to final. Keep the entire route
   and the pilot's look-ahead samples inside the active map.
2. Set `field.cx` and `cz` to the centre of a graded strip. The unit
   vector `ux,uz` points towards the approaching aircraft. The station
   decreases as it flies forward. Distances use metres and angles use
   radians. Set the half dimensions, glide slope (rise over run), aim
   station, speed, flare and camera offsets. For a different map also
   update taxi guides, markers and the starting pose. Start on level
   pavement at runway elevation.
3. Set the two main wheel indices and nose index to match the vehicle
   definition. Tune the speed, pitch, settling and compression thresholds
   for that airframe. [approach.js](../assets/Packages/flighttest/missions/brakes/approach.js)
   samples unloaded travel with gear down, then requires both mains to
   compress for a minimum time and distance before accelerating.
4. The pilot checks the approach and pavement for static obstructions
   and goes around if the approach is unstable. The camera observes.
   [main.js](../assets/Packages/flighttest/missions/brakes/main.js)
   uses the departure controls again for rotation and retraction. Edit
   the source records, refresh and check the package, then rebuild the
   collection. Test the flight and a rejected approach before release.

The example is for a calm, local, tricycle-gear test on a level runway.
It cannot schedule traffic, detect moving hazards or choose an alternate strip.

## Fixed-wing control loss

Copy the [Fjell missions](../assets/Packages/flighttest/missions) and
[airframe](../assets/studies/f16/vehicles/f16c/definition.json) with their
resources and new package IDs. Keep the map and aircraft versions pinned.

1. Give each detachable part a `section` with a positive `strength`, mass
   and hit box. Avoid overlapping the fixed hull. Include its mass in
   the original vehicle total. Set the aerodynamic `surface` part's
   `parent` to the section ID. Bind its optional moving mesh as usual.
2. Set `retained_area` to the fraction of neutral panel area that stays
   after the control leaves. It ranges from 0 to 1 and requires a
   breakable ancestor. Omit it for an entirely movable panel. A retained
   section contributes fixed lift and drag with no actuator deflection.
3. Point `module.trialcase` at a package resource. The example exports
   `losses` as null for the touch-and-go checkpoint, an empty array for
   the intact comparison, or one section ID per release station. Set
   target conditions, timing, views and recovery limits in
   [recovery.js](../assets/Packages/flighttest/missions/brakes/recovery.js).
   Keep the extension over clear terrain and test the new route.
4. From a live local observer callback, call
   `mission.separatePart(placement, name)` once per simulation step at most.
   The zero-based placement must exist, use component damage and own
   that intact breakable part. The request queues until script dispatch
   succeeds. Check `mission.vehiclePart(motion.host, name).detached` in
   the next callback using the host from `mission.vehicleMotion(placement)`.
   Invalid calls throw. Ordinary play, multiplayer and background missions
   cannot schedule these test failures.

## Simulation providers

Choose a mission in Creator to set simulation defaults. The [API 1 guide](CONTENT_STANDARD.md#replace-simulation-calculations)
describes per-actor and vehicle exceptions, typed batches and limits. Copy the
Simulation template into Mods to try the observation and pedal examples.
The player includes both runtimes. Only advanced authors compiling WebAssembly
need an external compiler.

## Play

Extract the entire ZIP to a writable folder on Windows x64 with a Vulkan 1.3
driver. Open `TheOpenProject.exe`. Choose **Play**, select a game mode and then a map.
Use the mouse or the arrow keys and Enter. A map with one mission launches
directly. For several missions on the same map, select a mission too.
Esc returns one level. The details list weather, deformable ground, medical
rules, AI and the required package versions. At a parent, a varying setting
or a package used by only some missions is marked. Use Page Up or Page Down
to read long lists. Launch shortcuts work on the final choice only.

**Mage Marines** runs local infantry team deathmatch against AI on **Arena**
and **Freight Yard**. **SAR** runs a helicopter rescue shift on **Meridia**
and a flat **Training Airfield** with two incidents. Each pair uses one
[mission preset](CONTENT_STANDARD.md#reusable-game-modes) and two authored worlds.

The ZIP includes `Creator.bat`, the browser-based `Creator.html`, editable map and mission
templates and two guides, `README.md` (this file) and
[CONTENT_STANDARD.md](CONTENT_STANDARD.md). Other links to source files,
build tools and design documents refer to the source repository.
Esc closes inventory first. Otherwise Esc offers to return to the menu.
The menu saves display, scope, mute, performance and content profile options
in profile.ini next to the player. The base game works offline. Select Play → Free Roam → Meridia. Content remembers individually disabled manifest
paths in the profile. Re-enable dependencies before loading their dependants.
A standalone replacement can supply its own complete package in Mods when
assets/package.json is absent. Keep all of its referenced resources beside it.

## Meridia / Rescue Flight

Choose Play → SAR → Meridia. At the forward door, press Space
to open it. Once it slides clear, press Space on Drive. Scroll to Close door
and press Space. The rear doors lead directly to the nearest adjacent seat.
Open your door on the ground before leaving. Tap Left Shift briefly to start. Wait about 10–11 seconds before
increasing collective. Holding Shift throughout startup also raises the
lever. From minimum, hold for about 1.7 seconds then use short taps.
Z lowers collective and releasing the keys holds the current position.

**Flying the rescue shift.** Follow the amber route on the powered moving
map. BRG is a compass bearing and M is horizontal distance in metres.
The first call is AIRFIELD FALL about 814 m east. Use Alt to look right
at the map. Choose your own level landing spot with a clear rear door
and a walkable route to the patient. The marker locates the patient.
There is no pickup radius. Stay stationary for two seconds away from
the base and hospital pads. Keep the helicopter there while the medic
gets out, reaches the patient, dresses the wound and escorts them back.
Wait for HOSPITAL before taking off. Land within 8 m of the hospital cross 40 m east of the starting
pad. Hold through the five-second transfer until HANDOVER OK. The counter
advances on exit. The next call arrives after 20 seconds. Shut down at the
starting pad and let the rotors stop for fuel and charging. Reset (default
F9) restarts the shift if the medic or patient becomes unavailable.

**Creator settings.** In a package requiring bothnia version 15, inherit
`bothnia.flight` and override fields in the mission definition. Set
`response.enabled` to false to disable dispatch. Use `response.medic` and
`response.patient` for distinct friendly guard IDs and `medic_seat` and
`patient_seat` under the same prefix for neighbouring seats sharing a door.
Enable perception and foot navigation for both. Give the medic a dressing.
Use the same prefix for `base` and `hospital` (X Z), `pad_m` for hospital
and service, `fuel_lps`, `charge_aps` (Ah per second), `settle_s`,
`unload_s`, `interval_s` and `seed`. Keep treatment reach (`reach_m`)
at or below the following distance (`escort_m`). The medic waits at
`wait_m`, which must be greater than the following distance.

For example, `"response.site.02":"1360 14620 0.24 0.00005 2 1 FARM ACCIDENT"`
supplies X, Z, wound severity, bleeding, wet weight, night weight and a
short display label. Place walking patients on accessible ground with potential landing sites nearby.
Empty strings remove inherited sites. The first sorted entry opens the
shift. Further calls exclude the last site if possible and multiply
the applicable weights during precipitation and between 18:00 and 06:00.
The stock package uses six locations and advances time at four times real time.

| Default | Flight action |
| --- | --- |
| Mouse or W/S and A/D | Cyclic pitch and roll |
| Q/E | Left and right pedals |
| Alt held | Free look with mouse |
| Arrows / Home | Look around / centre view |
| Numpad Enter | External camera |
| X | Engage or cancel auto-hover |
| U / hold V / Ctrl+U | Capture cyclic trim / capture on release / clear trim |
| T / B | Toggle automatic pedal compensation / onboard stabilisation |
| J | Alternate engine toggle |
| Hold Y and aim with mouse, then LMB | Operate a labelled switch using the centre cursor |
| Ctrl+J / L | Toggle instrument supply / cabin lighting |
| Ctrl+K / Ctrl+L | Increase / decrease instrument brightness |
| O / K | Zoom map in / out |
| N | Toggle north up / heading up |
| H | Acknowledge current warnings |

Scroll the interactions to Shut down engines and press Space. In flight
X captures the current position at low speed with power and stabilisation
available. Use X again to resume manual collective. Significant cyclic
input, keyboard collective, force trim or loss of required systems also
disengages hover. Check for drift in wind. After trimming, return a physical
stick to centre before making another input.

Look down using Alt and operate switches with Space, or hold Y for the
centre cursor. Release Y to return to mouse flight. Look right for the full
map. Reassign these actions in Controls, including joystick buttons.
A saved custom key takes precedence if a new default overlaps it.

The pilot display shows horizontal ground speed, heading, altitude above
sea level, clearance under the skids and vertical speed. The cyan drift dot
shows actual motion. The amber dot points towards the captured hover target.
The systems display shows rotor RPM, fuel litres, power and collective
percentages, shared temperature in Celsius, battery Ah and engine availability.
Green assist labels indicate enabled systems. Acknowledgement changes red
warnings to amber until the fault clears. A failed sensor shows NO DATA.
A damaged screen or unpowered bus leaves the display blank.

### Mouse, HOTAS and gamepad setup

Under Settings → Controls use the category button to cycle through the
contexts. Open Flight / HOTAS. Relative mode recentres the virtual cyclic
at the selected return rate. Virtual stick holds the deflection. Camera only
leaves the mouse for looking around. Adjust horizontal and vertical gain
independently. The default gain is 0.003 per mouse count.

1. Select a device and an action. Move a control and watch the input list.
2. Select the corresponding axis, button or hat direction. The graph shows
   the calibrated curve and current position before temporal filtering.
3. For a T.Flight HOTAS X, use stick X for cyclic roll and Y for cyclic
   pitch. Invert pitch if pushing forward gives a negative value. Bind
   twist or rocker to pedals. Bind the throttle to collective and check
   the endpoints read 0 at minimum and 1 at maximum. Use camera-only
   mouse mode if you fly entirely with the stick.
4. Set binding for each change, then Done → Apply. Use Clear binding before
   reassigning a control. Only one collective is active. Import and Export
   include device mappings and calibration in the controls file.

Minimum, centre and maximum use normalised hardware values from -1 to 1.
Dead zone and saturation are fractions. Curve ranges from linear (0) to
cubic (1). Filter sets smoothing time in seconds (0 disables smoothing).
The physical lever takes over when it meets or crosses the current position.
Reconnect or use Shift/Z to return to this pickup behaviour. On disconnect,
collective holds and directional input from the device releases. Identical
devices without serials may need checking if connection order changes.

### Authoring flight controls

Flight uses context mask 32, separate from ground vehicles (4). Include
both bits for shared actions. A public `controls` record can declare, for
example, `"axis.longitudinal":"pitch"` or `"bind.station_hover":"hover Ctrl+H press 32"`.
Use an unused binding when adding a second action. Axis endpoints are
`pitch`, `roll`, `pedals`, `collective`, `look_x` and `look_y`. Keep the
record ID and field names stable for player profiles. Physical device IDs
stay local. The H-45 shows how to set `flight.collective_rate` in full travels
per second, `flight.hover_speed_mps` for engagement and `flight.hover_gain`
for the position controller. Aircraft and missions can restrict
`flight.allow_hover`, `flight.allow_auto_pedal`, `flight.allow_sas` and
`flight.allow_trim`. Either side can disable a capability.

### Creating a helicopter

Use the H-45 Rescue vehicle preset in Creator or inherit `core.h45`.
An example package for a slower startup and manual pedals follows.

```json
{
  "id":"rescue", "version":"1", "requires":{"core":"1"},
  "definitions":{
    "aircraft":{"preset":"core.h45","flight.spool_s":15,"flight.auto_pedal":false},
    "field":{"preset":"core.grid_world","vehicle":"rescue.aircraft"},
    "practice":{"preset":"core.grid","world":"rescue.field","name":"Flight practice",
                "campaign_slots":false,"network_slots":"","network_roster":"",
                "actors":false,"casualty":false}
  }
}
```

Use `motion` = `rotorcraft`, direct seats, hull and skid boxes, and zero
wheels. Positions use metres with +Z forward, +X left and +Y up. Check
the whole rotor disc for clearance. Supply an optional visual model or
use the box preview. Set `origin_x` and `origin_z` together on a structure
to position a pad relative to the terrain at its centre.

* Connect a tank, primary engine and transmission. Both rotors use that
  transmission. List extra engines sharing that tank in the space-separated
  `flight.additional_engines`. Primary maximum RPM divided by transmission
  ratio sets main rotor RPM. Each engine contributes its own power and burn.
* Set `flight.main`, `flight.tail` and `flight.stabiliser` to component IDs.
  Rotor centres set the force arms. Use the preset for the required
  `flight.` fields. Main and tail radii, blade counts and speed ratio
  control the rendered blades and sampled strikes.
* Tune thrust, tail force, inertia, cyclic, spool, drag areas, response,
  induced and profile power, ground gain, vortex loss and freewheel gain.
  Set the freight centre with `flight.cargo_x`, `flight.cargo_y` and
  `flight.cargo_z`. The skid friction coefficient is shared by the compound body.
  `flight.auto_pedal` and `flight.sas` select initial assist states.
  Keep missions local with campaign slots off until aircraft state can
  be saved and replicated.

### Cabin authoring

In Creator select H-45 Rescue → General. Export a preset and override only
the desired fields. The same catalogue resolves the shipped and mod versions.
Coordinates in metres use local +X left, +Y up and +Z forward. The seat
position is the eye, independent of model geometry.

* `interior.enabled` opts an aircraft into this layout. Supply a starter
  battery and name a generator drive section in `interior.generator`.
  Set spool fraction `cut_in`, load `draw_a`, warning thresholds `low_l`
  and `low_rpm`, skid offset `skid_m` and initial half range `range_m`
  under the same prefix. The bus uses a single combined load.
* `interior.doors` counts numbered `interior.door.N` rows. Each gives
  centre XYZ, half extents XYZ, sliding displacement XYZ and travel per
  second. `interior.access` lists one zero-based door index per seat.
  The first `interior.stations` seats see instrumentation. The active
  pilot operates switches.
* `interior.displays` counts `interior.display.N` rows. Each gives page,
  centre XYZ, width, height, unit family, minimum, maximum, screen
  component, sensor component and refresh interval in milliseconds.
  Flight uses aviation units or metric m/s and metres. Digital systems
  use component units. Analogue scales use the supplied limits.
  For example, replace the standby rotor dial with
  `fuel .742 .17 2.19 .134 .134 metric 0 610 primary tank 100`.
  Supported pages are flight, systems, map, rotor, altitude and fuel.
* `interior.controls` gives three XYZ anchors for cyclic, collective and
  pedals. `interior.lamp` gives a mirrored pair's XYZ and intensity.
  Set `interior.switches` and number `interior.switch.N` from zero.
  Each contains a command and XYZ. Commands are engine, bus, light,
  brighter, dimmer, sas, pedal, hover, ack, zoom_in, zoom_out and orient.
* On the mission, `flight.allow_map` may disable navigation. Supply
  `flight.points` as up to 64 space-separated local world X Z pairs.
  Only publish points intended for both front stations. No live actor
  locations are read. `flight.hud` defaults to false and optionally
  repeats pilot ground speed and clearance.

## Sandbox

Choose **Play → Sandbox → Proving Ground → Free Practice**. The centre lane is clear. On the left are a
one-metre cube, a 1.8 m marker and two wall heights. On the right are
eight 18 cm rises and a bank with two ramps. F2 toggles local free flight.
F3 toggles telemetry. The mission starts at noon with a fixed clock.

The base profile also includes the [body comparison](../assets/studies/body_study/README.md)
and [head studies](../assets/studies/head_study/README.md). Select **Sandbox - Body
comparison**, **Sandbox - Unmasked head** or **Sandbox - Faces and headwear**
directly in Play. No separate installation is needed.

For a separate range, create `Mods/MyRange/package.json` beside the game,
select **Content → With mods** and choose **Reload packages**.

```json
{
  "id":"myrange","version":"1","requires":{"sandbox":"1"},
  "definitions":{
    "floor":{"preset":"sandbox.floor","extent_m":250,"grid_major_m":5,"bank_height_m":1},
    "test":{"preset":"sandbox.test","world":"myrange.floor","name":"My range"}
  }
}
```

On a `flat` world, `extent_m` sets the distance from the centre to each edge
(4–5000 m). Omit both grid spacings for bare concrete. Set `grid_minor_m`
and `grid_major_m` together for a grey grid. The major interval must be larger.
A bank is optional. Use even metre values for its centre (`bank_x`, `bank_z`)
and the length of each incline (`bank_run_m`). Set `bank_width_m` and
`bank_top_m` in multiples of four metres to align with the terrain lattice.
Set `bank_height_m` for the rise. Keep the entire bank inside the floor.
The `obstacles` field references a normal structure. In a `place.*` box row
the fields are centre X, base Y, centre Z, width, height, depth, RGB integer,
solid flag, material and surface. See `assets/Packages/sandbox/package.json`.

## Flares, sparks and tracers

Copy the entire `Templates/NightSignals` folder into `Missions/NightSignals` beside the game executable. Select **Content → With mods → Reload packages**. In Play, choose **Free Roam → Meridia → Meridia night signals**. Look slightly up from spawn. A red signal rises at 3 seconds, the illumination flare appears at 9 seconds and an aircraft pair crosses the sky around 16 seconds. Restart the mission to replay. Remove or disable the copied package to remove the example. The normal Meridia mission stays unchanged.

Use Creator or edit the source files in your own folder. For split sources
see [building a package](#building-a-package). The shipped definitions and the example use the same public catalogue as mods. Inherit a preset, change individual fields and give the new definition a package-qualified reference. Declare the packages you use in `requires`. An empty mission flare link removes a launch inherited from another preset.

| Parent | Connect your derived definition |
| --- | --- |
| `core.signal`, `core.illumination`, `core.aircraft_flare` | A `flare_launch` record refers to the emitter. Add each launch to the mission as `flare.<unique name>`. |
| `core.metal_sparks` | Set `sparks` on a derivative of `core.impacts`, then set the mission's `effects` to that derivative. |
| `core.trace_light` | Set `emitter` on visible ammunition. Reference that ammunition through the weapon and magazine feed. The feed decides which rounds trace. |

Launch positions use local world metres and velocities use metres per second. Positive Y points up. The launch tick is an absolute mission tick. One tick is 10 ms. `delay_ticks` delays ignition and `duration_ticks` controls the burn. A tracer ends when the actual round ends. The colour channels are linear values from 0 to 1. `radiance` drives the bright core, `halo` multiplies its radius, and `shutter_s` controls the streak independently of refresh rate. Set `light` to zero to omit the environmental light. `range_m` sets its cutoff. `enabled: false` disables the emitter.

Flare presets expose `drag`, `gravity`, `wind`, `trail_samples`, `interval_s` and `smoke_m`. Spark controls include `count`, `capacity`, `speed_mps`, `spread`, `gravity`, `wind` and `bounce`. The burst budget is at most 131,072 individual streaks. The mission can schedule up to 256 launches. Oversized authored values fail validation. The four brightest active lights share the existing lighting budget.

Set `vehicle_metal` and `wheel_metal` on the effects definition for defaults. Vehicle `hull_impact` and `part.<section>.impact` accept any material role below plus the legacy `metal`, `ordinary` or `inherit`. Put overrides on the target damage section. All collision boxes bound to that section share its response. Material overrides do not change penetration or damage.

### Impact materials

Pick an `impact_material` in Creator to export an inherited response and an effects binding. For example, place these definitions in package `north` with a dependency on version 1 of `core`. Use your own playable mission parent in place of the grid authoring preset when publishing.

```json
{
  "powder": {"preset":"core.impact_snow", "cloud_m":0.51, "pitch":1.9},
  "responses": {"preset":"core.impacts", "material.snow":"north.powder"},
  "play": {"preset":"core.grid", "effects":"north.responses"}
}
```

The roles are `steel`, `aluminium`, `painted`, `concrete`, `brick`, `plaster`, `wood`, `glass`, `rubber`, `fabric`, `plastic`, `rock`, `gravel`, `sand`, `soil`, `mud`, `snow`, `ice`, `water` and `vegetation`. Set `impact` on a physical object or set the vehicle fields above. Bind `material.<role>` on the selected effects definition. Any number of package presets may supply a role. Each mission selects one binding per role.

- Use linear `red`, `green`, `blue`, radii `cloud_m`, `chip_m`, `mark_m`, chip `stretch`, `speed_mps`, `restitution` and boolean `sparks`. Zero radius disables that layer. Set `ring` to select a ringing or dull sound, `gain` for level and `pitch` for playback rate.
- On the effects record choose `chips` (0–6), `clouds` (0–32) per hit and the spark emitter's `capacity` for each live burst pool. The stock settings use six chips, ten cloud particles and 512 bursts per pool.
- Stock `mark_ticks` is 9,000 (90 seconds), `mark_capacity` is 1,024 and `marks_per_cell` is 32. Zero ticks disables marks. The oldest mark in a full spatial bucket is replaced first.
- The point sample checks `snow_mm`, `water_mm`, `ice_mm` in order, then exposed soil against `mud_fraction`. These thresholds only affect presentation.

## Bundled packages

`Build.bat` prepares `build/Game` and the portable `build/TheOpenProject.zip`.
Both use the same staged assets as the [Windows diagnostics](WINDOWS.md#developer-diagnostics).
The base profile includes these packages.

| ID | Source under the repository root | Installed content |
| --- | --- | --- |
| `core` | `assets/` | Shared definitions, Creator presets and the Winter Ambush background |
| `bothnia` | `assets/maps/bothnia` | Free Roam on Meridia, SAR on Meridia and Training Airfield, and the Winter Convoy background |
| `skarv` | `assets/maps/skarv` | Skarv / Alpine Survey |
| `fjell` | `assets/maps/fjell` | Survey and world for use by missions, without a separate Play entry |
| `sandbox` | `assets/maps/sandbox` | Proving Ground exercises and Mage Marines on Arena and Freight Yard |
| `body_study`, `head_study` | `assets/studies/body_study`, `assets/studies/head_study` | Three character previews using Sandbox |

The game stages `core` at `assets/package.json`. It keeps `core.grid` (Test range)
and `core.island` (Koivu) as inheritance presets, removes the range script and
points `core.survey` at the compiled Bothnia map. Use a playable mission ID
such as `bothnia.explore` when starting a server.

The six bundled packages alongside `core` install as
`assets/Packages/<folder>`. The two templates in `assets/templates` install
under `Templates/Outpost` and `Templates/NightSignals`. Copy a template into
`Missions` to activate an example. Staging runs
`Server.exe --prepare-navigation` to build navigation for enabled missions.
That build command also validates the player catalogue, including background
missions and models, without opening a window. Check rendered scenes and
artwork separately in the player.

**Custom content.** Place personal packages in `Mods` or `Missions` next to
the executable. The build replaces `build/Game/assets/Packages`. The player
loads bundled packages in both profiles and reads the two personal folders
when **With mods** is selected. Both use the same catalogue. If a local
preview duplicates an ID from `assets/Packages`, the bundled version wins.
Give a fork its own ID and update qualified references. Keep matching
content on all LAN peers.

## Building a package

Choose a source format for each package. Both produce the same runtime
manifest. The [content organisation guide](CONTENT_STANDARD.md) describes
the folders and the distinction between source and installed files.

- **Single manifest.** A small mod can still use a hand-written `package.json`
  and local resources. Existing packages and Creator exports work without a
  conversion step. The JSON examples below show this format.
- **Split source.** Official packages use `source.json` for package metadata
  and one `<category>/<key>/definition.json` per definition. Each definition
  carries its own `id`. For example, the [ball round](../assets/Packages/ammunition/ammunition/ball/definition.json)
  has local ID `ball` under package `core`. Other definitions refer to it
  as `core.ball`. In a split package the checked-in
  `package.json` is a generated export retained for compatibility with package
  locks. Make changes in the source files and regenerate the export as
  described in the guide. Never edit that generated manifest by hand.

Run the public compiler from the repository root. Use separate source and
output directories. Supply an independent cache for each terrain source.

```powershell
python tools/build_package.py MySource build/export/MyPackage
python tools/build_package.py assets/maps/skarv build/export/skarv --cache build/terrain/skarv
```

The second command builds the stock survey for inspection. To install a fork,
first give it a distinct ID and update all of its own qualified references.
Build into a fresh output directory and put the resulting package under
`Mods` or `Missions`. Leave the authoring tree and cache outside the game.
Check the output includes each resource required by your mission.

## Create your first mod

1. Open Creator from the main menu. The offline page uses your browser.
2. Keep the helmet preset and set package ID to north. Name it Patrol helmet,
   set grams to 1250 and choose Export package.
3. Save north.json in Mods beside the player. Content opens this folder.
   Keep only one file per package ID. When updating a file replace the old copy.
4. Select Content, switch the base profile to With mods and use Reload packages
   after later edits. Go to Play and choose Patrol helmet. Check the head slot
   in inventory. The inherited `core.helmet` preset stays unchanged.
5. Switch back to Base game for an unmodified session. If a mod fails at
   startup the player identifies the error and falls back to the base profile.

The creator exports one edited preset per package with associated references
and a playable mission when supported. Reopen a creator export for further edits.
For larger packages combine definitions in a text editor. The creator reads
its built-in preset library from the same manifest when the player is packaged.
No SDK, Python, account or rebuild is needed to create variations.

## Package format

See [Select systems for a mission](CONTENT_STANDARD.md#select-systems-for-a-mission)
for Creator fields, dependencies, replacement profiles and a complete example.
New profiles discover installed mods by default. Existing profile choices are preserved.
Play prepares the chosen mission when launched. The live menu activates its own selection.
Physical ground deformation is opt-in. Surface grip, weather and pre-authored ruts
remain available when contact writes are disabled.


A package is a UTF-8 JSON file in Mods or a subfolder containing package.json
and local resources. Use a unique lower-case ID and literal UTF-8 names.
Manifest fields are shallow objects with single-line scalar values. Use
ordinary decimal numbers, quoted IDs and versions. Escape quotes and
backslashes. Maximum manifest size is 4 MiB. Version 1 examples use the
exact dependency version and one preset parent per definition.

```json
{
  "id": "north",
  "version": "1",
  "requires": {"core": "1"},
  "definitions": {
    "helmet": {"preset":"core.helmet","name":"Patrol helmet","grams":1250},
    "kit": {"preset":"core.kit","item.helmet":"north.helmet"},
    "patrol": {"preset":"core.grid","name":"Patrol","loadout":"north.kit"}
  }
}
```

Use the installed `assets/package.json` as a reference. A mission selects a world, a kit,
an initial hour and a time rate in game hours per real second. Worlds choose
an existing layout, resources, seed, vegetation and compatible vehicles.
Box parts add visible solid geometry in metres with centre x, y, z, half
extents hx, hy, hz and a decimal RGB colour. Test your spawn clearance.

Equipment mass is in grams and volume in tenths of a litre. One tick is
10 milliseconds. A role supplies defaults and fallback art. Multiple definitions with that
role can coexist and each physical item keeps its definition when moved.
Use the variant_kit preset on the test zone to compare the 980 g Light
helmet in the supply case with the heavier issued helmet. Each instance
retains its identity through a transfer.

- `item.helmet` selects a default. `actor.1.helmet` overrides it for the guard.
- `stock.000` set to `mag well 017` puts a magazine into the rifle at entry 017.
  Destinations can also be player or crate. Use unique zero-padded keys.
- `issue.0.00` set to `rifle primary self` equips the patrol. Later issue rows
  may reference an earlier row in the same issue list. Actor 2 is the casualty.
- `supply.light` set to `core.light_helmet` adds a specific variant to the crate.
- `mounts` lists compatible socket names. The well accepts a matching calibre.
  Magazine and box capacity is 1–4096 rounds with 65,535 serials per inventory.
- `wearer_slots` lists enabled wearer sockets. Every equipped item must fit.
- `feed.default` repeats a space-separated list from the bottom of a store
  to the top. `feed.0` overrides the first issued store. `feed.box_ball` and
  `feed.box_tracer` select the boxed lots. The words ball and tracer resolve
  through the active kit rifle. A fully qualified ammunition ID selects
  any other round. Set its visible flag for tracer presentation. Its
  name, mass and speed travel with it through transfers and chambering.

The rifle accepts intervals of at least 12 ticks and reloads of at least 30.
Ammunition controls individual cartridge mass and launch speed in m/s.
Stock models remain the default. Optional packed TOP1 meshes with a body
part replace the loose item and inventory preview. Worn and held animations
still use the existing character geometry.

## Power and geometry

Select the helicopter preset. Add a rotor named tail, choose its transmission,
change the ratio and move the throttle. The unloaded preview reports nominal
RPM, fuel use and temperature after a minute. A tank supplies an engine.
The transmission divides engine speed by its ratio and drives rotors or
a ground axle. The simple preview assumes constant throttle, no external
load and exponential warming. A dry tank stops the C++ test engine.
The helicopter assembly preset is a bench test. Use the H-45 vehicle preset for flight.

Try utility, six_wheel or carrier. These examples use 4, 6 and 8 wheel slots.
Seat zero drives. Direct entry supports 1–10 seats and walk-in entry
supports 2–10 with four mirrored panel definitions. Give each part a unique
name and each indexed group contiguous slots starting at zero. A derived
preset can drop an inherited part with `"remove.tail": true`. Update its
links too. A starter can reference a battery with limited charge. Edit
the named station anchors, hull collision boxes, engine and final drive.
Wheel mounts link to the drive. The drive sets shared tyre dimensions,
pressures, brake torque and low range. Keep the visual model in sync.
The carrier's four panel definitions are mirrored across the centreline.
Angles are in radians. For vehicle measurements use the
[driving benchmark](WINDOWS.md#automatic-benchmark) and inspect `Traction.csv`
in the repository root. Ordinary play leaves diagnostic recording off.
Temperature currently has no damage effect.

Open Creator and choose a GLB or a glTF with its binary buffers and PNGs.
Drag to orbit and scroll to zoom. Select a named mesh to inspect material
factors and the proposed dimensions in metres. Select a seat, door or box
and apply the fit only if wanted. Check dimensions and hinge pivots before
saving. The standalone preview uses transformed vertices and flat shading.
Use **Export visual test in Sandbox** for in-engine lighting. Put the downloaded
package.json and source files together in a new Mods directory and restart.
Keep the main package separate from this test package.

Expand **Base colour and UV0** in Model preview. Each textured part shows
its material, wrapping, filters, approximate texels per metre and the
fraction of surface area mapped to a line or point. A deliberate colour
swatch is fine. Check unexpected warnings in your UV editor. The preview
uses the bind pose and applies node transforms. Density in texels per metre
is `sqrt(width × height × summed UV area / summed surface area in m²)`.
It skips zero-area geometry and counts repeated UVs.
Inspect each manual visual level with
the second file picker after loading the base model. Its report uses
the base images and samplers matched by material name.

Image costs count each referenced base image index once per level.
The full RGBA8 chain includes all levels down to 1 × 1. Each dimension
halves independently, rounding down with a minimum of one. Missing
or unsupported PNG headers are flagged and excluded. These sizes
exclude driver alignment, staging and other models. The report checks
source files. Use the package compiler for validation of the full model.

An explicit .mesh reference must exist beside the subfolder manifest.
Both entry styles accept a packed body. Optional distant, cabin, turret,
wheel, rolling, seat and panel parts use the vehicle anchors. Assign a wheel
mesh by name with part.wheel0.mesh. A missing wheel uses tyre geometry.
A missing distant mesh uses the body. The model belongs to the current
presentation, so a later mission can select different art.

The transmission reads descending forward ratios from part.gearbox.forward,
a positive reverse ratio and upshift/downshift fractions of the RPM range.
The drive weight on the first wheel of each pair sets its share of torque.
Weights are normalised and at least one must be positive. Per-wheel
steer_rad and parking override the axle defaults. The underlying Jolt
gearbox remains automatic.

## World and mission placement

Use layout flat on a new world for an empty terrain base. Set vehicle_x
and vehicle_z in metres on the world. Optional spawn_height_m on the
vehicle offsets the chassis origin above terrain. A mission separately sets
spawn_x, spawn_z and heading_rad for the player. Object support references
must point to an earlier object. Use the grid world as a worked example.
Set actors to false for a player-only mission. A roster lists up to 256
members in key order. Give each a stable positive integer id, a behaviour
(patrol, guard or casualty), a faction reference, x and z in metres,
optional y, yaw in radians and an issue number from 0 to 255. The mission
casualty switch filters casualty entries. Reuse an issue number for the
same starting kit. Every character receives independent item instances.
For example, add these definitions to a package named demo requiring core
version 1 to place another guard in a mission derived from the range preset.

```json
{
  "team": {
    "preset": "core.team",
    "member.03.id": 77,
    "member.03.behaviour": "guard",
    "member.03.faction": "core.friendly",
    "member.03.x": 8,
    "member.03.z": 12,
    "member.03.yaw": 0,
    "member.03.issue": 1
  },
  "exercise": {"preset": "core.grid", "roster": "demo.team"}
}
```

For a different cast, define a fresh roster with kind set to roster.
Version-one standalone rosters with patrol_x and no member entries
still use mobile_count. When inheriting core.team, use member fields.

This complete loadout issues one item.

```json
{"kind":"loadout","crate_dl":10,"stock.0":"core.helmet head player"}
```

On a mission derived from core.grid, set actors to false and loadout to
the qualified ID of this record.

A timeline field such as
`"at.500":"infantry on simulation run"` sets two switches after five seconds.
Infantry takes on or off. Simulation takes run or freeze and controls the
existing training freeze. A reset starts the timeline again. Conflicting
orders for one switch at the same tick are rejected.

The test zone links two reusable structure definitions through targets and
obstacles. Keys such as place.010 are applied in lexical order. Override
a row with an empty string to omit it. A box row uses base-centre x, y, z,
full width, height, depth in metres, decimal RGB, solid (0 or 1), material
index and contact type. A container row takes x, y, z and decimal RGB.
Contact values 0–4 mean ordinary, scoring panel, steel, blast test and crate.
For example, the following two definitions add a concrete barrier at the
range. Include a mission derived from core.grid with world set to north.zone.

```json
{
  "barriers": {"preset":"core.obstacles","place.900":"box 8 0 20 2 1 0.5 8421504 1 17 0"},
  "zone": {"preset":"core.grid_world","obstacles":"north.barriers"}
}
```

The Koivu authoring preset exposes road bends, channel width, rut and
ditch depths through `core.island_world`. The stand controls scale range and sapling frequency. The
environment wetness value is initial saturation input in the range 0–1.
Audio rolloff, air absorption, particle size and opacity, inventory labels
and colours live in their respective presets.

## Standalone replacements

The authoring object maps shortcuts and Creator examples to qualified
definitions. The Windows diagnostic launcher selects `bothnia.explore` or
`bothnia.flight` through `assets/collection.json`. Creator reads the selected
package ID and version for preset exports. Sandbox previews depend on
`sandbox` version 1. Use Load standalone presets to choose a replacement
manifest with matching authoring keys. This changes the editor source only.
A derived preset may inherit another package's references without declaring
all of its dependencies. Any field you override must reference your own
package or a direct dependency.

## Create a mission

The portable build includes the JavaScript interpreter. You only need a
text editor. You can use a package entirely without scripts.

1. Copy the whole `Templates/Outpost` folder to `Missions/Outpost`.
   In a source checkout, build `assets/templates/Outpost` with the [package compiler](#building-a-package).
2. Open Content. Select the profile with mods enabled and reload packages.
   Select Play and then Outpost. Only enable packages from sources you trust.
3. Open inventory to see the objective in the footer. Score 20 points on
   the range targets and check that the objective changes. Two trucks share
   the road and the supply case has a field wrap.
4. Return to the menu. Edit `scripts/rules.js` to change the target.
   Reload packages and start the mission again. F9 resets the running
   session with its existing sources. A reset clears script variables.
5. To make another mission, change the package ID, all references to that
   ID and the mission display name. Keep shared dependencies in requires.

Mods and Missions are two locations for the same package format.
A package can contain missions, worlds, items, models and scripts.
Keep the manifest named package.json one directory below the root.
Use a unique ID across both folders. The base profile ignores both.
Data-only changes to existing missions can inherit the existing script.
Set script to an empty string to remove an inherited entry point.

### JavaScript

The mission's `script` field references a resource record for its entry
file. Each `module.NAME` references another resource. Use `import { x }
from "NAME"` to load it. Paths are relative to the declaring resource's
package. See the Outpost template for a complete manifest. JavaScript
modules run once per mission instance. The engine never loads arbitrary
paths, external bytecode, npm packages or native libraries through import.

```js
// The mission calls the standard engine API on the fixed simulation clock.
mission.onStart(() => mission.objective("Reach the supply case"));
mission.onEnter(3, 18, 2, () => {
    mission.objective("Hold this position");
    mission.after(10, () => mission.objective("Move out"));
});
```

Callbacks receive a read-only snapshot with seconds, x, y, z, score and
vehicle. The last field is a runtime vehicle handle or zero on foot.
Coordinates are the local player's position in metres. Handlers run
synchronously before simulation inputs for the next tick.

| Call | Effect |
| --- | --- |
| onStart(fn) | Once on the first tick |
| onScore(fn) | When the target score changes |
| onVehicleChange(fn) | When the player boards or leaves |
| onEnter(x, z, radius, fn) | On entering a circle, including an initial spawn inside |
| after(seconds, fn) | Once after the delay |
| every(seconds, fn) | Repeatedly at the interval |
| random(system, subject) | Draw a reproducible number from zero up to but excluding one. Use a name of 1–64 characters and a nonnegative safe integer subject, default zero. |
| setInfantry(boolean) | Request the roster activation state |
| setFrozen(boolean) | Request the simulation freeze state |
| objective(text) | Set up to 64 characters of inventory footer text. An empty string clears it |

Prefix each call with `mission.`. Timers use 10 ms steps. The last request
for each switch wins within a callback sequence. Explicit at.tick data
takes precedence over script requests on the same tick. Normal gameplay
constraints still apply. Script errors stop the session with a diagnostic.

The synchronous API has no file, process, network or wall-clock functions.
The interpreter limits source to 1 MiB across the entry and up to 64 modules,
with a 16 MiB VM heap budget and 1,024 handlers including scheduled timers.
An interrupt checks a 250 ms startup budget and a 10 ms callback budget per
tick. These checks are cooperative. They do not provide process isolation.

Use a separate stream per purpose and persistent subject, for example `mission.random("patrol", 42)`. Unrelated draws and rendering leave this sequence alone. A new mission starts the same sequences. Opted-in progress preserves their positions in the optional streams field. At most 1,024 distinct streams fit in a session and their state counts against the progress byte budget. Older builds do not preserve this new field. Timers still start afresh on reload.

### Session weather selection

Without an override the mission uses its environment. To select another
environment use its qualified ID. The selected environment supplies the
wind, exposure and sun azimuth. A seasonal environment needs a valid
calendar date.

With `provider.weather` set to `disabled`, the mission keeps its clock,
date, seasonal daylight, moon and authored overcast. Wind, front simulation,
snowfall and the weather water grid are off. There is no wetness adjustment
or inherited volume. An explicit `provider.volumetrics` remains independent.
Weather extensions require an active seasonal provider. A mission that
requires offline weather progression still needs simulated weather.

Use `exposure` for fixed camera gain. Set `overcast` from 0 to 1 for the
simple cloud deck. During the day a moving front can increase the cover
above this value. The deck softens the sun and fills open shade. A volumetric
cloud field projects its own shadow instead. Set `storm_visibility_m` for
changes in atmospheric extinction. Lamps and the HUD keep their own levels.
Creator copies direct weather and volume selections, weather extensions
and their declared package versions from the map's Free Roam definition
into the local preview. Install referenced packages before launching.

These entries belong in a package's definitions object. The example uses package ID `trial` with a dependency on `core` version `1`.

```json
{
  "season": {"preset":"core.winter","calendar_year":2028,"calendar_month":2,"calendar_day":29},
  "shower": {"kind":"weather_front","x":0,"z":0,"vx":1,"vz":2,"radius_m":320,
             "mm_h":4,"cooling_c":3,"repeat_h":0,"start_h":1},
  "wet": {"preset":"core.grid","provider.weather":"trial.season","extend.weather.01":"trial.shower"}
}
```

Each extension adds a named front to the selected seasonal environment. Use distinct zero-padded names for lexical order. Overlapping names, missing fields and extensions on disabled weather fail during loading. This contract selects data for the current solver. It does not load executable plugins.

### Vehicles and equipment

For a working fitted storage example, inherit a mission and set its loadout to
`core.mounted_kit`. This preset adds a double magazine pouch, a grenade
pouch and a practice item. Existing missions keep their chosen loadouts.

- Give a carrier `pouch_mounts` and its usual `capacity_dl`. Give each pouch
  `pouch_accepts`, `pouch_count`, `capacity_dl` and `access_ticks`. Match
  `pouch_accepts` to an item's `category`. Counts and volume both apply.
- Place a pouch in carrier cargo. Fitted pouches use mounts. Loose pouches
  elsewhere use ordinary storage. Stowing chooses the fastest compatible
  fitted pouch, then the lowest instance ID on ties. An explicit pouch
  destination rejects incompatible items. Dropping a pouch retains its cargo.
- Medical profiles can disable individual procedures with `dress_enabled`,
  `pressure_enabled`, `tourniquet_enabled`, `splint_enabled` or `seal_enabled`.
  Each defaults to true. Keep the corresponding duration and supply settings.
- Vehicle part `parent` names the physical parent within the assembly.
  `input` names a functional source. Omit it only when exactly one source
  has the required type. The compiler validates physical trees independently.
  Part `mass_kg` is metadata. Total dry mass still comes from the chassis.
  Destructive separation remains under development.
- Number seats consecutively from zero with the driver first. The ten-seat
  restriction is removed. Existing walkable portal geometry still applies.
  Use at least three wheels with pairs first and any single wheel last.
  Contacts count against the assembly budget of 256 parts.
  Specify a drive weight on the first slot of a pair or the last single wheel.

A world may use up to 64 vehicles. Each additional placement has a unique
key such as `vehicle.02.definition` with a qualified vehicle ID and matching
`vehicle.02.x`, `vehicle.02.z` and optional `vehicle.02.yaw` in radians.
Legacy vehicle, vehicle_x, vehicle_z and optional vehicle_yaw compile first.
Remaining keys sort lexically. Use zero padding and check spawn clearance.
All chassis share collisions and terrain. Each owns fuel, seats and damage.

#### Tracks and articulated ground vehicles

Set the axle field `part.drive.track_pitch_m` to the roller spacing in
metres (0.05–3) to use two powered belts. Use zero or omit the field for
tyres. Specify the belt width with `part.drive.width_m`. Each pair of
wheel slots represents a suspension station. Put +X first and −X second
with the same Z, and give each station a distinct Z. The belt uses the
weakest roller condition on each side. A failed side loses longitudinal
grip while retaining support. Terrain and the remaining drive determine
whether the vehicle can move. Steering and braking act on the belts as a
whole. The tyre axle torque weights and steering angles have no effect on
track steering. No visual model is required.

For a coupled chain add `hitch_x`, `hitch_y`, `hitch_z` to the towing
definition and `drawbar_x`, `drawbar_y`, `drawbar_z` to the following
definition. Coordinates are metres in local chassis space. A middle
section needs both sets. Optional `swing_rad` on the following section
limits joint swing (0.05–1.55 radians, default 1.22). Each section uses a
normal vehicle slot with its own mass, running gear, collision and seats.

For example, give the first section a hitch at (0, 0, -3) and the second
a drawbar at (0, 0, 3). On level ground with zero yaw and equal spawn
heights, place the second six metres behind the first. Set
`vehicle.02.tow` to the string `"01"` for an earlier placement named
`vehicle.01.definition`, or `"primary"` for the legacy placement.
Each hitch accepts one follower. Anchors must start within 15 cm.
The lead controls brakes and parking through the chain. Coupled followers
are unpowered. Runtime attach and release are authority-side C++ operations.
The [LAN fixture](../tests/build_network.py) shows a complete package example.

Start from plain_item in Creator or define an item using kind, name, grams
and volume_dl. The role, model and socket can be omitted for loose items.
Reference the item by its qualified ID in a stock or issue line, or add it
to the supply case with `supply.custom`. The template demonstrates this.

- `treatments` accepts space-separated dressing, pressure, tourniquet,
  splint and seal capabilities. A treatment consumes one item.
- `medical_only` limits a container to medical supplies. Give it capacity_dl
  and access_ticks. Its initial contents use the loadout pouch list.
- `fits_well` allows a compatible ammunition store into a weapon's magazine
  well. Set rounds and calibre, and provide the loadout's feed data.
- `attachment_recoil` multiplies recoil for an optic, rail or muzzle item.
  The rail modifier requires a second usable hand.

## Progress and local preview

Set `progress_version` on a mission to a positive integer to enable saves.
Omit it on a new mission or set it to 0 to disable saves inherited from a preset.
The game writes changed data to `Saves/mission-<id>-v<version>.json` every
`save_seconds` (default 30, range 1–3600) and on normal exit. Increment the
version to start a separate set of variables after a schema change.
The 256 KiB limit includes the inventory objective. The host owns the file.
Run only one writer per mission and folder. F9 starts fresh in solo play.
Back up a damaged file and move it out of Saves before restarting.

```js
mission.onStart(() => {
    if (!mission.restored) mission.objective("Reach the gate");
    mission.set("visits", mission.get("visits", 0) + 1);
});
```

Only JSON values explicitly stored with `set` and the current objective
survive. Reading an object returns a copy. Write it back after changing it.
Scores, timers, global variables, routes, equipment and physical state restart.

In Play, highlight any mission and press **P** to open a local preview.
For scripted missions, edit a declared JS file externally and press **F10**. A fresh interpreter runs startup with
the current variables and objective. Syntax errors, rejected imports and
startup errors leave the current interpreter running. A future callback can
still fail when its event occurs. Reopen the mission for manifest changes.
Preview ignores disk progress. Live hosts and guests cannot hot reload.

### Free camera

In Skarv / Alpine Survey, Sandbox, Meridia / Free Roam, a local preview or an interactive Windows diagnostic run, press **F2**
to fly from the current view. Press **F2** again to return to your
character. This also works on community maps. Use `"noclip":true` to opt a mission into local flight.
Hosted games, guests and automated benchmarks do not expose flight.

* Use the mouse to look around. **WASD** flies in the direction you look
  and strafes. **Space** rises vertically and **Ctrl** descends.
* Start at 5 m/s. Each speed step multiplies by 1.2 or divides by 1.2,
  down to 1 m/s. A step up and back returns to the selected speed unless
  a limit intervenes. Hold **Shift** for three times that speed.
* The mission ceiling stays at 20 m/s times `noclip_max_multiplier`
  (1 to 5000, default 25). Skarv and Meridia use 5000, or 100 km/s.
  Streaming may lag behind the camera at that speed.
* **F3** toggles telemetry. **Ctrl + Tab** releases the mouse.

The camera passes through terrain and structures. Terrain detail follows
the camera. The character receives neutral controls and remains subject
to physics, damage and vehicle movement. Sound stays with the character.

## Character orders

```js
mission.onStart(() => {
    mission.move(1, [[-2, 10], [-2, 12]]);
    mission.patrol(2, [[2, 13], [2, 11]]);
    mission.after(60, () => mission.hold([1, 2]));
});
```

Use positive roster IDs or arrays of IDs. Coordinates are metres in X and Z.
Patrol loops over at least two points. Move holds at the end. Each route
accepts up to 64 points and each tick accepts 256 individual orders.
Commands use the existing movement and injury rules. Supply clear routes
around obstacles. There is no automatic detour or formation planner.
A controlling human takes precedence over the route.

## Trusted LAN test

Networking is included in the standard game. Enable the same packages on all machines.
Highlight the same mission in Play. Press **H** to host or **J** to enter
the host's IPv4 address and press Enter. Use 127.0.0.1 for a local server.
The dedicated command from the game folder is `.\Server.exe bothnia.explore`. Stop with Ctrl+C. The dedicated process
loads all packages under Mods and Missions. It keeps the primary character
idle. Both host types use UDP 27020. Use a trusted private LAN only.
There is no account authentication, public listing or content transfer.

Set `network_slots` to a space-separated string of existing roster IDs,
for example `"1 2"`. The authority grants one unclaimed ID per connection.
Use `network_roster` for a separate roster used only during multiplayer.
Meridia / Free Roam inherits this from `core.island`. The connection checks authored records and the
selected script. Use identical asset files as well. Build hosts and guests from the same revision.
LAN protocol 15 requires matching builds. Rebuild the server and all clients together.

The server owns shots, impacts, ammunition, equipment, wound state,
treatments, vehicles, terrain and scripts. Use the usual solo controls.
An item transfer refers to the current stock revision. If someone changes
stock while your request is in transit, check the updated inventory and
retry. The authority checks reach and access. Guests cannot reset the world
or edit live scripts.

On disconnect the server immediately invalidates the old input generation. The character remains present and vulnerable. A return claim uses elapsed server time even if simulation is paused. Rejoin with the same OS profile, numeric server address, mission and matching packages. The client replaces its return key after a grant. Windows stores keys under `%LOCALAPPDATA%\.open-project\lan` and Linux under `$HOME/.open-project/lan`. Keep these private. Use separate profiles for independent local clients. This proves possession of a session credential only. An expired claim, changed session or lost key cannot guarantee the original character. The trusted host API can release an abandoned claim. No in-game recovery panel exists.

A vehicle definition can specify `"alternate_driver": 1` to enable an additional driving station at zero-based seat 1. Omit it on ordinary vehicles. Seat 0 remains the primary driver. In a vehicle with this capability, use the normal interaction selector at the alternate station to request control. The operator can consent within ten simulation seconds. Changing the operator preserves the seat occupants. Emergency takeover requires mission permission and an incapacitated operator. No existing vehicle is assumed to have duplicate driving controls.

Both official missions demonstrate the optional fields below. Put them
in any mission definition or inherit them from a preset.

| Field | Default | Effect |
| --- | --- | --- |
| `network_visibility` | `fog` | `fog` uses direct observations. `friendly` also discloses friendly positions. `all` also discloses other character, vehicle and object positions. Private fields remain restricted in all three modes. |
| `public_objective` | false | Publish the current shared objective text. Both core presets explicitly enable this. Set false when inheriting a preset with confidential objective text. |
| `return_seconds` | 120 | Reserve a disconnected character for 0–86400 real seconds. Zero releases the claim immediately. |
| `substitute_seconds` | -1 | Hold during the reservation. Zero allows existing AI orders immediately. Positive values up to 86400 delay AI eligibility during the reservation. No automatic new task is generated. |
| `player_handover` | false | Allow two connected roster players to request each other's slots through the controller API within ten simulation seconds. Enable only where all network slots can exchange roles. |
| `emergency_control` | false | Permit an eligible alternate driver to take over from an incapacitated operator. |
| `gm_control` | false | Permit a separately authorised game-master control group override with a reason. This grants no client administrative rights. |
| `snapshot_ticks` | 5 | Send a snapshot every 1–20 simulation ticks. Five ticks gives 20 snapshots per second. |
| `predict_movement` | true | Apply local on-foot input immediately and replay outstanding movement after acknowledgement. |
| `smoothing_ticks` | snapshot interval | Blend remote walking and vehicle transforms over 0–25 ticks. Zero disables blending. |

Terrain changes use reliable regional patches. Joining waits for local collision state and a permitted snapshot. More distant changes stream later. Driver view and steering input are predicted. Chassis motion and damage remain authoritative. A client needs a completed close examination for clinical details. Moving away revokes the detailed view.

These rules apply to runtime packets. Guests can read installed source, map data, authored spawns and item definitions. Do not include secrets in shared files. Host processes are trusted. See [M05 limitations](results/m05.md) before testing.

## Vehicle headlights

Both stock vehicles and mod presets use the same fields. Lamp positions use the existing mirrored local offsets in metres. Positive dip aims down. Angles are measured from the beam axis. The inner angle must be strictly smaller than the outer angle.

| Field | Stock value | Accepted range |
| --- | ---: | --- |
| lamp_power | 215 | 0–5000 relative output per lamp, zero disables the pair |
| lamp_dip_deg | 5.4 | −20 to 45 |
| lamp_inner_deg | 10 | 0–85 |
| lamp_outer_deg | 33 | 1–89 |

A running vehicle supplies one pair. Omitted fields inherit their preset. No model or custom shader is required.

## Current boundaries

Package definitions compile in memory per process. Simulation algorithms
and new component types require engine work. Both renderers use up to 32
nearby running vehicles for headlight pairs. Wheel diagnostics sample the
first placement. Measure performance with your actual content.

## Streaming worlds

Use an island world preset in the normal package registry. In the installed
game, inspect `assets/Packages/bothnia/package.json` and `bothnia.map` in
the same directory. The [Bothnia source](../assets/maps/bothnia) contains the
editable inputs.
A mod may replace the whole relief without compiling C++ or supplying a
model. For example, save this as `Mods/North/package.json`.

```json
{
  "id": "north",
  "version": "1",
  "requires": {"core":"1"},
  "definitions": {
    "heights": {"kind":"resource", "path":"north.map"},
    "world": {"preset":"core.island_world", "survey":"north.heights",
              "view_m":10000, "terrain_error_px":3, "terrain_cache_mib":128,
              "visibility_m":15000},
    "trial": {"preset":"core.island", "world":"north.world",
              "name":"North ridge", "spawn_x":1024, "spawn_z":0}
  }
}
```

Place `north.map` beside that manifest. This example is a gently sloping
4.096 km square with a low ridge. Heights are metres, ordered west to east
in rows running north to south.

```text
World 2
half_extent 2048
sector plain
focus 0 0
height_grid 3
10 20 10
12 23 12
10 20 10
```

* `half_extent` must precede the other records. Use a power of two from
  1,024 to 131,072 metres. These are accepted input sizes. Only Meridia
  has been exercised at island scale.
* The focus uses 256 m boundaries at least 512 m inside the map. Mission
  positions are relative to this point and its sampled elevation. North
  is negative Z. Regional surveys stream detail around each view.
* `sector plain` uses the supplied terrain throughout. `sector forestry`
  embeds the legacy winter fixture only on maps without habitat_grid.
  The existing `Meridia 1` header remains supported for old packages.
* `height_grid N` accepts 2 through 2,049 samples per side and exactly N²
  heights from −10,000 to 10,000 metres. Bilinear interpolation supplies
  the base lattice. Omit it to use the generated terrain preset. For that
  preset, `relief` sets coast radius and peak amplitude in metres and
  `islet` supplies an outlying centre. Both sources accept roads and water
  profiles. A profile cuts relief and does not furnish a town or a lake.
* `view_m` sets the default terrain request range. Zero allows the whole
  authored extent. The local Landscape setting can override this. Atmospheric
  attenuation uses `visibility_m` independently. `terrain_error_px` controls
  visual refinement, with smaller values requesting more detail.
* `terrain_cache_mib` sets the extra CPU mesh allowance from 32 to 512 MiB.
  A safety ceiling of 1,200 cached patches applies. Pinned terrain, worker
  scratch, GPU resources, physics and soil use separate memory. Vulkan also
  reserves up to one sixteenth of this setting per renderer for previously
  visible page buffers, with at most 128 retired pages. Active pages, worker
  storage, CPU edit comparisons and staging are additional. A replacement
  at the same coordinates invalidates the corresponding cached contents.
  Regular survey pages use the compact grid when no extra material channels
  or water geometry are needed. Adaptive pages keep their explicit corners.
  Far canopy cards follow the same species and range settings with either
  compute or CPU projection. No additional asset format is required.
* Vegetation records support `canopy_m` and `cluster_m`. Beyond the individual
  range the tallest member represents its group. The actual trunks remain
  in simulation. Authored static box parts are grouped by 256 m cell.
* The renderer can regenerate `build/landscape.cache`. It contains coarse
  visual heights only. Session changes require a reload. Use the same build
  and survey files on all LAN peers. The compatibility check now includes
  survey contents.

### Populating a benchmark world

In a World 2 survey, use the following optional rows after the site records.
The [legacy survey](../assets/maps/meridia.map) in the source checkout is a worked example. The portable build excludes it.
A mod references its own survey resource in its world definition, just
like the stock world. No external generator or additional executable is needed.

```text
landscape 274931 10 28 900
cover 3 29 88 17 1 0
town Grove 1200 200
district Grove residential 160 40 3
flight over_grove 800 200 1600 200 90 240
```

* `landscape` enables population. Supply an unsigned placement seed and
  the main road width (4–40), river width (4–256) and runway length
  (200–4000), all in metres. Roads are graded along their authored lines.
  Keep road endpoints on land. Water crossings are solid causeways.
* `cover` takes a region index, atlas material (20–31), density (0–100),
  tree height (1–40 m), crown (0 scrub, 1 conifer, 2 broadleaf) and
  agricultural flag (0 or 1). Density controls expected stems per stand.
  The region order from 0 through 13 is ocean, tundra, fjord, boreal,
  heath, alpine, farmland, steppe, Mediterranean, rainforest, savannah,
  desert, dunes and beach. The generated relief assigns these regions.
  A custom height grid currently uses boreal above sea level.
* `junction` adds a named X/Z road endpoint without a settlement.
  `district` references any earlier named site. Choose residential,
  industrial, base, port or airfield, then specify radius (40–1200 m),
  street spacing (28–160 m) and maximum storeys (1–30). Storeys scale
  residential and warehouse height. Runways run east–west. Keep sites
  outside the pinned central kilometre and its 24 m placement margin.
* `flight` specifies a lowercase label (letters, digits, underscores),
  start and end X/Z in survey coordinates, altitude above ground or sea
  (5–5000 m) and sample count (2–5000). Ordinary gameplay ignores these
  routes. The current Windows driving benchmark generates its own crossings.

These are simple benchmark presets. Building shapes, roof colours, road
grading and placement algorithms live in the engine. Static bounds remain
resident in a 64 m spatial index. Visual geometry streams with terrain.
Changing the camera cannot delete a physical trunk or building. Shrubs and
hedges are visual. Estimate memory on larger surveys before increasing density.

## Layered ground

World 2 optionally accepts named surface combinations and one square
classification grid. Here is a minimal 3 × 3 example.

```text
soil_column A grass 0.07 dirt 0.65 0.12
soil_column B mud 0.19 deep 1.60 0.85
soil_column C rock 0 rock 0 0
soil_grid 3
AAC
ABC
BBC
```

Each row defines an uppercase A–Z code, surface, top thickness in metres,
underlying material, its thickness in metres and additional saturation
from 0 to 1. The thicknesses sum to depth to rock (maximum 100 m).
Zero plus zero means solid ground. Define a code before using it.
Use concrete, asphalt, gravel, grass, dirt, wet, mud, deep, sand, snow,
ice or rock. Edit their depth_m, moisture, strength_kpa, grip and drag
through the world's surfaces preset. The preset depth limits deformation
within the authored layer. The stored contact depression stops at 910 mm.
Use a positive strength for deformable ground.

The grid spans the same endpoints as height_grid with 2–2049 characters
per row, no spaces. North first, west at left. The closest sample owns a
point. Regional contacts use sparse 10 cm edits throughout.
The cover selects the atlas slot. Wetness darkens soft ground and changes
bearing strength and traction. The habitat bake can use soil codes as its starting labels.
Older surveys retain their original material paths.

For the complete example see `assets/maps/bothnia/ground.json` and
`tools/terrain/materials.py` in the source repository. Build a separate map
using the [shared compiler](#world-editor-and-shared-map-build) and a unique
package ID. Playing a compiled map requires no Python or GIS installation.

## Seasonal environments

Mission authors can inherit an environment and add a Gregorian start date.
See the [working example](../assets/maps/bothnia/package.json). Its survey and
ground come from [the material bake](results/meridia-phase-d.md). Other
missions can reuse the environment without copying the survey.

- Set `calendar_year` (1900–9900), `calendar_month`, `calendar_day`. The
  mission supplies `hour` and `hours_per_second`. Omit the year for legacy lighting.
- `weather_side` sets 4–32 cells per axis. Temperatures use Celsius.
  `mean_c`, `annual_c`, `warmest_day` (1-based), `diurnal_c`, `south_c`,
  `lapse_c_m` and `daylight_swing_h` set seasonal and local variation.
- Add up to 16 groups like `front.west.*`. Supply x, z, radius_m in metres,
  vx, vz in m/s, mm_h of precipitation, cooling_c (negative warms),
  start_h and repeat_h in elapsed mission hours. Zero repeat means one pass.
- Initialise with initial_saturation (0–1), initial_pond_mm and initial_snow_mm
  (loose depth). Set canopy_mm, storage_mm and pond_mm for capacities,
  intake_mm_h, drain_mm_h and evap_mm_h for rates. Per-surface canopy.grass
  and intake.sand illustrate cover fractions and intake multipliers.
- snow_ratio converts water equivalent to loose depth. pack_kpa sets pressure
  for compression, drift controls wind transport, thaw_surface names exposed
  ground. freeze_c sets the threshold. freeze_mm_c_h and melt_mm_c_h
  are millimetres of water equivalent per degree-hour.

## Road and contact authoring

The portable player uses the same package fields as mods. A mission with
`preset_only` set to true can be inherited without getting its own Play entry.
That flag applies only to its declaring definition. [assets/collection.json](../assets/collection.json)
selects which developer missions are templates in release builds and which
diagnostic resources to remove or replace. Keep the game closed during a build.

For editable roads use [routes.json](../assets/maps/bothnia/routes.json) with the
matching kilometre polylines in design.json. Share exact coordinates at
junctions. Search offsets use 16 m increments. Grade and crossfall are
rise/run. Width means full running surface. Shoulder, blending, ditch
depth, horizontal bend smoothing and vertical smoothing use metres.
Drain is the fraction of surface wetness diverted from the crown at contact.
Surface, edge and bank select soil column letters. Run the same survey and
materials exporters as for [Phase D](results/meridia-phase-d.md).

World 2 accepts the following records after soil columns and grid.

```text
route_section 8 2 0.025 20 0.45 0.85 J K E
route_span 0 100 200 34 112 200 34.4
```

A section gives width, shoulder, crossfall, blend distance, ditch depth,
drain and three columns. A span gives zero-based section and two x,z,height
triples in absolute survey metres. Use segments up to 128 m. Maps support
64 sections and 150,000 spans. Setting axle `part.drive.track_pitch_m`
to a positive roller spacing selects belt contact using the existing width.
Omit it or use zero for pneumatic tyres. Character fields `body_kg`,
`boot_length_m` and `boot_width_m` control unladen weight and contact area.

## World editor and shared map build

### Creator projects

Run **Creator.bat** or choose **Creator** in the player. Python 3.10+
runs the local project service. The command window shows the loopback address
if the browser does not open. Keep it running while editing. Choose **Stop
Creator** when finished or press Ctrl+C in the command window. Anyone can
still open Creator.html directly for the offline file tools below. Playing
the game needs neither Python nor a running editor.

1. Choose a template, a private project or **New · Blank terrain**. Give
   the copy a new package ID and title. The suggested first project on
   Meridia is **kuusela**. **Create copy** forks the saved package. It
   preserves the map's editable data and rewrites local package references.
   **Open** resumes a saved project. To bring an editable mod into the
   list, put a working copy under `Projects/Worlds/<package-id>` and
   reload Creator. Use regular files and folders without links.
2. Choose **Jump to → Site · Kuusela** or **Airfield · Kuusela** and
   press **Go**. The Kuusela layout adds actual surfaces and fixtures to the
   original runway guide. See [road and airfield editing](#roads-and-airfields-in-creator) and [settlements](#settlements-in-creator). **Select guide** picks
   visible geometry. Use Ctrl or Shift in the list for multiple selections.
   Grouping changes list order and leaves paint order intact. Lock protects
   the selection. Hide only affects the editor. Use **Include in build**
   for a layer's compiled effect.
3. Select **Measure distance** to click two points. A loaded survey adds
   elevation and grade. **Place preview pin** sets a game location.
   Bookmarks, stable editor IDs, groups and locks live in `creator.json`.
   Keep unnamed ridge, lake and channel arrays in order when hand editing.
   Coordinates use kilometres east and south from the north-west corner.
   Game X and Z in metres subtract both the half extent and the focus
   offset. The two Kuusela positions are 1,459.93 m apart horizontally.
4. **Apply** first. Undo and redo cover the last 100 applied operations
   in this session. **Save project** saves the applied source set and
   leaves unrelated definitions, images and extensions in place. A short
   pause after a change writes a draft in `Projects/Recovery`. Choose
   **Recover draft** after reopening and save to accept. If the source
   changed externally, reopen first. Incompatible drafts are kept apart.
   The prior saved folder is kept in `Projects/Previous`. Use version
   control for longer history. Keep a single Creator host open per workspace.
5. **Save & build** runs the same `tools/build_package.py` compiler as
   a mod. It reuses the build's matching Python dependencies when available.
   For a portable installation, install NumPy, SciPy and Pillow for the
   Python used by Creator. A clean terrain bake can take minutes. The host
   is busy until the build finishes. **Load survey** reads just the height
   prefix of a World 2 or World 2B export. Changes to recipes or resources
   mark the saved build stale. Unapplied inspector text never changes it.
   Restart Creator after updating tools. The last successful build remains
   available after a failed compile.
6. Choose **3D at pin** to open a separate local player above the selected
   point. It uses the built map, the bundled catalogue and a temporary
   Free Roam mission. Use the existing camera bindings and Escape to close
   the preview before rebuilding. Preview does not mount installed personal
   mods or connect to a session. A map requiring other unbundled packages
   needs those dependencies in a separate normal mod test. An outdated
   preview uses the last build's coordinate system and terrain.

The editable project is an ordinary public package. Keep a separate source
copy if preparing a release. Only `Cache/Creator/<id>/Built/Map` contains
the compiled map to distribute. Leave the sibling `View`, build stamp,
bake cache and recovery files out. The player loads core maps and installed
mods through the existing catalogue. No player reads the workspace.

### Roads and airfields in Creator

Try **Meridia → Create copy → Save & build**. In **Canvas**, pick
**Airfield layout**, choose **Kuusela** and press **Centre view**.
Select a component and its ID to edit it. Move the preview pin to inspect
another part of the site in 3D. The same steps work on an editable mod.
An earlier project stays at its saved version. Start a fresh copy to
inspect changes shipped in a newer template.

#### Fit a road

1. Choose **Road presets**. Edit a shared preset or use **Copy as** for a
   variant. The blank terrain includes an access road preset. Importing
   presets requires matching keys in the map's own `ground.json` columns.
   Save shared settings in `routes.json`. Per-guide overrides live with the
   road in `layers.json`. Only one setting needs to change to override it.
2. Select a guide, use the point controls or drag a handle. With **Snap to
   roads**, release near another visible road point or segment. Applying
   an insertion splits the segment. Moving a shared point moves all joined
   guides in one undo step. Unlock affected guides before moving them, or
   detach the selected point and move it away. Crossing lines without a
   shared vertex remain independent. Exact coincident points always join.
3. Automatic alignment fixes endpoints, joins and the interior indices
   in `pins` (zero-based). `manual: true` keeps every turn in plan view.
   Both modes fit elevation. A shared point uses the largest connected
   `junction_radius_m` (0–40 m). Zero leaves the old profile. The inner
   half stays level. Crown, ditch, bank and rut depth return on the outer
   half. Reduce the radius or extend the approach if the grade cannot fit.
4. Turn on **Fitted roads** after a linked build. Select a road for the
   survey (gold) and final alignment (teal) sampled along the fitted line.
   The report shows distance, peak grade, maximum depths, separate cut
   and fill estimates, near-limit grades and possible stream crossings.
   A stale build hides its fitted line. Offline imports retain the
   guide-only survey plot. The `profiles` cache stays outside the Map export.

Use metres except for east/south coordinates in kilometres and grade as
rise divided by horizontal run. Width is 0.4–40 m, shoulder 0–10 m per side,
crossfall 0–0.15, blend 1–40 m, ditch depth 0–2 m and drainage 0–1.
`surface`, `edge` and `bank` use defined soil letters. Optional `turn_cost`
and `earthwork_cost` in 0–10 favour gentler direction changes and less
midpoint excavation. Zero omits that search cost. A positive earthwork
cost also tests water between candidate stations. The search retains at most
65 lateral candidates. The compiler rejects infeasible endpoint grades.
The ordinary centreline uses millimetre output precision. Refined junction
spans budget whole millimetres of rise, including short segments.

Set `max_cut_m`, `max_fill_m` or a common `max_earthwork_m` on the
preset or guide. The tighter bound applies. These are station limits against
the solver's supporting surface, including water at stream crossings. Report
volumes instead compare the fitted surface with the original bed along the
road. The estimate integrates width times signed centreline difference,
splitting at zero. It excludes shoulders, side slopes and overlap subtraction.
It is useful for comparing alternatives on the same survey.

#### Lay out an airfield

The runway axis stays in `design.json` as
`[name, east_km, south_km, length_km, degrees_clockwise_from_east]` under
`airports`. Create or select that axis, set the runway and apply, then
select each component. Place points with the canvas, coordinates or pin.
Press **Apply** after each edit. Save the project or export both files
when working offline. Keep airfield names unique.

[Kuusela](../assets/maps/bothnia/airfields.json) demonstrates the optional
`airfields.json` file. Version 1 has a `fields` array. Each entry references
an `airport` by name. An individual layout supersedes a blanket
`runways` route for that airport. Other airports retain their existing
behaviour. Widths, lengths outside the axis, spacing and heights use metres.

| Component | Controls and behaviour |
| --- | --- |
| Runway | Width, shoulders, surface, edge, blend, drain and longitudinal grade from −0.03 to +0.03. Zero grade is level. Snow retention uses `snow_hold` from 0 to 1. Kuusela clears its strip and taxiway. |
| Taxiways | Two or more points. Each inherits runway materials, drainage and snow unless overridden. Shared road spans carry the surface and shoulders. |
| Aprons | A simple polygon with three or more vertices, a surface and a grading blend. Aprons share the runway plane. The soil grid sets their material resolution and habitat controls winter snow. |
| Parking | Unique ID, point, heading clockwise from north and clearance radius. Keep the entire circle inside an apron and away from traffic lanes, other bays and buildings. |
| Buildings | Axis-aligned solid placeholder, centre point, width, depth, height and packed RGB colour. A foundation encloses the local terrain lattice. |
| Markings | Toggle `markings`, choose `centre` or `threshold`, adjust width and RGB colour. Taxi and stand guidance uses yellow. |
| Edge lights | Set `lights_m` to 0 or 10–500. Colour, height and intensity control the static lenses. Taxiway openings omit conflicting posts. No per-lamp dynamic light pass. |
| Clearance | Check surveyed terrain and building bounds with `clearance_m` half-width, `approach_m` and `approach_deg`. The earlier runway platform and water checks still apply. Inspect generated vegetation and traffic separately. |

The map supports up to 64 compiled route sections, 150,000 spans and
16,384 static site records. Identical guide overrides reuse a section.
The compiler grades only the affected airfield footprint and its blend
on a private bed copy. Road, material and layout edits reuse the watershed.
Moving or resizing a runway axis can require a fresh watershed. Rebuild
player and server together for new survey records. Keep a previous release
and its matching map for sessions locked to an earlier package version.

### Settlements in Creator

Start with **Creator → Meridia → Create copy → Save & build**. On the
canvas select **Settlement layout → Review plots → Kuusela → Frame
settlement**. Select a property in the list or on the plan. **View plot**
moves the view to it. Use **3D at pin** for the local mission preview.
The road junction is at 8.150 km east, 6.920 km south.

- Teal plots follow the road. **Pin as manual** copies the current position,
  property and orientation into an editable lot. Use **Edit manual** and
  **Apply** for further changes. Gold lots take priority during regeneration.
- **Omit** leaves a gap in a row. **Restore** allows that suggestion to
  return. Adjacent slots keep their IDs. Undo and redo work across these
  edits. Use **Save & regenerate** to replace the compiled preview.
- The report lists each skipped suggestion and its reason. A conflict on a
  manual lot stops the build. Correct its position, preset or road and
  regenerate. The previous successful build remains available on disk.
- **Export settlements.json** shares the applied layout. Import replaces
  the layout in the working copy. Check road names and surface columns on
  the receiving map. Use the normal map package for distribution.

#### Creating a village

Keep [settlements.json](../assets/maps/bothnia/settlements.json) beside
the map's design and road files. The optional document has `version` 1,
two dictionaries named `buildings` and `properties`, and a `settlements`
array. Every map package goes through the same compiler. Fitted plots
and rejection reports belong in the build cache.

1. **Building preset** sets width and depth (5–30 m), eaves (2.6–6 m),
   wall thickness, open doorway, window openings, wall and roof colours
   (packed RGB integers). A door defaults to 2 m wide and 2.2 m high.
   Zero turns faces north. Each quarter turn adds 90° clockwise.
2. **Property preset** groups buildings under local IDs. Give each a
   `preset`, an `offset` in metres [right, back from the front] relative
   to the lot centre, and an optional extra `turn`. Leave 4 m to the
   property edge and 7 m between buildings. Set lot width, depth,
   driveway width, optional surface, maximum driveway grade as a ratio
   and maximum foundation relief in metres. A positive `fence_m` closes
   the back and sides. The road-facing edge stays open.

   Select **Connect drive** on one building to carry the drive through
   the yard to its door. In source, set `drive_to` to that building's
   local ID on the property. For example, the Kuusela garage uses
   `"drive_to":"service"` and the croft uses `"drive_to":"barn"`.
   Leave it unset to stop just inside the gate.

   The compiler draws a straight segment from the gate to a level
   approach one driveway width long, aligned with the door. Keep that
   route clear of other buildings, fences and water. The compiler checks
   grades and cut or fill along the route. A blocked manual lot fails
   with a reason. For generated lots, check **Review plots** for skipped
   IDs. The drive uses the property's surface or inherits the linked
   road's surface. The same route spans supply traction, foot contacts,
   vegetation clearance and the visible surface. The map author still
   needs to choose suitable door dimensions for the intended vehicles.

3. **Settlement boundary** takes a simple polygon of 3–512 points in
   kilometres [east, south] from the north-west corner. A seed selects
   property types independently by settlement and slot.
4. **Road frontage** uses the fitted route ID and distances along it in
   metres, measured from the first point. Left and right follow increasing
   distance. The property setback starts beyond the shoulder and grading
   blend. Repeat a choice for more weight. This row is from Kuusela.

```json
{"id":"upland","road":"local 1","start_m":96,"end_m":334,
 "spacing_m":57,"side":"right","choices":["cabin","homestead","garden"]}
```

5. **Manual plot** takes a property preset, centre point, turn and road.
   Reuse a generated ID such as `upland_0` to replace that slot, or use
   a new ID for an independent lot. Keep frontage IDs stable when editing.
   The `omit` array lists suppressed IDs.

Check the result in both seasons. These are unfurnished single-storey
placeholders with open entrances. The floor is graded ground and can
carry snow. Frontage-only drives remain the default. Footpaths, interior
floor materials and operable doors remain future work. Airfield solid
shelters follow the separate airfield layout. See the
[Kuusela measurements](results/me03.md) for tested limits and cameras.

#### Building finishes

Copy Meridia in Creator. Under **Settlements → Building preset**, select
`workshop`. Set wall, trim and roof finishes to `lime_render`,
`pale_trim` and `slate`, respectively. Apply and regenerate. The workshop
at `kuusela.corner.service` is the only use of that building preset on
the supplied map. **Building finish** edits a shared preset. Copy it to
change one binding independently. Choosing **Colour only** restores the
original colour for that role.

The optional `finishes` table lives beside `buildings` in
`settlements.json`. This example defines a finish for the
`"wall_finish":"lime_render"` field of a building. The other optional
fields are `trim_finish` (jambs, lintel and sills) and `roof_finish`.

```json
{
  "finishes": {
    "lime_render": {
      "texture": "terrain.silt",
      "repeat_m": 4.8,
      "tint": 16774890,
      "roughness": 0.87,
      "detail": "terrain.plaster"
    }
  }
}
```

- `texture` selects a photograph from the world's existing `terrain`
  resource. The public names are `terrain.plaster`, `terrain.grit`,
  `terrain.pebbles`, `terrain.meadow`, `terrain.dirt`, `terrain.mud`,
  `terrain.silt` and `terrain.wet_rock`. Mods can supply the same
  [atlas layout](../assets/README.md). The optional `detail` layer
  modulates brightness by up to 10% at four repeats per tile.
- `repeat_m` is a tile width in metres from 0.05 to 64. Panel UVs share
  one local origin per shell and rotate with it. The optional `tint`
  is packed sRGB24, default white. `roughness` runs from 0 to 1 and
  defaults to 0.8. The renderer stores it as an unsigned byte.
- Each referenced finish uses one survey record. Unassigned presets
  leave the compiled map unchanged. Applying a finish changes the map
  revision, so retain a matching map for existing campaigns. Materials
  leave collision, openings, cover and ground heights unchanged.

### Offline folder tools

Open Creator.html → World editor. Choose the folder with `design.json`,
`ground.json` and either `source.json` or the single-file `package.json`.
If both manifests exist, the editor reads the split source. The [Bothnia](../assets/maps/bothnia) coast uses
shore.png. The [Skarv](../assets/maps/skarv) inland map uses geological guides
and an optional relief.jpg. Bundled maps and mods use the same editor.

- Select a layer or ridge, or choose New. Click to add points, drag a handle
  to move it, right-click to remove the last, scroll to zoom and Shift-drag
  to pan. Fit resets the view. Coordinates are kilometres east and south
  of the north-west corner. Snap uses the survey spacing.
- Under Ridge guide, edit the point uplift in metres above the base terrain,
  insert a midpoint or remove a point. Set the flank grade and bench half
  width. Geological settings exposes numeric parameters present in the source.
  Use Apply settings there or Apply in the inspector before changing selection.
- Undo and Redo operate on applied edits for the open source. Export design.json
  for ridges and geology and layers.json for strokes, roads and areas. Keep the
  originals under version control. Put the exported files in the source folder
  with their original names. Rebuild before relying on the result.
- Inspect compiled .map opens the package's World 2 or World 2B file. Show survey bed
  toggles the last compiled surface. Hover to read nearest-node elevation
  and local slope. A selected road or ridge draws a section from first to last
  point along its guide, with bilinear samples up to 2,049 per section.
  It follows the drawn path over the static bed before fitted roads, local
  erosion tiles, snow or other overlays. The editor checks the filename and
  grid header. It cannot date a matching older build. Reopen the new .map
  after rebuilding.

`Build.bat` bakes core sources automatically and caches them under
`build/terrain/<folder>`. The first bake may fetch NumPy, SciPy and Pillow
with pip. For a mod, run the same compiler from a source checkout with
these Python packages installed. Keep source, output and cache separate.
Give the copied package its own ID and update qualified references before
installing it. Use a fresh output directory when checking what will ship.

```sh
python tools/build_package.py MySource out/Mods/MyIsland --cache build/cache/MyIsland
```

**Check the output before installing.** A baked map includes `package.json`,
the `.map` named by `definitions.survey.path` and local resources declared
by the package, including mission scripts. For a split map, set the survey
filename in [resources/survey/definition.json](../assets/maps/skarv/resources/survey/definition.json). Keep each script in the source at
the relative path declared by its resource. Check that an entry point such
as `scripts/main.js` and each module are present in the exported folder.
Install the finished mod under `Mods/MyIsland` beside the player, enable
**With mods**, reload packages and test the mission.

Keep a separate cache per map. A road, material or habitat edit reuses the
watershed. A changed elevation or erosion region invalidates it. Keep the
source folder, cache and output outside the active session. Publish a new
package version for a changed world and retain the old one for locked saves.

Layers version 1 contains an ordered features array. Each entry has a unique
id, kind, optional enabled flag and points in kilometres east and south of
the northwest corner. The design seed controls local variation.

| Kind | Controls |
| --- | --- |
| road | Two or more points. Use a routes.json preset. Per-feature parameters override that preset. Set manual to true to pin the horizontal line. Shared coordinates define junctions. End heights can force steeper grades. |
| erosion | Polygon, value 0–4 and optional inward feather_m. The background strength is 1. Positive regions also generate 2 m detail. |
| level | Polygon, value in metres from −100 to 100 and optional feather_m. Applied before final river and runway grading. |
| material | Polygon and a ground.json column letter for dry land. |
| habitat, exclude | Polygon and a habitat letter. For exclusion choose a clear habitat with zero stocking and ground cover. |

Roads with rut_m use wheel_spacing_m and wheel_width_m for their grooves,
bank_m for their verges and encroachment for growth. Habitat channel_m
controls local drainage relief, edge_growth adds density by roads and shade
reduces grass under canopy. Values default to zero for legacy packages.
Existing design.json routes remain additive. Avoid duplicating them in layers.

## Regional vegetation and terrain

Use [Bothnia](../assets/maps/bothnia/package.json) as a working package example.
The shared terrain exporter reads optional [habitats.json](../assets/maps/bothnia/habitats.json)
beside ground.json. Map soil letters to habitat letters under `soil`.
The `plots` lists give centre X, centre Z, width and depth in kilometres
from the survey corner, then rotation in degrees and habitat letter.
The exporter applies `runway`, `strip_km` and `overrun_km` to design.json
airports after the plots. These clearings control vegetation only.

In World 2, follow soil_grid with `habitat_grid N` and N rows of N
uppercase letters on the same lattice. Optional `water_span x z count cm`
records give a row run at an inland water level above sea level, with
zero-based grid indices. Sea level is zero. With [directional exposure](#inland-banks-in-creator)
the compiler appends a space and `fetch:` followed by four printable
bytes per wet node. Subtract 33 from each byte and read the low then high
three bits as exposure (0–7), starting east and continuing clockwise.
The encoded value is `round(7 × sqrt(min(distance_m / 676, 1)))`, giving
short distances finer resolution than open water.
Keep spans ordered within each row. The loader rejects mixed plain and
directional records. Without habitat_grid the previous survey behaviour
stays available.

On the world's vegetation preset bind A with `"habitat.a":"my.forest"`
and so on. A habitat definition supports these numeric settings.

| Field | Range | Meaning |
| --- | --- | --- |
| stocking | 0–2 | Multiplier on tree density |
| infill | 0–1 | Chance of a secondary tree per 4 m square before density, clustering and root clearance. Default 0 |
| grove_m | 4–512 | Large-scale spacing of the shared canopy and shade field in metres. Default 43 |
| openings | 0–1 | Threshold below which the grove field suppresses mature trees, secondary cohorts and verge regrowth. The next 0.2 of the field fades in. Default 0 disables suppression |
| secondary_scale | 0.25–1.25 | Secondary tree scale relative to habitat scale. Default 0.72 |
| size | 0.1–2 | Tree scale multiplier |
| grass, wood | 0–4 | Understory and deadwood abundance |
| rocks | 0–8 | Boulder abundance |
| relief_m | 0–0.6 | Local terrain variation in metres |
| micro_relief_m | 0–0.15 | Short ridges on the physical 2 m grid. Defaults to 0. |
| clumps | 0–4 | Close cover density multiplier. Defaults to 1. Zero disables this layer. |

Unbound letters use neutral multipliers and 0.12 m relief. Species
follow the forest preset unless the habitat supplies spruce, pine,
birch and snag fractions totalling one. On the vegetation preset,
clearance_m controls road setback, ground_cover_m controls grass and
twig distance and rocks_m controls boulders and timber distance.
Meridia uses 1.45, 115 and 300 metres respectively.
Collision and saved ground edits are independent of draw distance.

The vegetation preset also accepts the following optional fields. Use the same preset links for bundled maps and mods. Changing physical relief affects the whole session. Start a fresh mission when changing a map profile.

| Field | Range | Default | Purpose |
| --- | --- | --- | --- |
| broadleaf | `bare`, `summer`, `autumn` | Unset | Fix the birch leaf phase. A fixed value, including an inherited one, takes precedence over the calendar. |
| broadleaf_calendar | 12 space-separated leaf phases | Unset | January through December in order. The loader validates every entry, even with a fixed phase. |
| clutter_m | 0–48 | 22 | Close instance radius in metres. Zero disables it. |
| recovery_hours | 0–720 | 24 | Time for crushed tufts to rise on the weather clock. Zero disables flattening. |
| gravel_depth_m | 0–0.06 | 0.018 | Dry relief scale in metres |
| mud_depth_m | 0–0.06 | 0.033 | Wet relief scale in metres |
| snow_depth_m | 0–0.06 | 0.012 | Snow relief scale in metres |

Use small depths. These offsets move texture samples and have no collision thickness. For deeper features use the physical surface. The terrain resource accepts eight square RGB8 layers of equal side length, 128, 256, 512 or 1024 texels, in the [stock layer order](../assets/README.md). The renderer derives relief and mip levels at load. Doubling a side multiplies texture memory by four. The shipped source remains 128.

### Seasonal birches

In Creator choose the `spruce` vegetation preset and fill in **Broadleaf
calendar**. Leave **Fixed broadleaf phase** on **Use calendar or bare**.
For an existing map, edit the vegetation definition linked by its
`forest` field.
This example uses [Meridia's calendar](../assets/maps/bothnia/vegetation/woods/definition.json)
for green leaves in May through August and autumn colour in September
and October.

```json
{
  "id": "seasonal_woods",
  "preset": "core.spruce",
  "broadleaf_calendar": "bare bare bare bare summer summer summer summer autumn autumn bare bare"
}
```

The mission environment's starting `calendar_month` selects the phase once
for all views, even with `provider.weather` disabled. Advancing the clock
keeps the selected phase until the next mission. Without a fixed phase,
an absent calendar or missing mission date leaves the birches bare.
To pin a local variant, derive a vegetation preset from the woods, set
`"broadleaf": "summer"` and link the world to that variant. To use a
calendar, start from a preset without a fixed phase, such as `core.spruce`.

## Shore and wetland settings

### Inland banks in Creator

Copy [Citadel Lake](../assets/maps/citadel) in **World**. Select a
**Lake seed** or place one in a closed basin. Keep the seed below its
positive water level and away from the edge of the survey. **Apply** changes
the selected entry in `design.json` under `geology.lakes`. For example,

```json
{
  "centre": [2.045, 2.858], "level_m": 421,
  "shore_width_m": 20, "shore_relief_m": 2.8, "shore_shelf": 0.75
}
```

The centre is in kilometres east and south from the north-west corner.
Bank reach (`shore_width_m`) runs from one survey step to half the map
width. Bank relief (`shore_relief_m`) runs from zero to half that reach.
Shelf strength (`shore_shelf`, 0–1) flattens gentle pockets. A reach
of zero disables shaping and requires zero or absent relief and shelf.
All three default to zero. The compiler shapes the connected margin
before the final flood, respecting protected terrain. This changes the
physical bed. Rebuild and check access at ground level. The build rejects
overlapping lakes and water spilling out of the survey.

In **Terrain processes → habitats.json → environment**, `lake_fetch`
includes inland water when calculating general exposure for habitat and
soil rules. Separately, `directional_fetch` bakes shelter for [moving
water](#open-water) from the distance across connected inland water in
eight directions. Both are optional booleans, default false. Enable both
for a new Citadel-style lake. **Save & build** after applying. Directional
water spans require a matching reader on every client and server. Version
your package and retain older builds for existing campaigns.

### Coastal relief and habitats

The [island example](../assets/maps/bothnia/design.json) uses optional headlands
with width_m, height_m and bias to control rock relief along the coast.
The focus is the coordinate origin. It no longer requires a height patch.
The public terrain compiler also accepts these optional habitat settings.

* In habitats.json, environment.fetch_m lists open-water measurement radii.
  Keep radii positive and supply at least one. drain_grade, rise_m and
  reach_m control how quickly moisture falls with grade, elevation above
  the nearest water and bank distance. Use positive values.
* The shores list runs in order. Each rule assigns a soil column on land
  within width_m of water and below height_m elevation. Restrict exposure
  with min_open and max_open in [0,1], or slope with min_grade and max_grade
  as rise over run. Later matching entries win. Map the resulting soil
  codes to habitat letters as usual. Plots and runway exclusions follow.
* In habitat definitions, cluster, saplings, shrubs, litter
  and reeds are fractions in [0,1]. stone_scale runs from 0.1 to 3.
  hummock_m controls physical relief up to 0.6 m with spacing_m from
  3 to 30 m. Set all four of stocking, grass, rocks and wood to zero to
  keep incoming neighbouring vegetation out of a clearing.
* On a world, water_absorption controls optical attenuation per metre
  (0.05–10), foam sets the maximum amount (0–1) and ripple_rate sets
  animation speed (0–5). The shader estimates the visible bed from the
  terrain atlas. This is independent of vehicle and infantry contacts.

For a standalone export from the repository root, use a fresh output
directory outside the game installation to avoid an ID collision.

```powershell
python tools/build_package.py assets/maps/bothnia out/Bothnia --cache build/cache/Bothnia
```

The optional World 2 environment_grid follows habitat_grid and has the same
side length. Each sample consists of three printable ASCII characters.
Subtract 33 from each byte to get bank distance in 2 m increments,
moisture potential in ninetieths and exposure in ninetieths. Each encoded
value ranges from 0 to 90. The renderer and simulation interpolate the
same four neighbours. A deterministic weighted choice gives each plant
one species and location. This layer stores no mutable weather or tracks.

## Campaign slots

**Use a fresh slot on the first run of this build.** M08.4 retires the global
M08.3 package lock. Older slots remain on disk and require their original
build and content. No automatic conversion is attempted.

A campaign checks the mission, world, survey revision, solo or host role,
script and modules, and the exact versions and manifest fingerprints of
the owning package and its dependencies. A valid unrelated mod can come
and go. Editing any definition in a required manifest still changes its
fingerprint, even if the edit affects a different mission. A mismatch
stops the restore and explains why. A corrupt generation can fall back
to the previous intact one. An intact but incompatible save cannot.
LAN peers still need the same active content.

An official mission and a mod preset use the same fields. Authors can inherit them or override them in their mission definition.

```json
{
  "preset": "core.grid",
  "campaign_slots": true,
  "campaign_seconds": 300,
  "campaign_offline_environment": false,
  "campaign_run_empty": false
}
```

Slots default to disabled unless inherited. The interval accepts 1–86400 simulation seconds. Offline catch-up requires a calendar and advances weather on load. The last option lets an empty dedicated server continue simulating. In standard sessions, existing selective script progress remains separate.

On a launchable choice in Play, **C** cycles standard play and slots 1–9. **Enter** starts or resumes solo. **H** hosts with separate network slots. **F11** requests a save. Clean shutdown saves again. **B** arms a copy on the next launch into the following slot, wrapping from 9 to 1. An existing destination is refused. Preview and guests have no campaign writer.

For a dedicated campaign, run `.\Server.exe bothnia.explore first` from
PowerShell in the game folder. After shutdown, run
`.\Server.exe bothnia.explore first branch` to create an independent copy
and exit. Run `.\Server.exe bothnia.explore branch` to host the copy.
Slot names use lowercase identifiers up to 32 characters. Keep the entire
campaign directory and its exact packages. Only open trusted local saves.
See [limits and rollback](results/m07.md).

Register callbacks when the module loads. Use named timers in campaign missions. Keep mutable state in mission values and pass JSON data to scheduled handlers. Top-level registration runs on load. The start event runs once.

```js
mission.handler("report", (state, data) => mission.set("phase", data.phase));
mission.onStart(() => mission.after(30, "report", {phase: 2}));
```

The same argument form works with `mission.every`. Anonymous timers cannot resume. The existing 256 KiB script snapshot limit includes timers and zone state. Existing selective progress has no implicit conversion to a campaign.

## Winter forests and road margins

Use [Bothnia's woods](../assets/maps/bothnia/vegetation/woods/definition.json) as a working example. Editing
the vegetation preset changes growth without editing the baked survey. Separate
seeds protect established trees when changing infill. Every generated stem
uses the same solid placement in the simulation and both renderers. Setting
forest density to zero suppresses regrowth too.

For finer automatic alignment add `station_m` (12–128, default 44) and
`lateral_m` (2–64, default 16) to the route preset. These are longitudinal
and cross-track search intervals in metres. Limit the search to 32 offsets
per side. Search is offline and pins endpoints and shared junctions.
Use `search_m` of zero to follow the guide with normal smoothing. The
manual option also disables horizontal smoothing. A worn route may add
`bank_wave_m` (1–100 m) to vary piles of soil along the verge. This writes
a sixth value on `route_wear`. Omit it for the original bank profile.
Add optional `tread_m` (0–0.03 m) after `bank_wave_m` for broken physical tread relief. Both apply to worn routes. Rebuild clients and servers together before using either extended record.

A worn route with both fields may also specify `rut_variation` (0–1,
default 0). This varies groove width and depth across the bed. When
positive the map compiler writes two drainage coefficients after the
six coordinates of each route span. They follow the downslope outlet
at each station, interpolating continuously between stations. The
section drainage still controls the ditch. Old records without these
fields remain readable. Build both endpoints with the same compiler.

After `rut_variation`, the optional `rut_lip_ratio` sets the ridge
height as a fraction of nominal groove depth before local wear. It
accepts 0–0.6 and defaults to 0.26 when omitted. At 0.088 m depth and
0.43 the nominal ridge rises 37.8 mm. The compiler appends the ratio
to `route_wear` only when supplied. A zero ratio suppresses this ridge.
The same bed feeds contacts and rendering. Bake again after editing
[route profiles](../assets/maps/bothnia/routes.json).

### Surface settings

Use the same [package](../assets/maps/bothnia/package.json) fields for a world supplied by a mod.
The environment owns the physical rule. The other settings affect presentation only.

| Owner | Setting | Range and default | Purpose |
| --- | --- | --- | --- |
| Environment | rut_fill | 0–1, default 0 | Fraction of depression depth available locally. Zero keeps the previous wet-soil response. Positive values require actual surface liquid or ice. |
| Environment | rain_softening | 0–1, default 0 | Maximum extra weakening from traffic churn in wet deformable ground. Drying or ground frost suppresses the extra loss. |
| World | wet_darkening | 0–1, default 0.22 | Maximum moisture darkening |
| World | water_roughness | 0.04–1, default 0.16 | Roughness at full liquid coverage. Use wave_scale for wave amplitude. |
| World | water_reflection | 0–1, default 0 | Strength of terrain and tree reflections in open water, including lakes and river reaches |
| World | canopy_reflection | 0–1, default 0 | Strength of static terrain, structure and forest occlusion in reflected sky |
| World | rut_detail_m | 0–16, default 0 | Inner road refinement radius around a position snapped to 4 m |
| World | grain_strength | 0–2, default 0 | Short-range photographed grain on tracks |
| World | stone_size | 0.25–3, default 1 | Scale of small decorative stones |
| World | leaf_width | 0.25–3, default 1 | Width of close grass blades and fronds |
| World | grass_sway | 0–2, default 1 | Response to the local wind, with 0 for still plants |
| Habitat | tuft_scale | 0.25–1.75, default 1 | Size of off-road tufts and fronds, and height of sparse grass |

See [Skarv's habitat definitions](../assets/maps/skarv/habitats). Its field uses
`tuft_scale` 1.32, fen 1.22, taiga 1.04 and ridge 0.82. Set this on the
habitat or inherit it from a preset. Use `clumps` and `grass` to change
density independently. Road margins keep their own size rule. The world's
`grass_sway` changes rendering only. Wind and snow come from the environment.
Loose snow shortens exposed grass, then the raised snow surface hides it.
Foliage recovers as cover melts. Static distant detail and debris stay still.
These controls do not alter physical cover or require a new elevation bake.

The world terrain resource accepts eight RGB8 square layers at 128, 256,
512 or 1024 pixels per side. Optionally append three equally sized RGB8
layers for snow, mud and gravel in that order. Red and green encode the
two slope components with neutral 128, blue encodes height. Keep the edges
tileable. With eight layers the renderer still derives these channels from
the source photographs. Both paths have the same runtime texture count.

For changing atmospheric depth, set `visibility_m` on the world and
optionally `storm_visibility_m` (10–1,000,000 m) on the environment.
The renderer blends extinction by front coverage at the eye and applies
its height falloff along each ray. Both projections see the same air.
This does not change page range, sensing, projectile travel or collisions.
Omission keeps the clear visibility setting.

Add the following five fields together to a [route preset](../assets/maps/bothnia/routes.json).
Distances start at the edge of the road surface. Each preset has its own mix.

| Field | Constraint | Use |
| --- | --- | --- |
| trunk_clearance_m | At least young_clearance_m, up to shoulder_m + blend_m | Setback for mature and secondary trees |
| young_clearance_m | 0.25 m or more | Minimum roadside sapling setback |
| strip_m | 0 to shoulder_m + blend_m | Outer limit of verge regrowth |
| regrowth | 0–1 | Chance before habitat sapling weight, density and spacing |
| snow_hold | 0–1 | Retention on the road, with 1 leaving habitat snow unchanged |

The shared writer emits an optional `route_margin` after its section, in
the order trunk, young, regrowth, strip, snow. Omitting the group preserves
legacy clearance. Optionally append all three snow fields in the order below.
Omit the trio to keep the previous profile.

| Route field | Range | Meaning |
| --- | --- | --- |
| snow_edge_m | 0 to the smaller of 4 m and half the road width | Maximum sideways snow reach. Zero disables the variation. |
| snow_wave_m | 5–40 m | Broad pattern wavelength across the survey |
| slush | 0–1 | Intensity of the dirty wet transition |

Use a snow hold below 1 for the road treatment. Snow depth follows the
current climate and local compression. The slush control changes
presentation only. This does not shift the surveyed road or clear more
trees. Rebuild the map after editing [routes.json](../assets/maps/bothnia/routes.json).
Bothnia 17 leaves the optional edge trio off all roads. Use `snow_hold`
of 1 to inherit surrounding snow. With a worn route you can also set
`rut_snow_hold` (0–1) to reduce retention only in existing wheel grooves.
The writer appends `ruts` and this value to the five margin values.
The setting requires `rut_m` above zero and excludes the side treatment.
With no wheel setting only fresh traffic disturbs the inherited snow.
The forestry track example uses 0.105, local roads 0.16 and maintained
tracks 0.22. The underlying materials still apply when the snow melts.

In [habitats.json](../assets/maps/bothnia/habitats.json), the
optional `snow_hold` object maps habitat letters to loose depth multipliers
from 0.05 to 2. Unspecified habitats use 1. The writer emits one
`snow_hold A 0.72` style record per entry. Rebuild the map when changing
these sources. The water budget remains regional. The tyre and foot contact
model samples the exact local profile. The renderer approximates it using
vertex interpolation and signed road coordinates. Snow relief is visual.
The collision bed still follows the surveyed terrain and physical ruts.

Use the mission environment's `initial_snow_mm` for the starting blanket.
For cold precipitation, `snowflakes` selects a maximum of 0–4096 candidates
around each camera, default 0. Setting it to zero leaves the weather simulation
active. The same particle list supplies the main view and optic. The graphics
weather field quantises snow to centimetres up to 90 mm and five centimetres
above it, saturating at 390 mm. Saved simulation data keeps its own precision.


### Open water

In **World → Lake surface**, choose the split world definition that
references the local survey. Apply the changes, then save the project.
Offline, export `definition.json` to the selected path. Leave a number
blank to inherit it. The standalone Creator also exposes these controls
on island world presets. See the [Citadel world](../assets/maps/citadel/worlds/world/definition.json)
and [bank controls](#inland-banks-in-creator).

| Field | Values | Effect |
| --- | --- | --- |
| `water_motion` | `legacy` (default), `weather`, `glass`, `calm`, `breeze`, `moderate`, `chop` | Keep the existing profile, follow the wind, select still water or use a fixed wave strength. |
| `wave_scale` | 0–2, default 1 | Scale the wave amplitude. |
| `wave_height_m` | 0–0.15 m, default 0.06 | Limit cosmetic displacement from the mean level. Zero keeps shading only. |
| `ripple_rate` | 0–5, default 1 | Scale animation speed. Zero freezes the phase. Use `glass` for a flat mirror. |

For example, a mission that requires Citadel 2 can inherit
`{"preset":"citadel.explore","water_motion":"chop"}` to override that
mission alone. Omit the override to follow the selected world. The loader
rejects unknown modes and out-of-range numbers. These choices leave
physical water level, buoyancy and contacts unchanged.

For weather, set the environment's wind in metres per second. The
renderer samples wind at the mission focus. Moving fronts ease in over
three seconds. A fixed strength uses the authored wind direction. Shared
environment grids supply depth and general shelter. Enable directional
fetch for eight-way shelter from the surrounding bank. Maps without the
environment grid retain flat geometry. Fine water motion fades to zero
at tile edges, in the shallows and by 48 m. Only the visible surface moves.
The underlying bed and the mean water altitude are the gameplay values.

On an enabled map the renderer samples the survey height and habitat grids
once at 512 × 512 (1 MiB of raw texels). Visible water traces a bounded ray
through it in world space. Misses, disabled worlds and worlds without
survey grids use sky reflection. Narrow peaks and banks may disappear in
this approximation. The reflection includes broad tree cover. It omits individual
branches, dynamic objects, altered terrain and the full cloud volume.

### Winter surface example

Bothnia 17 retains the annual cycle. Its repeating western front uses
`front.west.cooling_c` of −5 to warm the affected area by up to 5°C.
It begins with 1.75 mm of surface water and `rut_fill` of 0.26.
These environment choices affect gameplay. Changing `canopy_reflection`
or `water_roughness` only changes the image. A zero canopy strength
keeps directional sky and skips local skyline queries.

Liquid and ice each use four bits per weather sample with a square-root
curve up to 12 mm before local retention. These are display limits only.
The seasonal field and contacts retain their full precision.

## Vehicle damage and separation

A vehicle preset or derived mod record can set `damage_mode` to `components`
(default), `threshold` (route damage to hull condition, stop propulsion at zero)
or `disabled`. A mission may override the whole fleet with
`provider.vehicle_damage` using the same values. Use a fresh campaign after
changing content. The loader resolves names once for each definition.

For example, merge these fields into a record inheriting `core.utility`.
The existing wheel keeps its original geometry and mass.

```json
{
  "preset": "core.utility",
  "part.wheel0.armour": 0.1,
  "part.wheel0.resistance": 1.2,
  "part.wheel0.strength": 2.0
}
```

- Give a collision box a `part.<id>.target` naming a component or `hull`.
  Numbered damage slots remain compatible. Keep at least one permanent hull box.
  Vehicle defaults include `hull_armour`, `hull_exposure`, `dent_m`,
  `crash_damage`, `wheel_strength`, `panel_strength` and `panel_kg`.
- Each hit subtracts armour from the normalised load and divides the positive
  remainder by resistance. One cumulative unit disables the part. A positive
  strength sets the cumulative load for separation. Zero keeps it attached.
  Exposure runs from 0 to 1. Mirrored doors use the additional suffix `.right`.
- Use `parent` for physical attachment and `input` for functional supply.
  A detachable section needs positive `mass_kg` and half extents `hx`, `hy`,
  `hz` in metres. Use local `x`, `y`, `z`. Wheels derive shape from the axle
  setup. Assigned mass comes out of dry mass. Use a section for detachable
  geometry, with the box targeting it. Avoid baking it into the main body mesh.
  Optional detached mesh names append `.broken` to the panel or section mesh.
  Wheels use `wheel.broken`. Keep TOP1 names within 15 bytes.
- `ignition` sets the minimum single hit loss for direct ignition. Zero disables
  direct ignition. `spread`, `heat`, `resource` and `loss` control linked fire,
  heating and local stores. Vehicle fields include `overheat_c`, `thermal_loss`,
  `fire_damage`, `burn_lps` and `suppression` (automatic discharge seconds).
  Ammunition uses a one-shot authored store. Do not count it as inventory stock.
- In authoritative mission callbacks, `mission.vehiclePart(host, "wheel0")`
  returns a frozen snapshot with `condition`, `integrity`, `fire` and
  `detached`. Unknown hosts and names raise errors. Avoid publishing private
  diagnostics to players through mission UI.

See [verification and outstanding work](results/m08-damage.md).

## Vehicle service and recovery

Stock vehicles and mod presets go through the same assembly compiler. A name
such as `engine` below refers to an existing local component ID. No mesh is
required. This example inherits the utility's existing recovery points and
adds a powered side point.

```json
{
  "preset": "core.utility",
  "service.level": 2,
  "service.radius_m": 10,
  "service.fuel_l": 80,
  "service.materials": 8,
  "service.foam": 6,
  "repair.engine.basic": 0.35,
  "repair.engine.field": 0.8,
  "repair.engine.seconds": 45,
  "recovery.side.part": "hull",
  "recovery.side.x": 0.95,
  "recovery.side.y": 0.4,
  "recovery.side.limit_kn": 90,
  "recovery.side.pull_kn": 50,
  "recovery.side.length_m": 20,
  "recovery.side.speed_mps": 0.6
}
```

### Vehicle fields

- `service.level` ranges from 0 to 3. Level 1 includes an onboard basic kit,
  2 provides nearby field support, and 3 is a mobile workshop. The default
  support radius is 8 m from the target envelope. `service.reach_m` limits
  continued work. Starting work requires the usual physical interaction.
- `repair.<part>.basic` and `.field` are condition ceilings between zero and
  one. `.seconds` sets basic duration. `.replace` permits field replacement,
  true by default for wheel stations, including tracked running gear.
- `service.fuel_l`, `.charge_ah`, `.ammo`, `.foam` and `.materials` are finite
  service stores. Ammunition goes to declared component stores. Cargo and
  carried ammunition remain separate. `service.fold_seat` identifies a passenger
  seat that a workshop can exchange for use of a cargo rack. Park, vacate the
  seat and unload the rack before switching.
- Each `recovery.<name>` needs `.limit_kn`. Set local `.x`, `.y`, `.z` in metres
  and an optional `.part` to follow a breakable component. Positive `.pull_kn`
  enables winching. Default length is 15 m and speed is 0.65 m/s. Author the
  sockets on accessible surfaces. The solver supports a single outgoing
  connection on each host and multiple recovery vehicles on distinct points.
- Transport decks require `service.deck_kg`, `.deck_length`, `.deck_width`
  and a suitable `.deck_y` for the cargo vehicle centre. Provide physical
  deck geometry and accessible attachments in the assembly. Park the load in
  alignment before securing it. There is no automatic loading or teleport.

### Items, missions and scripts

An item can supply space-separated `service_tools` capabilities from
`toolkit field jack mechanic extinguisher`. Use `materials` alone on a loose
consumable. Examples include `core.tools`, `core.fieldkit`, `core.extinguisher`
and `core.repair_stock`. Issue them through normal inventory definitions.

Mission flags are `service.enabled` (default true), `service.require_mechanic`,
`service.require_materials`, `service.field_rebuild` and `service.proximity`
(default false). Proximity relaxes which part can receive fuel and charge.
The worker must still interact with the vehicle. Set `service.time_scale`
as a duration multiplier, or override `service.field_seconds` and
`service.workshop_seconds`. Set `service.workshop_x`, `service.workshop_z`
and `service.workshop_radius` for a circular maintenance area in metres.

In authority callbacks, `mission.vehicleService(host)` returns a frozen record
with `enabled`, `working`, `progress`, `connected`, `target`, `tensionN`,
`materials`, `fuelStock` and `cargoLayout`. Use `mission.vehiclePart(host,name)`
for individual faults. Scripts can query these records. Workers use ordinary
character commands with the same checks for ownership, permissions and stock.

## Volumetric weather

In Creator, select **volume_profile / layered_weather** from the core presets.
Exporting supplies an environment and a preview mission. In an existing
package, link a profile from the selected environment. Here is a complete
example for Mods/Lake/package.json.

```json
{
  "id": "lake",
  "version": "1",
  "requires": {"core": "1"},
  "definitions": {
    "layer": {"preset": "core.layered_weather", "base_m": 620,
              "thickness_m": 510, "coverage": 0.44, "seed": 840531},
    "air": {"preset": "core.winter", "wind_x": 3.2, "wind_z": 0.9,
            "volumetrics": "lake.layer"},
    "play": {"preset": "core.grid", "name": "Lake weather", "environment": "lake.air"}
  }
}
```

The [Skarv winter environment](../assets/maps/skarv/environments/winter/definition.json)
links to the [lake weather profile](../assets/maps/skarv/volume_profiles/lake_weather/definition.json). The profile is resolved when the session starts. Altitudes use
world Y in metres. Values apply to every player and to the authority.

| Profile fields | Meaning and accepted range |
|---|---|
| enabled, seed | Boolean switch and integer seed from 0 to 2,147,483,647 |
| base_m, thickness_m | Base −10,000 to 30,000 m and depth 20 to 8,000 m |
| repeat_m, drift | Tile width 256 to 64,000 m and environment wind multiplier 0 to 8 |
| coverage, extinction_per_m | Density bias 0 to 1 and peak cloud extinction 0 to 1 per metre. Zero for either removes the cloud field. |
| range_m, samples | Integrate cloud out to 100 to 50,000 m, with an integer maximum of 8 to 48 steps per ray. These affect sensors too. |
| mist_level_m, mist_height_m | Peak density plane −10,000 to 30,000 m and exponential falloff distance 1 to 4,000 m above and below it |
| mist_extinction_per_m | Mist at the peak, 0 to 0.5 per metre. Zero removes mist. |
| shadow, multiple_scattering, detail | Each 0 to 1. Adjust ground shadow, diffuse fill or fine lighting variation without changing visibility. |

To restore the previous sky set `volumetrics` to `"disabled"` on the
environment, omit the link entirely or disable the profile. A disabled
weather provider clears the link too. Keep the previous package version
for existing locked sessions. Changing cloud controls does not require
changing the terrain source. The profile applies one repeating layer.
Storm fronts still influence the existing air visibility at the observer.

## Smoke and fire

See [NightSignals](../assets/templates/NightSignals/package.json) for timed sources on Meridia. Follow the [mission installation steps](#flares-sparks-and-tracers). Watch beside the vehicle for fire after about a second and a smoke screen after six seconds. Existing missions need no new map or launcher mode.

In Creator choose a preset below, edit its fields and export. Each uses an inherited effects definition and a mission referencing it. A mission may override any number of bindings together. Use `atmosphere: false` on its effects record to disable local emissions independently of weather. Legacy records without this switch keep local emissions inactive.

| Effects binding | Public record | What it controls |
|---|---|---|
| screen, dust, soot | smoke_profile | Linear colour, initial radius, growth, wind coupling, vertical speed, decay, extinction and turbulence |
| combustion | combustion_profile | Fuel, consumption, heat and smoke interval in multiples of 10 ticks |
| flames | flame_profile | Colour, power, size and ember count |
| heat | heat_profile | Cooling, injury, inhalation, local snow loss in mm/s and heat haze |
| spread | spread_profile | Eligible fuel.* surface roles, ignition delay, reach and wetness threshold. Set enabled false for no spread. Set wide true for successive generations. |
| sensors | sensor_response | Visible, infrared and laser extinction multipliers and minimum transmission |

For example, these entries go under a package named `winter` in its definitions object, with core declared as a dependency.

```json
{
  "mist": {"preset":"core.screen","decay":0.41},
  "policy": {"preset":"core.spread","enabled":false},
  "fx": {"preset":"core.impacts","screen":"winter.mist","spread":"winter.policy"},
  "source": {"kind":"air_source","medium":"smoke","x":0,"y":1,"z":5,"tick":100,"duration_ticks":600},
  "play": {"preset":"core.grid","effects":"winter.fx","air.example":"winter.source"}
}
```

Use any unique air.* mission binding. Coordinates use world metres with Y up. The mission clock runs at 100 ticks/s. Sources are processed in groups of 10 ticks. Smoke, dust and soot repeat over the requested duration. Fire ignites once and burns according to fuel. The current budgets are 128 scheduled bindings, 256 clouds, 128 active fires and 8,192 persistent scars per mission. At capacity matching overlapping clouds can merge. Excess requests are dropped and counted.

During a mission callback the authority may queue up to 32 operations per update. A true result means queued. Queries read the current state before queued writes. Unavailable providers, invalid coordinates, unsupported roles and excess commands throw an error.

```js
mission.onStart(() => {
    mission.emitSmoke(0, 1, 5, "dust")
    mission.ignite(3, 0.1, 5)
})
```

- `mission.emitSmoke(x,y,z,type)` defaults to smoke and also accepts dust or soot.
- `mission.extinguish(x,y,z,radius)` defaults to 2 m with a maximum of 50 m. Nearby vehicle sections and ground fires can be extinguished.
- `mission.smokeDensity(x,y,z)` sums local parcel extinction at a point. `mission.heatAt(x,y,z)` includes burning vehicle sections. Both require the local effects provider.
- `mission.transmission(x,y,z,u,v,w,sensor)` returns the fraction reaching the endpoint, from 0 to 1. Enabled weather and local parcels contribute along the same path. Either provider suffices. Choose visible (default), infrared or laser. Solid visibility requires a separate geometry check.

## Models

Use the same model record for official and community art. For example,
put the following package.json and crate.glb in Mods/Crate. The mission
inherits Sandbox and places two instances of one resource.

```json
{
  "id":"crate","version":"1","requires":{"sandbox":"1"},
  "definitions":{
    "art":{"kind":"model","source":"crate.glb","lod":"automatic","lod_error":0.02},
    "map":{"preset":"sandbox.floor",
      "prop.a.model":"crate.art","prop.a.x":0,"prop.a.y":0,"prop.a.z":0,
      "prop.b.model":"crate.art","prop.b.x":2,"prop.b.y":0,"prop.b.z":0,
      "prop.b.scale":0.75,"prop.b.yaw_rad":1.57},
    "play":{"preset":"sandbox.test","world":"crate.map","name":"Crate comparison"}
  }
}
```

- Use metres, glTF Y up, one unique name per node, uncompressed triangles
  and UV0. Export GLB or glTF 2.0. Keep external buffers and images under
  the model directory. Embedded binary buffers and GLB image views work.
  Use separate PNGs for glTF images. Avoid sparse accessors, required
  extensions, morphs and compressed meshes. Use at most four weights.
- Static props use the default scene, opaque base colour and optional PNG
  up to 4096 × 4096. Export opaque pixels. The compiler preserves normal
  and metallic/roughness image slots, joints, bind transforms and animation
  tracks for later use. These additional maps do not yet drive shading.
  Character previews can play clips. Creator previews base factors and supports 200,000 triangles.
- Base colours and light are combined in linear space. Use linear glTF
  colour factors with sRGB PNGs. The default repeats on S and T with
  trilinear minification and linear magnification. A texture can reference
  a glTF sampler with independent repeat (10497), clamp to edge (33071)
  or mirrored repeat (33648) on each axis. Use 9728 or 9729 for nearest
  or linear without mips. Minification also accepts the four glTF mip
  filters 9984 through 9987. Keep tiled UV coordinates continuous.
  For example, to clamp horizontally and mirror vertically, include
  the following fields in the glTF document. Point the material's
  `baseColorTexture.index` at texture 0.

  ```json
  {
    "images": [{"uri":"tile.png"}],
    "samplers": [{"wrapS":33071,"wrapT":33648,"minFilter":9987,"magFilter":9729}],
    "textures": [{"source":0,"sampler":0}]
  }
  ```

- Set `lod.1` through `lod.4` or `shadow` to alternative source filenames
  for individual overrides. Match node names, transforms, material names and
  skeleton. Automatic generation respects seams and a relative error from
  zero to one. Use `"lod":"manual"` to disable generation. Gaps reuse the
  previous available level. A visual level inheriting a texture by material
  name still needs UV0. An opaque shadow can omit both the image and UV0.
  Level selection only affects presentation.
- Play indexes metadata at discovery and prepares models for the selected mission. Full validation also checks unused models. Source edits,
  dependencies, compiler revision and settings determine the disposable
  Cache/Models entry. Source imports still read dependencies to check for
  edits. To distribute a precompiled asset, copy the generated .top2 from
  a clean test cache, rename it and use that filename as source. Omit all
  separate level files. Keep original editable art elsewhere. A bad source
  reports an error and leaves the previous cache entry intact. Restore the
  source to roll back. Cache files are never gameplay authority.
- TOP2 v1 models use the default sampler. Recompile from the glTF source
  to recover authored wrapping or filters discarded by older compilers.
  The compiler writes TOP2 v2 only when a material needs a non-default
  base sampler. V2 adds one byte per material and requires an updated reader.
- An item or vehicle can refer to a model ID via `model`. Its rigid adapter
  expects a mesh node named `body`. Vehicle meshes use the same opaque
  base-colour image, UV0, sampler and linear tint as static props. UVs
  follow hinges, rolling wheels, dents and detached parts. Colour-only
  vehicles require no UVs. Loose item meshes use the material colour.
  Existing TOP1 resources and data-only definitions remain valid. Visual props do
  not create gameplay collision. For a separate solid, use the existing
  structure box syntax with `collider` in place of `box` and the solid flag
  set to 1. See sandbox.fixtures and sandbox.floor for an example.

## Standing character previews

The reference in Sandbox uses a normal character definition with optional
art. It does not spawn an actor, grant inventory, change hit detection or
require a GPU on the server. Copy this example into Mods/Study/package.json
to preview a second instance with a different animation weight and phase.

```json
{
  "id":"study","version":"1","requires":{"sandbox":"1"},
  "definitions":{
    "motion":{"preset":"sandbox.standing","weight":0.2,"speed":0.8},
    "subject":{"preset":"sandbox.infantry","motion":"study.motion"},
    "map":{"preset":"sandbox.floor","prop.second.character":"study.subject",
      "prop.second.x":1.5,"prop.second.y":0,"prop.second.z":0,
      "prop.second.phase":0.25,"prop.second.yaw_rad":0.4},
    "test":{"preset":"sandbox.test","world":"study.map","name":"Standing pair"}
  }
}
```

For your own model, reference a public model ID in the character's
`model` field. Name your rig nodes freely. Map `bone.<role>` on the
skeleton to the exact exported node name. Use a normal animation record
with `idle` and optional `overlay` clip names. Set `mask` to the role at
the root of the subtree receiving the overlay. Without a mask the whole
rig receives the overlay. Weight ranges from 0 to 1, speed from 0 to 8 and
starting phase from 0 to 1. Omit clips to inspect the rest pose. Each
layer loops at the length of its longest channel. Use ordinary local
translation, quaternion rotation and positive uniform scale. The current
vertex layout supports four influences and 256 total joint entries per
model. Split larger rigs before export. View-dependent mesh detail cannot
advance an action. See sandbox.roles, sandbox.standing and sandbox.infantry.

## Live character art

Choose a mission's `character` record to bind the session's presentation.
A character can omit art. For a skinned subject, start from `core.human`,
`core.human_rig` and `core.walk`. The built-in woodland model is a normal
model record. A package can use its own GLB with the same compiler. Use
metres, Y up, positive Z forward and a standing bind pose. Use one skin.
Map the hips, chest, head and paired thigh, shin, foot, arm, forearm and
hand roles. Descendants inherit the closest mapped transform. The current
spine, ribs, neck and shoulder roles follow the chest. Set `chest_anchor_m`,
`head_anchor_m` and `sole_m` to suit the bind pose. For distinct finger
motion in the stationary preview use clip channels.

Assign `wear.<material name>` on the character. The default is `body`.
The other slots are `uniform`, `field`, `base` (no uniform), `vest`, `pack`,
`helmet`, `glasses`, `radio`, `head` and `hands`. Use separate primitives
for independently visible pieces. An equipped rigid item with its own
model takes precedence over the equivalent clothing. Use `head_style` to
select one head material and `build_scale` (0.85–1.15) for live torso width.
The woodland choices are `mask` and `hood`. Keep critical geometry out of
unconditional body materials if it must disappear in first person.

For example, add these definitions in a package called `north` requiring
Sandbox 1. The sample and playable body share art. Only the sample plays
the standing clips.

```json
{
  "gait":{"preset":"sandbox.standing","walk_cycle_m":1.4,"jog_lift_m":0.1},
  "scout":{"preset":"sandbox.infantry","motion":"north.gait","head_style":"hood"},
  "floor":{"preset":"sandbox.floor","prop.sample.character":"north.scout"},
  "play":{"preset":"sandbox.test","name":"Scout trial","world":"north.floor","character":"north.scout"}
}
```

For walk, jog, sprint, crouch and crawl, set `_cycle_m` for the distance of
one full stride and `_lift_m` for boot clearance. The first three also use
ascending `_speed_mps` blend points. Set `shoulder_swing_rad` and
`slope_limit_rad` in radians. The shared movement solver drives the live
pose, including treatment and impaired movement. Mesh detail stays visual.

### C07 movement and handling

Select the animation through the character's `motion` and the weapon
through the loadout's `item.rifle`. These examples go inside
`definitions` in a package requiring core 1.

```json
{
  "patrol_gait":{"preset":"core.walk","walk_speed_mps":1.4,
    "brake_mps2":26,"view_bob_m":0,"landing_dip_m":0},
  "compact":{"preset":"core.rifle","muzzle_m":0.62,"support_z":0.38,
    "reload_ticks":180,"remove_remaining_pct":70,
    "insert_remaining_pct":30,"chamber_remaining_pct":10}
}
```

- Walk, jog and sprint speeds drive actual movement. Set `crouch_mps`,
  `accel_mps2`, `brake_mps2`, `air_mps2`, `reverse_scale` and
  `strafe_scale` on the motion. Set `patrol_controls` to 1 to send line
  patrols through character controls. Omission preserves legacy fixtures.
- `blend_per_tick` controls response at 100 Hz. `turn_limit_rad` caps
  hip lag. `plant_weight` scales lateral support and pelvis correction.
  `view_bob_m` and `landing_dip_m` only affect the rendered eye.
- On the motion profile, `weight_shift_m` sets lateral hip travel,
  `hip_swing_rad` controls pelvic rotation and `rifle_brace_rad` turns
  the chest towards the supporting arm. `patrol_low_ready` set to 1
  lowers rifles on looping waypoint orders. Investigation and engagement
  can raise them using the usual readiness control. Human control takes priority.
- On the skeleton, `grip_curl_rad` enables a simple closed grip for
  hand descendants. Use it with fingers hanging down the bind Y axis,
  curling inward about Z. Set `palm_m` to the wrist-to-knuckle distance.
  Set curl to zero for rigs with different axes or other hand attachments.
  Omission on a new skeleton keeps rigid hands. The default human rig
  uses 0.91 radians per joint and a 0.075 m palm.
- Cosmetic updates use increasing `skin_range_m_0` through `skin_range_m_2`
  and `skin_hz_0` through `skin_hz_3` (1–100). The local body updates every
  frame. Gameplay joints stay current. A new identity or large head movement
  forces an early refresh. One changed row refreshes its whole skin page.
- Define `stock`, `support`, `rail`, `trigger` and `mag_grip` with suffixes
  `_x`, `_y`, `_z` in metres to the right, up and forward. Trigger and
  magazine X values mirror by hand. `sight_x` and `sight_y` align the
  sight at full aim. `muzzle_m` sets forward distance, `bore_y` sets
  height and `extension_m` adds muzzle attachment length. Set
  `ready_side_m`, `ready_drop_m`, `low_angle_rad`, `raise_per_tick`,
  `lower_per_tick` and `aim_per_tick` for handling.
- Reload markers count down from 100. Remove at 55–94, fetch at 50,
  insert at 6–45 and chamber later at a distinct positive tick. Zero
  chamber timing feeds on insertion. A live chamber is retained.
  Interruptions preserve committed inventory changes.

In Creator import the GLB, open **Character rig and Sandbox playback**,
inspect the skeleton, set the exact role names and clips, then tick the
playable export option. Save package.json beside the model and its local
dependencies under Mods. Select the exported preview mission for playback.
The browser canvas displays the bind pose.

## Body proportions (C04 stage 30)

Set dimensions on the character's skeleton preset, in metres. For example,
an external package can give a character a rig derived from this record.

```json
{
  "scout_rig": {
    "preset":"core.human_rig",
    "height_m":1.794, "eye_height_m":1.68,
    "shoulder_span_m":0.428, "hip_span_m":0.196,
    "upper_arm_m":0.30437, "forearm_m":0.27173,
    "thigh_m":0.41051, "shin_m":0.43219
  }
}
```

The spans are distances between joint centres, independent of clothing.
Measure the arm from shoulder to elbow and elbow to wrist. Measure the
leg from hip to knee and knee to ankle. Use the rest skeleton for both,
since the boot sole offset is a separate presentation setting. A legacy
`arm_m` or `leg_m` takes precedence over the corresponding pair and sets
both segments to the same length. Omit those keys to use unequal links.

The solver uses these lengths for knees and elbows. Planted boots and
grips stay anchored when a target is beyond reach, with the excess taken
up at the hip or shoulder. A collapsed limb instead clamps the endpoint.
Height and eye height are validated profile measurements at this checkpoint.
They do not yet resize the collision shape or move the gameplay camera.
The existing mass and boot settings remain on the character. Use the same
package for player and AI characters. Edit the GLB to match a new shape.

### C08 weapons and controls

Run Build.bat and choose Play → Sandbox → Proving Ground → Free Practice. Press 1 and fire the carbine. Open
inventory with I. Drag a weapon from the Sandbox weapon bag to the primary
slot. This returns the previous weapon to the bag with its magazine, chamber
and selector intact. Press 2 to draw a carried pistol. Press 1 to take the
first available long gun or use inventory for a specific one. B selects
the rangefinder. Placeholder guns share their art and audio.

| Default gesture | Action |
| --- | --- |
| Double Ctrl, X, Z | Low ready, crouch, prone. X releases first when applicable |
| Ctrl with wheel or W/S, Ctrl with A/D | Adjust stance, fine lean |
| Right click, hold right mouse | Toggle sights, focus |
| F, Ctrl+F | Cycle mode, toggle safety |
| R, Shift+R, J | Reload, drop the old magazine on reload, cycle action |
| Alt+R, Ctrl+R | Estimate fill, check chamber |
| Page Up/Down, keypad +/− | Change zero or magnification within the weapon limits |
| Ctrl+right mouse, L, H | Backup sight, fitted light, rest on a supporting surface |

Open Settings → Controls or choose Controls from the Esc prompt. Search
by action, click a row, choose Primary or Alternate, then press the new
key, mouse button, wheel or modifier combination. Trigger changes the
gesture. Resolve conflicts marked ! and click Apply. The local file is
controls.ini. Import and Export use controls-export.ini in the same folder.
Reset all restores package bindings. The tap threshold is in milliseconds.

The core controls record demonstrates the public format. A controls record
uses bind.local_name with four space-separated fields. They are the engine
command, key or chord, gesture and context mask. Add 1 for foot, 2 for
inventory, 4 for vehicle, 8 for free camera and 16 for emergency release.
Use a stable package and record ID. These records bind registered operations.
Adding a completely new operation still requires an engine handler.

For a worked mod example, see [Sandbox](../assets/maps/sandbox/package.json).

- Inherit core.rifle. Set feeding to magazine, belt, internal, tube or single.
  Set modes to a space-separated subset of semi, burst and auto. Burst needs
  burst_size. Manual actions use semi and cycle_ticks. Internal feeding uses
  insert_ticks per round. Set rpm for fractional timing at 100 ticks per second.
  Otherwise interval_ticks applies. Use a one-round well for single loading.
- A calibre links compatible stores. Use stock entries for the gun, its well
  and each spare. Numbered feed entries address ammunition stores in issue
  order starting at zero. Each repeating list runs from bottom to top.
  Set equipment_only to false and supply a volume for stowable weapons.
- Ammunition grams counts carried mass. projectile_g sets total flying mass.
  speed_mps, drag, wind_scale and flight_ticks govern travel. pellets and cone
  control spread. contacts bounds continuations. resistance.wood and other
  skin names cost joules per metre of solid prop thickness. Omitted resistance
  blocks passage. graze is the maximum incidence cosine for a hard glancing
  impact and retention is the fraction of speed retained. Vehicle sections
  continue to resolve their own damage. Appearance and tracer effects never
  determine collision.
- Set exact_ammo on a mission to expose numeric HUD and inventory counts.
  The default shows approximate fill and a separate chamber check.
- Smoke test each weapon, interrupt the pump reload with fire, change guns
  and switch back, then check that the chamber, safety and magazine persist.
  Check Ctrl chords, right-click versus hold, loss of focus and remaps after
  restart. Verify X releases a casualty without toggling crouch.

## C09 perception

In Play, select Sandbox mode and the Proving Ground map, then highlight **Sandbox - Perception** and press **P** to enter local
preview. Cycle observers and then close the overlay with **F4** (perception
in Settings → Controls). Check actor 2 at spawn, move behind the tall wall,
make a sound, then watch the last estimate age. The normal Sandbox stays empty.
The overlay requires inspect_perception and local preview. It is unavailable
in hosted and connected games.

Use any package requiring core 1. Here are three entries for the definitions
object in a package named watch.

```json
{
  "eyes":{"preset":"core.eyes","range_m":140,"curve":"0 0.35 1"},
  "sentry":{"preset":"core.human_senses","vision":"watch.eyes"},
  "test":{"preset":"core.grid","name":"Watch","perception.actor.2":"watch.sentry",
          "script_perception":true,"inspect_perception":true}
}
```

Select a perception record with provider.perception. An absent or disabled
provider leaves the system off. The stock missions select core.human_senses.
More specific assignments override earlier ones in this order.

1. Mission provider
2. perception.role.guard, perception.role.patrol or perception.role.casualty
3. perception.group.7 for members assigned group 7 via group.2 (actor ID 2)
4. perception.actor.2

A perception record links six sense definitions by stage. See
[the human senses definition](../assets/Packages/awareness/perception/human_senses/definition.json)
in the source tree and [build a package](#building-a-package) to test changes. Each stage accepts response
linear, soft or strict. An optional curve of 2–256 space-separated values
between zero and one starts at zero and overrides that response. The runtime
interpolates the table at evenly spaced inputs. Units are metres, seconds,
degrees and 100 Hz simulation ticks.

| Stage | Inputs and controls |
| --- | --- |
| vision | Range, cone, peripheral response, lighting floor, movement, prone exposure, camouflage, foliage, scan intervals, candidate count and priority slots |
| hearing | Cue ranges, hearing gain, wall attenuation, positional error and masking by engines and precipitation |
| sensors | Optical magnification and sensitivity to injury |
| recognition | Acquisition time and increasing notice, detect, recognise and identify thresholds |
| memory | Contact count, decay and uncertainty growth per second |
| communication | Delay, quality and voice, gesture and radio ranges. Same-vehicle intercom takes precedence |

Worn shirts and vests can set visual_contrast. Headgear can set hearing_gain.
Both default to 1 and accept 0–3. The mission can set sense_cell_m from 8 to
1024. Cell size changes search costs. Actual range tests remain in metres.

### Authority scripts

Opt in with script_perception. Pass a roster ID to the following functions.

- mission.stimuli(2) returns up to 64 recent observations from the last
  second, before recognition. Rows include an estimated x, y, z, tick,
  radius, signal before the response curve, confidence after the curve,
  transmission, light and mask. Source 0 is vision. Sources 1–9 correspond
  to shot, step, reload, impact, engine, door, crack, blast and speech.
  Sound rows include the cue name and omit the emitter identity.
- mission.contacts(2) returns aged estimates. Stages 1–4 mean noticed,
  detected, recognised and identified. Team 0 means unknown. Contact source
  values 0–5 mean sight, sound, voice, gesture, radio and intercom.
- mission.selectPerception(2,"watch.sentry") switches the observer to a
  profile declared by this mission. Predeclare additional choices through
  perception.choice.NAME links. Existing contacts carry over up to capacity.

Queries return copies and never supply a live target handle. The authority
runs the physical checks. Custom algorithms can consume estimates in mission
scripts, and authored profiles can change the six responses. Arbitrary
replacement of native query code is outside this implementation.

## C10 individual combat decisions

**Play → Sandbox → Proving Ground → Sandbox - Combat** starts a local training round with two opposing
guards, raised obstacles and the normal Sandbox loadout. The player is on the
friendly side. A downed participant starts a three-second countdown to a
whole-round reset. For inspection highlight the mission in Play and press
**P**. In preview use the perception action (default **F4**) to cycle the
observers. Noclip is available through the existing binding. The overlay shows
the current task, reason, stress, engagement and protection scores. Negative
scores mark ineligible actions. The point markers are remembered estimates.

An absent or disabled provider.decisions preserves existing behaviour. Enable
perception and link a decisions record to opt in. The profile, actor and
group links use the public package catalog. A complete mod example follows.

```json
{
  "id":"watch", "version":"1", "requires":{"core":"1"},
  "definitions":{
    "sentry":{"preset":"core.infantry_decisions","control":"directed",
              "engagement":"hold","allow_pursuit":false,"weight.observe":1.2},
    "test":{"preset":"core.grid","name":"Sentry test",
            "provider.decisions":"core.infantry_decisions",
            "decisions.role.guard":"watch.sentry",
            "script_decisions":true,"inspect_perception":true}
  }
}
```

### Policy selection

The mission, decisions.role.guard, decisions.group.7 and decisions.actor.2
apply in increasing order of specificity. Use group.2 to assign actor 2 to
group 7. Declare extra profiles with decisions.choice.NAME. Stock examples
include core.reserve_decisions, core.veteran_decisions and core.civilian_decisions.
A mission may set round_respawn_ticks only for local training without network
or campaign slots. Zero disables automatic reset. This resets everyone together.

| Control | Behaviour |
| --- | --- |
| directed | Follow authored routes and permit configured interruptions |
| autonomous | Score independent actions within permissions and the movement leash |
| strict | Preserve route commands and prohibit independent position changes |
| scripted | Run requested eligible actions or wait for mission commands |
| passive | Initiate no actions. Explicit route controls remain available |

Use engagement values never, hold, return, identified or custom. Hold and
custom require script authorisation. Return uses a recent passing-round cue
as a danger signal. It cannot attribute the shot to an individual. All modes
require fresh direct visual identification for a new trigger request. A
contact report, sound or stale position alone cannot authorise a shot.

The core profile is the field reference. Decision intervals, reaction,
freshness, firing cadence and deadlines use 100 Hz ticks. Distances are in
metres, turn speed in radians per second and aim tolerance in radians.
Personality parameters accept 0–1. Set weight.ACTION from 0 to 10, with 0
disabling selection of that action. Physical eligibility takes priority over
scores. The previous eligible task receives switch_margin to avoid oscillation.
Protection is crouching with a local lateral cover check. Investigation and
pursuit are short direct movements using physical controls. Neither supplies
long-distance pathfinding.

### Mission scripting

Enable script_decisions to use these authority calls. To read C09 stimuli and
contacts also enable script_perception. Select a roster ID, independent of the
inventory host ID. For example, from an existing mission module:

```js
mission.onStart(() => {
  mission.selectDecisions(2, "watch.sentry");
  mission.commandAI(2, "authorise");
  mission.scoreAI(2, "observe", state => state.stress * 0.4);
});
```

- mission.decision(id) returns a copy of the task, reason, revision, profile,
  stress and last evaluated scores.
- mission.scoreAI evaluates the supplied function on demand and retains its
  finite adjustment from −10 to 10. Invoke again from a mission event or
  timer to change it. This avoids running JavaScript on every simulation step.
- mission.commandAI accepts duty, observe, investigate, protect, reload and
  engage. A request remains selected until replaced or cancelled. An ineligible
  request waits and reports a restriction. Pause and resume use "pause" and
  "resume". "cancel" clears the request and firing release. "authorise" and
  "withhold" control the release used in hold and custom.
- mission.selectDecisions switches to a declared profile and clears adjustments,
  requested task and firing release. Connected human controls retain precedence.

The decision snapshot is private to the simulation authority. It uses the
existing save and replay paths. This API supplies scoring and action requests.
It does not expose a hidden target reference or bypass shared weapon handling.

## C11 navigation

Play → Sandbox → Proving Ground → Sandbox - Navigation runs three repeating patrols. One guard detours
around a wall, another operates a hinged door and the third climbs the stairs
to a raised walkway and returns. Highlight the mission
and press P to preview it. F4 cycles the observers and displays the local
route, status and repair count. These are the default bindings.

Use a mission with perception and a roster. The following example inherits
the Sandbox testing package. Coordinates are world X and Z in metres.

```json
{
  "scout": {
    "preset": "core.foot_navigation",
    "cost.mud": 3,
    "doors": true
  },
  "walk": {
    "preset": "sandbox.navigation",
    "provider.navigation": "addon.scout",
    "patrol.1": "0 -9 0 4",
    "patrol.3": "-16 -5 -16 6",
    "patrol_y.3": "2.52 0",
    "nav_preload": "0 4 11 4 -16 6",
    "nav_requests_per_tick": 24,
    "nav_searches_per_tick": 2,
    "cover_points": "-4 2 4 2",
    "script_navigation": true
  }
}
```

Place these records in the definitions of the addon package with the Sandbox
dependency. One patrol point means stop there. Multiple points repeat.
The last matching assignment wins in provider, navigation.role.NAME,
navigation.group.NUMBER and navigation.actor.ID order. An absent or disabled
provider preserves the original direct waypoint behaviour. Existing move
and patrol script orders use the selected foot profile. A vehicle profile
is for cost queries only. Keep infantry assigned to a foot profile.

- Geometry uses radius_m, height_m, step_m, max_grade and max_depth_m.
  The depth limit uses the simulated ground material depth.
- cell_m sets the local sample spacing. region_m sets minimum regional
  spacing. cache_tiles bounds retained local meshes. Larger cells cost
  detail and can close narrow passages.
- Set cost.NAME for concrete, asphalt, gravel, grass, dirt, wet, mud, deep,
  sand, snow, ice or rock. One is the minimum. drag_factor weights physical
  drag for direct and regional choices. Local polygons use material costs.
- turn_rad_s controls turning. avoid_m governs group spacing. cover_m
  limits automatic cover searches. Optional cover_points pass the same
  reach and obstruction checks as generated candidates.
- retry_ticks, timeout_ticks and refresh_ticks govern retry, stalled
  movement and cover reservation. The simulation runs at 100 ticks/s.

- road_factor multiplies the cost on surveyed road surfaces. Values below
  one also attract regional samples to nearby roads. regional_weight is
  the A* estimate multiplier (1–3, default 1). The stock example uses 1.6
  to reduce exploration and can choose a more expensive route. Set
  regional_refresh_ticks for the maximum time to reuse a direction.
  A failed local leg releases it early. direct_cost sets the
  threshold for trying an alternative to an unobstructed leg relative to
  the cheaper endpoint. On live soil, a clear but costly leg is compared
  with two short bends. Every leg still requires physical clearance. queue_spacing_m sets group separation
  alongside avoid_m.
- patrol_y.ID supplies one absolute height per patrol point. Use it when
  two floors share X and Z. A replacement order inherits that height only
  at the same indexed waypoint. nav_rooms optionally replaces automatic
  room centres with space-separated X Y Z triples. Automatic detection
  looks for enclosed components on the prepared pages. These markers are
  hints and can include raised surfaces.
- nav_preload lists X Z pairs before patrol points in preparation order.
  Door positions also supply anchors within the page budget. A mission
  without points starts with the spawn area. The normal build runs the packaged server with --prepare-navigation.
  Authors can run the same command in their game directory after adding
  local packages. The server and game read checked spans under
  build/navigation/v2. A cache miss uses the same sampler. Keep the
  generated files out of source packages.
- nav_requests_per_tick limits first checks (default 8). A route requiring
  a mesh or regional search enters a separate queue with
  nav_searches_per_tick grants (default 2). nav_age_ticks sets the priority
  advantage per level (default 10). Older requests eventually take priority.
  nav_lease_ticks sets door reservation duration (default 75). The
  controller has to keep moving to renew its lease.

With script_navigation enabled, mission.navigation(id) returns status,
cost, revision, repairs, nodes, waits, priority, portal and corners for the
current local leg. A queued request is pending. Portal -1 means unassigned.
Use mission.navigationRooms(id) and mission.navigationEntrances(id)
for public [x,y,z] markers on the authority. Call mission.move or
mission.patrol to set a route and mission.hold to cancel movement.
mission.replan(id) requests a fresh plan on the next movement command.
A failed route waits for a new goal or an explicit replan. An unknown
roster ID or a missing capability raises a script error.

## C13 individual reinforcements

See [the Sandbox deathmatch mission](../assets/maps/sandbox/missions/deathmatch/definition.json) and its
[patrol script](../assets/maps/sandbox/deathmatch.js). The same package can be
staged by the build or loaded from Mods. Copy the mission under a new ID
and reference your own world, roster, equipment, decision profile and
script. There is no check for a specific mission ID in the simulation.

Declaring `respawn_ticks` enables the following required settings. Time
uses the 100 Hz authority clock. Use active actors, friendly and hostile
roster entries, perception, no round reset, no network or campaign slots.
The player occupies the friendly side. Each roster member's issue number
selects equipment. The player uses the loadout's player stock.

| Setting | Sandbox | Meaning |
|---|---:|---|
| respawn_ticks | 1000 | Minimum delay after death |
| spawn_retry_ticks | 50 | Retry when every site is unsafe or the body is being moved |
| enemy_clearance_m | 25 | Minimum distance from live opponents, in addition to the sight check |
| friendly_spawns, hostile_spawns | 16 each | Separate strings of world X Z pairs in metres |
| allow_give_up | true | Allow the local unconscious character to surrender their life |
| enemy_points, friendly_penalty | 1 each | Add points for an enemy kill or deduct for a team kill |
| kill_credit_ticks | 18000 | Credit the last recorded wound, including delayed death |
| assist_ticks | 3000 | Count other qualifying attackers once per victim life |
| corpse_ticks | 6000 | Release remaining gear at the body position |
| abandoned_ticks | 12000 | Retire abandoned gear, preserving items taken by another character |

Body and remaining kit lifetimes start at death. Separately dropped items
start their own timer on the ground. Keep corpse lifetime at least as long
as respawn delay and gear lifetime at least as long as corpse lifetime.
Set kill credit at least as long as assist credit. Scores persist through
individual replacements until the session resets. In a mission callback
read `state.friendlyScore` and `state.hostileScore`. Changes trigger
`mission.onScore`. The existing `state.score` still counts practice targets.

The example patrols leave cover and cross the centre. The script retries
failed paths every ten seconds. It uses the ordinary navigation permission.
The decision profile makes routine patrols outrank distant observation.
Hold the scoreboard action (Tab) to see the figures. The display fits up
to 16 entries per side. The give_up action defaults to a long K press.

### Mountain surveys and manual sculpting

Copy [Fjell](../assets/maps/fjell) to a new source folder. Rename the package ID,
survey path and world reference together. Keep the resource key `survey`.
Run `python tools/build_package.py SOURCE OUTPUT --cache CACHE` with three
separate directories. Install the export under `Mods`. The normal build uses
the same compiler for the map sources in `assets/maps`.
A mission can reference `fjell.world` or the equivalent ID from a mod.

Open Creator.html → World editor and choose the source directory. The optional
relief.jpg is a guide to the previous bake. Without one the editor draws the
range and valley guides. After rebuilding, copy CACHE/watershed/relief.jpg
back beside design.json to update the guide. It is never simulation input.

- Select Sculpt, choose a radius in metres and a signed height change.
  Drag one stroke or click once, then Apply. Overlapping strokes add.
  Blue lowers the surface and amber raises it. A stroke tapers to zero
  at its edge. Sampling the same point repeatedly does not increase depth.
- Paint geology sets the rock preset under a stroke. Overlap uses the
  last painted rock. Hardness affects relief, strike affects fractures and
  the soil letter selects the surface above ground.json's outcrop_grade.
  Erodibility scales historical incision and weathering. Ground material polygons override classification.
- Protect from erosion excludes brushed ground from historical and regional erosion.
  Apply an Erosion polygon to direct the existing 2 m local detail pass.
  With historical erosion enabled the polygon also scales the earlier regional solve.
- Edit or delete features using the list, undo or redo, export layers.json
  beside design.json and rebuild. The editor draws guides. Only a bake
  recomputes water and the final heights. Keep the original sources in version control.

Geology version 1 in design.json selects inland generation. Omit it for
shore-mask maps. Coordinates are X east and Z south in kilometres from
the northwest corner. Focus is in metres relative to the centre. Step is
in metres. Height fields use metres above sea level. Use a positive dry
bed and an enclosed lake with the seed below the requested level. Lake
flooding follows connected four-neighbour cells. Touching an open edge or
another lake fails the bake. Catchments on the drainage lattice use eight
neighbours and the perimeter as outlets. Set guide_step_m and drainage_step_m
to divisors of the map width, at least the survey step. Drainage uses at
most 512 intervals per side to bound scratch memory. The game reads only
the final map and manifest.

The example defines named rock presets, rotated uplift ellipses, range
polylines and branch count, local peaks, passes and valley profiles.
Bands are wavelength in km and vertical amplitude in metres. Detail windows
add finer bands with a tapered border at the same survey resolution. Brush
kinds sculpt, rock and protect use points and radius_m. Sculpt also takes
value, rock takes preset. Each feature needs a unique id. Exported elevations
must be finite and safe for squared float distances. Float precision decreases
at extreme elevations. The old 10 km elevation ceiling does not apply.

### Historical erosion

Copy [erosion.json](../assets/maps/fjell/erosion.json) alongside a geological
design. Version 1 runs after geological painting and signed height edits.
Omit the file for the unweathered survey. Set any of ice, water or
weathering to JSON null to skip it. Keep talus_deg keyed by every rock
preset. No extra runtime module or map ID registration is needed.

- Ice starts from initial_m scaled by height above snowline_m plus any
  cover needed to reach inherited_surface_m. Set the latter to zero for
  bare valleys. transition_m controls the altitude band. accumulation_m
  and melt_m apply per iteration. flow controls face exchange from 0 to 1.
  width_m controls valley smoothing. scour_m and cirque_m control incision.
  Optional `quarry_m` controls additional vertical cutting in metres along
  sloping banks inside a glacial trough. The effect increases with ice motion,
  thickness, concavity and bed erodibility. Start at 0 (the default), then
  try [Skarv's 18 m](../assets/maps/skarv/erosion.json). Check road cuts and
  lake outlets after baking. Steep banks can become steeper as a trough widens.
  till_fraction retains 0–1 of the debris before slope and motion losses.
- Water combines relative rain and melt inputs. Set both to zero to suppress
  incision. channel_km2 is the catchment scale for incision_m. Below
  settling_grade (rise/run), rivers drop sediment up to max_deposit_m.
  Drainage uses the public flood solver and open survey perimeter.
- Weathering uses frostline_m and band_m as centre and half width of the
  historical frost zone. break_m releases mobile rubble. talus_deg gives
  the repose angle per rock. transport scales downhill transfer from 0 to 1.
  Each enabled iterative stage uses 1–128 steps. Steps are artistic controls,
  independent of real elapsed time or in-game seasons.
- protect_fade_m tapers historical changes outside protected strokes.
  The 2 m detail pass reserves additional interpolation clearance. Erosion
  polygons set the historical strength from 0–4 with a default of 1 elsewhere.
  Only painted areas request additional fine erosion tiles.
- Optional ground.json sediment entries classify dry nodes by min_m of loose
  debris and optional min_grade or max_grade. Later matches win. Soil must
  name an existing column. Manual material paint keeps precedence.

Rebuild after edits and refresh the editor guide as described above.
The cached Loose.npy is mobile debris depth in metres. It stays in the
compiler cache. Changes to soil thresholds reuse the watershed. Historical
recipe edits invalidate the complete basin solve. A rejected bake leaves
the previous published map available. Version packaged surveys when changing
terrain and test with a fresh mission before using old saves.

### Cliff formations

Copy [the historical formations fixture](../tools/terrain/fixtures/formations.json) into a geological
map source folder. Use the same `tools/build_package.py` command as for
historical erosion. The compiler reads the final bed and rock survey. Loose material
from erosion.json is optional. Omit formations.json for a bare surface.
Matching geology names are required. The order in design.json determines
material IDs. Rebuild and version a changed map before distribution.

1. Select the exposed areas with min_slope_deg, max_loose_m and min_area_m2.
   The area test uses eight connected neighbours. Seed and patch_m set
   broad variations. Coverage is a noise threshold from zero to one.
   Spacing sets the size of the sampling cells in metres, rounded to the
   survey step. Jitter moves the anchor by a fraction of a survey cell.
2. Set strike_weight between zero (follow the local contour) and one
   (follow the rock's strike_deg). Each profile controls width, depth,
   height in metres and one to four layers. Dip_deg limits sideways tilt.
   Recess and projection control inward lean and occasional overhangs.
   The scree radius and density select nearby boulders on gentler ground.
3. Define a convex ring around zero with 4–12 points in positive X/Z
   winding within the unit square from −1 to 1 on both axes. Taper
   scales the top outline. Use a six-digit RGB tint, atlas texture index
   0–7 and scale_m for the texture repeat. Fjell uses the existing
   [CC0 Seaside Rock](../assets/README.md) layer. Limits are 15 geological
   profiles, one boulder profile and 250,000 instances per compiled survey.
   Invalid recipes fail the bake.
4. In Creator open the source folder. Guide cliff adds eligible ground,
   including shallow slopes. Exclude formations overrides guides, even
   when painted first. Protection strokes, water, map margins and
   fitted roads have priority. Export layers.json and rebuild to see
   the result. Formation edits reuse the existing watershed.
5. Detail_ratio and visibility_ratio use estimated extent divided by
   view height. The former selects the merged silhouette and the latter
   removes small instances. Shadow_m limits caster range. These controls
   affect presentation only. Zero shadow range disables formation shadows.

World 2 stores rock_lod, rock_shape and rock_block records. Use the
compiler to generate them. Both the client and server must understand
these records. Rebuild map caches with this version before use.

### Local differential erosion

For regional refinement use regional_bed and the refinement object in the example.
The grade pair selects 4 m and 2 m detail by rise over run. Set passes for
erosion and transport for sediment movement. Set cut_m and quantum_m in metres.
Shelter and snow_breakup control local retention. Use automatic.connected and
sustain_m in [cliff.json](../assets/maps/fjell/cliff.json) to trace sustained faces.
Vary the seed in fractures for reproducible variation. Rebuild after edits.
The packed World 2B recipe has a 256 MiB relief payload budget. Raise grade
thresholds to reduce coverage if exceeded. Older World 2 maps remain readable.

See [Fjell's editable example](../assets/maps/fjell/strata.json). Add a version 1
strata.json in a geological world. The older formations.json is optional. The ordinary
world build tracks the recipe, local mesh and optional JPG or PNG. Keep
both filenames in this folder. Removing the recipe restores the ordinary
formation pass. No runtime filename, package ID or mission selects this path.

1. Place one centre_km in kilometres east and south of the survey's
   north-west corner. Set radius_m (64–1024) and fade_m (at least 16).
   The baker refines this area at 2 m intervals. Keep it inside the world.
2. Set strike_deg, dip_deg, period_m and bands. Each pair ends at an
   increasing fraction of the period and supplies hardness from 0 to 1.
   End at 1. Fold, slip and joint settings distort the beds. Creator's
   Bed resistance brush adds −1 to +1 to every layer in the painted column.
   Fractures can still open. Use protection for areas that must remain intact.
3. Set ice_bearing_deg, slope_deg, cut_m and steps for erosion. The debris
   fraction, talus angle and transport steps control downslope movement.
   All passes run during the build. Check the surface after changing relief.
4. Choose existing ground columns for exposed stone and loose debris.
   The optional photo replaces the fallback texture on the face. Set tint,
   repeat_m and shade. The boulder has separate texture, tint and scale.
   Its [JSON mesh](../tools/terrain/fixtures/boulder.json) has two indexed triangle
   levels with X/Z in −1..1 and Y in 0..1. Match the convex ring and taper
   to the scan. The ring determines contact even when a cheaper mesh is drawn.

World 2 bed_material declares the material, optional bed_pixels supplies RGB
and each bed_tile stores signed centimetre offsets and three masks for
128 × 128 samples. Rock skins follow their rock_shape. These optional
records require a reader with local bed support. Older maps need no edits.

### Fractured bedrock and terrain detail

[Fjell v5](../assets/maps/fjell/strata.json) demonstrates the optional fractures
object. It operates inside the existing local erosion mask. Omit it for
the earlier erosion and transfer model.

- seed is a non-negative 31-bit integer. variation controls continuity and
  thickness. collapse controls how much loosened rock leaves broken edges.
  Both range from 0 to 1. Existing joint spacing, width, slip and strike
  still set the scale and direction.
- outcrop_density is the chance of rooting a scanned stone in an eligible
  steep ledge. The boulder settings supply the size, shape and material.
- fine_fraction selects the most strongly curved exposed samples, between
  0 and 1. fine_m caps centre displacement at 0–0.44 metres. One metre
  sub-quads are for immutable paged terrain. Maps with habitat traffic
  fields keep their live surface tessellation and omit the centre offsets.
- photo_relief (0–5) optionally packs monochrome brightness and derived
  slopes into one RGB layer. Use 0 or omit it to retain a colour photo.

The normal build writes optional World 2 bed_lod records for aligned
64, 128 and 256 m pages. Each specifies the north-west sample, width,
error in metres and altitude bounds. bed_detail stores three bytes per
2 m sample, centred on ASCII 77, for signed centimetres and two normal
components. bed_relief uses the photo slot in place of bed_pixels. These
records require the updated reader. Existing surveys without them still load.
No changes to mission scripts, camera settings or terrain_error_px are needed.

### Single fault face

Copy [cliff.json](../assets/maps/fjell/cliff.json) alongside strata.json and
formations.json in a plain geological survey. Run the usual map build.
The same compiler and World 2 reader serve bundled and community maps.
Omit cliff.json to keep the previous bed. This trial supports one solid
strip rising towards +X and running along +Z in a single 32 m page.

- toe_m gives the first low edge in metres from the northwest survey
  corner. Use even coordinates and an even length_m of at least 4.
  Keep 2 m clear on every page edge including the 2 m uphill run.
  The entire strip must be inside unprotected, full-strength strata.
- throw_m (0–35) adds a fault after erosion. Set zero for existing
  escarpments. fade_m (8–128) controls the uphill and downhill apron.
  minimum_slope_deg gates the connected interior after displacement.
  A failed gate keeps the edited bed as ordinary terrain.
- Each beds entry supplies a cumulative height fraction ending at 1,
  thickness in metres and signed projection. dip controls the tilt.
  seed, joint_spacing_m and joint_width_m vary the breaks. depth_m
  controls relief and smooth_m filters small spikes before quantisation.
- segments_per_cell accepts 8, 16 or 32. rows accepts multiples of 8
  from 16 to 256. detail_m specifies increasing close and middle
  distances in metres with optic magnification accounted for. The
  ordinary terrain error budget still controls parent page selection.

The optional cliff record follows bed_material. It stores toe coordinates,
length, segments, rows, both distance thresholds and the row-major signed
millimetre depth offsets from toe to crest. All four borders are zero.
Local stone and outcrop densities are independent. Set both to zero for
an uninterrupted face. Habitat and live traffic terrain are outside this trial.

### Connected cliff and seasonal terrain

The single-page recipe above remains version 1. Copy the source files in
[the Fjell example](../assets/maps/fjell) into a World 2 authoring package and
adjust the identifiers and survey coordinates. The same package compiler
handles the bundled and community forms. Keep the version 2
cliff inside a fully weighted, unprotected part of the local rock survey.

* In cliff.json, toe_m is the low corner in survey metres. The corridor
  rises towards +X over run_m (4, 8 or 16 m) and follows +Z for up to
  256 m. Leave 2 m on each side in X within one 32 m page. Length and
  coordinates use 2 m steps. Set rows to a multiple of four times run_m.
  Length times segments_per_cell times rows must be at most 524288.
  bend_m controls lateral variation and trace_m tapers the ends.
  datum_m and period_m anchor the tilted courses in elevation. Set throw_m
  to zero to test the original slope. A shallow corridor keeps its terrain.
  The escarpment record adds run_m before the version 1 fields.
* In strata.json, outcrops requires fractures. grade uses rise over run.
  soil_m, shelter_m and connection_m control burial and connected exposure.
  slab_m and erosion_bias adjust physical relief. With a traced fault,
  reach_m bounds the added relief and fade_m eases it out inside that radius.
  Keep the stone and outcrop scatter densities at zero to isolate the bed.
* Optional stone needs the packed photograph. depth_m limits apparent
  relief to 80 mm. ranges_m sets three increasing distances for the
  march, single sample and cutoff. height_blend controls broken edges.
  broad_repeat_m scales the second projection. The compiled record is bed_optics.
* Optional retention requires outcrops. grade, prevailing_deg, drift,
  hollow, solar_deg and sun_loss shape an immutable bed_hold byte per
  2 m sample. The bed_winter record supplies rise_m and lift. Mission
  environment selects fjell.summer or fjell.winter, or an equivalent
  definition from any package. initial_snow_mm specifies loose depth.
  solar_melt_mm_h defaults to zero and accepts 0–20 mm water equivalent
  per clear midday hour. No snow is baked into the colour map.

### Jointed rock and scanned materials

Fjell v8 uses two optional, independent additions. The
[example](../assets/maps/fjell) is compiled with the public World 2 tools.
Existing version 2 corridors without joints retain the previous chart.

* In cliff.json, joints.lean controls fault inclination and warp_m bends
  the breaks. split_m is a minimum and maximum horizontal span in metres.
  recess_m cuts into joints, throw_m offsets neighbouring slabs and
  chip_m erodes their edges. wear blends the worn surface with the sharp
  chart and scar_fraction controls missing sections. Both are in [0,1].
  These affect permanent geometry. Rebuild the survey after editing.
* In strata.json, scan requires stone and the existing relief photo.
  Supply local square JPEG or PNG files for albedo, normal (OpenGL),
  height (white is high), roughness and ao. side is 1024 or 2048.
  Inputs must be at least that large and at most 4096 pixels per side.
  saturation, gain and normal_gain tune colour and relief. samples gives
  minimum and maximum march steps between 2 and 16. near_m starts
  reducing them. fade_m and end_m control the transition back to the
  atlas. snow_edge controls height sensitivity and snow_feather softens
  partial coverage. Neither changes mission weather or collision.
* The portable builder checks for Pillow with DXT5 encoding. No external
  textures are loaded by the player. The bed_scan header follows bed_optics.
  It stores side, normal gain, three distances, two sample limits and both
  snow settings. Lowercase hex lines contain 32768 bytes each except for
  the final remainder. Read two BC3 layers per level from full size to
  1×1. Each layer occupies max(16, side²) bytes at that level. The first
  contains RGB and roughness, the second XY normal, AO and height.
  Keep asset provenance with source packages and exports.

### Regional bed and automatic cliffs (Fjell v9)

Set `"regional_bed": true` in strata.json with outcrops and retention.
Use `"automatic": {"sustain_m": 12}` in the version 2 cliff.json to add
faces outside the detailed study. Omit automatic to keep only the authored
fault. Omitting both options preserves the previous local workflow.

* The public compiler reads the final 16 m survey. Set minimum_slope_deg
  for the uphill grade and sustain_m to an even length from 4 to 28 m along
  the wall. A 32 m page keeps 2 m clear at each edge. The strongest
  continuous eligible strip wins. The four possible uphill axes share the
  source run, beds, trace, fracture and display settings.
* Protect and no_cliff brushes, roads and water exclude cuts. A cliff brush
  still explicitly requests legacy formations. Leave those brushes out and
  set coverage and scree_density to zero for the Fjell approach.
* World 2 bed_region follows bed_winter and uses the soil grid dimensions.
  Each row stores four printable bytes per node (33 plus exposure, debris,
  shade and retention). The first three use 89 units per whole and snow
  uses 45. Local bed and snow tiles take precedence at the study.
  A bed_face record prefixes the escarpment fields with a quarter turn
  from 0 to 3. Its origin is the minimum X/Z corner in survey metres.
  Build through the ordinary package compiler. Earlier readers require
  the previous map package.

## Mountain crest guides

An optional geology.ridges object in design.json uses the normal World 2
compiler. See [the shelf example](../tools/terrain/fixtures/mountains/D.json)
and [build instructions](results/g10.md). The compiler combines the highest
ridge contribution with existing range uplift before applying peaks, passes,
valleys and sculpting. The coordinates share the geological warp.

- Set lines to a list of guides. Each needs at least two points in
  [east km, south km, uplift m] from the north-west corner. Uplift is relative
  to the regional bed. The grade is flank rise over run and must exceed the
  longitudinal slope of every segment. Optional half_width_m broadens a crest.
- spacing_m sets average spacing along a line, with a four-sample minimum.
  reach (0–2) scales spur length. Zero disables spurs. drop (above 0 through 1)
  sets the descent relative to flank grade. secondary (0–1) scales child
  branches. Zero disables the second generation. toe (0–1) softens the base.
- The design seed and line order determine branch placement. Retain order to
  keep an existing layout. Rebuild and version edited packages before sharing.

### Natural ridge structure

Use the optional geology.ridges.structure object in [this basin design](../tools/terrain/fixtures/mountains/natural/C.json).
Supply all five numbers. Omit the object for the G10 behaviour. The public
compiler bakes these changes into ordinary terrain before final sculpting.

| Field | Range | Effect |
| --- | --- | --- |
| asymmetry | 0–1 | Bends connected ridges together at scales relative to spacing_m. Large values can move the apparent summit. |
| irregularity | 0–1 | Varies spur gaps, lengths and directions and favours downhill branching. Changes which branches appear. |
| foundation_m | 0–half extent in metres | Broadens the base by raising concave parts of the ridge field. |
| blend_m | 0–foundation_m | Softens local junctions and sets the neighbourhood for evaluating the floor. |
| floor_grade | ≥ 0 | Below this mean rise over run, progressively reduce the regional noise bands. Zero leaves those bands unchanged. |

For a clean comparison, keep the same seed and lines and toggle the whole
object. The smoothing acts on the new ridge layer before it is combined with
older range uplift. The grade control applies to regional noise across the
survey. Inspect low slopes elsewhere before publishing a new map version.

### Optional geological networks

In a geological design.json use [geology.networks in example A](../tools/terrain/fixtures/mountains/networks/A.json) as a complete starting block. Omit it for legacy terrain. The shared World 2 compiler shapes the bed before optional historical erosion, then exports the usual survey. Keep the drainage spacing aligned to the survey and choose dimensions the routing grid can resolve.

- strike_deg rotates the bedding axis from +x towards +z. dip_deg ranges from −90 to 90. period_m sets bed repetition and slip_m offsets beds across joints.
- joint_spacing_m sets two fracture spacings. Each spacing and the bed period must span at least four drainage cells. joint_width_m spans at least one cell and at most half the smaller spacing.
- area_km2 sets the upstream area where channel cutting begins. width_m is the broad smoothing radius, at least one drainage cell. floor_grade is a positive rise/run controlling slope protection.
- rock_m and channel_m set nonnegative relief scales. Set either to zero to disable its contribution. Both use the terrain seed, rock hardness, lake and protection masks and the erosion paint layer. Avoid cuts reaching sea level.

A routed path may cross an existing hollow at spill height. A route alone does not imply visible water or a cut on flat ground. See the [study checks](results/g102.md).

#### Differential erosion

Add this optional member inside geology.networks to use the [G10.3 settings](results/g103.md).

```json
"differential": {"span_m": 160, "flank_m": 78, "gully_m": 76}
```

Use span_m between two and sixteen drainage steps to set the distance sampled on each side of a slope. Raise flank_m to steepen shoulders beside ridge crests or gully_m to deepen concave faces. Both are nonnegative metre scales before rock erodibility, hardness, slope, downstream and painted limits. Zero disables that contribution. Omit the block to reproduce older bakes. This offline shaping step precedes any separate erosion.json simulation.

#### Rock fracture and angularity

Add an optional facets member to geology.networks in design.json. This [study recipe](../tools/terrain/fixtures/mountains/facets/A.json) uses the existing bedding orientation, terrain seed, joint fields and painted erosion gain. Omission or zero depth preserves the earlier result.

```json
"facets": {"span_m":198, "depth_m":88, "cross_deg":68, "min_grade":0.58, "detail":0.46, "tip_grade":1.35}
```

- span_m sets broad spacing, at least four drainage steps. depth_m sets relief from zero to half the span before masks and limits.
- cross_deg rotates the secondary set by an angle strictly between 0 and 180 degrees. min_grade is the nonnegative slope threshold for exposure. Fine cuts use the largest local drop per grid step.
- detail ranges from 0 to 1. Zero directs all depth to large faces. Increasing it assigns more to fine cuts and tip trimming. A positive tip_grade sets the local rise relative to the shoulders before trimming. Raise it to preserve high crowns.

These cuts affect the compiled bed and all its consumers. Inspect the actual survey, especially near high peaks. [G10.4 results](results/g104.md) document the limits.

## G10.5 · Ridge morphology and terrain checks

In design.json, optionally add this complete group under geology.ridges.
Omitting it preserves older ridge behaviour. All generation runs offline.

```json
"morphology": {
  "aspect_deg": 122, "contrast": 0.12, "shoulder": 0.52,
  "coherence": 0.7, "apron": 0.14
}
```

- aspect_deg points from east towards south in degrees. contrast (0–0.35)
  makes that flank shallower and the opposite flank steeper on narrow guides.
  Bench guides retain their width and symmetric cross section.
- shoulder (0–1) aligns related spurs and breaks long ones into a saddle
  and outer shoulder. coherence (0–1) tones down short bands and fine cuts
  on connected faces. apron (0–1) adds broad support under the range. It
  also raises summits. Check levels, water and roads after changing it.
- An optional max_earthwork_m in a route style limits the absolute difference
  between the fitted height and the sampled ground in metres at each station.
  A failed fit reports the section and position. Move the guide, change the
  corridor or adjust the limit. The check does not cover the entire road width.
- [Skarv](../assets/maps/skarv) includes a printable atlas recipe. Optional atlas.json
  version 1 sets title, subtitle, interval_m and labels. Each label has a name,
  a kind (peak, pass, place, valley or lake) and at [east, south] in kilometres.
  The atlas tool needs the current build cache and reads fitted route spans.
  Sheet annotations have no effect on terrain, missions or cache keys.

## Valley authoring with regional habitats

[Skarv](../assets/maps/skarv) is a complete source example. Keep the source
directory together, including its six [credited images](../assets/README.md).
Use **Creator → World editor → Open map source**. In **Terrain processes**,
choose the file and expand the section. Apply records one reversible change.
Export each changed file into your working source. Rebuild the survey and
reload the mission to inspect the result. The displayed relief is the last
compiled preview. The editor preserves arrays and texture paths. Use an
external editor for those and the world definition.

* In ground.json, `survey_lod: true` measures each coarse page against the
  survey triangles and merges local rock bounds. Supply habitats, a
  power-of-two extent and a power-of-two sample pitch from 2 through 64 m.
  The default is off. Live cuts still use the local check.
* In erosion.json, start with `ice.quarry_m` at zero. Check roads and
  protected areas after cutting the valley. Use a small study radius in
  strata.json for 2 m work. Set `regional_bed` for wider coverage. With
  habitats, omit the separate `refinement` atlas and cliff replacement
  charts. Both retain their existing plain-ground requirements.
* Under retention, optional `shelter` and `snow_breakup` are a pair in
  0–1. They control leeward retention and shedding from exposed rock.
  On plain maps using refinement keep them in the refinement section.
  Habitat snow storage and bed retention multiply before traffic edits.
  Mission weather owns snowfall and melting.
* The optional boolean `environment.lake_fetch` in habitats.json includes
  inland water in the open-water calculation. The default covers the sea.
  Zero habitat stocking also excludes neighbouring tree stems and saplings.
* The island world accepts `upper_haze` (0–1, default 0) and
  `fog_height_m` (1–10,000 m, default 55). The former is the fraction of
  extinction that persists above valley fog. The latter sets the height
  over which the low component falls by a factor of e. Visibility and
  storm profiles still supply total extinction at the local datum.
* Use the existing vegetation properties `snow_depth_m`, `mud_depth_m`
  and `gravel_depth_m` for apparent close relief. The world property
  `grain_strength` controls fine grains and broad water ripples. Surface
  shading never changes collision, water levels or traction.

For an independent build, run the following from the repository root.

```sh
python tools/build_package.py assets/maps/skarv build/export/skarv --cache build/terrain/skarv
```

For a separate mod, change the package ID, all its qualified references
and the survey filename together. Use its own cache and output folder.
The ordinary game build compiles the bundled source automatically.

## Inland channels and lake basins

Open a geological map in **Creator → World editor**. Select **River channel**
and click along the centreline. Choose a point to edit the full width in metres.
Set a water elevation, a centre depth and the blend distance into the banks.
Use **Lake seed** for an existing depression. Drag the seed to change which basin
floods. Apply, export design.json, rebuild with the ordinary package tool and
open the new survey in Creator. Undo and redo apply to both kinds of guide.

The optional `geology.channels` array uses the following record format.

```json
{
  "points": [[0.4, 1.024, 64], [1.0, 0.8, 92], [1.65, 1.024, 192]],
  "level_m": 620,
  "depth_m": 6,
  "bank_m": 64
}
```

- Points use kilometres east and south from the northwest survey corner,
  followed by width in metres. Place 2–512 points. Width must span at least
  three grid intervals. The bank blend must span at least one interval.
- The cyan preview rounds bends twice and interpolates width. Use several
  points through tight turns. The compiler carves a parabolic section after
  erosion. Banks ease back into the original terrain. It leaves protected
  areas and existing deeper ground intact. The resulting waterline depends
  on terrain, including any low ground connected to the channel.
- Each channel seeds a flood from its first point. Join reaches at the
  same level. Keep water inside the survey. A dry seed, overlapping levels
  or a spill off the map fails the bake. A protected causeway can split a
  channel. Add a lake seed on the far side if both pools should flood.
- These are level reaches suited to estuaries and slow rivers. There is
  no current or downhill hydraulic solver. Bed and water go through the
  usual ground, navigation and rendering records. No spline evaluation
  runs during play. Existing surveys omit channels.
