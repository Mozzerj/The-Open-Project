# The Open Project

A C++20 military sandbox in early development. **Ridge 01** is the first
first-person 3D test. Explore a road through a supply depot and the
surrounding hills. Both sheds are open. Climb the stairs on the right to
reach the rear platform. The simulation uses a fixed time step and runs without
a graphics context. The desktop client adds an OpenGL view.

![Two infantry models on the depot road](docs/infantry-depot.jpg)

The soldier on the left [walks and turns](docs/infantry-walk.jpg).
The [guard on the right](docs/infantry-guard.jpg) scans the road, raises
the rifle and [crouches](docs/infantry-crouch.jpg). Both soldiers block
movement and intercept rounds. Step into the patrol route to make the
walker wait. Step aside to let the patrol continue.

Look at a soldier within three metres and hold **F** to [inspect equipment
and impacts](docs/infantry-inspect.jpg). **F6** freezes both soldiers in
place. **F7** removes or restores them, including collisions. **F9**
resets both soldiers and the range. Behaviour is scripted. Impacts cause
a brief flinch and leave a record until reset. Wounds and medical
treatment are planned.

## Windows quick start

Update the complete project and double-click **Windows-Test.bat**. You
need Visual Studio 2022+ or Build Tools with Desktop development with C++,
a Windows SDK and a driver supporting OpenGL 3.3. Python 3.10+ enables
additional tests after the window closes. No asset downloads are needed.

Use **WASD** and the mouse. Hold **Shift** to sprint or **Ctrl** to
crouch. Hold **Z** to go prone and crawl. Hold **Q** or **E** to lean
left or right. The view tilts and dips while your feet stay planted.
**Space** jumps, **F9** resets, **Tab** releases the mouse,
and **Esc** closes the window and checks the replay.

[Leaning past the container](docs/ridge-peek.jpg) · [Crawling under cover](docs/ridge-bench.jpg)

Look down while walking to see [your boots, webbing and sleeves](docs/player-walk.jpg).
Try crouching and crawling. The body follows movement without adding
camera bob.

Press **1** to equip the prototype rifle. Hold **right mouse** to aim,
click **left mouse** to fire and press **R** to reload. The rifle stays
low while the support hand changes magazines below your line of sight.
Four painted
practice panels stand behind the striped barriers. **F9** resets the range,
including ammunition, equipment and scores.

Hold **T** to inspect your shot groups on all four panels. The latest
hit is gold. Earlier hits are turquoise. Each hit scores 10, 7, 4 or
1 point from the centre outwards. Accuracy includes all shots fired.

![Range card from a ten-shot replay test](docs/ridge-card.jpg)

**M** toggles sound. A shot produces a quick muzzle flash. Practice
panels ring and throw sparks, while other surfaces produce a thud and
dust. The client mixes these sounds in stereo using Windows XAudio2.
**F8** toggles a sound test. Stand still and turn right. The repeating
ping should move to your left as you turn.

[Hip-fire flash](docs/ridge-flash.jpg)

The rifle lowers near obstacles and during sprints. While lowered, the
ammo counter turns amber and the rifle cannot fire. Hold aim as you
step back or lean past the edge. Wait for the sight to return, then
click again to fire.

[Close to the container](docs/ridge-lowered.jpg) · [Leaning clear](docs/ridge-raised.jpg)

![First-person shot and magazine change captured in Ridge 01](docs/player-reload.gif)

[View through the red dot](docs/ridge-ads.jpg)

Press **2** to return to the rangefinder, selected by default.
Hold **right mouse** for 4× picture-in-picture magnification.
Press **P** to switch between PiP and full-screen magnification. **AZ** is the clockwise
bearing from north. **RNG** is the distance in metres to the centre of
the reticle. Aim at the sky to see a missing return, displayed as dashes.

![Ridge 01, picture-in-picture rangefinder](docs/ridge-pip.jpg)

[Inside the sheds](docs/ridge-shed.jpg) · [Full-screen optics](docs/ridge-optics.jpg)

[Windows test instructions](docs/WINDOWS.md) · [3D engine notes](docs/RIDGE.md)

## Build and test

From the repository root with GCC and Python 3 on Linux

```sh
python3 tests/build.py
python3 tests/measure.py build/probe build/run-001.csv
```

From a Visual Studio developer prompt with Python 3 on Windows
(awaiting Windows verification)

```bat
py -3 tests\build.py
py -3 tests\measure.py build\probe.exe build\run-001.csv
```

The first command runs seven C++20 tests, including the earlier top-down
yard regression. Windows also builds the native Ridge window. On Linux,
add `--render` to `python3 tests/build.py` for the optional offscreen EGL
test. The standard suite has no graphics dependency.
Python is only used for tooling. The expected negative test prints a work
mismatch at tick 3001. Measurement is optional and requires a new output
filename each time. It alternates steady and stalled runs and rejects missing
metrics or changed workload counts before writing results.

Run the probe directly with `--stall` to batch 37 intervals midway through
the distant observer run. The clock allows four updates per call, carries
the rest forward and must end with no outstanding time. The 10 ms interval
and catch-up limit are experimental settings. Timing includes validation.
Peak resident memory is sampled after both runs through Linux procfs or
Windows process counters. Exit code 3 means the memory metric was unavailable.

## Sustained movement

Run `build/movement` (Windows `build\movement.exe`) to move 768 points
across cells, split them by altitude and compare every neighbour list
with a full scan. [Movement results](docs/MOVEMENT.md) cover allocation
costs, tail timings and the paired benchmark.

## Spatial queries

Run `build/spatial` (Windows `build\spatial.exe`) to test exact 3D point
queries, movement, overlapping positions, slot reuse and dependent jobs.
Record five validated runs with
`python3 tests/measure_spatial.py build/spatial build/spatial-001.csv`.
Use a fresh output path. Run `build/spatial --reuse` to follow the same
output buffers through crowd formation and dispersal. The standard suite
also checks capacity recovery. See [measurements and limitations](docs/SPATIAL.md).

## Entity experiment

Run `build/entities` (Windows `build\entities.exe`) to compare 4,096 entities
over 100 ticks at four change rates. Zero workers means direct execution.
The test compares every result against a full scan after each tick. It also
checks slot reuse, duplicate writes, stale references, rejected batches,
failure recovery and equivalent results with one and four worker threads.
See the [results and limitations](docs/ENTITIES.md).

The original probe’s 264 slots are synthetic counters and positions. No players, AI, physics
or multiplayer are implemented yet. See the [foundation review](docs/FOUNDATION.md)
and [handover](docs/HANDOVER.md) for the evidence and outstanding tests.
