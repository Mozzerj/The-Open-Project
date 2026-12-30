# Play menu and campaign compatibility · 30 December 2026

[Player controls](../PACKAGES.md#play) · [Create a variant](../CONTENT_STANDARD.md#reusable-game-modes) · [Earlier audit](../architecture/REVIEW_2026_12_30.md)

## What changed

The old launcher showed a flat list of mission IDs. Its catalogue also attached every
mounted package to every campaign. The [catalogue](../../src/content/catalog.hpp)
now builds a dependency list once per owning package, visiting dependencies first
and including a shared dependency once. The menu, campaign lock and navigation cache
use that list. Network admission still checks the full catalogue and mission script.

An existing public mission can supply the rules through preset inheritance. Each additional
mission selects a world and overrides only the parts that differ. The [browser](../../src/game/ui/mission_browser.hpp)
groups these authored combinations on refresh. The parent choices show differences
and the final choice resolves to a concrete mission ID. No scene loads for a hover.

| Mode | World selection | Mission ID | Required package versions |
| --- | --- | --- | --- |
| Mage Marines | Arena | `sandbox.deathmatch` | core 1, sandbox 1 |
| Mage Marines | Freight Yard | `sandbox.freight` | core 1, sandbox 1 |
| SAR | Meridia | `bothnia.flight` | core 1, bothnia 15 |
| SAR | Training Airfield | `bothnia.training` | core 1, bothnia 15 |
| Free Roam | Meridia or Skarv | `bothnia.explore` or `skarv.explore` | core 1 plus the selected map package |
| Sandbox | Proving Ground | Eight training missions and studies | core 1, sandbox 1 and any study package for the selected mission |

The combat and rescue placeholders are local. Freight Yard uses the same AI orders
and respawn rules as Arena with different cover. The flat Training Airfield keeps
the helicopter, crew and rescue logic and provides two calls, a pad and hospital.
The system list describes active settings and the selected character's medical
profile. A system can live inside a shared package. The package list includes all
declared requirements, even if a particular playthrough never touches every asset.

## Evidence

Linux checks used the public collection build with cached terrain. The release contained
283 runtime definitions from seven packages, 14 playable missions and two backgrounds.
The nine source packages including templates contain 297 definitions.

| Check | Observed result |
| --- | --- |
| [Browser](../../tests/acceptance/mission_browser.cpp) | All 14 release missions reached once. Six maps launch directly and Proving Ground has eight missions. A mod with a single map kept the map step. A second mission on a shared map added a third step. Disabled weather and diamond dependencies passed. |
| [Layout](../../tests/acceptance/menu_layout.cpp) | Six sizes from 800×600 to 3840×2160. A separate Linux harness used simulated Win32 input and text measurement to check click, Enter, back, preview, shortcut guards, reload and paging through 120 lines. This did not exercise native fonts or Vulkan. |
| [Deathmatch](../../tests/deathmatch.cpp) | Each map ran 15 AI routes and 16 participant slots. Respawns, giving up, scoring, assists, equipment isolation and reset passed with 78 solids in Freight Yard and 140 in Arena. |
| [Rotorcraft](../../tests/rotorcraft.cpp) | Cockpit checks on both maps. Ground checks for all six Meridia calls, both training calls and both hospital pads. A separate headless pilot harness completed 20,392 ticks each for Airfield Fall, East Apron and South Field, including treatment, boarding, hospital delivery and redispatch. South Field was moved first for that run. |
| [Campaigns](../../tests/acceptance/campaign.cpp) | Corruption recovery, generation selection, forks, M08.3 refusal, changed mission, map, host role, script and dependency reasons. An unrelated item moved catalogue indices. The resumed state and stable inventory keys matched. A required package edit with the same version failed and restoring the original package worked. |
| Staged saves | Saved an altered player position in Meridia and Skarv Free Roam. Built the documented Late shift mod into a renamed Mods folder and restored both positions exactly. |
| Authoring | All 13 Python tests and the Node Creator and World editor suites passed. Creator kept optional labels through export and reopen. |

Run the browser executable without arguments in the checkout and with `--staged` in
the staged game folder. In that folder the rotorcraft executable accepts `flight`
or `bothnia.training`. Append `response` for the ground checks.

## Costs and limits

GCC 14.2, C++20, -O2, Linux shared runner. In six alternating pairs using the same
14-mission release data, the previous revision (12cdba2) copied IDs in a median
0.00058 ms. Building the grouped choices and descriptions took about 0.074 ms
per refresh, measured in batches of 500. The probe preceded a small change to leaf
label formatting. Median headless catalogue load was 2.62 s before and 2.67 s after.
Runs overlapped in range and had concurrent build activity. These numbers cannot
establish a startup speed change. Neither timing measures frame rate. The menu
reuses the compiled choices until content changes.

M08.4 starts with fresh slots. No migration or deletion of earlier campaigns.
Manifest identity remains package-wide. A required package edit can still block a
restore even if only display metadata changed. Native Windows input and rendering,
a live LAN pair, minimum hardware performance and the other five full Meridia
flight routes remain unverified.
