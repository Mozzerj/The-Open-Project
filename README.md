# The Open Project

A military sandbox in early development. This first C++20 experiment runs a
fixed-step simulation without a window, graphics driver, network or game assets.
It checks one rule that matters for distant units. Changing what an observer
can see must leave authoritative simulation results unchanged.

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

The first command builds all five C++20 executables and runs the tests.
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
