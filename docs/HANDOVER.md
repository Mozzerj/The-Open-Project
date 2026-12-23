# Handover · 23 December 2026

Initial main branch, from an empty repository. The foundation review and
native experiment are partial. See [the comparison](FOUNDATION.md) and the
[build instructions](../README.md). The probe and test runner are isolated in
src/probe.cpp and tests/check.py. There is no playable build yet.

## Linux evidence

GCC 14.2.0, Linux x86-64, virtualised AMD EPYC 9V74, single-threaded,
-O2, source Git blob 032c3eade22508a5ca79201fdc462914e8ad060c.
The README suite passed, including rejection of an omitted update at tick
3001 and two invalid command lines. Repeated with -O1 -g -fsanitize=undefined
-fno-sanitize-recover=all and the same C++ standard. No sanitizer finding.
The dynamic dependency listing showed standard runtime libraries only.

Five further pairs, microseconds for 6,000 ticks including observation and
verification, always near first. These are raw samples on a shared host.

| Run | Near | Far |
| --- | ---: | ---: |
| 1 | 7617 | 5845 |
| 2 | 9910 | 17666 |
| 3 | 8105 | 8082 |
| 4 | 6571 | 5591 |
| 5 | 8094 | 6455 |

Every run completed 1,584,000 slot updates. Near and far visibility totals
were 16,755 and 0 respectively. Each world occupied 2,112 bytes of state.
Process memory, minimum hardware, hosting, frame times, Windows and managed
execution remain unverified. No prior baseline exists.

## Next action

Run the renderer-free managed E001 fixture described in the review on a
.NET 10 SDK machine. The Linux test workspace lacked dotnet. Keep the C++
control available for E002 and repeat the suite on Windows.
