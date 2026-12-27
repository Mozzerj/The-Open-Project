# Windows performance · 27 December 2026

Both new archives passed the result validator and completed the launcher checks. The previous runs were on d7f1943 (26 December) and the new ones on de6573e (27 December). ZIP identifiers below omit Windows-Test- and .zip.

| Route | Previous | Current |
|---|---|---|
| Meridia | 20261226-181710-269252 | 20261227-124229-218403 |
| Retired reference | 20261226-181256-591264 | 20261227-123808-528205 |

Same RTX 3060 Ti, driver, 16 logical CPUs, compiler, nominal 100 Hz display and Vulkan 1920×1080. Both asset fingerprints changed, as did Meridia's survey revision. These single observations describe the whole builds. The strict comparison tool correctly rejects them as controlled pairs. No isolated change or minimum hardware target can be credited from these results.

## Meridia

| Metric | Previous | Current |
|---|---:|---:|
| Samples | 3,000 | 3,000 |
| Frame throughput (1000 / mean frame ms) | 80.67 | 108.74 |
| Sum of phase wall times (s) | 37.53 | 27.88 |
| Median / p95 / p99 (ms) | 12.06 / 17.00 / 20.90 | 8.53 / 13.35 / 17.30 |
| Over 16.67 / 33.33 ms | 179 / 8 | 34 / 14 |
| Longest consecutive 60 Hz misses | 10 | 9 |
| Worst (ms) | 149.35 | 172.86 |
| Peak process RAM / private commit (MiB) | 410.59 / 570.26 | 462.87 / 599.10 |
| Peak reported local heap (MiB) | 223.98 | 209.61 |

Frame times cover work through present submission. Throughput excludes between-frame overhead and does not measure displayed FPS. Quantiles use nearest ranks across raw frames. Miss thresholds use 1000/60 and 1000/30 ms.

| Phase | Mean ms, old → new | p99 ms, old → new | 60 Hz misses, old → new |
|---|---:|---:|---:|
| First turn | 10.94 → 8.62 | 27.54 → 45.94 | 13 → 10 |
| Repeat turn | 9.94 → 6.97 | 13.15 → 9.46 | 0 → 0 |
| First crossing | 13.12 → 10.25 | 18.92 → 18.01 | 53 → 14 |
| Repeat crossing | 13.68 → 9.80 | 22.95 → 16.34 | 110 → 7 |
| Live | 10.94 → 7.57 | 16.41 → 15.54 | 3 → 3 |

## What to investigate next

1. **Cold views and camera cuts.** Thirteen of fourteen frames over 33.33 ms fell within eight frames of a phase start. On frames 1, 721, 1681 and 2641 the CPU tree placement scope took 101.75, 43.90, 115.41 and 98.09 ms. Corresponding GPU times were 49.19, 1.23, 1.64 and 7.28 ms, matched by gpuFrame (2,998 available). Split placement into discovery, generation, culling and instance packing. Test reuse of unchanged cells and bounded preparation around the current view. Count cold work and peak memory, preserve visible density and avoid benchmark-specific preloading.
2. **Moving vehicles.** Reproduce under load on Meridia before tuning. Measure contact sampling, soil, solver substeps and allocations with the same driver inputs and endpoints across vehicle definitions. Verify traction and rut depth alongside timing. The current live phase has 720 ticks, one parked vehicle and no active actors. Its 0.125 ms tick p99 cannot qualify driving or large battles.
3. **Other stalls and memory.** Frame 926 spent 33.11 ms recording with 2.49 ms GPU time. Separate command recording, terrain uploads and synchronisation. Check first-turn GPU work and waits too. No pipeline builds were recorded. Repeat crossings long enough to distinguish retained caches from memory growth. Track the additional 52.28 MiB of process RAM before expanding caches.

## Final reference run

Across mixed presentation modes and 11,710 → 11,712 frames, median / p95 / p99 fell from 10.30 / 16.45 / 24.11 to 10.13 / 16.20 / 22.53 ms. Misses above 16.67 ms fell from 549 to 493. Those above 33.33 ms rose from 27 to 30. Worst frame rose from 322.56 to 335.59 ms and peak RAM from 1,003.27 to 1,038.49 MiB.

Optics mean fell from 23.75 to 11.53 ms and 60 Hz misses from 119 to 4 of 120. Assisted driving mean rose from 10.79 to 11.33 ms, p99 from 13.96 to 18.69 ms and misses from 2 to 83 of 2,681. Tick p99 rose from 4.03 to 5.35 ms. Median vehicle physics per two-tick frame rose from 4.63 to 5.15 ms. Stock driving misses rose from 1 to 67.

## Single benchmark going forward

Launcher 36 uses the portable profile for both preview and timing. Staging excludes the old survey and range script and keeps the creator presets inactive. Headless tests still exercise the source fixtures. Historical ZIPs remain readable. The old benchmark shortcut was removed from the manifest, so expect a fresh fingerprint. Preserve the five existing phases. Consider separately reported driving and optics phases on this same map after agreement. No timing above measures launcher 36.
