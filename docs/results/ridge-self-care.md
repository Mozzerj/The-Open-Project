# Inventory self-care · 24 December 2026

The owner approved shared player injuries, an equipped inventory model,
direct hover and wheel selection, self-treatment and repeatable grid
injuries. A single left click starts self-care. World actions keep Space.
This follows master §§4–7, corrections C08–C11 and C13 and the
[simulation](../architecture/SIMULATION.md) and
[presentation](../architecture/PRESENTATION.md) contracts.

## Ownership and choices

- The existing [treatment system](ridge-care.md) owns wound eligibility,
  supplies, duration and findings. **player_health.hpp** shares the option
  builder between the roster and player. **simulation.hpp** checks each
  request against the current patient and equipment revision. The player
  uses items in their own worn kit. Completion revalidates the wound and
  supply before use. Opening a menu never pauses blood loss.
- **RoundSource** distinguishes the player's rounds from incoming ones.
  A swept incoming segment checks the player's first-person joints and
  worn coverage up to the first other person or scenery hit. The view
  rig has the reverse lateral indexing to the shared anatomy, so the
  conversion swaps limb pairs. The grid's F8 drill sends short segments
  at the current body without requiring AI or occupying player flight slots.
  A reset saves the outgoing player medical state for replay comparison.
- [Camera picking](https://docs.godotengine.org/en/4.4/tutorials/physics/ray-casting.html)
  informed the use of an orthographic cursor ray. Fixed rectangles drift
  when a body rotates. **self_view.hpp** uses the same neutral joint pose
  for the equipped mesh and the nearest anatomical section under the mouse.
  Gear deliberately does not intercept this inspection ray. The simulation
  receives the anatomical site and action. Rotation stays local.
- The model has its own depth pass. **presentation.hpp** rebuilds its
  mesh when the inventory revision or applied support changes. Camera
  rotation, wound cues and progress use shader parameters. A second
  texture keeps prompt updates from invalidating the inventory sheet.
  The player panel adds 320 units beside the original 1280. At 16:9
  the layout scales by 0.8 and 46 by 44 icons become 43 by 41 before
  scaling. Large previews change from 480 by 98 to 450 by 92. This
  yields roughly 75% of the previous linear size. The full row remains
  clickable, although the wider layout reduces its on-screen size too.

## Trial and limits

See [the hover frame](../ridge-self-care.jpg) and [Windows steps](../WINDOWS.md#self-care).
The inspection pose shows worn gear and a slung rifle. The warm injury
cue represents an uncovered external wound. Only one cue is drawn per
site. Existing limb wraps are approximate. There is no health bar.

The opposite arm must retain at least 25% simulated function for manual
treatment of an arm. Other sites require one working arm. Examination
remains possible while conscious. A severely impaired leg prevents
sprinting and jumping. These are game thresholds. There is no detailed
hand reach solver, player fall animation, hostile firing AI, medication,
resuscitation or respawn system in this pass. Blackout suppresses the
view and actions. F9 resets the trial, including after death.

## Evidence

- The first projectile integration treated legacy shots as incoming.
  An existing cover test failed when the shooter intercepted the shot.
  Explicit incoming provenance restored the original test without
  changing its assertions. A separate test covers lethal incoming fire.
- Linux `python3 tests/build.py --render` passed, including deterministic
  replay. The range test also passed AddressSanitizer and UndefinedBehaviorSanitizer
  with leak detection disabled. The final offscreen run passed after
  adding depth limits to the cue and a narrow-window picking check.
- The tests cover left and right, kit availability, stale requests,
  opposite-arm restrictions, rotation versus clicks, completion,
  interruption, loss of consciousness, reset and cover. The OpenGL
  test exports self-care frames at arguments 51–54. The presenter runs
  on EGL Mesa llvmpipe. Native Windows messages, Windows fonts and
  hardware graphics performance remain unverified.

GCC 14.2 -O2, shared Linux AMD EPYC 9V74, four runs per build in
prior/current/current/prior order twice. Every run verified replay.

| Median | 038e4c5 | Self-care |
| --- | ---: | ---: |
| 10,000 outdoor ticks with 400 shots | 707.1 ms | 746.3 ms |
| Peak RSS for 30,000 alternating look inputs | 30,090 KiB | 31,130 KiB |

The timing median rose 5.5% with overlapping ranges (705–726 and
620–838 ms). The replay workload used 1,040 KiB more peak memory.
These tests measure simulation and replay, excluding inventory rendering.
