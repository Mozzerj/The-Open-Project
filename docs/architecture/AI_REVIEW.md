# Phase 9 · Artificial intelligence

26 December 2026 · Research record. [Master Design v2 §9](../MASTER_DESIGN.md) includes the six recommendations, seven follow-up decisions and direct creator access to individual AI decisions. No implementation or new dependency is authorised.

## The test for a useful order

A creator asks a group to collect six named civilians from a village and take them to a shelter. The bridge collapses, the driver is injured and five civilians arrive. The order remains incomplete. The creator can see who is missing, what the group knows, which part failed and whether it can recover. A commander in the game only receives reports that reach them.

## Current behaviour

At `2525d3ae`, the [mission API](../PACKAGES.md#character-orders) accepts move, patrol and hold for one or more roster IDs. [Script processing](../../src/range/mission_script.cpp) stores one route per ID. [Steering](../../src/range/mission_orders.hpp) checks roster IDs and terrain bounds, then requests ordinary movement towards successive points. It yields to other input and skips characters who are aboard, occupied or unable to stand. This path provides no structured reason for the pause. A list of IDs gives each recipient a route. It does not establish a coordinated group with shared completion rules.

The documented 64 points per route and 256 individual orders per tick are current implementation constraints. The [package tests](../../tests/content_parity.cpp) exercise waypoint progress and group hold. Passing these tests does not establish detours, perception, command succession or recovery. Keep working controls and simple calls while extending the public interface.

## Recommended design

### 1. Give every order an observable result

[Reforger's Game Master](https://community.bistudio.com/wiki/Arma_Reforger%3AGame_Master) illustrates how completion differs by waypoint type. Specify what success means for each task. A move can require the leader, selected members or the whole group. A transport checks the named passengers. A patrol continues until cancelled or an agreed condition is met.

Return a task ID. Report acceptance or rejection, start, progress, interruption, blockage, recovery and a final result. Include affected IDs, last progress, reason and next permitted action. Distinguish cancellation, replacement and failure. Reject invalid orders immediately. For temporary blockers, wait for a relevant change or try a permitted alternative. After a configurable deadline report failure or request instructions. Never loop silently. A replacement explicitly ends the previous task unless it is suspended for resumption.

### 2. Keep the creator in control

Use the five modes agreed in §4.7. Autonomous chooses goals within policy. Directed keeps the assigned goal but can change methods. Strict follows explicit instructions and reports blockers. Scripted lets mission logic choose steps through ordinary actions. Passive initiates no tasks. Default to directed for assigned work. Physical limits and permissions apply in every mode.

Mission rules constrain who can give orders. A human retains direct control of their character. Make competing instructions explicit through replace, queue, pause and resume. An interrupt records what was suspended and why. Revalidate before resuming. Let creators permit or prohibit specific interruptions such as helping a casualty. Do not quietly turn a strict instruction into a different goal.

Use small interruptible tasks with explicit preconditions. When several choices are permitted, rank only those options and keep the current one unless circumstances materially change. [Utility reasoning](https://www.gameaipro.com/GameAIPro2/GameAIPro2_Chapter03_Dual-Utility_Reasoning.pdf) helps choose between alternatives. A score must never override a restriction. Avoid starting with a general planner or requiring creators to author a full behaviour tree.

### 3. Separate observation, memory and communication

[Epic's perception system](https://dev.epicgames.com/documentation/en-us/unreal-engine/ai-perception-in-unreal-engine) supports distinct senses and ageing observations. Keep source, time, last estimated location and confidence. Let uncertainty grow with time and the kind of observation. A closed door may remain where remembered while a moving person becomes uncertain quickly. Never follow a hidden actor through a stored reference.

Use sight, hearing, available sensors and delivered reports. Account for weather, smoke, obstruction, equipment and injury. Hearing speech can reveal activity without revealing exact words or identity. Share information by actual voice, gesture, intercom or radio paths. A report retains its observation time even when relayed. The world solver can prevent collisions without leaking unseen facts into AI planning. Keep privileged mission logic and Creator inspection separate from character observations.

### 4. Navigate the changing world through ordinary actions

Use roads and regions for longer trips, then local paths, accessible entrances, rooms and crew stations. Evaluate clearance, injuries, load, vehicle dimensions, surface conditions and permitted areas. An infantry route is not automatically suitable for a vehicle. Aircraft require their own movement model. Compare [Recast and Detour corridor validation](https://recastnav.com/classdtPathCorridor.html) against current movement before selecting a navigation backend.

Invalidate affected routes after known changes. Recheck real clearance when acting. A remote bridge collapse should only inform a traveller once observed or reported. Preserve known alternatives and bound retries. Use short reservations for scarce places such as seats, doors and loading positions, borrowing the [Smart Objects reservation principle](https://dev.epicgames.com/documentation/en-us/unreal-engine/smart-objects-in-unreal-engine---overview). Release reservations on cancellation, incapacity, invalidation or reassignment. Avoid bypassing interaction checks by teleporting agents.

### 5. Coordinate groups, crews and civilians

Let leaders assign work to members, adapt formations and delegate crew tasks. Support succession with transfer of available reports and outstanding responsibilities. Human recipients may decline or ignore an AI leader's request. Use the same capability checks for care, carrying, resupply, buildings, equipment and all supported vehicles. Keep team orders and individual exceptions visible in the commander interface.

Provide editable conventional, irregular and civilian profiles. Civilians can retain homes, jobs, relationships, routines and possessions under §5.2. Start with skill, experience and morale. Consider initiative and caution as optional author settings. Limit automatic resupply to permitted supplies by default. Make wider scavenging an explicit rule.

Allow missions to enable a higher commander for objectives, transport, reserves, assistance and logistics. Run opposing groups without human participants. Use available reports and actual assets. Mission scripts govern objectives, reinforcement availability and the economy.

### 6. Make behaviour editable, inspectable and efficient

Offer editable helpers for patrol areas, building searches, transport, casualty assistance, defence, withdrawal and civilian routines. Define participants, named spatial data, allowed methods, completion and failure conditions. For a building search, record visited and inaccessible rooms separately. A locked room must not count as inspected. Let creators copy helper source or install a replacement AI provider through the public package API.

Extend the integrated simulation inspector with the current order, issuing authority, permitted knowledge, route, reservations, last decision and reasons for rejecting alternatives. [Epic's AI debugger](https://dev.epicgames.com/documentation/en-us/unreal-engine/ai-debugging-in-unreal-engine) demonstrates the value of seeing perception alongside behaviour. Limit detailed history to selected agents in authorised sessions.

Prefer event-triggered reassessment plus scheduled deadlines, following [Epic's event-driven behaviour guidance](https://dev.epicgames.com/documentation/unreal-engine/behavior-tree-in-unreal-engine-overview). Batch spatial queries and share static map data. Keep decisions on the simulation authority, using local workers where measured. Never reduce behavioural accuracy at a distance. Persist tasks, known information, pending reports, controller ownership and timers. Revalidate routes and reservations on restore.

## Accepted defaults

1. Default to directed orders, with strict mode available per task.
2. Let creators specify permitted interruptions and whether to resume. Default to resuming valid interrupted work.
3. Let memories become uncertain at different rates, with reports constrained by communication.
4. Support optional initiative and caution alongside skill, experience and morale.
5. Restrict routine resupply to authorised stocks. Make scavenging opt-in.
6. Allow leadership succession and an optional higher commander. Keep orders to human players advisory.
7. Put order explanations in Creator. Show players concise status reports appropriate to their role and communication access.

## Proof before adoption

Repeat the village transport with a detour allowed and forbidden, one missing passenger, an incapacitated driver, a leader change and a save during loading. Test a blocked doorway, a lost report, stale information, competing seat requests, cancellation and direct player takeover. Compare an official helper with an equivalent mod. Check observer knowledge when an unseen person moves. Repeat without graphics, with a distant camera and on a dedicated server.

Profile the §2 workloads with identical accepted inputs and completed work. Record task completion, time stuck, response latency, unnecessary replans, route queries, missed deadlines, CPU time and memory. Compare fixed polling against event-driven updates. A cheaper run that skips distant decisions fails the comparison.

Test a mission that replaces visual recognition before detection while keeping standard memory and navigation. Then change destination scoring and target selection independently. Confirm the default stage no longer prefilters the replacement, the inspector explains the selected policy, and identical checks apply to a mod provider. Verify a guest cannot install its own policy into a running server.
