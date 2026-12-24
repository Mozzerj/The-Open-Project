# Ground and vehicle range · 24 December 2026

The approved sequence starts with the floor. The first vehicle is an
original four-seat utility truck on the grid. Other scenes stay on foot.
Read the [Windows exercise](../WINDOWS.md#driving-the-44) for controls.

## Ground check

Long flat draw triangles now use sections at most 16 m across. The painted
boundaries have their own triangles on the floor, with no overlapping
decal or bank projection. The fine and coarse grid use world coordinates
and independent screen footprint filters. Flat collision remains coarse.
The bank and vehicle surface use the same node heights and diagonals.

With Mesa llvmpipe at 1280 × 720, the largest absolute centreline residual
against an independent ray-plane intersection over 17 stationary camera
turns fell from about 1.26 px to 0.43 px. In 11 more views the bank had
zero stray amber pixels in the central test region. The checks are in
tests/range_gl.cpp. This measures line position and colour on one renderer.
The owner's Windows GPU, motion in the full scene and the earlier dark
frames still need visual confirmation.

## Selection and integration

- The existing [upright handling tests](ridge-objects.md) cover door
  sweeps and handheld loads. Their restricted axes cannot reproduce roll,
  pitch, yaw or independent wheel motion. That solver stays in place.
- Reviewed [Jolt's wheeled controller](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Vehicle/WheeledVehicleController.h),
  [vehicle constraints](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/Jolt/Physics/Vehicle/VehicleConstraint.h)
  and [wheel tests](https://github.com/jrouwe/JoltPhysics/blob/v5.3.0/UnitTests/Physics/WheeledVehicleTests.cpp).
  The small C++ adapter can use the project's existing compiler. The
  [PhysX vehicle SDK](https://github.com/NVIDIA-Omniverse/PhysX/tree/main/physx/source/physxvehicle2)
  was a fallback and [Chrono Vehicle](https://api.projectchrono.org/group__vehicle.html)
  a reference for tyre, suspension and terrain separation. Only Jolt ran
  in the comparison. No cross-library speed ranking is justified.
- Jolt v5.3.0, commit 0373ec0dd762e4bc2f6acdb08371ee84fa23c6db.
  The ZIP contains Jolt/ and LICENSE from that revision. Its SHA-256 is
  7ad18269d6ebba735cce5859df1b31a7317460b660cb1b3ed6943f6d1d57bcdd.
  [MIT notice](../../third_party/Jolt-LICENSE.txt). Both launchers compile
  the source locally. No prebuilt executable or network fetch is required.
- The optional comparison uses the upstream checkout from the door
  experiment. Run `sh tests/vehicle-backends.sh build/props/jolt`.
  Both wheel tests passed all 123 assertions. At 8 rad/s a 4.4 m rotating
  rail crossed the post at one and two substeps. Four stopped it in both
  the 8 and 16 rad/s cases. Four substeps per 10 ms tick are provisional.
  The result is specific to these shapes, starting angles and speeds.

## Simulation boundaries

1. **Body and definition.** The range owns the truck snapshot. A private
   six-degree-of-freedom Jolt world owns the live constraint and contact
   history. Only vehicle.cpp includes Jolt. Reset destroys this world.
   The grid supplies triangles and static boxes. The crew and object
   solvers supply kinematic obstacles. These resist the chassis but
   receive no reciprocal Jolt impulse. The fixture has one truck.
2. **Mass and road contact.** The dry shell, fuel, seated characters,
   their actual inventory loads and a secured case determine the loaded
   centre and inertia. Rebuild on appreciable changes (0.1 kg or 0.1 mm).
   Wheel cylinders, independent springs, axle anti-roll bars, longitudinal
   and lateral slip, transmission and differentials use the Jolt solve.
   The rolling resistance estimate uses the previous contact state.
   Soft ground modifies grip and resistance. There are no permanent ruts.
3. **Controls.** The same validated seat owner supplies normalised pedal
   and steering inputs for keyboard or actor orders. Ignition, fuel,
   automatic drive, neutral, reverse, low gearing, steering rate and speed
   sensitivity are simulated. The lock setting uses a very tight 1.001
   limited-slip ratio. Pressure is a two-state grip approximation. Hardware
   wheel bindings, force feedback and engine audio remain open.
4. **Crew and load.** Space requests use the existing interaction ray,
   inventory revision and a fresh availability check. The seat determines
   control authority. Exit checks nearby ground and clearance. A secured
   supply case keeps its host and item identities. A seated occupant keeps
   the same medical and equipment state. Entry places the occupant at a
   seat anchor without an animated climb. The bed case follows position
   and yaw. Passenger fire and casualty extraction are outside this trial.
5. **Consequences.** Projectile contact selects hull, engine, fuel or a
   tyre. Loss of condition affects propulsion, fuel leakage and grip.
   Abrupt velocity changes feed hull condition and the shared landing injury
   model. These coefficients are provisional. There is no calibrated
   restraint model, passenger compartment penetration or vehicle fire.
6. **AI and verification.** Ordered actors can approach, enter, drive and
   leave. The existing patrol makes no autonomous route choices. The tape
   stores actor identity, resolves fresh handles and reconstructs the
   simulation from spawn. It compares vehicle, crew and inventory state
   on the same build. This is neither a mid-drive save nor a cross-platform
   determinism claim. The renderer reads poses without affecting the solve.

## Measurements

Run `python3 tests/build.py --render` on Linux. The native tests include
driver and passenger swaps, denied stale requests and moving exits, cargo
identity, ignition, steering, brake, reverse, gear changes, lifted wheels,
repeatability, projectile damage, impact injury, reset and full trips
from spawn under player and guard orders.

After building, run the following in the repository root.

```sh
g++ -std=c++20 -O2 tests/vehicle_cost.cpp build/vehicle.o build/jolt-5.3.0/libJolt.a -pthread -o build/vehicle_cost
build/vehicle_cost
```

Linux GCC 14.2, single-threaded adapter, Jolt built at -O1. One trial,
300 driving ticks and 1,000 initially parked ticks. Each copy has its own
identical world. These numbers omit rendering, actor and inventory work.

| Isolated copies | Initially parked µs/tick | Driving ms/tick |
| ---: | ---: | ---: |
| 1 | 0.005 | 0.076 |
| 10 | 0.052 | 0.912 |
| 50 | 0.512 | 5.314 |
| 100 | 0.930 | 10.513 |
| 250 | 2.071 | 29.478 |

The parked column measures the fixed, supported spawn before first
activation. The first activation built its world in 0.47 ms for one copy.
At 100 and 250 active copies this exceeds the entire 10 ms tick budget.
A shared-world fleet benchmark with mutual contacts and wake tests is
still required. No simulation accuracy is reduced for distant observers.
