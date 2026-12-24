# Koivu terrain, vegetation and persistence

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

## A · Physical terrain and persistence

- [ ] 01 Establish terrain memory and performance benchmarks.
- [ ] 02 Define shared terrain material properties.
- [ ] 03 Separate original terrain from persistent changes.
- [ ] 04 Extend deformation depth representation.
- [ ] 05 Implement sparse deformation patches across Koivu.
- [ ] 06 Benchmark packed storage and Zstandard.
- [ ] 07 Benchmark SQLite against indexed binary storage.
- [ ] 08 Implement background saving and loading.
- [ ] 09 Implement terrain working-memory budgets.
- [ ] 10 Verify persistence, interrupted saves and restoration.

## B · Meaningful terrain

- [ ] 11 Model soil layers and underlying firm ground.
- [ ] 12 Model ground moisture and saturation.
- [ ] 13 Model bearing strength and progressive failure.
- [ ] 14 Improve wheel pressure and sinkage.
- [ ] 15 Model chassis grounding and bogging.
- [ ] 16 Support shared tracked-vehicle contacts.
- [ ] 17 Apply ground resistance and exertion to infantry.
- [ ] 18 Establish physical water and buoyancy.
- [ ] 19 Build swamps, peat bogs and wetlands.
- [ ] 20 Provide shared traversal queries for AI.

## C · Ground appearance

- [ ] 21 Acquire and prepare PBR textures with provenance.
- [ ] 22 Implement compressed terrain material storage.
- [ ] 23 Improve material blending.
- [ ] 24 Improve close-up parallax.
- [ ] 25 Improve erosion and drainage detail.
- [ ] 26 Model snow accumulation and exposed ground.
- [ ] 27 Show wetness, puddles and water-filled ruts.
- [ ] 28 Verify alignment of persistent physical and visible tracks.

## D · Vegetation

- [ ] 29 Distribute vegetation by ecological conditions.
- [ ] 30 Improve mature trees and root geometry.
- [ ] 31 Introduce younger trees and saplings.
- [ ] 32 Introduce shrubs and forest undergrowth.
- [ ] 33 Introduce grass, moss and ground cover.
- [ ] 34 Introduce dead vegetation and forest debris.
- [ ] 35 Add wind response and vegetation movement.
- [ ] 36 Implement physical vegetation interaction and damage.
- [ ] 37 Persist vegetation changes.
- [ ] 38 Optimise vegetation rendering and visibility.
- [ ] 39 Build representative Finnish wetland and woodland areas.
- [ ] 40 Test combined performance, persistence and gameplay.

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
contracts. [Weather ideas](WEATHER.md) remain separate proposals.
