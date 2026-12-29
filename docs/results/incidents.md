# Selective performance diagnostics · 29 December 2026

[Run and read a capture](../WINDOWS.md#finding-a-performance-incident).
The [sampler](../../src/range/performance.hpp) collects existing frame,
simulation, vehicle, memory, streaming, vegetation and transfer counters.
The [recorder](../../src/range/incidents.hpp) lives only in explicit
diagnostics and benchmarks. No replay changes, network transfers, setting
changes or dependency additions. Official and community content share this
path. The thresholds are test policy, outside mission control.

## Selection

| Flag | Initial trigger |
|---|---|
| hitch | Work through present, matched GPU duration or frame interval exceeds 33.33 ms |
| misses | Three successive frames exceed the 60 Hz budget. Allow 0.5 ms jitter on interactive start spacing only |
| backlog | At least 30 ms of simulation debt |
| queue_age | Oldest waiting terrain job reaches 250 ms. Rearm below 200 ms |
| cache_full | Terrain requests blocked by cache capacity with no landscape uploads for at least 500 ms |
| ram | Process working set reaches 4,096 MiB. Rearm below 3,968 MiB |

A trigger describes an observation. A blocked request might be out of view.
Queue age excludes running workers. Working set is a provisional process
budget, distinct from installed RAM, local device heap use or system-wide
pressure. Memory and queue age use the existing periodic sample. A negative
timing or memory value means unavailable. Missing wheel data produces no
wheel row. Inspect the flags, nearby timings and individual scopes together.
Client wall time includes waits. CPU and GPU scopes can overlap.

Merge triggers until 250 ms of quiet or a phase boundary. Keep the peak
by the largest ratio of frame duration to 16.67 ms, debt to 30 ms, queue
age to 250 ms, resident memory to 4,096 MiB or blocked duration to 500 ms
(capped at 2 for the latter). Keep up to 32 highest peaks in chronological
order. The log reports total, retained and discarded incident counts.
Flags span the group. The before and after values are the neighbouring
frames' work through present in the same phase. The peak and its neighbours
may have different GPU costs.

The five-slot buffer accepts results up to four submissions later and
matches by original ID. A phase boundary separates incidents while keeping
the preceding submissions available for delayed measurements. No extra
readback wait. Interactive Vulkan diagnostics enable the existing terrain,
vegetation and scope pass queries when supported. These measure groups of
draws, including other objects in the ground pass. Benchmark CSVs preserve
their original GPU association and all rows for complete-run calculations.
A crash or forced close can lose buffered reports. Partial final seconds
have no completed window. No report replaces full benchmark percentiles.

## Evidence

Linux AMD EPYC 9V74, GCC C++20 -O2. Compare revision `200e927c` with
this change, ten alternating pairs per mode. Feed Performance::record
12,000 frames at 1920 × 1080 with a stub display and no vehicle, a 10 ms
cadence (9 ms client and 1 ms present), two simulated ms reported and
a 39 ms workload on frame 20 of each 500. Supply previous start spacing
in manual mode and current work in benchmarks. Include finish and CSV
output in the timer. Exclude startup, file opening and GPU work.

| Mode | Median before / after, ms per 12,000 | Median paired change, ms | CSV bytes before / after |
|---|---:|---:|---:|
| Interactive diagnostics | 110.74 / 2.21 | −108.78 | 2,153,130 / 9,365 |
| Full benchmark | 105.28 / 109.66 | +3.11 | 2,153,118 / 2,153,118 |
| Overlay | 22.89 / 22.65 | +0.90 | 0 / 0 |

All 24 hitches were retained. The incident lines added about 7,720 bytes.
Benchmark CSVs matched byte for byte on these inputs. The paired benchmark
increase was around 0.26 microseconds per sample, with substantial variation
on this shared host. No inferred frame-rate change. The recorder object
occupied 39,200 bytes plus a bounded number of shared one-second rows.
The [automated check](../../tests/acceptance/incidents.cpp) also exercises
silent runs, attribution across phase changes, grouped misses, resource
pressure, restart, unsupported data, wheel selection and 100 separate
events. The four ZIP tests passed. Native Windows and minimum hardware
are still open. Verify actual query cost and a packaged run next.

## F2 controls

The adapter applies [Windows wheel units](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-mousewheel)
to the bound action. An isolated adapter probe passed +120, +240, −30
and −90, reversed mappings and keyboard down/up. Headless motion, look,
diagonal boost and speed limits passed. The Meridia region check passed
16,384 blocks and 34,816 edge pairs. See [Skarv](skarv-render-review.md)
for the separate optional-grid failure. A million advance calls took
42.1 ms before and 33.4 ms after across ten interleaved runs (medians).
Different travel speeds change trajectories. Check actual feel on Windows.

## Design references

- [Perfetto buffering](https://perfetto.dev/docs/concepts/buffers) and
  [Windows Performance Recorder modes](https://learn.microsoft.com/en-us/windows-hardware/test/wpt/logging-mode)
  informed bounded recent history and deferred output.
- [Khronos query flags](https://docs.vulkan.org/refpages/latest/refpages/source/VkQueryResultFlagBits.html)
  distinguish availability from waiting for completion.
