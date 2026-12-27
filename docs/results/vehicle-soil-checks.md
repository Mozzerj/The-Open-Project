# Vehicle load and wheel spin · 27 December 2026

The Windows log from `3de3f10` ended after the Finland crew check.
Running its range test on Linux reproduced that sequence and exposed
the uncaught assertion `loaded>empty` in the next test. The original
Windows log did not record the expression, so native confirmation is pending.

## Controlled comparison

Each trial starts with fresh soil, identical placement and 300 unpowered
ticks. Half the trials then apply throttle for 150 ticks. Slip sums absolute
longitudinal slip speed times the 10 ms step across all wheels over the
powered interval. Churn sums the soil nodes' dimensionless churn values.

| Cargo | Final input | Peak cut at 300 ticks | Peak cut at 450 ticks | Powered slip | Churn |
| --- | --- | ---: | ---: | ---: | ---: |
| Empty | Idle | 445 mm | 492 mm | — | 0 |
| 550 kg | Idle | 484 mm | 521 mm | — | 0 |
| Empty | Throttle | 445 mm | 516 mm | 10.51 m | 9,158 |
| 550 kg | Throttle | 484 mm | 498 mm | 6.92 m | 4,006 |

The lighter truck spun further across the contact patches and churned
more soil. The deepest single sample after throttle conflates pressure,
slip and wheel movement. The strict loaded-depth comparison now uses
the two unpowered runs. Both powered runs must slip and increase churn
relative to their own control. All four must sink, stay bogged and cut
more than 200 mm. Values above are observations, not tuning targets.

[Contact tests](../../tests/contact_load.hpp) also isolate pressure and
sliding using the production footprint and soil response. They cover the
4×4 and 8×8 plus package-defined three-wheel, six-wheel and tracked
fixtures. No vehicle or soil calculations changed in the game.

## Regression checks

The separate [heightfield test](../../tests/heightfield.cpp) had assumed
fewer than 100 samples on every upload. The first two edits straddle
three-sample Jolt blocks. Their combined update needs 12 × 9 samples
including the border. Subsequent updates change only one block and need
9 × 9. All 1,000 updates required exactly one upload, with peak error
0.260 mm against the terrain bed.

Run `python tests/build.py` for the default suite. The component and fleet
cases are part of `python tests/build.py --m08`. The Windows launcher
already redirects stderr. A deliberate assertion in an isolated probe
returned exit code 1 and printed the source, line and failed expression.
A native fault outside C++ exception handling may still require a dump.

The Linux component and fleet runs covered up to 150 vehicles. Four
additional mobility runs finished without bogging. Ordinary, mixed,
low-range and island drives took 5,824, 5,827, 5,766 and 10,699 ticks.
The island reached 456.034 m with 3.02 ms median and 5.47 ms p99 vehicle
time during concurrent test work. This is a smoke measurement only.
No test instrumentation runs during gameplay.

The full default Linux regression suite passed on the final binaries.
