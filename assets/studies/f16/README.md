# F-16C aircraft study

Original unarmed single-seat F-16C placeholder for The Open Project, package version 4.
The Open Project / Codex, 30 December 2026. Original geometry and material colours.
No third-party model, texture, insignia or external art files. No third-party attribution required.
General proportions reference the [USAF fact sheet](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104505/f-16-fighting-falcon/).
Dimensions and pivots are approximate. This is visual test art.

The public model ID is `flightstudy.airframe`. The model uses metres, +Y up,
+Z forward. Ground level is Y = −1.92 m with gear extended. Use the named
left and right wing, leading edge, flaperon, stabilator, ventral fin,
speed brake, strut, wheel and door nodes. The rudder is a child of the fin.
The engine and pilot eye are reference points. The origin is an art datum.
The mesh does not specify dynamics. The [vehicle record](vehicles/f16c/definition.json)
defines the thrust, wheels, mass, control surfaces and drag. The
[test mission](../../Packages/flighttest) seats an AI driver and commands
the aircraft through takeoff, the [mountain circuit](../../../docs/results/fw03.md)
and a [touch-and-go](../../../docs/results/fw04.md). The same physical model
works without artwork. Follow the [authoring guide](../../../docs/PACKAGES.md#fixed-wing-departure)
when replacing the named nodes or changing the gear pivots. The wheel
bays are simplified and there is no airframe-specific flight validation.

The [surface-loss comparison](../../../docs/results/fw05.md) uses four
breakable sections. Left and right in the section names are the pilot's
left (+X) and right (−X). The original art nodes and panel IDs use the
opposite naming convention. Preserve the explicit parent bindings when
replacing the mesh. Each 52 kg flaperon accounts for 10% of its wing's
area. Each 110 kg stabilator carries its whole tail panel. These study
values and the rectangular hit boxes are approximations.
