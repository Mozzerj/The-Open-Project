# Weather, seasons and player choices

Approved direction · 24 December 2026 · [Approved terrain plan](KOIVU.md)

Launcher 32 has a lighting clock, a preparation-time erosion pass and
shaded wet patches. Those do not yet supply a calendar, weather-driven
moisture, stored water depth or snow history. The decisions below guide the integrated sequence. The forestry delivery is an illustrative test, not a required game mode.

## Agreed direction

- Use region-specific seasons, a configurable calendar, moving local weather
  and one clock. Empty servers pause unless the host chooses otherwise.
- Accumulate and deform snow. Model drainage, puddles and floods. Weather
  may hide tracks and change the ground. Preserve meaningful physical damage.
- Share wind across systems. Temperature affects people, vehicles and soil.
  Keep weather-driven damage and obstructions in persistent saves.
- Offer imperfect forecasts through appropriate equipment as an option.
  Keep simulation independent of graphical quality.

## First encounter · The forestry road

Give the player a practical reason to travel. A field station needs
supplies before evening. There is a short route through a peat clearing,
a gravel detour over higher ground and a footpath beside the stream.
Use the same mission and layout across the following conditions.

| What changes | Evidence the player encounters | Decision and consequence |
| --- | --- | --- |
| Morning frost after a wet night | A white crust over dark ground, soft shoulders beside the road | Check the ground on foot. A thin crust can break under an axle. |
| A thaw reaches the sunny side first | Water runs from snowbanks into old tracks | Deliver heavy cargo earlier, take the ridge or split the load. |
| Rain falls upstream | The ford rises even after local rain stops | Mark the last safe crossing, wait or use the bridge. |
| A culvert blocks | A puddle widens across the road while the ditch below stays dry | Clear debris and watch the water drain. The soaked road stays weak. |
| Fresh snowfall | Tracks soften first in the open and remain visible under some trees | Follow sheltered traces. A buried rut can still steer the next wheel. |
| Overnight freeze | Dark glassy puddles, crunching verges and thin ice over water | Keep to gravel. Surface frost alone cannot guarantee a safe crossing. |
| Fog pools beside the stream | Treetops and the ridge remain visible above the fog | Move uphill to regain sight or slow the convoy and use landmarks. |
| Gusts build into a storm | Canopy motion, blowing snow, falling limbs and distant thunder | Shelter, change route or return with tools to remove a fallen trunk. |

These activities need no compulsory mission type. A mission author can
use the same conditions in a persistent sandbox. Keep recovery tools,
forecast interfaces, culverts, bridge work and rescue objectives optional
until agreed. An initial playable test needs only the existing road,
a low hollow, a firm bypass, a vehicle and a person on foot.

## One calendar, many regions

Give missions a start date, local clock, time scale and a choice of fixed,
scripted or evolving weather. Default to advancing only during simulated
time. Allow accelerated dates independently of the physical timestep.
Use one sun and clock across the island. Regional climate profiles govern
rain, temperature and snow tendency. Koivu can have a thaw while the
tropical region has a wet season and the desert is dusty. Use gradual
changes across boundaries. Exact high-latitude daylight and equatorial
daylight cannot both fit a small island with a shared sky.

| Koivu season | Distinct change |
| --- | --- |
| Winter | Snow accumulates, wind redistributes loose cover and prolonged cold firms the ground. |
| Spring | Meltwater over frozen subsoil makes formerly reliable routes soft. |
| Summer | Longer daylight, leaf cover, dry-road dust and short storms change visibility. |
| Autumn | Leaf loss opens sight lines, long rains saturate peat and early frost hides water. |

Other regions can use the same machinery for flash flooding of dry channels,
windblown sand, tropical downpours and mountain snowlines.

## Keep the model small

1. The mission owns time and weather settings. Compare authored moving
   fronts with a full fluid simulation. Start with fronts and a coarse
   regional grid. Interpolate wind, temperature, cloud, humidity and
   precipitation. Apply elevation, shelter and canopy exposure locally.
2. Terrain owns snow cover, liquid water, soil moisture, frozen depth and
   persistent shape. Rain and melt first enter a water budget. Soil takes
   what it can absorb. Excess collects in depressions up to the lowest
   spill point, then drains downhill. Evaporation and infiltration continue
   after rain. Sample the edited surface so ruts, trenches and blocked
   drains matter. Start with shallow pooled water. Deep flows need the
   later physical water system.
3. New snow fills hollows and reduces visible contrast. A thin dusting
   can soften prints while a drift hides a whole rut. Maintain a distinct
   compacted layer. Thaw can expose a lasting depression. A transient
   footprint in melted snow must not reappear on fresh snow.
4. One weather sample drives vegetation, smoke, spray, sound, fatigue,
   visibility and vehicle response. Wind direction and strength affect
   canopy motion, loose snow and smoke together. Evaluate fog along a
   sight line for observers and AI. Keep headless results independent of
   particle count and render distance. A lightning flash and its delayed
   thunder should refer to the same event.
5. Persist coarse environmental state and changed local patches at the
   same committed tick as the world. Keep snow and rain accumulation
   off the dense contact grid except where detail matters. Store stable
   IDs for damaged vegetation. Let the host own the state. Clients receive
   nearby revisions. Do not keep an indefinite event log of every footprint.
6. Unloaded areas still need coarse updates. Preserve event order across
   thaws, freezes and storms. Explicitly account for runoff crossing
   unloaded cells. Compare continuous simulation with unloading, saving,
   restarting and revisiting. Bound catch-up work by checkpointing and
   test memory against the terrain budget. Avoid silently deleting tracks.

## First proof

Drive through the hollow, save, unload, apply snow locally, reload and
repeat after thaw and rain. Compare against a continuously active control
and a dry adjacent patch. Verify water balance, visible track contrast,
physical depth, wheel loads and the walking route. Check two observers
on opposite sides of the weather front and compare low and high graphics
settings. Do not assume a visual puddle means a non-traversable surface.

## Research

- [Finnish Meteorological Institute, seasons](https://en.ilmatieteenlaitos.fi/seasons-in-finland) for regional timing and thermal seasons.
- [USGS, water budgets](https://water.usgs.gov/watercensus/AdHocComm/Background/WaterBudgets-FoundationsforEffectiveWater-ResourcesandEnvironmentalManagement.pdf) for storage and flow accounting.
- [NWS, blowing snow](https://marine.weather.gov/glossary.php?word=Blowing+Snow) and [valley fog](https://www.weather.gov/arx/why_valleyfog) for observable cues.
- [Project Chrono, terrain models](https://api.projectchrono.org/vehicle_terrain.html) for local contacts and incremental terrain changes.

These references inform game approximations. They do not validate
specific vehicle crossing limits or local weather parameters.
