# Koivu terrain, weather, vegetation and persistence

Owner-approved sequence · 24 December 2026 · [Playable sector](results/meridia.md)

These are implementation targets. A box is checked only after verification.
Keep the same simulation rules for players, AI, physical objects and vehicles.
Retain the original Finland benchmark as a control.

## Five agreed decisions

1. Retain consequential deformation throughout the persistent campaign. Let weather obscure or remove superficial evidence. Cross-mission transfer remains a separate mission policy.
2. Permit severe bogging, immobilisation and submersion where conditions warrant. No scripted swamp stop, escape boost or automatic rescue.
3. Vegetation responds to contact according to size, strength and load. Brush yields, saplings can flatten and large trunks can obstruct movement.
4. Trial 256 MiB for active deformation data alone. Account separately for base terrain, render and physics caches. Measure peaks and never discard persistent edits to meet a budget.
5. Prove the systems in Koivu before widening play. Include a bog, firm detour, dense forest, clearing and muddy forestry road.

## Reading the sequence

The owner approved the original 40 tasks and the weather recommendations.
The order below interleaves both. Parentheses preserve the earlier task
numbers. New tasks have no earlier number. This is a dependency order,
not a claim that every referenced system already exists. Test shared
inputs now and verify each downstream system when available.

Use the [weather design](WEATHER.md) for player encounters and test cases.
Advance one authoritative environment across loaded and unloaded areas.
The graphics preset can vary particle density and shading cost without
changing grip, visibility rules or persistence.

## A · Baseline, calendar and world state

- [ ] 01 Establish terrain memory and performance benchmarks. (original 01)
- [ ] 02 Define shared terrain material properties. (original 02)
- [ ] 03 Set the mission calendar, date, local time and independent day and seasonal rates. Keep physics at 100 Hz. Pause empty servers by default, with a host option to advance.
- [ ] 04 Drive shared daylight, night length, moon phase and moonlight from the clock. Preserve scripted lighting for reference tests.
- [ ] 05 Define regional season profiles, gradual transitions, elevation and exposure. Support local wet and dry seasons under one island sky.
- [ ] 06 Separate original terrain from persistent changes. (original 03)
- [ ] 07 Extend deformation depth representation. (original 04)
- [ ] 08 Implement sparse deformation patches across Koivu. (original 05)

## B · Weather and persistence

- [ ] 09 Support fixed, scripted and evolving weather. Move fronts across a coarse grid of precipitation, cloud, humidity, temperature and pressure.
- [ ] 10 Sample shared wind, gusts, density and turbulence with local shelter. Expose the same observations to simulation, AI and presentation.
- [ ] 11 Record weather order, snow, water and frozen layers at the same committed tick as terrain edits. Bound inactive area catch-up.
- [ ] 12 Benchmark packed storage and Zstandard. (original 06)
- [ ] 13 Benchmark SQLite against indexed binary storage. (original 07)
- [ ] 14 Implement background saving and loading. (original 08)
- [ ] 15 Implement terrain working-memory budgets. (original 09)
- [ ] 16 Verify persistence, interrupted saves and restoration. (original 10)

## C · Water, snow and load

- [ ] 17 Model soil layers and underlying firm ground. (original 11)
- [ ] 18 Improve erosion and drainage detail. (original 25)
- [ ] 19 Model ground moisture and saturation. (original 12)
- [ ] 20 Balance rain, melt, absorption, evaporation and runoff. Fill local depressions to their spill points and transfer overflow across tile boundaries.
- [ ] 21 Establish physical water and buoyancy. (original 18)
- [ ] 22 Route stream flow, rising fords, blocked drains and local flooding. Preserve water across unloads.
- [ ] 23 Model snow accumulation and exposed ground. (original 26)
- [ ] 24 Compact and redistribute snow with wind and traffic. Conceal surface evidence while retaining underlying damage. Melt temporary snow prints permanently.
- [ ] 25 Simulate freeze and thaw history, crust failure, slush and ice strength under load. Distinguish a frozen surface from frozen soil.
- [ ] 26 Model bearing strength and progressive failure. (original 13)
- [ ] 27 Improve wheel pressure and sinkage. (original 14)
- [ ] 28 Model chassis grounding and bogging. (original 15)
- [ ] 29 Support shared tracked-vehicle contacts. (original 16)
- [ ] 30 Apply ground resistance and exertion to infantry. (original 17)
- [ ] 31 Build swamps, peat bogs and wetlands. (original 19)
- [ ] 32 Provide shared traversal queries for AI. (original 20)

## D · Ground appearance and vegetation

- [ ] 33 Acquire and prepare PBR textures with provenance. (original 21)
- [ ] 34 Implement compressed terrain material storage. (original 22)
- [ ] 35 Improve material blending. (original 23)
- [ ] 36 Improve close-up parallax. (original 24)
- [ ] 37 Show wetness, puddles and water-filled ruts. (original 27)
- [ ] 38 Verify alignment of persistent physical and visible tracks. (original 28)
- [ ] 39 Distribute vegetation by ecological conditions. (original 29)
- [ ] 40 Improve mature trees and root geometry. (original 30)
- [ ] 41 Introduce younger trees and saplings. (original 31)
- [ ] 42 Introduce shrubs and forest undergrowth. (original 32)
- [ ] 43 Introduce grass, moss and ground cover. (original 33)
- [ ] 44 Introduce dead vegetation and forest debris. (original 34)
- [ ] 45 Drive seasonal foliage, leaf loss, canopy interception, snow loading and exposed understory from local conditions.
- [ ] 46 Add wind response and vegetation movement. (original 35)
- [ ] 47 Implement physical vegetation interaction and damage. (original 36)
- [ ] 48 Persist vegetation changes. (original 37)
- [ ] 49 Optimise vegetation rendering and visibility. (original 38)

## E · Atmosphere and consequences

- [ ] 50 Use shared atmospheric visibility for fog, haze, cloud, precipitation, blowing snow and dust. Compare AI and player sight lines and sensor-specific responses.
- [ ] 51 Render regional rain, snow, hail, sandstorms, cloud shadows, mist and distant fronts. Scale visual detail independently of simulation.
- [ ] 52 Connect local wind to smoke, dust, loose objects, wave appearance and fire spread. Supply conditions to flight and projectile systems as they become available.
- [ ] 53 Coordinate storm gusts, tree falls, lightning, delayed thunder and weather ambience. Retain obstructions and damage.
- [ ] 54 Apply wetness, wind chill, insulation, exertion and temperature to characters. Validate shelter, drying, warming and changing clothes.
- [ ] 55 Apply weather to vehicle starting, batteries, cooling, visibility, glazing, optics and accumulation. Test wipers, heating, defrosting and cleaning where supported.
- [ ] 56 Offer imperfect local forecasts through suitable equipment when the mission allows them. Separate observations from predictions.

## F · Koivu validation

- [ ] 57 Build representative Finnish wetland and woodland areas. (original 39)
- [ ] 58 Test combined performance, persistence and gameplay. (original 40)

## Evidence to retain

Launcher 32, 622 m stock BTR diagnostic at 100 Hz. The run ended at tick
10,691 of driving with 117 allocated soil tiles, 116,463 modified nodes,
8,985,600 bytes of node arrays and 933,652 bytes from Soil::save. A separate
lossless Zstandard level 1 trial on 117 packed grids totalled 306,721 bytes
before indexing and checkpoint metadata. This is one route and excludes
other caches. Neither dependency nor a storage format has been selected.

Start with the same drive, an untouched sector, repeated traffic and
several independent active areas. Compare peak resident memory, dirty
bytes, time per tick, save latency and restored contacts. Include a
crash during a save and a vehicle resting across a patch boundary.
Preserve old saves and the last verified checkpoint. Compare implementations
against the [world](architecture/WORLD.md) and [session](architecture/SESSION.md)
contracts.
