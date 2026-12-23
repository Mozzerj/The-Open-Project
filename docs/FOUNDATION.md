# Foundation review · 23 December 2026

The game needs a common simulation in solo, local hosting and dedicated mode,
offline operation and a GPU-free server on Windows and Linux. Mission rules
must eventually run through a sandboxed, live-testable editor API. The current
experiment only tests the observer boundary from the v0.3 design, sections
1 and 14–16. It makes no shipping language or licensing decision.

| Candidate | Headless path | Authority and integration cost | Evidence still needed |
| --- | --- | --- | --- |
| Existing managed engine | A separate server library looks promising. Its demo brings UI, content and platform build steps. | Least new infrastructure, highest coupling to existing session, editor and physics assumptions. | Standalone startup, dependency and redistribution review, lifecycle tests and real gameplay transport. |
| Selective reuse | Isolate only compatible modules behind a server entry point. | Medium integration cost inside the same runtime. Native interop adds ownership, copying and deployment risks. | Measure dependency closure, boundary crossings and memory. Review rights for each component. |
| Independent C++20 core | The console probe builds with the standard library on Linux. | Direct control over data layout. Greatest remaining cost in persistence, tools, networking, safety and portability. | Windows run, managed comparison, integrated workload, memory profile and long sessions. |

No third-party engine code, assets or dependencies were imported. Reuse
requires a rights review. A public source licence remains an owner decision.

## E001 · proposed managed host test

Build a console entry point against the candidate server library with no
demo, editor, graphics device, content cooker, account or network service.
Log managed and native dependencies. Register a counting module, start once,
advance exactly 6,000 fixed intervals, stop and dispose. Check total ticks
and reverse teardown order. Repeat with failed startup, a throwing tick,
negative elapsed time and an excessive backlog. Require bounded catch-up,
visible errors and no live workers after shutdown. Repeat on both platforms
before introducing physics, then add one body and inspect native dependencies.

## E002 · first native control

An isolated world owns 264 positions and update counts. A tick adds a value
cycling from 1 to 5 with a per-slot offset. A read-only observer counts visible
positions. A closed-form reference checks every position and count on every
tick. Two fresh runs must agree on final state while visibility changes.
The negative control omits the last slot once in the distant run.

For the managed comparison preserve the starting positions, integer arithmetic,
loop count, observation and validation work. Record cold startup separately
from repeated warm timings, peak process memory, allocation and collection
costs. Alternate run order. Follow with an integrated scene before choosing
a runtime. No engine selection follows from these timings alone.

## Risks to carry forward

- R04 and R10 remain open. A server library without direct renderer references
  still needs clean builds and actual startup on both operating systems.
- R05 and R06 remain open. Test intent validation, authoritative application,
  delivery to another peer and recovery after overflow as one sequence.
- R03 has a synthetic regression check. Repeat with actual AI, collisions,
  persistence and changing relevance before claiming distance independence.
