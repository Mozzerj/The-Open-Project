# Range treatment and interaction · 24 December 2026

The owner approved one contextual action at a time, wheel selection and
direct interaction with a body part. This follows the [injury model](ridge-medical.md)
and its master design references. See the [live range frame](../ridge-care.jpg)
and [Windows playtest](../WINDOWS.md#treatment-selection).

## Evidence and scope

- [ACE3 medical settings](https://ace3.acemod.org/wiki/feature/medical-system)
  informed the distinction between checking a patient and spending kit.
  The existing posed body provides selection, so no second medical menu
  or body diagram is required.
- [Reforger's guide](https://reforger.armaplatform.com/news/boot-camp)
  and its [action cancellation API](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__JumpOutAction.html)
  were references for contextual prompts and interruptible actions.
  The fixed simulation owns timing and validation. Inventory access remains
  separate from permission to use supplies in place.
- [Microsoft's wheel message documentation](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel)
  describes fractional deltas. The selector accumulates them until a full
  step and wraps in either direction. Changing body or limb clears any
  partial step. On the same limb it retains an available action by identity
  even if its position in the list changes.

## Range behaviour

A 2.15 m trace selects a site on a living injured soldier. Upper arm,
forearm and hand share one side-specific choice, as do thigh, shin and foot.
Helmet maps to head, vest and pack to torso. A weapon can obscure the body.
A permitted Equipment entry follows medical actions. A dead soldier offers
only the existing equipment interaction.

Examine a site, check response at the head, pulse at the head or arm, or
breathing at the torso. Findings are short observations. Available dressings,
pressure dressings, tourniquets, splints and chest seals depend on current
injuries and supply. Duration includes access to the worn garment and pouch.
The patient supplies items first, then the helper. Ground and crate stock
must be taken into worn storage. Timings and effects are fictional game
parameters. Wounds and lost blood persist. Internal bleeding can continue.

Space starts once. The wheel locks until completion or interruption. Right-click,
looking away, losing reach, sprinting, jumping, firing, changing equipment
or losing permission can cancel the action. Consumption occurs at completion.
F6 freezes automatic progression while still allowing manual actions.

The limb wraps are approximate markers attached to joints. They do not
track precise wound coordinates. Torso and head treatments have no
dedicated mesh. Applied supplies cannot yet be removed. There is no player
injury path, medication, resuscitation or treatment hand animation.

## Checks and costs

The Linux suite passed, including offscreen Mesa OpenGL. The extended
graphics test shoots a guard on the grid, approaches the left arm, cycles
from dressing to pressure dressing, starts, checks the wheel lock, captures
progress, finishes and verifies replay. The range test covers split wheel
deltas, wraparound, site changes, interrupted work, permission, stale input,
stock priority, consumption and reset. It also passed AddressSanitizer and
UndefinedBehaviorSanitizer with leak detection disabled. Native Windows
messages, fonts and hardware rendering still need a playtest.

Same host and GCC -O2 as the previous test, four runs each alternating
968f6a8 / current / current / 968f6a8 twice. All runs verified replay.

| Median | 968f6a8 | Direct care |
| --- | ---: | ---: |
| 10,000 outdoor ticks with 400 shots | 791.8 ms | 768.5 ms |
| Peak RSS for 30,000 alternating look inputs | 27,510 KiB | 30,058 KiB |

Timing ranges overlapped (608–881 and 687–893 ms). The replay test used
2,548 KiB more peak memory with the added command and per-run care state.
Neither benchmark measures Windows FPS or many simultaneous patients.
