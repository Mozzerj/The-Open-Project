# Reverse release and forward selection · 27 December 2026

## Cause and decision

In ce3a9bb the shared driver controls used a 32-tick hold below 0.25 m/s in both directions. Releasing forward partway through that hold cancelled the request. The manual reverse gear in the Jolt adapter kept full clutch friction every tick, even with zero throttle. Idle engine speed could pull the vehicle backwards again. Changing only the timer would still leave the clutch engaged on early release.

Keep the reverse-entry hold so normal braking does not immediately request reverse. Open the reverse clutch when the reverse pedal is released or forward braking begins. Holding forward selects drive at the existing safe speed. Releasing early allows coasting. No queued acceleration or automatic parking brake.

Jolt's automatic shift latency can also keep first gear engaged after a short forward tap. With no throttle in first, compare signed road speed to idle speed using the existing wheel radius, gearing, final drive and low range. Disengage below that speed. Higher-speed forward engine braking remains available. This adds no wheel queries, new configuration, persistent state or allocation. Stock and mod wheels and tracks use the same adapter.

## Reproduction

Use the packaged Meridia bothnia.explore benchmark. Settle for 300 ticks, board through tick 350, hold S for 250 ticks, hold W for 72 ticks, then release both for 400 ticks at 100 Hz. Record gear, signed speed and position along the spawn road. The starting road points along positive Z.

| Four seconds after release | Original | Fixed |
|---|---:|---:|
| Net displacement along Z | −1.454 m | +0.017 m |
| Signed final speed | −0.525 m/s | −0.004 m/s |
| Gear | Reverse | Neutral |

With W held for 250 ticks, forward speed reached 2.21 m/s. The handling regression fails on the previous adapter with the reverse clutch engaged. It now checks both chassis fixtures, a brief forward tap, subsequent acceleration, parked restraint and unbraked downhill rolling. The component test also checks a custom ten-wheel tracked tractor pulling two trailers. The shared package and range suites passed.

## Performance check

Three repeat runs per revision of tests/acceptance/activation.cpp with the staged two-vehicle mission on the shared Linux host, pinned to one CPU. Median of per-run percentiles in ms per simulation tick. The runs before reverse retained the same suspension and ground signatures. Reverse travel changed from 6.588 to 6.607 m as the clutch now waits for actual pedal demand after the selector changes.

| Phase | Old p50 | New p50 | Old p95 | New p95 | Old p99 | New p99 |
|---|---:|---:|---:|---:|---:|---:|
| Drive | 2.424 | 2.388 | 3.890 | 3.155 | 14.861 | 7.702 |
| Coast | 2.474 | 2.471 | 3.191 | 5.538 | 8.060 | 13.728 |
| Brake | 2.120 | 2.148 | 2.682 | 2.769 | 3.504 | 15.061 |
| Reverse | 2.504 | 2.363 | 6.848 | 2.758 | 15.690 | 5.716 |

Typical costs were similar. Coast and brake tails increased. An earlier concurrent run also had an isolated 261 ms braking tick. Timing varies on this shared host. Check frame pacing during coasting and braking on Windows before qualifying hardware performance.

Dedicated LAN 12 loopback passed both normally and with packet loss, including reconnects and modded handover.
