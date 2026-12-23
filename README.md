# The Open Project

A military sandbox in early development. This first C++20 experiment runs a
fixed-step simulation without a window, graphics driver, network or game assets.
It checks one rule that matters for distant units. Changing what an observer
can see must leave authoritative simulation results unchanged.

## Run the probe

From the repository root on Linux with GCC and Python 3

```sh
g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror src/probe.cpp -o probe
python3 tests/check.py ./probe
```

From a Visual Studio developer command prompt on Windows with Python 3
(proposed commands, awaiting Windows verification)

```bat
cl /std:c++20 /EHsc /O2 /W4 src\probe.cpp /Fe:probe.exe
py -3 tests\check.py probe.exe
```

Run the executable directly for a single comparison. The test runner also
checks the intentional failure from `--omit-one` and two invalid invocations.
A successful test run therefore includes an expected mismatch at tick 3001.

The 264 slots are synthetic counters and positions. No players, AI, physics
or multiplayer are implemented yet. See the [foundation review](docs/FOUNDATION.md)
and [handover](docs/HANDOVER.md) for the evidence and outstanding tests.
