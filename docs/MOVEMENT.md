# Sustained movement and altitude · Linux 001

Stage 01, E004 and E012. The question was whether repeatedly crossing grid
cells, concentrating, separating by altitude and regrouping changes query
accuracy or causes repeated allocation. This is a synthetic point workload.

## Workload and correctness

Four formations of 192 points move 13 units along X and −7 along Z per
10 ms simulation tick. Each repeats a 64-tick spacing and altitude cycle.
The 96-unit grid answers 80-unit radius queries for all 768 points on four
workers. When compressed, pairs can share both horizontal coordinates.
At phase 16 each query returns 192 points. At phase 32 the same formation
occupies eight layers, 144 units apart, yielding 24 points per query.

A second stage sums the sizes of each point's neighbours' lists. After the
timed section, a separate exhaustive squared-distance scan checks every
ordered result. The test checks the dependent totals, return to the same
results across cycles, dirty counts, clock completion and deallocation of
all metered list storage. Each version completed 1,179,648 measured queries
with 121,995,264 hits including self and 234,752 point updates that changed
horizontal cell. Diagonal crossings count once.

## Buffer policy

Allocator-aware queries keep the caller's allocator when compacting a
vector. The fixture uses a separate counting memory resource per list,
with one writer per stage. It counts actual requests and releases, including
multiple growth operations in one tick. Snapshot buckets, the scheduler
and other allocation sites are outside the meter.

The previous policy compacted lists over 64 entries of capacity when the
size fell below a quarter of capacity. Rejoining formations immediately
needed that space again. The new policy allows moderate occupancy changes
to retain up to 256 entries per list. A drop below one sixteenth still
triggers compaction above 64 entries. Larger buffers keep the quarter rule.
Thresholds use integer division.

The exemption divides a 2 MiB allowance across the row count in units of
one index, clamped to 64–256 entries. These are experimental choices.
The allowance assumes one result list per row. It is neither a total
memory cap nor a limit on returned hits. The 64-entry floor remains for
large populations. Tests also check release after dispersal and a separate
8,192-row case where the extra retention is disabled.

## Paired measurements

[Per-process summaries](results/movement-linux-001/runs.csv) include UTC and
executable hashes. [Per-tick observations](results/movement-linux-001/ticks.csv)
include hit counts, checksums, crossings, elapsed nanoseconds and list
allocator metrics. Baseline 9624885 includes the same instrumentation
with the original compaction policy. The candidate is the revision adding
this report. Debian 13 x86-64, virtualised AMD EPYC 9V74, GCC 14.2, C++20,
-O2 -pthread -Wall -Wextra -Wpedantic -Werror. No GPU work.

Four alternating process pairs. Each process discarded one 64-tick warm-up
cycle and measured six more. Pooled nearest-rank percentiles include
movement, snapshot construction and destruction, both stages and change
acknowledgement. Verification happens between samples. There is no
real-time pacing, renderer or network traffic. Timings are elapsed work
per tick, not frame rates.

| Metric over 1,536 measured ticks per version | Previous | Candidate |
| --- | ---: | ---: |
| Result-list allocation calls | 155,456 | 0 |
| Result-list releases | 155,456 | 0 |
| Mean live list bytes | 871,795 | 1,466,368 |
| Peak live list bytes | 1,523,712 | 1,466,368 |
| Median ms | 0.473 | 0.450 |
| p95 ms | 1.532 | 1.289 |
| p99 ms | 5.901 | 4.287 |
| Maximum ms | 163.296 | 21.561 |
| Samples above 10 ms | 7 | 2 |

Correctness passed. Each candidate process avoided list allocations after
warm-up at the cost of 594,573 additional mean live bytes. Tail timing is
inconclusive. Candidate p99 was worse in trials 1 and 3, and trial 2 showed
large stalls for both versions. Preserve the outliers. These shared-host
results do not establish hardware compliance or guarantee zero allocations
for arbitrary movement.

## Reproduction

From the repository root on Linux, use a fresh destination directory.

```sh
python3 tests/build.py
mkdir -p build/movement-base
git archive 9624885 src tests | tar -x -C build/movement-base
g++ -std=c++20 -O2 -Wall -pthread -Wextra -Wpedantic -Werror build/movement-base/tests/movement.cpp -o build/movement-parent
python3 tests/measure_movement.py build/movement-parent build/movement build/movement-comparison
```

The default suite runs two cycles per movement test. The paired runner
requests seven with `--measure` and rejects incomplete or mismatched work.
