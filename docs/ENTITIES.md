# Entity update experiment · E003 and E004

A persistent ID is a nonzero value supplied by the caller. Only live IDs
must be unique. A runtime handle identifies one world, slot and generation.
Resolve persistent IDs again on load. A new world rejects old handles even
if the slot and generation match. No save format or ID allocator is defined.

The owner keeps one packed component per entity. Removing a row swaps the
last row into the gap and repairs the index. Generation wrap retires a slot.
Repeated writes mark one dirty entry. This list describes current values only.
It cannot serve as a deletion log for replication or persistence. Consumers
must handle destruction separately. The ID map may allocate during creation.

Freeze the store during publication. Compute independent derived values
directly or in chunks of up to 32 on a fixed worker pool. If every row changed,
use packed order. Otherwise follow the changed handles. After a successful
barrier the owner publishes by identity and acknowledges the whole batch.
Publication must be nonthrowing and independent of order. A callback failure
or exception prevents publication and leaves the change list intact. Claimed
chunks can finish before the caller returns. Discard the scratch results.
Concurrent submissions and batches exceeding capacity are rejected. A hung
callback cannot be preempted. This is a synchronous batch executor with no
general dependency graph or external cancellation.

## Linux 001

Run `python3 tests/build.py` from the root, then repeat `build/entities`.
[Raw results](results/entities-linux-001.csv) include UTC and executable
hash. GCC 14.2, C++20, -O2 -pthread, Debian 13 x86-64, virtualised AMD EPYC
9V74. One warm-up process and five measured processes, same fixed order.
Each case uses 4,096 entities for 100 ticks. Initial publication covers all
rows. Subsequent ticks use the count below, with repeated writes and slot
reuse. Compare all values on every tick, then checksums across worker counts.

Median microseconds for 100 ticks. Each cell pairs full scan / changed values.
Full scan recomputes every derived value. Changed work includes scheduling,
scratch writes, publication and acknowledgement. Both exclude input mutations,
fault injection and verification. Full scan always runs first.

| Changed per tick | Direct | One worker | Four workers |
| ---: | ---: | ---: | ---: |
| 0 | 2318 / 34 | 2755 / 143 | 2806 / 216 |
| 41 | 3089 / 128 | 2882 / 5472 | 3247 / 7699 |
| 1024 | 2865 / 1822 | 3301 / 10022 | 3034 / 17252 |
| 4096 | 3002 / 4277 | 3174 / 12591 | 3174 / 19515 |

Correctness passed. Direct sparse updates helped this cheap kernel at low
change rates. Full recomputation won at full density. Worker dispatch was
expensive here. No universal cutoff or game performance estimate follows.
Unchanged inputs are sufficient only for this pure derived calculation.
Never infer that ongoing movement, AI or physics can skip work.

Separate builds of tests/entities.cpp used -std=c++20 -pthread -O1 -g
-fno-sanitize-recover=all with -fsanitize=thread or -fsanitize=address,undefined.
ThreadSanitizer passed. LeakSanitizer failed during teardown in this environment.
The address and undefined behaviour run passed with ASAN_OPTIONS=detect_leaks=0.
Leak status remains unknown.
