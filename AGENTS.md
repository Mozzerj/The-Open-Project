# The Open Project

## Simple is best

Give every hand-written source file a short header explaining its job, who uses it and why, and which dependencies it uses and why. Keep these notes current when ownership changes. Explain non-obvious decisions inline. For formats without comments use adjacent documentation.

Choose the simplest design that meets the master design, correctness and performance requirements. Use established engine techniques and libraries where they fit.

- Give each piece of state one clear owner. Keep simulation independent of rendering and put scene-specific choices in scene data.
- Reuse an existing engine system when it fits. Introduce a new layer, dependency or special case only when you can name the current problem it solves.
- Reproduce faults in the smallest representative scene. Isolate one variable at a time, fix the cause in the responsible system and verify the result in the original scene on the affected platform.
- Remove redundant paths when a replacement is verified. Keep diagnostic experiments separate from normal gameplay.

## Permanent content rules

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
