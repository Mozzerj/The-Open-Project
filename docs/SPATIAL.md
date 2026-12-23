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

## Dense cells and reusable outputs · Linux 002

An exploratory direct run on the previous grid measured about 28.7 ms of
sorting in a 44.5 ms clustered pass and 22,778 pushes at capacity. This
instrumented run motivated the change. Use the paired measurements below
for comparisons.

For buckets with at least 64 rows the snapshot keeps a sorted index list
and the 3D bounds of its points. If the most distant corner is in range,
every point in the box qualifies. The query merges one such list backwards
into the remaining sorted hits. Other cells and partial overlaps take the
ordinary exact path. This saves repeated sorting without changing ID order.
The threshold is a tuning choice. A wide query covering several dense cells
may still spend time sorting the remaining hits.

The following describes the Linux 002 checkpoint. See the [subsequent movement test](MOVEMENT.md) for the current policy. Caller-owned vectors retain normal capacity between frames. When capacity
exceeds 64 entries and the new size is below a quarter of capacity (integer
division), the query replaces the oversized vector with a compact copy.
This adds work when a crowd disperses and can cause allocation churn if
density oscillates. No hit count is capped.

### Paired experiment

[Raw reuse measurements](results/reuse-linux-001.csv) compare parent
48880f4 and this version with the same updated test driver, four workers
and 4,096 entities. The seed, compiler, host and flags match Linux 001.
Start spread out, move 1,024 existing entities into a 32 by 32 cluster,
repeat unchanged, then restore their positions. This preserves the IDs
and differs from the original slot replacement fixture. The new scene
has 1,073,120 dense hits and 26,940 sparse hits. All ordered lists were
checked against the independent scan. The runner checks workload checksums
across versions. Tests also cover two dense cells with interleaved IDs,
partial overlap and extreme altitude differences.

Run from the repository root on Linux after building the suite. Use a fresh
output path. Only the spatial header changes between these two builds.

```sh
mkdir -p build/previous/src build/previous/tests
cp src/*.hpp build/previous/src/
git show 48880f4:src/spatial.hpp > build/previous/src/spatial.hpp
cp tests/spatial.cpp build/previous/tests/
g++ -std=c++20 -O2 -Wall -pthread -Wextra -Wpedantic -Werror build/previous/tests/spatial.cpp -o build/previous/spatial
python3 tests/measure_reuse.py build/previous/spatial build/spatial build/reuse.csv
```

One discarded pair and five measured pairs in alternating order. Each
process uses one pool for all four snapshots. Median elapsed time includes
index construction, queries, sorting, trimming and dependent totals. It
excludes movement, verification and pool creation.

| Phase | Previous ms | New ms | Previous capacity (bytes) | New capacity (bytes) |
| --- | ---: | ---: | ---: | ---: |
| Spread | 2.006 | 1.938 | 286080 | 286080 |
| Cluster | 8.745 | 5.241 | 17038240 | 8675712 |
| Repeat | 6.525 | 3.012 | 17038240 | 8675712 |
| Disperse | 1.436 | 1.798 | 17038240 | 268808 |

Capacity sums the output vectors only. Both versions kept the same capacity
on the repeated frame. A changed list count measures net capacity changes,
not allocator calls. Median maximum reported resident memory per process
was 16,551,936 bytes previously and 12,341,248 bytes now. This includes
test overhead. The environment sometimes reported a lower VmHWM after
dispersal, so use the maximum sampled value per run and treat it as
approximate. Returning vector storage does not guarantee an immediate
drop in resident memory.

The [original fixture rerun](results/spatial-linux-002.csv) also retained
every ordered result, including 1,074,590 clustered hits. The four-worker
cluster median including index construction was 4.940 ms. The paired test
above controls for run order better than comparing separate checkpoints.
Neither result predicts a game frame rate.
