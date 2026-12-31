# C-130H transport study

The Open Project, 31 December 2026. Original unarmed exterior placeholder,
including original geometry and colours. No third-party mesh, textures or
markings. The [USAF C-130 fact sheet](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/1555054/c-130-hercules/)
and [Wyoming Air National Guard dimensions](https://www.153aw.ang.af.mil/Media/Fact-Sheets/Display/Article/453292/c-130b-hercules/)
provided references for the standard-length Hercules silhouette.
The test model is 40.4 m across, 29.8 m long and 11.6 m tall on its wheels.

The [public vehicle definition](vehicles/c130/definition.json) supplies
mass, suspension, fixed-wing panels, drag, controls and damage for
`c130study.c130`. Its [model](models/airframe/definition.json) is
`c130study.airframe`. All dimensions use metres, with +Y up, +Z forward
and +X on the pilot's left. The ground sits at Y = −3.04 at nominal sag.
The two main gear slots and the steerable nose slot each represent one
wheel group. Keep each named wheel under its own strut when editing
the model. Gear doors and control surfaces rotate about their node origins.

One combined thrust component drives all four nacelles. The propellers
are static visual placeholders. Ailerons and elevators detach separately,
leaving the fixed portions of their respective lifting surfaces in place.
The preset represents a lightly fuelled test flight. Handling, gear
kinematics, hit volumes and breakaway properties are gameplay estimates.
