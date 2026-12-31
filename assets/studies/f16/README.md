# FW01 aircraft study

Original unarmed single-seat F-16C placeholder for The Open Project, package version 2.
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
defines ground thrust, contact points, mass and braking. The [test mission](../../Packages/flighttest)
seats the pilot and observes this vehicle. Changing the art must preserve the
wheel names and their parents. Check swept clearances before adding flight.
