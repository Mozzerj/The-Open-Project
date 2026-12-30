# Content, tools and permissions

Use the [current content standard](../CONTENT_STANDARD.md) and [package guide](../PACKAGES.md)
for supported workflows. This earlier proposal also describes planned capabilities.

Historical R001 proposal. [Master Design v2](../MASTER_DESIGN.md) governs reviewed topics, including version retention, external code editing and native code restrictions. See the [review sequence](../MASTER_DESIGN.md#review-sequence) and [Phase 11 research](PRESENTATION_REVIEW.md).

[Design index](README.md) · Proposed contract · §§2–4, 6–9, 11–16, 20

## Asset and definition pipeline

A package declares namespace, release version, compatible API and content schema ranges, dependencies, optional capabilities, conflict rules, permitted host roles, source provenance and a manifest of typed records. Resolve a profile to one installed compatible version per package. Topologically order dependencies with explicit user precedence for permitted overrides. Report cycles, missing dependencies, conflicting overrides and unresolved references by package and source path. Never let incidental file order select a gameplay definition.

| Phase | Inputs and result | Invalid case |
| --- | --- | --- |
| Import | External models, textures, animations, terrain and sound → normalised units, axes, skeleton roles, channels and stable source IDs | Reject invalid transforms, missing required anchors, bad bounds and unsupported data |
| Compile | Typed definitions → immutable tables, references, collision and interaction proxies, sensor data and presentation assets | Reject cycles in ownership, incompatible sockets and missing action or effect bindings |
| Package | Versioned simulation assets, client assets, optional editor sources and a dependency manifest | Exclude external dependency bytes. List explicit redistribution and attribution requirements |
| Activate | Resolve stable keys, verify compatibility and integrity, assign dense session handles and prefetch required data | Keep prior valid registry on failure |
| Retire | Release old versions after jobs, audio voices and graphics fences complete | Retain pinned data until all readers release it |

Use the same path for official and creator equipment, skeletons, character and vehicle systems, factions, worlds, sound environments, effects, radio equipment, AI profiles and conversions. A headless install needs simulation proxies and gameplay definitions, including animation anchors and acoustic parameters, without texture or playback dependencies. Package version and content fingerprint travel with a save. Rebuild derived assets from explicit source and compiler versions.

Live reload in development compiles a candidate generation in isolation. Swap presentation-only assets at a frame boundary. Replace gameplay definitions or scripts at a preview tick fence only after explicit state compatibility checks. Restart the preview with a diagnostic if migration is unsafe. No silent replacement in a public session. Live mission-logic editing by a game master remains open.

## Mission contract

A mission consists of immutable placements, map edits, declared settings, dependency references and text scripts with serialisable state. The host binds a versioned capability interface. The following conceptual operations illustrate responsibilities. They fix neither language nor public signatures.

| Capability | Read or subscribe | Request or publish |
| --- | --- | --- |
| World | Permitted queries, zones, timer expiry, contact, lifecycle and objective facts | Spawn by definition, move, remove, interact or schedule a timer |
| Mission | Declared rules, scoped variables, seeded random stream and participants | Objective changes, completion conditions, respawn, reinforcements and optional economy |
| AI and command | Known contacts, permitted groups, factions and order results | Orders, restrictions, waypoints, behaviour profiles, relationships and logistics requests |
| Presentation | Permitted equipment, map networks, objectives and input actions | Custom HUD, interactions, markers, panels and cosmetic cues |
| Communications | Registered message schemas and authorised audiences | Typed messages and synchronised variables with scoped permissions |
| State | Explicit schema, persistent variables and pending callbacks | Atomic script state changes and version migrations |

Each callback reads a frozen view and queues typed requests. The authority revalidates at execution. No direct references into mutable stores. Serialize named callbacks and data, never a raw VM stack. Bind deterministic time and random streams. Enforce instruction, memory, event recursion, outstanding request and message budgets. On callback failure discard its uncommitted requests and variable changes, identify script, line, tick and cause, and suspend the failing handler. Critical script failure can pause the mission with an operator diagnostic. Preserve the last valid editor document.

**Range example, pseudocode for a proposed public API**

```text
on mission start
    remember placement named demonstration_plate
    subscribe to permitted surface contacts with that placement
on matching contact
    request cosmetic cue using the range blast definition at the contact
    use the contact key to suppress duplicate delivery
on scoring face contact
    update the range script's own group record
    publish the permitted scorecard changes to the shooter
```

Change the selected plate in the editor and run the preview again. A normal plate does not detonate. Removing the script removes the demonstration and its score UI without modifying weapons, the renderer or real explosive behaviour. A direct fixture adapter is acceptable while the sandbox is unavailable. It cannot serve as proof of public API support.

## Authoring and play surfaces

- The dedicated terrain editor produces canonical world layers. The mission editor owns a revisioned document with 2D and 3D views, searchable assets, snapping, alignment, rotation, selection, bulk property editing, duplication, compositions, templates, named lockable and hideable layers, terrain, roads and vegetation overrides.
- Model edits as operations with target revision, author, preconditions and inverse data. The collaboration host serialises compatible edits. Report conflicting edits with both revisions and require a rebase. Undo applies a validated inverse without silently reverting a colleague's later change. Reconnect from the current document plus ordered changes.
- Integrated text editing, API help, breakpoints, variable inspection, script errors and performance profiling attach to the isolated preview. Play starts from a snapshot and stop discards preview mutations. Placement tools remain visual. Mission logic is script-first with reusable helpers and no visual node language.
- Live game masters have separate, revocable roles for placement, removal, possession, formations, weather, time, objectives and communication. Check permissions per action and per read, including faction-limited or omniscient views. Resolve conflicting possession atomically. Persist accepted edits. Never grant the development debugger through this role.
- Provide a friendly-unit commander interface backed by permitted observations and ordinary orders. Missions define command rules. Outside a mission support reusable profiles, loadout editing, an equipment and vehicle reference library and a plain-text guide. Validate loadouts at admission. In mission, physical map, compass and GPS depend on equipment. Map markers follow communication routes. No global progression or unlocks.

## Trust, updates and distribution

Ordinary scripts have no ambient file, process, raw network or native access. Provide scoped package reads, declared persistent state and validated messages. Apply server policy separately to server-only modules, required shared packages and optional client assets. Offer missing dependencies when possible, verify signatures and integrity with established libraries and configured trust policy, stage installation, revalidate the resolved profile and retain a rollback path. A signature identifies a source under a trust policy. It does not imply permission to execute native code.

Compiled extensions and source-level conversions can replace deeper systems only through explicit informed approval and compatible versions. Treat in-process native extensions as trusted code with host privileges. Reject incompatible versions and never auto-enable a downloaded binary. Keep the native ABI open. Use the embedded QuickJS-NG runtime for synchronous mission scripts. See [the public API](../PACKAGES.md#create-a-mission). Test malformed data, denied capabilities, runaway scripts and offline manual activation.

Support portable Windows and Linux layouts with separate writable profiles, saves, caches and logs. Stable and experimental channels have explicit manifests and rollback. Updates are optional. Offline play and editor use require no account. Support manual distribution and personal mission repositories. Workshop integration is conditional on a Steam release. Public server discovery and dependency offers confer no integrated mod browser.

The initial content contract includes one map, real and fictional factions, civilian vehicles, clothing and equipment, representative modern and Cold War equipment, reconnaissance and attack drones, playable sandbox missions, public examples, documentation and official development tools. Exact content remains open. Track authorship, redistribution permissions and dependency obligations before release. Preserve the master’s free official game, source-sharing, contributor ownership, resale restrictions, donations, commercial hosting and standalone fee intent. No legal instrument, fee mechanism, third-party rights or platform commitment is selected here.
