# Phase 6 · Characters, equipment and medical systems

26 December 2026 · Research record. All six recommendations and seven follow-up decisions were accepted. [Master Design v2 §6](../MASTER_DESIGN.md) includes the final scope and the owner’s clarification on item-specific pouch capacity. This describes fictional gameplay.

## A situation to design around

An exhausted character carrying a heavy pack injures an arm. They drop the pack to climb into a vehicle. A teammate starts helping, then has to stop. The server saves. An AI takes control of the character. On return the pack must still contain the same items, the injured arm must still limit actions and only completed steps should have consumed supplies.

## What to keep

- Preserve one character across controller changes, authoritative decisions and the same physical rules for players, AI and civilians. Keep conventional aiming, free look, adjustable stances, physical clearance, climbing, swimming, resting, falls and recovery. Automatically choose available hands.
- Keep capacity-based storage, accessible pouches, slower packs, compatible mixed ammunition, ordered magazines, separate chambers, belts, attachments, ready positions, physical obstruction and mission-controlled information. Protect only covered areas. Exclude degradation of armour, personal equipment damage, weapon wear, jams, overheating and cleaning.
- Keep location-based injury, simplified internal volumes, blood loss, pain, hearing effects and separate consciousness and physical ability. A conscious character may be unable to stand. Preserve agency under suppression. AI decisions may account for morale. Keep optional hunger and thirst and exclude sleep.
- Keep anchored world actions, wheel selection and Space, with hover and click on the inventory body for self-care. Preserve drag and carry, consent where applicable and emergency release. Assisted walking remains deferred. Two-person carries and stretchers are out of scope.

## Evidence and limits

At revision `078cfda3`, [anatomy](../../src/range/anatomy.hpp) and [physiology](../../src/range/physiology.hpp) already separate persistent injuries from current capabilities. [Rescue](../../src/range/rescue.hpp) refers to existing patients and equipment. [Care](../../src/range/care.hpp) defines five supply procedures. [Package loading](../../src/range/content.hpp) configures timings and supply bindings, while [action selection](../../src/range/player_health.hpp) checks wound candidates and inventory. Adding a new behaviour still depends on the supported actions. Preserve working paths and test the public extension boundary before considering a rewrite.

| Research | Application |
| --- | --- |
| [Bohemia's field manual](https://community.bistudio.com/wiki/Arma_3%3A_Field_Manual_-_Health) links load and exertion to breathing and steadiness. | Communicate effort through the character. Keep selected walking speed stable under load. |
| [Epic's Lyra inventory](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-inventory-and-equipment-in-unreal-engine) separates stored items from active equipment. | Preserve item identity through equip, drop and transfer. Our persistent character or container owns the item even when the controller leaves. |
| [Epic's ability lifecycle](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-gameplay-abilities-in-unreal-engine) covers prerequisites, costs, execution and cancellation. | Use the same small set of action rules for a reload, lift or treatment. Reuse existing actions before considering more infrastructure. |
| [ACE3 medical settings](https://ace3.acemod.org/wiki/feature/medical-system) expose different injury consequences. [Its scripting interface](https://ace3.acemod.org/wiki/functions/medical) exposes saved medical state. | Offer presets over one shared simulation, with explicit permissions and persistence for custom providers. |

## Recommended choices

1. **Physical capability.** Use the other hand automatically where feasible. Distinguish actions that become slower from impossible ones. Give a brief reason such as “Needs two free hands”. AI receives the same reason and can choose another action.
2. **Effort and fatigue.** Recover breath quickly after exertion. Recover longer fatigue gradually through lighter activity or rest. Strength, fitness, load distribution, terrain and exposure affect effort. Dropping a pack immediately reduces effort and noise while accumulated fatigue remains. Use physical cues with accessible equivalents. Keep fatigue, morale, suppression and medicine independently configurable.
3. **Equipment access.** Keep transfers within an open inventory simple. Charge time for physical access, drawing, changing gear and using supplies. Prefer accessible compatible items and allow explicit selection. Reserve the relevant hands and item, recheck access at each irreversible step, retain completed steps and release unused reservations on cancellation. A removed magazine stays where it was put.
4. **Medical depth.** Ship a standard preset focused on stabilisation and evacuation and a forgiving preset for short sessions. Allow optional medic or facility requirements for fuller recovery. Keep the existing simplified anatomy and small supply set initially. Defer additional organ and fictional medication types until they create distinct gameplay choices. Expose new combinations of supported effects through data. New behaviour uses a registered provider with the same validation, save and permission rules.
5. **Information.** Show observable signs immediately. Offer a brief examination on the relevant body region for less obvious findings. Give plain-language findings and capability limits. Reserve exact internal numbers for authorised diagnostics. Offer equivalent non-graphic cues when gore is reduced or disabled. AI and scripts acting for a character get only permitted observations.
6. **Unconsciousness and death.** Default to a dark view, no positional intelligence, no in-character speech or radio transmission, and a minimal indication of assistance. Preserve pause, accessibility and connection controls. Recovery follows character state. Mission rules decide death, respawn and spectating boundaries, with no automatic transfer of the old character's kit.

## Verification before adoption

Use [existing range tests](../../tests/range.cpp) as a starting point. Compare a human, AI and a controller handoff using identical equipment. Interrupt reloads and treatment before and after consumption. Race two helpers for one supply. Save during a carry, change controllers, restore and join late. Check ownership, wound state and permissions. Compare graphic and non-graphic cues, local and dedicated authority and a mod-defined equivalent. Confirm healthy idle characters incur no unnecessary wound processing. Measure frame time, tick cost and memory under the master workloads before claiming any improvement.
