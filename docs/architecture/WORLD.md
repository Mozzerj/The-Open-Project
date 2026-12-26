# World, streaming and physics

Historical R001 proposal. [Master Design v2](../MASTER_DESIGN.md) governs reviewed topics, including version retention, external code editing and native code restrictions. See the [Phase 5 evidence](WORLD_REVIEW.md), [Phase 6 evidence](CHARACTER_REVIEW.md) [Phase 7 evidence](VEHICLE_REVIEW.md) and [Phase 8 discussion](PHYSICS_REVIEW.md).

[Design index](README.md) · Proposed contract · §§1–3, 8–10, 13

## Coordinates and queries

Use metres, seconds, kilograms and radians in engine contracts. Keep Ridge's Y up and north along negative Z. Encode durable positions as signed 64-bit cell coordinates plus bounded local offsets on each axis. Trial a 256 m cell edge with double precision offsets in [0, edge). Use floor division across zero. Normalise after integration and validate finite values and checked arithmetic on import, network decode and teleport. Report format limits before loading an unsupported extent. Cell size is an indexing choice independent of creator map size.

Subtract nearby integer cell origins before converting relative offsets to device floats. Avoid overflowing a subtraction by first testing a bounded query window. A physics island, renderer and listener can use different origins. Changing a client's origin never rewrites the world. Store attached bodies in parent coordinates, retain a sampled parent transform and angular velocity, and inherit point velocity on release. Check for cycles. Reparent at a tick boundary with continuous world position and velocity. A floating origin alone would leave distant simultaneous solvers without a stable frame.

| Request | Inputs | Result |
| --- | --- | --- |
| Ray or swept shape | Snapshot revision, start, displacement, shape, query mask and excluded handles | Earliest fraction, normal, point, surface, owner, feature and optional bone |
| Overlap or support | Bounds, local frame, layer and required revision | Stable candidate set refined by geometry, support and clearance |
| Coverage or propagation | Segment, time, sensor or sound band, environment sample | Intersected media, obstruction and attenuation applicable to that channel |
| Navigation | Start, capability, clearance, destination and known topology revision | Corridor with references to traversed regions and invalidation dependencies |

All return **ready**, **pending** or **invalid** separately from a valid miss. Missing collision never means open air. Keep simulation geometry independent of render meshes, shader material numbers and render LOD. Compile collision, terrain, surface IDs and render data from the same source. Validate alignment with sampled probes. Use sparse world cells, per-cell static hierarchies and a dynamic index of swept bounds. Include cross-border objects in every intersected query with duplicate suppression. A large-object hierarchy avoids duplicating extreme bounds. Resolve equal fractions by declared layer priority and stable IDs. Keep Ridge's nearer static obstruction rule.

## Residency and edits

Separate immutable source tiles, persistent modifications and disposable caches. Each tile has a content version, change revision, physical dependencies and independent presentation residency. Compile handwritten and generated inputs to the same tile contract. Persist generator version and seed where needed. Procedural settlement and road generation scope remains open.

1. Determine simulation requirements from all active sweeps, path queries, occupied structures, support dependencies, scheduled events and remote AI. Forecast using velocity, acceleration bounds and measured load latency. Add camera requests to a separate visual queue.
2. Fetch and decompress off the simulation thread. Apply edits, validate border samples and build collision, navigation and render products with matching revisions. Discard stale results.
3. Publish physical changes together. Mark stale routes impassable until revalidated. Use an immediate collision overlay for a changed opening or obstruction if derived geometry is still rebuilding. Ensure sight, sound and physical queries agree on its revision.
4. Pin until all outstanding reads and dependent bodies release the tile. Evict visual detail independently. Flush dirty persistent state before discarding cold pages. Sleeping items keep wake proxies, relationships and deadlines.
5. On visual delay keep a valid parent mesh with seam stitching and current obstruction coverage. On essential-data delay prioritise loading, stall the affected commit and report a traversal failure if necessary. Ordinary traversal requires seamless operation. Never claim a fast result from missing geometry.

Keep terrain height samples shared at borders with a single writer for each edge. Store signed height edits for excavations, trenches and physical craters. Use explicit solid and walkable surfaces for stacked interiors, tunnels, bridges and overhangs where a heightfield is insufficient. Base buildings expose furnished interiors, portals and support connections. A visual crater is a separate decal. Test all four visual and physical combinations. Road condition changes traction even if decals are disabled.

Store geographic weather fields and time of day under mission control. Sample wind, density, temperature, precipitation, cloud coverage and turbulence from the same time and position for vehicles, characters, sensors and effects. Sky shading consumes those fields. Clouds and smoke require gameplay visibility queries. Represent water volumes, entry resistance, buoyancy and flooding or submersion capabilities where applicable. Fine wave physics has lower priority.

## Motion and contact

Build conservative candidate pairs from old and predicted bounds, including angular motion. Sweep fast bodies and projectiles against moving shapes. Order impacts by time of contact, resolve impulses and constraints in connected islands, recompute affected sweeps and integrate the remainder. Use error-bounded substeps where necessary. A convergence failure triggers subdivision or a visible failure with the last valid state retained. Never accept tunnelling to meet a time budget. Validate impulse and energy residuals against known fixtures. The general material and rigid-body parameter set remains open.

Use collision layers for movement, weapons, sensor queries, interactions and sound. A rendered blade of grass need not be a rigid body. A wall that protects an actor must exist in every relevant query. Test representational simplifications against reference shapes. Use hinges for doors and hatches, springs for suspension and constrained segments with shared anchors for ropes, winches, towing and sling loads. Physics owns the motion of an island across cells, including moving interiors. A passenger walking inside a moving vehicle has local contact with the floor and a world sweep against external hazards.

Sleep supported, stationary islands only after a stability check. Retain their broad-phase entries. Contact, changed support, terrain edits, forces, moving anchors, fire, fluid changes and pertinent scheduled events wake affected dependencies before solving. Verify sleep against an always-active stack, then remove its base with the observer absent. Distance is never a sleep criterion.

## Damage and persistence

Use authored breakable sections and a support graph as the first candidate. A uniform fine voxel world would require separate memory and update evidence. Identify a struck patch, apply local damage, change collision and support links, and recompute connected support. Unsupported sections become bodies. Allow full collapse. Keep windows, furniture, doors, vegetation, trunks and branches independently addressable where they affect play. Provide efficient local vehicle deformation without full soft bodies. Specific support thresholds and ground component detachment remain open.

At rest, consolidate eligible rubble into a collision compound with a revision and source-piece mapping. Preserve material, walkable surfaces, significant gaps, obstruction, recovery interactions and the ability to reactivate disturbed pieces. If equivalence fails retain sleeping shapes. Replicate the new aggregate and retired IDs atomically. Save the resulting state or the active pieces during collapse. Decorative fragments can expire. No memory policy may erase a required obstruction, wreck or supply. Mission object limits and retention need explicit policy before cleanup.

**Crossing test.** Fly a loaded aircraft through positive and negative cell boundaries while a passenger walks inside, a distant building collapses, and a second camera shifts origin. Compare collision times, seat ownership, passenger transform, visibility, section identities and settled geometry with a local-origin reference. Repeat cold, warm, with forced missing tiles and after save/load. Record maximum position and angular error against a tolerance declared per collider or sensor before running.
