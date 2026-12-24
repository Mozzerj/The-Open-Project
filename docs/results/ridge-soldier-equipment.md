# Soldier equipment and looting · 23 December 2026

The agreed range fixture exercises inventory access before the medical system.
It follows the master design v0.3 §§4–7, 11, 13 and 17, [runtime ownership](../architecture/RUNTIME.md)
and the [equipment component decisions](ridge-components.md).

## Research and scope

- [Bohemia’s casualty action API](https://community.bistudio.com/wikidata/external-data/arma-reforger/ArmaReforgerScriptAPIPublic/interfaceSCR__RemoveCasualtyUserAction.html)
  separates showing an action from being able to perform it. A proximity label
  alone could reveal a soldier behind cover. Ridge uses the existing pose and
  scenery trace for selection, with a small [bag and key hint](../range-interaction.jpg).
  The simulation independently validates commands. The hint cannot grant access.
- [ACE disarming](https://ace3.acemod.org/wiki/feature/disarming) illustrates
  why condition matters for access. The [permission table](../RIDGE.md#soldier-equipment)
  is the owner's policy for this range. The mission supplies condition and
  relationship through one subject category. Only the friendly patrol, hostile
  guard and dead casualty are placed. Surrender and unconsciousness are policy
  entries only. Weapon hits still drive the existing scripted responses.
- The [instance model](ridge-components.md) lets a live soldier and a casualty
  use the same host. Generating a loot list on death could duplicate rounds or
  discard prior changes. The [inventory view](../soldier-inventory.jpg) reads
  that host directly. Pack-only permission exposes the interior and prevents
  removal of the pack itself. The renderer and posed equipment boxes refresh
  after transfers even with scripts frozen. Replay starts with the layout's roster.
- Windows forwards posture keys during browsing, so opening the menu while
  prone should keep the original eye position. Movement remains suppressed.
  Native key release and display scaling await the [Windows test](../WINDOWS.md).

## Verification

Linux x86-64, GCC 14.2, Mesa 25 llvmpipe. The full suite passed with
`python3 tests/build.py --render`. A separate offscreen run produced the
two screenshots. The range and 150-panel tests passed under AddressSanitizer
and UndefinedBehaviorSanitizer with leak detection disabled.

The simulation tests cover occlusion, reach, mission overrides, protected
slots, stale moves, weapons swapped twice, exact magazine identity, contents
retained on pack exchange, cancellation on loss of focus, F7, F9 and replay.
The rendered test compares the hint with a frame without it, opens the vest,
moves a magazine, removes the helmet, checks the model changes, exchanges
rifles and verifies replay. The existing score card stops at 80 target hits
even if the player obtains more ammunition.

## Cost

Medians of four runs per build on a shared Linux host, GCC -O2, alternating
old/new/new/old twice. The baseline is 4ec6390. These are process measurements
and do not predict Windows frame rates.

| Workload | Baseline | Soldier equipment |
| --- | ---: | ---: |
| 150 warmed 1280×720 crate panel repaints with changing hover | 126.4 ms | 120.6 ms |
| 10,000 outdoor simulation ticks, 400 shots, replay verified separately | 651.9 ms | 625.1 ms |
| Grid replay peak RSS, 30,000 alternating look inputs, unchanged stock | 22,172 KiB | 27,362 KiB |

Timings overlap across runs. Panel checksums matched. Grid peak memory grew
by about 5.1 MiB (23%) with the extra actor and larger equipment state.
The comparison does not isolate their individual contributions or measure
repeated equipment changes. Profile longer sessions before expanding the roster.
