# Performance history

**1 January 2027** · The [GR01 corrections](results/gr01.md) start new
driving-v2 and rescue-v2 baselines. Timing now includes the first GPU
interval. Compare matched workloads within each series. The [audit](architecture/GR01.md)
describes the earlier measurements. See [§2](MASTER_DESIGN.md#2-performance-and-scale)
for the 60, 100 and 120 FPS targets. No new hardware qualification.

**30 December review** · The [benchmark audit](architecture/REVIEW_2026_12_30.md#4-performance-evidence)
found missing live contact inputs in benchmark renders and overlapping GPU pass labels.
Keep historical timings as measurements of their recorded routes. Repeat matched gameplay
before making hardware claims. [Skarv](results/skarv-vegetation.md) remains unqualified
on minimum hardware. The [source build checks](results/content-layout.md) measure offline work only.

**27 December 2026** · [Meridia and the final reference run](results/meridia-windows.md). Meridia recorded 34 frames over 16.67 ms, down from 179. Severe stalls increased. Future Windows comparisons use Meridia alone.

[Home](../README.md) · [Progress](PROGRESS.md) · [Windows instructions](WINDOWS.md#automatic-benchmark) · [Performance backlog](TODO.md)

**26 December 2026** · Both M04 routes completed. More frames exceeded 16.67 ms on both routes than in M03. Reference peak process memory rose by 81.17 MiB while Meridia fell by 8.02 MiB.

![Frame times for M02, M03 and M04 on Windows](frames.svg)

[M07 campaign measurements](results/m07.md) separate cold weather updates, checkpoint capture, disk activity and restore.

[M06 Linux spatial measurements](results/m06.md) cover one guest update, including observer movement. These CPU timings are separate from Windows frame times.

## Recorded Windows results

One run per revision on each route, RTX 3060 Ti, driver 2605432832, Vulkan at 1920 × 1080. M04 used MSVC 19.52.37032 x64. The p95 and p99 columns show the time within which 95% and 99% of frames finished. A miss means a recorded frame took longer than 1000/60 ms. The reference includes offscreen work and different presentation modes. Actual display timing was unavailable.

| Route | Revision | Mean ms | p95 ms | p99 ms | Misses | Mean tick ms | Peak process MiB |
|---|---|---:|---:|---:|---:|---:|---:|
| Reference | [M02 · 304ac66](results/m03.md) | 11.06 | 17.95 | 26.48 | 816 | 2.169 | — |
| Reference | [M03 · f0df56a](results/m04.md) | 10.04 | 14.86 | 23.53 | 296 | 2.1791 | 922.10 |
| Reference | [M04 · d7f1943](results/m04.md) | 10.18 | 16.45 | 24.11 | 549 | 2.1588 | 1,003.27 |
| Meridia | [M02 · 304ac66](results/m03.md) | 12.47 | 18.04 | 23.15 | 234 | — | 412.93 |
| Meridia | [M03 · f0df56a](results/m04.md) | 12.03 | 16.37 | 20.64 | 128 | 0.05787 | 418.61 |
| Meridia | [M04 · d7f1943](results/m04.md) | 12.40 | 17.00 | 20.90 | 179 | 0.05746 | 410.59 |

Dashes indicate values omitted from the paired summaries. Reference ran 27 phases with 11,710 frames and 13,844 ticks. Meridia ran five phases with 3,000 frames and 720 ticks. Compare revisions within each route. M03 and M04 matched phase endpoints and tick counts. Reference tile counts differed on 490 frames and upload bytes on 225. Meridia matched terrain counts and bytes throughout. A single pair cannot establish causation.

## Where M04 missed the budget

![Meridia phase breakdown with 110 misses on the repeat crossing](misses.svg)

The repeat crossing went from 43 to 110 misses. The other four phases together went from 85 to 69. On the reference route, return_north accounted for 148 misses, optics for 119 and harrow for 79. The worst individual frames took 322.56 ms on reference and 149.35 ms on Meridia.

The M04 breakdown uses Benchmark.csv phase counts and Frames.csv from the 18:12:56 and 18:17:10 Windows runs. See the [paired record](results/m04.md) for the archive identifiers. Both archives passed integrity checks and the logs recorded passing additional tests.

## CPU and memory investigations

- [M01](results/m01.md) separates the cost of recording from ordinary play. [M02](results/m02.md) tests bounded retention under repeated impact loads and slow readers.
- [M04 Linux tests](results/m04.md) measured a 628-order lookup sweep at 154.953 µs linear versus 3.245 µs indexed at p50, including index construction. The wider 12,000-input constant workload still took 25.22 ms longer by median paired difference. The lookup test excludes physics, rendering and networking.
- [Open investigations](TODO.md) include reference memory growth, upload timing, frame pacing and host load. The next routine Windows comparison follows M08, with earlier checks under the [testing rule](../AGENTS.md#permanent-testing-cadence).

## Hardware goals

| Profile at native 1080p | Hardware | Players / active AI | Goal | Qualification |
|---|---|---:|---:|---|
| Standard | Ryzen 7 2700X · GTX 1660 6 GB · 8 GB RAM | 32 / 100 | 60 FPS | Open |
| Large | Ryzen 5 5600 · RTX 3060 · 16 GB RAM | 64 / 200 | 100 FPS | Open |

See [Master Design §2](MASTER_DESIGN.md#2-performance-and-scale) for all four workloads. Qualification still needs sustained hosting and playing together, with fixed settings, memory pressure and measured delivery to the display.
