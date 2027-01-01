# Windows game build

Double-click **Build.bat** or run `.\Build.bat` from the repository root on
Windows x64. The first build can download several GB. Approve Windows
installer prompts. If an installer requires a restart, restart Windows and
run the same file again. Check `build/Build.log` and the installer output if
a step fails.

- The setup script checks the x64 C++ compiler and Windows SDK using the
  same discovery code as the build. It can install standalone Microsoft
  Build Tools 2022 or add its C++ workload to an incomplete installation.
  The Visual Studio editor is optional.
- It looks for Python 3.10+ x64 with pip, a Vulkan SDK with glslang and,
  when networking needs building, Git. Missing tools use WinGet and its
  package and source agreement flags. If WinGet is absent, setup attempts
  Microsoft's WinGet repair module from PowerShell Gallery. These installers
  may change the system. GPU drivers remain the user's responsibility.
- Setup reuses standalone vcpkg from VCPKG_ROOT or PATH if available. Otherwise
  it checks out [this Microsoft revision](https://github.com/microsoft/vcpkg/commit/84bab45d415d22042bd0b9081aea57f362da3f35)
  in build and verifies the revision before bootstrapping. GameNetworkingSockets
  and SDL3 install into `build/lan`. Setup skips installation if it finds the
  required headers, import libraries and runtime DLLs there.
- Jolt, QuickJS-NG and Recast/Detour come from the repository. Terrain baking
  can fetch NumPy, SciPy and Pillow into `build/`. Players need none of these
  build tools.

Open `.\build\Game\TheOpenProject.exe` on a Vulkan 1.3 machine. Keep the
whole folder together. The same build includes [LAN and dedicated hosting](PACKAGES.md#trusted-lan-test).
Run `.\Server.exe bothnia.explore` from the game folder for a dedicated host.
Close both executables before rebuilding. The build replaces
`build/Game/assets/Packages` and preserves user content in `build/Game/Mods`
and `build/Game/Missions`. Distribute `build/TheOpenProject.zip` from the
clean staging folder. The archive includes `README.md` and
`CONTENT_STANDARD.md`, the public package builder and the offline terrain scripts.

In **Settings**, choose **Game FPS** and **VSync** before launching a
mission. The defaults are 120 and Auto. Unlimited removes the software
cap. Auto prefers Mailbox and On uses FIFO. Off requests Immediate and
can cause tearing. The menu indicates when the device must use FIFO.
Display refresh and the driver can still limit the result. The live menu
has separate background scale and FPS controls. New profiles use 100%
and 60 FPS. Existing profiles retain their scale and rate.

The source tree keeps shared definitions in `assets/`, maps in `assets/maps`,
character previews in `assets/studies` and mission examples in
`assets/templates`. In a split source, edit `source.json` and the individual
`definition.json` files. The checked-in `package.json` is generated. See
[content organisation](CONTENT_STANDARD.md) and [building a package](PACKAGES.md#building-a-package)
for the public compiler, cache choices and installation paths.

**What the build checks.** Packaging runs `Server.exe --prepare-navigation`
against the staged files. That command opens the player catalogue with models
and menu missions, releases it, then prepares navigation with the dedicated
catalogue. This runs without a GPU. Rendering and player startup still need a
native check. Normal dedicated sessions retain their headless loading path.

For a native smoke check, extract the ZIP into a fresh writable folder and
open `TheOpenProject.exe`. Check the menu fills the monitor and Winter Convoy
starts moving with background motion enabled. Record any loading error.
Toggle Alt+Enter twice and check mouse selection. In Play, select Mage Marines
and check Arena and Freight Yard. Use Esc and select SAR. Compare the ground
and weather details for Meridia and Training Airfield. Confirm only core and
bothnia are required for the stock SAR pair. Check that Sandbox always opens
its map choice first and then the list of missions. Check a long list with
Page Down and Page Up. Choose Play → Free Roam → Meridia, press Esc while
loading, then launch again. Confirm Esc
in play returns to the menu with the cursor free. Re-enter and close with
Alt+F4. Check the same process and window survive until exit.

## Developer diagnostics

Run these from PowerShell at the repository root with the x64 C++ tools,
Windows SDK and Python 3.10+ installed. `Build.bat` can set up prerequisites.
For Vulkan use the [x64 SDK](https://vulkan.lunarg.com/sdk/home#windows)
with glslang and a driver supporting Vulkan 1.3 and dynamic rendering.
The launcher checks `VULKAN_SDK` and the usual `C:\VulkanSDK` folders.

| Command | What runs |
| --- | --- |
| `.\tests\Windows-Test.bat` | Interactive Vulkan preview of Meridia / Free Roam |
| `.\tests\Windows-Test.bat opengl` | Interactive OpenGL 3.3 comparison on the same mission |
| `.\tests\Windows-Test.bat benchmark` | [Vulkan ground, optics and driving benchmark](#automatic-benchmark) |
| `.\tests\Windows-Test.bat rescue` | [Vulkan rescue flight benchmark](#rescue-flight-benchmark) |

Check for **Ridge 01 - launcher 38** and the selected renderer in
`Windows-Test.log`. The launcher builds a separate `build/Ridge.exe` and
stages the same official assets as the game in a temporary directory.
It starts the chosen mission directly, bypassing the player menu, network
and SDL3 joystick paths. A first terrain bake may fetch Python dependencies.
Use **F2** for the free camera in preview and **F3** for telemetry.
Both automated workloads require Vulkan.

## Display and telemetry

The Windows client defaults to borderless on the primary monitor. Vulkan renders
1920×1080, scales to fit and adds black bars where needed. **Alt+Enter**
switches to a resizable window. The reference OpenGL path renders at the
client area's native size. Check the inventory pointer at all four corners
after switching and after Alt+Tab.

**F3** toggles the overlay. The first sample takes a second. The packaged game samples on demand without opening diagnostic files. Windows-Test.bat records even with F3 hidden and replaces Performance.csv in the project directory. Keep it with
Windows-Test.log. Nothing is transmitted. Frame intervals include presentation
and any software limiter. Vulkan prefers Mailbox with a 120 Hz ceiling.
FIFO fallback uses the display queue for pacing. See the
[measurement notes](results/mobility-pacing.md) before comparing logs.

### Finding a performance incident

Run `.\tests\Windows-Test.bat` for manual diagnostics. Exit normally.
In the resulting ZIP open **Windows-Test.log** and search for **Incident**.
Read the flags and compare the peak with its immediate neighbours. The
peak frame number connects the log to **Frames.csv**. Up to 32 groups
survive per run. Smooth runs can have header-only CSVs.

In this mode **Frames.csv** retains one row per selected peak, **Performance.csv**
retains the corresponding completed one-second windows and **Traction.csv**
retains the most heavily loaded wheel at each applicable peak. Diagnostics
join delayed GPU times to the originating frame. The legacy
`previous_interval_ms` column still describes the previous interval.
Use `interval_ms` in the log for the interval starting at the peak.
The two automated benchmarks retain all the existing CSV measurements
needed for comparison. See [thresholds and interpretation](results/incidents.md).

## M02 retention check

Preview and the driving benchmark run the retention regression before packaging their results. The rescue benchmark skips it. Look for `PASS M02 repeated sessions, delayed readers, saturation and terrain retention` in Windows-Test.log. A standalone run from an x64 Visual Studio developer shell uses `python tests/build.py --m02`. For a separate desktop diagnostic overhead comparison use `python tests/build.py --m01` in the same shell. It prints paired headless results and uses disposable files.

See [M02](results/m02.md) for the additional Performance.csv memory columns and the scope of each measurement. LAN builds must match on both ends.

## Session isolation

Every diagnostic command runs the initial `tests/range.cpp` check.
The preview and driving commands also run `tests/build.py --regressions-only`
after the scene closes. Look for the M03 session isolation, M04 command
identity and M05 disclosure checks in `Windows-Test.log`. Rescue goes
straight to result validation after the flight.

For focused checks, run `python tests/build.py --m03`, `--m04` or `--m05`
separately in an x64 developer shell. The M03 command also compares
publication strategies. Timing differences alone do not fail a run.
[LAN checks](PACKAGES.md#trusted-lan-test) are separate. Use matching
protocol 15 builds on the host and clients.

## Rescue flight benchmark

Run `.\tests\Windows-Test.bat rescue` from the repository root in PowerShell.
Use the same Vulkan prerequisites as the automatic benchmark. Leave the
window in front and let the test pilot fly. Esc cancels. The launcher
skips the unrelated regression suite for this targeted run. Send the
new `Windows-Test-*.zip` from the repository root. If the flight fails,
keep the log and partial CSV files.

The rescue-v2 workload uses the shipped Meridia mission at 1920 × 1080,
two 10 ms simulation ticks per frame. The five fixed sampling windows are
startup (696 frames), outbound (3,300), collection (1,400), return flight
(3,100) and hospital (1,700). This gives 10,196 frames and 20,392 ticks.
Event timing can vary within these windows.
The pilot uses the real controls. The camera looks outside during pickup
and transfer. Completion requires care, both people back aboard, exactly
one handover and the next call. Compare only matching workloads. These
are diagnostic frame times with fixed work per frame and telemetry enabled.

## Automatic benchmark

From PowerShell in the repo root, run `.\tests\Windows-Test.bat benchmark`.
Use Vulkan. Leave the window in front
until the launcher finishes. Allow several minutes including builds.
Esc cancels the run.

The driving-v2 workload uses Meridia / Free Roam. The first 3,000 frames cover two 360-frame ground turns, two 960-frame crossings and 360 live frames.

The launcher then runs a 120-frame picture-in-picture sweep and two fresh driving trials. Each trial uses 176 boarding frames and 600 driving frames with two simulation ticks per frame. The first uses stock settings. The second enables low range, differential lock and reduced tyre pressure on the same straight stretch with fresh soil. Each vehicle must advance at least 35 m from its boarding endpoint. The camera follows behind. No manual inputs are needed.

The full run has 4,672 frames and 4,064 simulation ticks. Compare totals only against another driving-v2 run with matching assets. The v2 routes include the same live contacts, body lists, mission clock and participant streaks used by the game. The scripted cameras and fixed tick counts remain. Keep v1 as a historical series. Benchmark modes control their own presentation and bypass the gameplay cap.

Keep the window focused. Send one timestamped ZIP from the project root. Each benchmark includes Windows-Test.log, Performance.csv, Frames.csv, Traction.csv and Benchmark.csv. Regular diagnostics omit Benchmark.csv. Originals remain until the next run. If the benchmark is cancelled, misses an endpoint or fails validation, retain the raw files before trying again.

Compare two runs of the **same** workload with `python tests/benchmark_results.py baseline.zip candidate.zip`. Keep hardware, driver, display, content and settings fixed. Alternate run order for at least five pairs before drawing conclusions. See [measurement scope](results/m01.md).

[Earlier Meridia measurements and limitations](results/meridia-windows.md). If packaging fails, send Windows-Test.log.

- **Windows-Test.log** records the commit, device, tests and phase summaries.
  Look for **Benchmark complete**. Check the nominal display rate,
  supported modes and optional Display rows. Actual display intervals
  are unavailable on drivers without timing support.
- **Benchmark.csv** gives frame ranges, mean, P95, P99, worst time, frames
  over 33.33 ms and final vehicle z per phase. Timings cover simulation
  through submission or present. Use mode and wall_ms for whole-phase
  comparisons, excluding scene loading. low_1pct uses the slowest 1%
  of frame workloads. over_16ms counts frames beyond 1/60 second.
- **Performance.csv** provides the usual per-second summary. During the
  benchmark the interval is the measured frame workload.
- **Frames.csv** records CPU scopes in ms, tick count, pending simulation
  time, mapped upload bytes, section and collision patch counts, Vulkan
  buffer/image allocations and GPU pass timings. Scopes overlap. Match
  GPU samples to gpuFrame, usually two submissions earlier. A negative
  GPU time means unavailable. Interactive diagnostics report the preceding frame
  interval including the limiter. In a benchmark, frame_ms measures current
  work and previous_interval_ms measures start-to-start spacing, including
  phase changes. The first interval is unavailable. gpu_setup_ms, near_ms,
  far_ms, world_ms, local_ms and finish_ms partition the GPU total. The
  scene_geometry_gpu_ms and vegetation_rocks_gpu_ms scopes and their lens
  equivalents sit inside the world interval. Adding them again double counts
  work. The offline comparison lists 60, 100 and 120 FPS work budget misses,
  their longest runs and the number of missing GPU samples by phase.
  Compare wait, acquire_ms, submit_ms and queue_present_ms separately.
  present_queued indicates a successful request, not a confirmed display.
- **Traction.csv** samples the last simulated step every fifth frame when
  the vehicle is active. Each wheel records load, grip, slip, rut depth
  in mm, packing and churn. Material IDs 5, 6 and 7 mean wet, mud and deep.
  Rolling and belly are vehicle resistance coefficients repeated per wheel.
  Contact x/z, patch length, pressure, sliding speed and suspension length
  help explain individual wheel behaviour. Filter for contact before using
  contact coordinates.

For a manual bogging incident, run `.\tests\Windows-Test.bat`, drive and exit after the incident. Send the new ZIP and note roughly when it happened.

---

# Archived fixture notes

These walkthroughs preserve earlier test areas and commands for reference. Use the [current launcher commands](#developer-diagnostics) above. Historical route names and controls may no longer work.

## Finland winter drive

Run `.\tests\Windows-Test.bat island` in PowerShell at the project root.
For the reference renderer run `.\tests\Windows-Test.bat island opengl`.

1. Approach the left side from behind. Stand about 1.3 metres back from
   the gap between wheels two and three. Look at the upper door. Tap
   **Space** for **Open door**, **Lower step**, then **Climb in**, waiting
   for each movement. Step back if the door stops against you. **X**
   cancels the climb. Both sides work.
2. Inside, use **WASD** and the mouse. The low roof keeps you crouched.
   Face the front and follow the left aisle past the turret. Look down
   at the front left seat and tap **Space** on **Drive**. The engine and
   lamps start. Front right is the commander. Aim at the centre seat
   under the turret for the gunner. The other seven seats are for passengers.
3. Scroll at an open side entry to raise the step, then close the upper
   door. The two front hatches provide alternate access from beside the
   forward wheels or inside near the front seats. A climb needs a stationary
   vehicle, a clear landing, usable legs and a free hand.
4. **W/S** drive and reverse, **A/D** steer, **Shift** brakes, **C** switches
   the driver's chase view. Transmission is automatic. **G**, **L**, **H**
   toggle low range, differential lock and reduced tyre pressure while
   stopped. **F9** resets vehicle and soil. The mission clock continues.
5. From the driver or commander seat scroll to operate your visor. Hold
   **RMB** for the observation port. The gunner turns the turret with the
   mouse. Passengers can look around or hold **RMB** for their side view.
   Stop, return to first person and tap **Space** on **Leave seat**. Walk
   back to the doorway, look out and select **Climb out**. Check the
   opposite door as well. The grid truck retains direct interaction.
6. For a comparison record 15 seconds outside, 15 in the driver's seat,
   then the first bend in chase view. Check the snow, cabin, steering and
   tyre marks. The sun crosses the horizon after about 11 simulation
   minutes. Press **Esc** and wait for replay verification before sharing
   both logs. Include the monitor resolution, refresh rate and GPU.

### Checking the trees

At the start, walk to a low spruce by the track. Look up through the
branches and walk around its trunk. Look for gaps between needles, snow
on the upper surfaces, and gaps in the shadow on the ground. Branches
should stay fixed as you turn. Look through the optic towards the bend,
then drive past the same trees. Check for flicker, abrupt changes in
density or missing shadows. If you see an issue, include the camera
view and approximate distance. Save the log after pressing Esc.

See [scene details](results/finland.md) and [foliage checks](results/foliage.md).

## Lighting and motion

1. Run `.\tests\Windows-Test.bat`. Before the window opens, the launcher records
   the GPU, surface probes, a turn across the grey stripe, a moving-camera
   shadow test, a parked truck view, a container approach and a road test
   in Windows-Test.log. A REVIEW result still lets the
   range open. The console repeats the readings after you exit.
   Compare the Lighting container, Lighting shadow and Survey turn rows
   with the [Linux reference](results/ridge-lighting.md#launcher-25).
2. On foot, turn slowly and sidestep across a grey intersection. Compare it
   with the yellow paint. Watch for sliding bands on bare concrete and mud.
   Check the truck and rifle sight for lost detail. Walk up to the blue
   container near the truck. Watch the paint under the vent. It should
   keep its colour as you approach.
3. Close the range. Save a copy of Windows-Test.log before the next run.
   Run `.\tests\Windows-Test.bat island` to check the sunset in Koivu.
   Look for ground movement while turning and inspect the BTR lights.
4. If anything moves with the camera or looks black in daylight, send the
   log and a short clip showing a stationary turn followed by a sidestep.
   Include whether you used the cab, external camera or on-foot view.

## Driving the 4×4

From PowerShell in the repository root run `git pull --ff-only` and
`.\tests\Windows-Test.bat`. Stay on the default grid. Launcher 34 builds the
bundled Jolt source once with MSVC. Allow several minutes the first time.
Delete build/jolt-5.3.0 after changing compiler or platform.

1. Stand still and rotate slowly across the grey grid, the yellow line and the bank west
   of spawn. The line should stay attached to the floor. Check for a stripe
   climbing the bank, sliding grid lines, or unusually dark shadows.
2. Turn around. Walk around the truck to its left side as seen from
   behind it. Look down at the front door panel. Scroll to **Drive** and
   tap **Space**. The opposite side offers **Ride**. A passenger has no
   driving authority. Stop and use **Space** to get out.
3. The engine starts when you take the driver seat. Press **W** to move
   forward. Keep **S** held to brake, stop and reverse. From reverse,
   **W** stops the truck before driving forward again. **Shift** holds
   the handbrake. Exiting secures the truck.
4. Cross the bumps slowly. Beyond them the course is three lanes wide.
   Facing along the posts from spawn, the extra lanes are to your left.
   The lane straight ahead runs through wet dirt, mud, ice and asphalt.
   The next lane has grass, sand, deep mud, snow and dirt. The far lane
   has gravel, dirt, rock, wet dirt and concrete. Try a slow pass, stop,
   get out, walk across a rut and drive through it again. Compare tyre
   pressure settings from a fresh **F9** reset. The deep pit can trap a
   truck permanently. Reset clears the soil and restores the vehicle.
5. Reset with **F9**. Move the supply case close behind the tailgate and
   release it. From beside the case look at the tailgate and press **Space**
   on **Secure case**. Drive, stop, get out and use **Unload case** at the
   back. Leave room for the case. Check that the same inventory survives.
6. Try a collision on the range, then use **Esc** to check replay.
   Send Windows-Test.log if a check fails. For a visual problem, include
   the view direction, resolution and a short capture if possible.

| Control | Function |
| --- | --- |
| Shift | Hold the handbrake |
| W / S | Forward / reverse, braking first when changing direction |
| A / D | Steer left / right |
| G / L / H | Toggle low range, differential traction setting and reduced tyre pressure while stopped |
| C | Toggle chase view when the mission permits it |
| Mouse / Space | Look around / use the selected action |

Dashboard lamps from the driver's left indicate ignition, parking brake,
low range, traction setting, reduced pressure, neutral and reverse.
The engine is silent in this build.

## Casualty transport

In PowerShell from the repository root, run `git pull --ff-only` and
`.\tests\Windows-Test.bat`. Use the default grid. Check for launcher 36 in
Windows-Test.log.

1. **Start with the body to the right of spawn.** Move about a metre right,
   look down at the chest or shoulder, scroll past Equipment to **Drag
   casualty** and tap **Space**. Wait 1.4 seconds for the grip. Back up with
   **S**. Check that the boots follow the ground, that you can turn and
   that your rifle stays slung.
2. Tap **Space** on **Set down**. Try the same with **Shoulder carry**.
   The lift takes 4.6 seconds. Try a narrow doorway and turn beside a wall.
   Either body should be able to block the turn. Press **X** to release
   immediately. Check the body settles, then check its equipment again.
3. **Live drill.** Use **F9** to reset, then **F5** to move the guard to
   the patch four metres left and three metres forward of spawn. Walk
   round the supply case. The guard collapses and can wake after about
   ten seconds. Start a drag before then. Watch for the change in posture
   after you set the guard down. Use **F9** then **F5** to repeat.
   The guard remains hostile. Once awake, a new pickup needs consent.
4. In a separate run use **F8** during a lift to test the existing
   injury drill. The grip should release if an arm loses function.
   **F9** clears the entire exercise.
5. Check the ground beside the cases to the right beyond the stairs.
   Shadows should darken the grey grid without changing the material.
   Look from both directions. If it still goes dark, please send the
   log, a screenshot and the direction you were looking.
6. Exit with **Esc** to run replay verification. The automated tests also
   drive a guard carrying the local player and a patrol soldier dragging
   the guard. Autonomous rescue decisions are outside this exercise.

## Doors and cargo

In PowerShell, from the repository root, run `git pull --ff-only` and
`.\tests\Windows-Test.bat`. Check for launcher 36 in Windows-Test.log. Stay on
the default grid. Turn right, walk past the stairs and look left towards
three doorways and a row of cases. Use **F9** to restore the starting layout.

1. Aim at the left door from within about a metre. Tap **Space**. Walk
   through, turn round and close it. Stand in its path and try again.
   It should stop against you. Step clear before trying again.
2. Hold **Space** for at least 0.18 seconds. Move the mouse forward or
   back, or scroll for small changes. Stop moving before letting go to
   leave a gap. Let go while moving to check momentum. Walk against
   the partly open middle door. The right door should stay locked.
3. Aim at a small case. Tap **Space** to carry or hold **Space** on
   Grab and release to let go. With a case in hand, hold **RMB** and move
   sideways with the mouse to turn it. Check that firing, reload and
   climbing are unavailable. Look down and scroll to **Place**, **Drop**
   or **Throw**, then tap **Space**. Try placing one case on another.
4. Use the separate medium case for two-handed carrying. The larger case
   should obscure the lower view. Remove anything stacked on a lid before
   lifting its base. Select **Push / pull** on the heavy case and hold
   **Space** while moving with **WASD**. Try blocking a doorway.
5. At spawn, aim at the supply case lid to open equipment. Use a short
   end to select handling. Check the same contents after moving it.
   Use **F8** to check the change in available actions after injury.
6. Press **Esc** to exit. Send Windows-Test.log if compilation, play or
   replay fails. For clipping or handling issues, include the case or door,
   side of approach and control sequence. A short clip helps.

## Advanced movement

Start the default grid with `.\tests\Windows-Test.bat`. Use **F9** between
tests. The starting view looks along the firing lanes.

1. Hold **Ctrl**, scroll down and up in steps and release it. Check the
   chosen height persists. Toggle **X** on and off
   to return to standing. Tap **Z** to crawl under a low bench. Tap
   it again beneath the bench and check that standing waits for clearance.
2. Walk straight and hold **Left Alt** while looking sideways. Your
   shoulders, rifle and travel should stay on course. Release to centre.
   Check that Alt+Tab and returning to the game leave no key stuck.
3. Tap **V** in the open to jump. Face the low walls ahead and left,
   stop about half a metre from the face and hold **V**. Release after
   movement starts. Check for hand placement and feet passing through
   the wall. Holding V in the open should not produce a jump on release.
4. Beyond the walls, try the narrow rail and the window. Face the opening
   squarely. Try the wide block on the right, turn around near the edge
   and hold **V** to descend. Try the tallest blocks and a blocked corner.
   A rejected attempt should leave you on the original side.
5. Press **F8** once. Compare the waist-high rail with a high two-hand
   climb. Reset and repeat with both arms. Check that firing, reloading
   and treatment cannot run during a crossing.
6. Walk left from spawn about 26 grid squares to the bank, then forward
   up the gentle incline. Descend the steep far face. Check for sliding,
   going low and recovering. Compare a normal jump with walking off the
   high stair landing. Look in inventory for any injury.
7. Exit with **Esc** and check the replay verdict in Windows-Test.log.
   Report the obstacle, approach direction, stance, pack and injury state
   for any snag, camera jump or missed input.

## Inventory layout

Press **I** beside the supply case. Compare the [layout](ridge-inventory.jpg)
at 1280 × 720 and your usual resolution. Check the names, capacities,
Open labels and footer for clipping. Scroll the case one step and drag
the last visible item to a free store. Resize the window narrower and
wider, then check the same row and the forearm in the drill below.

## Physical consequences

1. Start the default grid with `.\tests\Windows-Test.bat`. Leave **F6** off.
   Press **F9**, then **F8** once and **1**. Aim downrange and fire.
   Check that the left hand releases the rifle and that the dot moves
   with the rifle. **R** while standing in the open should fail.
2. Hold **Z**, aim roughly level and wait until still. Press **R**.
   Check the slower reload. Repeat after firing, then move halfway
   through the reload. Check the removed magazine stays in inventory.
3. Reset with **F9**, press **F8** twice, then try **W**, **Shift**
   and **V**. Check you drop, can look around and can crawl. Stop.
   Press **I**, hover over your right shin, scroll to **Splint** and
   left-click once. After completion check you can stand and walk
   with a limp, but cannot jump or sprint.
4. Repeat the [soldier checks](#injury-and-recovery). Watch the moving
   patrol after the fall settles. Report sliding, failed support, or a
   mismatch between the selected action and the result. Exit with **Esc**
   outside inventory and check the replay verdict in Windows-Test.log.

## Self-care

1. Start the default grid with `.\tests\Windows-Test.bat`. From a fresh
   **F9** reset, press **F8** once, then **I**. Look for a muted mark
   on the model’s left forearm, on your right as you face it.
2. Hover over the forearm. Compare the [prompt](ridge-self-care.jpg)
   with the in-world one. Scroll both ways and check the middle option
   matches the preview. Scrolling over a long case list should move the
   list alone. Drag the model around to see the pack and rifle. No
   treatment should start from a drag.
3. Select **Pressure dressing**, left-click once and move the mouse away.
   Check the progress line continues. Right-click before it finishes.
   Open the medical pouch in your uniform and confirm the dressing remains.
4. Repeat to completion. Check for the wrap and one fewer supply in the
   pouch. Reopening inventory should preserve the result. Remove or swap
   clothing, equipment or the backpack and check the model updates.
5. Reset. Press **F8** twice for the arm and shin. Check that jumping is
   impaired. A third impact in quick succession can knock you unconscious.
   The screen goes dark and treatment is unavailable. Use **F9** to reset.
   Leave **F6** off during this test so the medical clock keeps running.
6. Exit with **Esc** outside inventory. Check the replay verdict in
   Windows-Test.log. If a click lands on the wrong limb, record the
   window dimensions and rotation angle along with a screenshot.

## Interaction and ammunition boxes

1. Run `.\tests\Windows-Test.bat` from PowerShell. Face empty space and press
   **Space**. Nothing should open. **V** should jump. **I** opens your kit.
2. Close with **Esc**. Look down and left at the case. Pan slightly
   and check the icon stays on its lid. Use **Space** when the bag appears. Check that the upper right is clear and that
   clicking there leaves the menu open. Click **ALL** once to show ammo.
3. Hold **Shift** and drag the ball magazine onto the 20/60 tracer box.
   Expect 19/20 in the magazine and 21/60 in the mixed box. Drag the box
   back onto that magazine. Both original counts and colours should return.
4. Drag the full box onto the tracer box. Right-click during the transfer.
   Check both progress lines stop and counts still sum to 80.
5. Move a box to the backpack header. Close, face the ground and open
   **I**. Drop the box and close. Check that the bag icon follows it
   as you move and open it with **Space**. Verify its
   remaining load. Check **R** never selects a box. Reset with **F9**.

## Soldier equipment on the grid

1. In PowerShell, run `.\tests\Windows-Test.bat`. Move about a metre right
   and look down at the casualty’s chest. Check the [prompt](range-interaction.jpg)
   disappears when you turn away and returns when you look back.
2. Press **Space**, open the field vest beside the model and move its magazine
   to your backpack. Reserve ammunition should rise from 60 to 80.
   Go back, drag the rifle to your primary slot and check that your
   original rifle appears on the casualty. Remove the helmet and close
   the menu. The model should match.
3. Hold crouch or prone while opening the menu. Check you stay low
   and release the key while browsing to check you can stand again.
4. Freeze the patrol with **F6** and approach it. Check only the
   contents of its pack are available. The guard should offer no gear.
   **F7** twice should preserve changes. **F9** should restore all kit.
5. Exit with **Esc** and check the replay result in Windows-Test.log.

## Grid and equipment swaps

1. Start with `.\tests\Windows-Test.bat`. Expect a flat grid, low cover and
   crawl spaces to the left, stairs on the right and targets ahead.
2. Look down and left at the supply case and press **I**. Drag the
   field vest to the patrol vest column. Expect a 5 L empty vest,
   zero rounds in reserve and a patrol vest with three items in the case.
   Swap back and check the mixed magazine sequence and 60 reserve rounds.
3. Swap the uniform and backpack the same way. Load something into the
   new backpack. Drag its header onto **Ground**, close the inventory
   and look at the backpack. Reopen **I** and equip it again. Its
   contents and carried mass should return.
4. Check the square panel corners and native text at your window size.
   Exit the game with **Esc** and check replay in Windows-Test.log.

## Crate storage

1. Reset with **F9**, look down and left at the supply case and press
   **I**. Click **Open** on the field backpack. Move the canteen into
   it and check that the worn pack has 1.2 L more space.
2. Click **Crate**, open the same backpack and move the canteen back.
   Confirm that the patrol backpack stayed equipped.
3. Drag the field vest onto your vest column. Open the stored patrol
   vest. Expect three magazines and zero reserve rounds. Move the mixed
   magazine into your empty field vest. Expect 20 reserve rounds.
   Put it back and check the order of the coloured marks.
4. Return to **Crate** and drag the dressing onto **Open** for the field
   uniform. Check that it appears inside. Close the inventory, look away
   and reopen. The case should be unavailable.
5. Check that the text is legible against the grid and the case.
   Exit with **Esc** and check replay in Windows-Test.log.

## Ground storage

1. Reset with **F9**, look down just ahead of your feet and press **I**.
   Drag the patrol backpack header to **Ground**. Click **Open** beside
   the backpack. The source column should show the canteen, brake and grip.
   The backpack slot should still be empty.
2. Move the canteen into the vest. Check that it occupies 1.2 L.
   Return the canteen and click **Ground**. The backpack should list
   three items. Drag the backpack back to its header.
3. Drop the vest and open it. Check for zero reserve rounds. Move the
   mixed magazine to the backpack and expect 20 reserve rounds. Put it
   back and check its coloured sequence. Return to **Ground**.
4. Close the menu, turn away and reopen it. The vest should be absent.
   Look at it again to retrieve it. Repeat with the uniform and dressing.
   Exit and check replay in Windows-Test.log.

## Open range check

1. Press **1**, aim with **right mouse** and click **left mouse**.
   Compare hits on opposite shoulders and a leg with **F6** unfrozen.
   Look for different turns, arm movement and knee bends.
2. Fire quickly at two spots on the floor. Both clouds should remain visible
   together. The pale steel plates on the left should spark and ring.
3. Shoot the yellow X on the right. Look for a short flash, jets of dirt,
   low dust and a rising plume. Listen for a delayed boom and turn to
   check its direction. Repeat before the smoke clears. Use **F7** if
   you want to clear the firing line.
4. **F9** clears the effects. **Esc** closes the client and checks replay.
   Send Windows-Test.log and a short clip if anything looks or sounds wrong.

Use the test zone for the remaining checks. The depot route was retired.
Use the stairs on the right and the shipping containers behind the truck.
Older screenshots and depot-specific comparisons are historical.

## Player body and reload check

1. Look straight down at spawn. Walk, strafe and stop. Check that the
   boots and knees move and the sleeves swing. Check each foot on the shed stairs. Tap **X** to crouch,
   then **Z** to crawl. Check for gaps or fabric covering the view.
2. Press **1**, aim with **right mouse** and take a shot. Press **R**.
   The rifle should drop out of aim. The support hand changes magazines
   below the view and comes back to the fore-end. Check that the road
   stays visible. Repeat beside cover with the rifle already lowered.
3. Try walking, leaning and sprinting with the rifle. Check that your
   grip follows the rifle as it lowers near the container. Press **2**
   to put it away. **F6** and **F7** only affect active range soldiers.
4. Press **Esc** and check the replay verdict in Windows-Test.log.
   Send a screenshot or short clip if you spot an awkward pose.

## Treatment selection

1. On the grid, press **F6** to hold the patrol and guard still. Select
   **1** and hit the guard's forearm once. Release aim. Approach within
   two metres and point at the injured arm. The dead soldier by spawn
   only offers equipment.
2. Check the [cross](ridge-care.jpg) follows the forearm as you lean.
   Wheel up should move the smaller label above into the middle. Wheel
   down should select the one below. The ends wrap. Move onto the upper
   arm and check your choice holds. Point at the other arm and check
   the side and choices update.
3. Select **Pressure dressing** if offered. Tap **Space**, then
   right-click halfway through. The action should stop without aiming.
   Repeat and look away. Both times the supply should remain available.
4. Finish the action while looking at that arm. Check for a wrap and
   updated choices. Try **Check pulse** and wait for a short result.
   The guard's own pouch supplies the dressing first. Press **I** and
   open your uniform's pouch to check your supplies are still there.
5. Press **F6** again for normal movement. **F9** resets the scene.
   Exit with **Esc** and check Windows-Test.log for the replay verdict.

## Injury and recovery

1. Run `.\tests\Windows-Test.bat` for the grid. Leave **F6** off. The soldier
   lying beside spawn is the original pre-placed casualty. Use the
   walking patrol and the guard ahead for injury tests.
2. Select **1**. Compare the response to a leg hit on the patrol with
   an arm hit on the guard. Watch past the initial flinch. Some hits
   impair movement or grip. Others clip equipment or pass through a gap.
   Reset with **F9** between trials.
3. Watch a soldier collapse and settle. Check for stretched limbs,
   sinking joints and collisions that prevent you from stepping away.
   Approach and look down at the torso. If permitted, select
   **Equipment** or use the bag prompt and take an item. Check the model changes.
4. If the soldier wakes, check that access returns to normal. A conscious
   guard blocks access, even if unable to stand. The friendly patrol
   shares backpack contents. A fallen pose alone cannot tell you
   whether a soldier is dead. There is no revive action yet.
5. **F6** pauses medical progression and motion, including falling.
   **F7** suspends the roster. **F9** clears injuries and restores kit.
   Quit with **Esc** and check Windows-Test.log for the replay verdict.

## Physical infantry check

1. Stand in the left soldier's path by the red container. Listen for
   footsteps from the boots. Check that the patrol waits, the guard keeps
   moving and the patrol resumes when you step aside.
2. Press **F6** while the guard is standing. Walk towards the guard and
   try leaning. The frozen soldier should still block you. Back away and
   use **2** and right mouse to compare the range on the soldier and the
   road beyond. Press **F6** again to resume.
3. From several metres away, use **1** and fire a test shot at a soldier.
   Check the response at the contact point. **T** should show a shot but
   no panel hit. Use **F9** to restore both soldiers before the next check.
4. Press **F7** to remove both soldiers. Stand where the guard was and
   press **F7** again. Both should return once you move clear. Use **F9**
   to reset, then **F7** for an empty range. **Esc** ends the run and
   verifies replay. Send Windows-Test.log if anything behaves unexpectedly.

## Range card check

1. Press **1** and click **right mouse**. Shoot one painted panel and
   then the road. If the panel rings, hold **T** and check for two shots,
   one hit and 50% accuracy. Look for a gold dot on the matching panel.
2. Release **T**, hit another panel and check the card again. The first
   dot should be turquoise. Switch to the rangefinder with **2** and
   inspect the panel up close. A mark should remain after the sparks fade.
3. Press **F9** and hold **T** to check that all four groups are clear.
   The last totals before closing appear in Windows-Test.log.

## Check lean and stereo positioning

1. Face the road. Hold **Q** and **E** separately. The horizon should
   tilt in opposite directions, with a slight drop in eye height. Release
   to return upright. Both keys together centre the camera. Try aiming
   near the red container. Cover can limit how far you lean.
2. Shoot a panel with stereo headphones or speakers. Turn right as the
   ring decays. It should move to your left. Check for dropouts or crackle.
3. Try the rifle between the container stacks and then on the open road.
   Listen for short reflections. A shot directly ahead can sound centred.

## Equipment check

1. At the range spawn, look down and left at the green case with the
   yellow label. Press **I**. The crate should contain a tool kit,
   canteen, first aid kit, three field garments and two ammo boxes. The vest should show three full magazines.
2. Drag the tool kit into the uniform. Check that the move is rejected.
   Right-click to cancel. Click the tool kit and then the backpack.
   The pack should gain 2.4 L of contents. Try moving the helmet to the pack
   and back to its head slot.
3. Move all three spare magazines into the backpack one at a time.
   Close with **Esc**, look away and press **I**. The crate should
   be unavailable. Close the inventory, press **1**, fire once and
   reload with **R**. Expect 2.5 seconds and 021 / 058.
4. **F9** restores the original equipment. Exit with **Esc** and check
   Windows-Test.log for the replay result.

## Attachments and repacking

1. Press **F9**, then **1**. Aim and check the red dot. Open **I**.
   Drag the reflex sight to the vest. Wait for completion and close
   with **I**. Confirm that aiming shows neither hood nor dot.
2. Return the sight to the optic slot. Try the brake in the lower rail
   and expect rejection. Right-click to cancel. Fit it to the muzzle,
   then fit the grip to the lower rail. Let each change finish. Check
   the profile and the first-person rifle.
3. Reset, select **1**, fire five shots, reload with **R**, fire seven
   more and reload again. Open **I**. The vest should contain 14, 13
   and 20 rounds in separate magazines.
4. Drag the 14-round donor onto the
   13-round receiver. Right-click midway. The pair should still total
   27. Resume with the same donor and receiver. Expect 7 and 20,
   with the other full magazine unchanged. Check the seated count
   stays at 20 and the chamber stays loaded.
5. Exit the inventory, then the game. Check Windows-Test.log for replay.

## Mixed loads and pickups

1. Press **F9**, then **I**. Check the three vest rows for ball,
   mixed and tracer. Compare the models with the gear in the world.
   Drag the mixed magazine onto the carbine. Wait for the reload.
   The first magazine mark beneath the carbine should be amber.
2. Close **I**. Fire at distant terrain. The second and seventh shots
   should show a short tracer. Use **Shift+R**. Look down, open **I**
   and return the dropped 13-round magazine to the vest.
3. Hold **Shift** and drag the tracer magazine onto the
   13-round magazine. Expect 19 and 14. The receiver's leftmost
   mark should be amber. Check that no more rounds move.
4. Drag the carbine onto **Ground**. Close **I**, check the ground
   model and try **1** and fire. Look away and open **I** to check
   that the rifle is unavailable. Look down at it again, open **I**
   and drag it to the empty carbine slot. Check the attachments,
   magazine and chamber. Repeat with the rangefinder and its slot.
5. At the supply case, switch between **Crate** and **Ground**.
   Exit the inventory and game. Check Windows-Test.log for replay.

## Rifle check

1. Press **1**. The top right should show 020 loaded and 060 in reserve.
   Click **right mouse** to raise the red dot. Look at the painted panels
   ahead.
2. Click **left mouse** once and hold it briefly. Look for the kick,
   a short impact mark and a count of 019. Holding should not repeat shots.
3. Press **R** and wait 1.5 seconds. You should stay in place as the rifle dips and returns,
   with 021 loaded and 058 in reserve. Try a shot while leaning.
4. Press **B** and click right mouse to check the rangefinder. Tab out
   and click to resume. The resume click should never fire a shot.
5. **F9** resets the entire range. **Esc** closes it and checks the replay.
   Character damage is still absent.

## Sound and effects

1. Start at a comfortable low volume. Equip the rifle with **1** and
   fire from the hip at the road. Check for one report, a quick flash
   and a small dust puff. Aim at a painted panel for sparks and a ring.
2. Reload with **R**. Listen for separate removal and insertion sounds.
   With an empty magazine, a trigger click should have no flash or kick.
3. Press **M** to mute and again to restore audio. Pause with **Tab**.
   Click back in and check that no shot plays. Exit with **Esc** and
   confirm the replay stays silent.
4. The log should show **Audio XAudio2 ready** when playback is available.
   If there is no output device, Ridge can run silently. Include the log
   if sound is missing, clipped or delayed.

## Rifle clearance

1. Reset with **F9** and press **1**. Approach the red container on
   the left, facing its doors. Click **right mouse** and walk up close.
   Check the rifle lowers, the dot disappears and the ammo turns amber.
2. Click once. The counter should stay at 020 and there should be no kick.
   Keep aiming and step backwards. The sight should return without firing.
3. Repeat just inside the right edge of the doors. Hold **E** to lean
   clear. The rifle should rise when the barrel clears the edge. Release
   **E** to tuck it back down. Check for flickering near the threshold.
4. Sprint on clear ground. The weapon should lower while running and
   return when you slow down. Check that the rangefinder still works on **2**.

## Lean and crawl

1. Approach the front of the red container to your left. Stop just
   inside its right edge and hold **E**. You should see down the road.
   Try **right mouse** while leaning. Release E and check the view centres.
   Turn sideways beside the wall and lean towards it to check clearance.
2. Press **F9**, then strafe left until you face the yellow and black
   striped bench beyond the stacked containers, in line with the stairs
   in the left shed. Walk towards the bench. Crouching should stop you.
3. Hold **Z** and **W** to crawl underneath. Release Z halfway through
   and keep moving. You should stay low until you clear the far edge.
   Check that you can sprint and jump again once upright.

## Picture-in-picture and stairs

1. Click **right mouse**. Move across the tower and check that only the
   image inside the lens is magnified. Tap **P** to switch to the black
   surround, then tap it again. Report any stutter or flicker in either view.
2. Release the button and press **F9**. Strafe left past the red container
   until lined up with the open shed beyond it. Walk forward through the
   wide entrance. Both sheds open towards the spawn end of the road.
3. Walk up the yellow-railed stairs on the right without jumping. Turn
   left onto the platform, then come back down. Check for snagging,
   unexpected drops or camera jolts. The space underneath is accessible.

## Quick rangefinder check

Before moving the mouse, click the **right mouse button**. The road at
spawn should read **AZ 000°** and **RNG 048 M**. Look up at empty sky
for dashes, then aim at the tower windows to the right. Expect roughly
23 m near the centre of the window bank. Release to restore normal zoom.
Try Tab while zoomed, release the button and click back into the window.
You should be at normal zoom. Press F9 before trying the movement route.

## Try this route

1. Check the window opens looking down a road with a tower on the right.
   Move the mouse. Look up and down, then turn all the way around.
2. Walk with **WASD**. Approach the coloured containers and striped barriers
   diagonally. You should slide along their edges without walking through.
3. Hold **Shift** to sprint through the centre gap. Beyond the last pair
   of barriers, turn off the road. Walk up a grassy hill, then look back.
   Your feet should track the slope. Tap **X** to crouch. Press
   **V** to jump while standing.
4. Press **Ctrl + Tab** to pause and release the mouse. Click inside to resume.
   Try Alt+Tab while moving, then release the key before coming back.
   Resize the window. Check for stuck input or a distorted picture.
5. Press **F9** to reset. Press **Esc** to exit. Wait for the console to
   finish, including optional Python tests. A deliberate missing update
   at tick 3001 is expected. Look for **PASS headless 3D input replay**
   and **END Windows test**.

Send **Windows-Test.log** from the project root, plus a screenshot if
the picture is blank or looks wrong. Include any mouse sensitivity,
collision or stutter observations. Each launch replaces the log. Review
it before sharing as compiler errors may include local paths. No
automatic upload occurs.

After a successful build, `build\Ridge.exe` runs directly. Use the batch
file for a fresh build and log. If the console disappears early, open
Command Prompt in the project folder and run `tests\Windows-Test.bat` there.
If automatic tool discovery fails, try the x64 Native Tools Command Prompt.
A Vulkan setup failure, missing OpenGL function or shader error is recorded in the log.

## Straight walking and ground check

Press F9, turn about 20 degrees off the road and leave the mouse still.
On clear ground, hold W briefly, add Shift, release Shift and then release
W. Watch for sideways movement as you start and stop. Reset and walk down
the road, looking across the surface and then down at your feet. If you
see bands, capture a screenshot and note whether they move as you walk.
