# Spatial queries and dependent work

The world owner freezes point entities while constructing a snapshot.
The snapshot copies rows and builds a horizontal X/Z grid. Negative
coordinates round down. Points in the candidate cells must pass an inclusive
3D radius check with Y as height. If probing cells would exceed the row
count, scan the snapshot instead. Altitude and distance from a camera have
no effect on which simulation jobs run.

Positions use signed 64-bit integers, query radii and cell widths use unsigned
32-bit integers in the same caller-defined units. These are fixture choices.
The distance test subtracts squared terms from a remaining budget to avoid
sum overflow. Queries include the centre entity and coincident points.
Results are snapshot row indices ordered by persistent ID. Do not reuse
indices after rebuilding. Check handles against the live store before applying
changes. Queries cover points only. They do not establish visibility,
collision bounds or an AI contact.

Each first-stage job collects neighbours for one point. After a barrier,
each second-stage job sums the neighbour counts of those neighbours.
This exercises dependencies across worker chunks. The caller owns scratch
and decides whether to publish after all stages succeed. Rejection stops
later stages. Previously completed scratch writes are retained. No rollback,
general task graph or asynchronous cancellation is implied.

## Linux 001

Run `python3 tests/build.py`, then
`python3 tests/measure_spatial.py build/spatial build/sample.csv`.
[Recorded observations](results/spatial-linux-001.csv) include the binary
hash and UTC. GCC 14.2, Debian 13 x86-64, virtualised AMD EPYC 9V74,
-std=c++20 -O2 -pthread -Wall -Wextra -Wpedantic -Werror. One discarded
process and five measured processes. Fixed order within each scene was
full scan, direct grid, then grid with a four-thread pool. Both grid modes
share the same build and full-scan measurements within a scene.

The fixture uses 4,096 entities, MT19937 seed 20261223, cell width 96
and query radius 120. The second scene moves every third entity. The third
replaces 1,024 entities with a tight cluster. Each mode queries every
entity and computes the dependent totals. Every hit list and total must
match the independent scan. The test also checks 404 extra combinations
of query centre, radius and cell width, signed limits, slot reuse, zero
radius, failure and recovery after 100 oversized dependent submissions.

Median milliseconds across five runs. Grid times include building the
snapshot and running both stages. All modes include hit sorting and exclude
scene setup, worker creation and comparison. These are synthetic workload
times on a shared machine, not game frame times.

| Scene | Hits including self | Full scan | Direct grid | Four-worker grid |
| --- | ---: | ---: | ---: | ---: |
| Spread | 26,940 | 40.104 | 4.633 | 2.170 |
| Moved | 25,226 | 35.648 | 5.033 | 1.972 |
| Cluster | 1,074,590 | 56.438 | 51.569 | 21.695 |

All comparisons passed. Three or four threads took query jobs in the
four-worker runs. This does not establish fairness or sustained scaling.
The cluster shows why a grid alone cannot bound cost when the required
output grows quadratically. No hits were capped. A first large-radius test
expected three points and failed. Reviewing the moved point showed that
all four remaining non-extreme points belonged in range. The regression
now checks their exact persistent IDs.

Separate spatial builds used -std=c++20 -pthread -O1 -g
-fno-sanitize-recover=all with -fsanitize=thread and
-fsanitize=address,undefined. Both passed with leak detection disabled
for the address run due to the earlier environment failure.
