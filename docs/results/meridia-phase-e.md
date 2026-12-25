# Meridia · roads and contact · stages 41–50

The island author and gameplay tests use the same [route and contact
fields](../PACKAGES.md#road-and-contact-authoring). The portable game
has one stock mission, `bothnia.explore`. F2 detaches the local camera.
The 5000× ceiling is relative to 20 m/s. World time and movement of the
character are independent of this multiplier. Multiplayer stays locked.

## 41 · Fit the roads

The old survey tested gradients but exported no alignments. Following
[Galin et al.](https://doi.org/10.1111/j.1467-8659.2009.01612.x), consider
grade and obstacles during path selection. Use a bounded lateral search
along the original corridors to preserve towns and links without a full
island graph. Favour straights, penalise slope and water, smooth bends
and align both tangents at shared through junctions. Pin shared points.
Fit the vertical profile separately. Check the fitted spans against the
land mask and compare heights over 100 m, after rounding the export.

| Route | km | Previous peak over 100 m | Fitted peak over 100 m |
| --- | ---: | ---: | ---: |
| Main | 111.29 | 11.14% | 5.50% |
| Local | 64.41 | 10.51% | 7.50% |
| Track | 71.98 | 13.97% | 11.50% |
| Footpath | 5.07 | — | 11.04% |

A diagnostic sampled successive headings. The largest main-road change
fell from 86.9 to 14.3 degrees per span after the junction correction.
The shortest span need not be 12 m. These are centreline measurements.
A vehicle can encounter different grades near banks and the detailed sector.
The authored Koivu kilometre still has its own fine ground and blend zone.

## 42–44 · Sections

The [FHWA gravel guide](https://www.fhwa.dot.gov/construction/pubs/ots15002.pdf)
informed the ordering of crown, lower shoulder and ditch. Values are editable
game parameters. An immutable 64 m spatial index limits queries to nearby
spans. Terrain nodes, contact and shading use the same section. Signed
distance interpolates road edges across triangles. Ditches lower the bed
and increase local wetness while the running surface sheds water. Regional
water balance remains the weather model's responsibility. There is no
culvert solver or separate bridge simulation. Tracks and paths use narrower
sections with softer layered foundations. Distant detail is limited by LOD.

## 45–49 · Traffic

The existing tile store already records changed nodes, like the incremental
updates described in [Chrono terrain](https://api.projectchrono.org/development/vehicle_terrain.html).
Keep those values as the single history. Split large remote footprints by
area. Sample centre and edges for loaded tyres and sliding equipment.
Belt support uses the area carried per suspension station. It does not
implement articulated tracks or tracked steering. All characters use their
body, inventory and carried loads with editable boot area. Repeated compaction
and shear change grassy contact towards dirt and darken worn patches.
Near the origin the fine mesh deforms. Remote terrain uses 2 m history,
traction and visible wear on the nearest pages with static collision geometry.
This is not a full island of 10 cm deformable mesh.

## 50 · Verification

Run `python tools/terrain/test_terrain.py` for a synthetic hill and flat
control. Build the game and run tests/ground.cpp and tests/weather.cpp
with the same flags and libraries as tests/range.cpp. From the packaged
game directory pass an empty string as the extra content folder and
`bothnia.explore` as the mission. For an upgrade also repeat with `Mods`.
The probes check material coverage, contact pressure, trails, restoration,
survey mismatch, LAN baseline and seasonal change. The soil codec persists
these values when saved. No automatic campaign save on exit was added.

On Windows open Play → Meridia / Free Roam. Use F2, mouse wheel and
WASD to inspect the route network. Slow down and allow terrain to refine
before judging ground-level detail. F2 returns to the original character.
Test range and the old benchmark remain source-only diagnostics. Local
mods and user missions remain available through Content.
