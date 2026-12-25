# Meridia · Bothnian Sea · Phase A

World authors use this proposed layout to agree geography before generating
terrain. It depends on the [60-stage roadmap](../ISLAND-PLAN.md), the
[Koivu requirements](../KOIVU.md) and [season design](../WEATHER.md).
It supplies no runtime data. V1 stays available as the comparison build.

![Geography proposal with Koivu, the central divide and the southern farm belt](meridia-phase-a.jpg)

## 1 · Koivu as the reference

Preserve the original footprint, placement seed, road alignment, stream,
vehicle start and benchmark on revision 5c35cc5. The 1,024 m square has
11,738 tree placements in the baseline export, a 2 m terrain lattice, local
erosion, detailed banks, rocks, sticks and stems. The 32 × 960 m forestry
corridor supports 10 cm soil samples. Checkpoints for comparison are
the first bend, the snow bank, the stream bank and the sector edge.
Keep the existing 10 km control and return flight.

Apply the same close-up quality and physical materials everywhere. An open
field must look like a detailed field, not a forest with the same stem count.
Test matching views at the original road, a second forestry road, a marsh
margin and a farm approach. No cheaper outer-island asset path. Collision,
track state and AI queries remain independent of the camera.

## 2 · Setting and scale

The owner chose a fictional northern Baltic island near Finland. Use the
Bothnian Sea west of Finland, roughly 62°N, with Finnish place names.
Meridia remains the working name. The position is a climate reference,
not a claim that this land exists or a chart for navigation. Use one clock,
one sun and a common seasonal cycle. This replaces the original plan to
compress the world's climate zones onto this island.

The square is 32,768 m on a side. The centre is (0, 0), X east, Z south,
north up, height above mean sea level. The sheet grid is 2 km. Koivu's
reference centre remains (0, −10,240) m, with the village 1,121 m south
of that point. The drawing uses 8 m per map pixel. Record cell ownership
at 256 m as in V1. These are island choices, not limits for other maps.

## 3 · Coast

Aim for a navigable western inlet, skerries in the northwest, more open
water east of the main island and long south-facing peninsulas. The draft
mask covers 574.4 km² of islands including 36.1 km² of inland water,
leaving 538.3 km² of dry land before narrow channels. Small islets and
water edges are approximate. Blue gradients offshore are shore-distance
shading. Bathymetry has not been designed.

## 4–5 · Geology, ridges and crossings

Use the NW–SE grain of glacially shaped rock, elongated lake basins and
till. Exposed granite and thin soils dominate the western headlands.
Peat collects in poorly drained inland hollows. Former marine sediments
give the southern lowlands deeper field soils. Design low wooded ridges
rather than alpine peaks. The proposed 226 m summit lies on Kiviselkä.
The west gap and Harju saddle connect the two sides without straight cuts
through the crest. Test the actual gradients and sight lines in Phase B.
The five spot heights are design targets, not sampled elevations.

## 6 · Water

| Basin | Proposed drainage | What to verify in Phase B |
| --- | --- | --- |
| North | Koivu stream and Pieni feed Koivujärvi, draining west through Salmi | Keep the original stream banks and set a single lake outlet |
| West | Myllyjärvi drains past Mylly to Kiviniemi | Confirm the mill crossing and harbour reach |
| East | Itäjärvi drains through Jokela's fields to the eastern coast | Check floodplain width and bridge locations |
| Southwest | Särki drains to Koivulahti | Reserve room for a wet river margin and dry port |
| South | Pitkäjärvi and Lampi share the Etelälahti outlet | Check peat storage and overflow through the marsh |
| Southeast | Ruoko drains south, with a separate coastal creek east of Niemi | Separate short coastal catchments from the main valley |

The drawing checks shore intersections, not water flow. Stage 20 must
verify the full outlet chain, downhill channels, flat lake surfaces,
catchment boundaries, bridge and culvert clearance and absence of false
dams at road grades. Retain natural closed hollows where intentional.

## 7 · One year on the same ground

Use a maritime fringe, sheltered interior and cooler, more exposed ridges.
These are gradual influences. On the same day a coastal shower can be rain
while the interior receives wet snow. No simultaneous summer and winter
zones or map swap. Use the ordinary public environment and layer definitions.

| Condition | Expected change | Test location |
| --- | --- | --- |
| Autumn rain | Water infiltrates, then pools where storage and drainage are exhausted | Isosuo and the forest bypass |
| Early winter | Snow falls, briefly melts on warm ground and builds as surfaces cool | Port road and Koivu track |
| Midwinter | Snow settles, drifts and compacts. Tyres reach different underlying support | Forest gravel versus peat |
| Spring thaw | Melt feeds ruts, ditches and lakes. Night frost can refreeze water | Pitkäjärvi outlet and farm lanes |
| Summer | Snow disappears. Drainage and exposure determine how quickly tracks dry | South fields and shaded woods |

Represent snow mass, density, liquid fraction and compaction separately
from the base. Rain, settling, melting and freezing must conserve water.
Overlay fresh prints on the existing physical surface. New snow can conceal
a rut without repairing it. A melted footprint must not reappear after
the next snowfall. Verify identical results after unloading and revisiting.
Use the same simulation for all characters and vehicles. Leave cloud,
particle and texture choices to presentation. These are later tests,
not weather functionality delivered by this drawing.

## 8 · People and infrastructure

Propose one principal harbour town at Koivulahti serving the southwest
farms and timber traffic, two smaller centres at Kiviniemi and Itäsatama,
16 villages and one inland airfield with a provisional 1.6 km runway.
Use existing names where appropriate. Reserve track access to the forestry
district, field lanes, two central crossings and a longer southern bypass.
The airfield still needs dry foundation and approach checks. Town marks
show indicative built extent, not street or building layouts. No transfer of
V1's larger airport and city counts is assumed without owner review.

## 9–10 · Map and decision

The coast, inland pools, coverage and route alignments are a design draft.
Centreline samples at roughly 20 m spacing and all settlement anchors
were screened against the sea and lake masks. Streams need crossings.
The owner should review the settlement scale, inland relief and road
network before authoring import data or a heightmap. Stop at this point.

Geographic references for the proposed setting include the Finnish
Meteorological Institute's [seasons](https://en.ilmatieteenlaitos.fi/seasons-in-finland)
and [snow statistics](https://en.ilmatieteenlaitos.fi/snow-statistics),
and Metsähallitus on [inner and outer island landscapes](https://www.luontoon.fi/en/articles/from-the-inner-archipelago-to-the-outer-archipelago).
