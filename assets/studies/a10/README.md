# A-10 aircraft study

Original unarmed, single-seat A-10 placeholder by The Open Project / Codex,
31 December 2026. The mesh and colours are original. No third-party models,
textures, insignia or external art files are included. General proportions
follow the [USAF fact sheet](https://www.af.mil/About-Us/Fact-Sheets/Display/Article/104490/a-10c-thunderbolt-ii/)
and [USAF demonstration team specifications](https://www.dm.af.mil/Portals/99/Docs/Public%20Information%20Docs/A-10%20Demo%20Team%20MEDIA%20KIT.pdf?ver=XDABh0USwOGASe6ChuOCWg%3D%3D#page=5).
The model measures 17.53 m across, 16.26 m long and 4.47 m high.

The public vehicle `a10study.a10` references `a10study.airframe`. The editable
[glTF](models/airframe/a10.gltf) uses metres, +Y up, +Z forward and +X to
the pilot's left. The ground is at Y = −1.95 m with the wheels extended.
Keep the named strut, wheel, door and control surface pivots when replacing
the art. The pilot eye is a reference point. Wheel bays and doors are
simplified. The two high-mounted engine pods share a single thrust source.

The [vehicle definition](vehicles/a10/definition.json) supplies the shared
fixed-wing simulation with its mass, wheel positions, aerodynamic panels
and breakable sections. Each side has an independent aileron and elevator.
If an elevator comes off, the fixed tailplane remains. Tuning values and
damage boxes are approximations for game testing. See the
[public authoring guide](../../../docs/PACKAGES.md#fixed-wing-departure).
