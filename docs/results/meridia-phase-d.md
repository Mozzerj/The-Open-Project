# Meridia · weather and seasons · stages 31–40

Map authors and testers use the [public environment](../PACKAGES.md#seasonal-environments)
with the Phase C survey. The built-in package takes priority over the previous review folder.
No separate winter map or runtime dependency. Keep V1 and Test range as controls.

## 31–33 · Calendar, temperature and moving fronts

The mission clock drives calendar dates and the regional forecast. Soil
advances the whole grid every ten simulated minutes, independent of visibility.
Bothnia uses 144 regions about 2.73 km across. Elevation, position, time and
two moving fronts determine local rain, snow, wind and temperature.

## 34–36 · Rain, infiltration and pools

A limited canopy store intercepts rain. Throughfall and melt supply surface
water. Intake, drainage, evaporation and downhill overflow update the budget.
The [HEC canopy model](https://www.hec.usace.army.mil/confluence/hmsdocs/hmstrm/canopy-surface-infiltration-and-runoff-volume/canopy-interception/simple-canopy-model)
informed the storage approach. Regional stores avoid integrating fluid
particles across unloaded terrain. There is no ditch-scale hydraulic solver.

## 37–40 · Snow, contact, freeze and seasonal response

Store snow as water equivalent. Use a [temperature index](https://www.hec.usace.army.mil/confluence/hmsdocs/hmsum/4.10/subbasin-elements/selecting-a-snowmelt-method)
for melt with configurable rates rather than a full energy budget. Values
are illustrative. Foot and wheel contacts keep local compression and displaced
snow separate from lasting soil ruts. Snowfall covers marks and thaw clears
them. Surface state alters grip and resistance. Snow and ponds do not raise
the collision mesh. No falling precipitation particles in this phase.

Both renderers interpolate a 12 by 12 visual field. Contacts use regional
values. A summer Vulkan capture exposed a permanent wet highlight on the
track. Seasonal missions now use the water state there. At the same camera
with noon light, elapsed hours 1, 7 and 3004 showed about 60, 28 and 0 mm
of loose snow, with 12.6 mm of pooled water at hour 7 and none in summer.

## Reproduction

After building the normal test dependencies, from the repository root run

```sh
python tools/terrain/author.py docs/authoring/bothnia out/bothnia
python tools/terrain/materials.py docs/authoring/bothnia out/bothnia out/Mods/Bothnia
g++ -std=c++20 -O2 -pthread tests/weather.cpp build/mission_script.o build/quickjs-ng-0.19.0/libqjs.a build/vehicle.o build/jolt-5.3.0/libJolt.a -o build/weather
build/weather out/Mods bothnia.explore
```

The 366-day probe returned relative water balance error 1.235e-7 and
3,472 bytes of regional state before transport headers. Checked leap day,
thaw, re-freezing, print removal, soil checkpoint restore and replication.
Use matching builds and package revisions for LAN. Dedicated loopback
tested two clients and reconnect with a small seasonal mod. The ground
probe checked 4,198,281 survey nodes outside the fine corridor. These
are Linux tests. Windows hardware performance remains unmeasured.

On Windows rebuild with Build-Game.bat. Select Play → Meridia / Free Roam.
The commands above are for standalone authoring tests only.
Start on 24 March at 08:00. One minute of play advances one hour.
Compare the track after one and seven minutes without pausing.
