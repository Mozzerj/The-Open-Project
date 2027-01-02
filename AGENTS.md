# The Open Project

## Permanent design rules
- For each mountain terrain iteration, compare all eight [reference cases](docs/results/mountain-references.md) and the previous results. Report individual regressions and untested cases. Keep the same public tools for all terrains.
- Use Arma 3’s default control schemes wherever applicable across the game, unless the owner has explicitly agreed an alternative. Preserve existing custom bindings when defaults change.
- Generate navigation, cover and environmental interactions from the public physical world and asset definitions. Manual annotations are optional. Invalidate only affected information. Current terrain conditions are shared knowledge. Keep character observations private.
- AI may act only on authorised observations and orders. Drive the same controls and physical checks as human characters. Never grant hidden knowledge or privileged gameplay capabilities, including through mods.
- Register every player-facing gameplay action through the shared input system and expose it in Settings → Controls. Official content and mods use the same registration path. Keep physical keys and mouse buttons out of gameplay code. Resolve prompts from the active player bindings.

- Prioritise functionality, performance and moddability. Unless the owner
  explicitly requests art work, use very low-detail placeholder models and
  leave visual refinement to artists. Keep usable dimensions, rig bindings,
  sockets, clearance and collision. Define gameplay independently of art.
  Artists and modders must be able to replace assets through the public
  package tools without engine edits. Preserve rendering and animation
  capabilities. Retain current models as placeholders where usable.

- Search for reusable assets before making new ones. Prefer verified CC0
  or public domain work. Accept CC BY 4.0 with credit. Require commercial
  game use, modification and redistribution of editable and compiled assets.
  Review other terms, including ShareAlike, individually before approval.
  Exclude non-commercial, no-derivatives, Arma-only and unverified extracted
  material. Verify provenance and rights for every mesh, texture, animation
  and other input separately. Keep code and tool licences separate.
- Use the same public asset pipeline for official content and mods. Record
  creator, source, version, licence evidence, notices and changes. Generate
  credits for the game, distribution and exports from those records per
  Master Design §4.8. Until automation ships, verify and include credits
  manually. Preserve recipients' rights to licensed material.


Read [Master Design v2](docs/MASTER_DESIGN.md) first. Latest explicit owner corrections win, then the master, accepted engineering decisions and verified behaviour. For unreviewed subjects retain the earlier master with §§17–20 corrections. Flag missing evidence and conflicts. Keep accepted requirements, proposals and measured implementation status distinct. Record accepted changes in the master and update the handover.

- Honour the current design phase. Research and discussion authorise documentation only. The owner decides player experience, creator freedom, scope and material trade-offs. Within agreed work choose simple technical details, libraries, tests and layouts using evidence. Bring back material changes before coding. Avoid repeat approvals for routine choices.
- Keep one simulation authority across solo, hosted and dedicated play. Apply behaviour by capability across characters and vehicles. A camera, distance, client interest or graphics budget must never change outcomes. Optimise sleeping or deferred work only with equivalent wake-up and results. Make AI task results and failure reasons observable.
- Use the same public tools, virtual Assets hierarchy and validated contracts for official work and mods. Resolve one provider per enabled replaceable system. Allow extensions and explicit disabled states. Reject incompatible dependencies, incomplete APIs and ambiguous overrides with actionable reasons. Preserve sources and existing saves. Lock sessions, validate migrations on copies and provide rollback.
- Keep mission code sandboxed, authority checked and resource bounded. No downloaded native extensions. Offer downloads with consent. Restrict live edits to local preview. Preserve offline use.
- Simulate the behaviour that matters to gameplay using the least computationally expensive method that achieves the required result. Define the outcomes first, then verify them and measure total cost on representative workloads. Apply this across the engine, game and public systems. Preserve fairness, persistence and shared authority. Discuss changes to agreed behaviour before implementation.
- Examine performance down to small recurring costs. Start with redundant work, allocation, copying, data locality, compact sparse state, shared definitions, incremental updates and streaming. Measure before adding parallelism, SIMD, GPU work or complexity. Check total cost including contention, spikes, memory and I/O against the workloads in §2. Report equivalent completed work, settings, revision, hardware and regressions. Preserve correctness and fairness. Never infer target hardware performance from a proxy.

## Background missions

Use the public mission compiler, sandboxed mission API, world builders,
lighting, vehicle physics and projectile queries for background missions.
No separate menu implementations of simulation, terrain, scripting or
lighting. Keep the menu host limited to presentation, live local mission lifetime and
presentation controls. Target 60 FPS without recording or replay caches. Never connect a background to a session, save or network endpoint.

## Permanent graphics rules

1. Follow [Master Design §§2 and 11](docs/MASTER_DESIGN.md). Aim for the readability and economy of 2010–2012 games. Battlefield V is the upper visual reference. Use original or suitably licensed assets.
2. Spend effort on lighting, stable shadows and materials before extra geometry. Preserve proportions, silhouettes, openings and physical contacts.
3. Use real material textures at consistent physical scales. Support tileable surfaces, shared presets and optional detail maps.
4. Render gameplay at native resolution. Benchmark at native 1920 × 1080 and disclose any scaling.
5. Keep exposure and quality under explicit control. Never adapt resolution or quality to frame time. Fixed, view-dependent LOD still applies.
6. The baseline must work without ray tracing or expensive real-time global illumination.
7. Bake and cache stable work wherever safe. Invalidate affected data when inputs change and measure the total cost.
8. Preserve gameplay visibility, concealment, sensor limits and simulation accuracy across presets, views, hardware and distances.
9. Expose graphical features through the same public data and tools for stock and mod content. Use Vulkan for gameplay, live menus, Creator and all graphics checks. Keep the simulation and dedicated server independent of graphics devices.
10. Verify changes in matched views and in motion. Report frame times, spikes, memory, workloads and hardware. Keep targets separate from verified results.

## GPU residency

Keep reusable resources resident within measured budgets. Upload only new or changed information where practical. Reconstruct predictable data when it reduces measured total cost. Distinguish CPU writes, device copies, GPU reads and waits. Preserve identical content paths for stock and mod packages and keep authoritative simulation independent of rendering hardware.

## Optimisation throughout development

Choose the best end result over the fastest implementation. Apply §13 from design through testing, including public tools, official packages and mods. In order, eliminate unnecessary work, avoid repeated calculations, update only changed data when worthwhile, cut memory and copies, improve locality, batch operations, reuse memory, improve algorithms and spatial indexing, parallelise measured bottlenecks, consider SIMD or hardware acceleration, and refine small recurring costs. Stop when added complexity has no demonstrated benefit.

For each significant feature, establish a representative baseline and benchmark equivalent work before calling it complete. Compare with a serial or simple reference where applicable. Record §2 measurements, tail latency, waits, temporary peaks and profiling overhead. Include host plus client and long-running memory where relevant. Investigate regressions and discuss material trade-offs. State missing evidence and never count an untested target as passed. Keep author-visible costs attributable and preserve fixed user graphics settings.

## Permanent testing cadence

- Compile and check correctness for every implementation. Run automated regressions and comparable Linux performance measurements every milestone. Run multiplayer loopback whenever affected. Preserve comparable revisions and inputs so a later regression can be isolated.
- Batch one owner-run Windows benchmark every 3–5 milestones using the staged Meridia mission. Keep legacy fixtures confined to automated regression checks. Request an earlier targeted Windows check only for material platform risk such as renderer, physics backend or memory architecture changes, a Windows-specific failure or a consequential regression that cannot be isolated here. Explain what the check decides. Reuse existing evidence and minimise owner time.
- Request manual gameplay checks only for player-facing behaviour needing human judgement. Record pending Windows and hardware qualification separately. Batching does not waive correctness, evidence, milestone approval or rollback requirements.

## Simple is best

Give every hand-written source file a short header explaining its job, who uses it and why, and which dependencies it uses and why. Keep these notes current when ownership changes. Explain non-obvious decisions inline. For formats without comments use adjacent documentation.

Choose the simplest design that meets the master design, correctness and performance requirements. Use established engine techniques and libraries where they fit.

- Give each piece of state one clear owner. Keep simulation independent of rendering and put scene-specific choices in scene data.
- Reuse an existing engine system when it fits. Introduce a new layer, dependency or special case only when you can name the current problem it solves.
- Reproduce faults in the smallest representative scene. Isolate one variable at a time, fix the cause in the responsible system and verify the result in the original scene on the affected platform.
- Remove redundant paths when a replacement is verified. Keep diagnostic experiments separate from normal gameplay.

## Permanent content rules

- Build the entire official game through the public interfaces available to modders. Document the technical justification for any exception. A mission selects capabilities and compatible replacements through public data. Resolve dependencies once before play. Keep installed content separate from active work and never download missing content without consent.

- Work as a mod author. Follow the [content standard](docs/CONTENT_STANDARD.md) for all game content. Use one editable definition per folder, stable namespaced references and optional art. Shared resources have one owner. Keep maps, missions, presets, templates and profiles under the same public authoring root. No shipping sources in documentation or private official-only fields, builders or runtime branches.
- Edit split records and source metadata. Rebuild and verify compatibility exports with the public tools. Test renamed mod copies, release and headless loads, dependencies, assets, cache reuse and campaign locks. Treat profile changes as compatibility changes. Keep installed personal content outside build-managed folders.


- Ship all core maps, missions, assets and other official content through the normal game build and its portable archive. Make them available in the base profile through the same public package pipeline as mods. Never require a separate content download, manual copying or enabling mods to play core content. Cache expensive bakes by input and preserve local mods, missions and settings on rebuild.

- Every new engine feature must expose its configurable content through the public content system from its first implementation. Official content must demonstrate how a community creator would use that feature.

- Drive content through data wherever possible, across all engine systems.
- Official maps, missions, assets and community packages must use the same public discovery, compiler, runtime loader and rendering paths. Trust and permissions may differ. Benchmark equivalent workloads.
- Models are optional. Keep simulation, collision, anchors and interaction independent of artwork. Allow explicit import of fitted collision data with editable overrides.
- Build functional parts from reusable, composable components with named connections. Keep shared definitions separate from instance state.
- Provide functional, editable presets. Ordinary content creation must work without programming. Keep text scripting for mission logic and custom behaviour.
- Add engine code only for genuinely new functionality. Never require a special branch for a new content ID. Prefer simple, established solutions.
- Migrate legacy compiled examples through the public path. Document remaining exceptions and retire adapters after equivalence checks.

## Research and discuss before implementation

The owner requires this process for features, fixes, refactors, optimisations and new dependencies. It also applies when continuing unfinished work.

1. Read the latest owner direction, the applicable master design sections and corrections, the [architecture](docs/architecture/README.md), decisions and [handover](docs/HANDOVER.md). Trace the current implementation, its consumers and existing tests. State any missing evidence or conflict.
2. Research each affected system before choosing an approach. For changes spanning several systems, record what you checked for each one and how the systems interact. Reproduce relevant behaviour where possible. Compare the current approach with credible alternatives using primary sources, comparable implementations or measured results. Explain which evidence applies here and what remains uncertain. Check for an existing shared solution before adding a special case.
3. Discuss the proposal with the owner **before writing implementation code**. Explain what the player would see, the alternatives, recommendation, ownership and data flow, costs, failure cases, compatibility and how to test it. Keep the discussion proportionate to the change.
4. **Wait for the owner's agreement to the proposed approach and scope.** A request for a feature starts research. A roadmap entry, a passing test or silence does not approve a design. A clear go-ahead on the discussed proposal is enough. Resume agreed work without asking again unless the scope, behaviour, architecture or material trade-offs change.
5. Implement only the agreed work. Check the narrow case, regressions and comparable performance where relevant. Report failures, untested platforms and any departure from the design. Update the handover.

Read-only review, running existing checks, isolated diagnostic measurements and requested documentation can proceed during research. Keep experiments separate from shipping changes. If a review finds defects, report them and discuss the proposed fixes before changing behaviour.
