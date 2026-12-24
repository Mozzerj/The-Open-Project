# Finland 01 · Launcher 31 · Mobility and frame delivery

The owner approved the twenty-stage pass covering measurement, presentation,
vehicle contact, soil response, verification and the Windows harness. The
master design retains automatic operation, load-sensitive mobility and the
100 Hz simulation. [Simulation](../architecture/SIMULATION.md) still owns
ground and occupants. [Presentation](../architecture/PRESENTATION.md)
consumes the result. No renderer setting changes the physics timestep.

## 1–7 · Frame delivery

The owner's Launcher 30 1080p RTX 3060 Ti capture at commit 500cf54 is the
Windows baseline. The subsequent packaging commit 0add769 retained that
engine. Track frames 977–4176 averaged 9.91 ms through present, P99 18.40 ms.
203 of 3,200 exceeded 16.67 ms. Their mean fence wait was 12.01 ms against
3.55 ms on the other frames. Simulation averaged 3.61 versus 3.80 ms.
The application sometimes submitted frames in alternating short and long
intervals. This evidence cannot establish what the monitor displayed.

The previous launcher always chose FIFO. Compare the same camera sweep
using FIFO, Mailbox and Immediate when supported, then bypass presentation
to measure the workload without the final blit or display queue. Use two
fenced slots and request at least three swapchain images where allowed.
Prefer Mailbox in play with a 120 Hz software ceiling. FIFO is the fallback
and relies on its own pacing. Immediate is diagnostic only. These are
provisional choices pending Windows results. Mailbox may discard intermediate
frames and increase power use.

- [Khronos present modes](https://docs.vulkan.org/refpages/latest/refpages/source/VkPresentModeKHR.html)
  define the queueing and tearing trade-offs. An accepted presentation
  request does not guarantee that the image reached the screen.
- [Khronos presentation history](https://docs.vulkan.org/refpages/latest/refpages/source/VkPastPresentationTimingGOOGLE.html)
  supplies asynchronous actual display timestamps on compatible drivers.
  Log the source frame, interval, delay beyond earliest presentation and
  margin when available. Unreported images are unknown. Delay is not
  end-to-end input latency. For independent validation compare displayed
  and presented intervals using [PresentMon](https://github.com/GameTechDev/PresentMon).
- Keep fence wait separate from timestamp retirement, image acquisition,
  submission and the present call. GPU samples refer to the earlier
  gpuFrame. Measure whole-phase throughput separately from per-frame work.
  The Linux headless driver offered FIFO and Mailbox with no display history.
  Refresh rate, Immediate, real display cadence and user-perceived latency
  require the [Windows run](../WINDOWS.md#automatic-benchmark).

## 8–18 · Mobility

Run the same boarding sequence on untouched Finland soil. The driver
aims six metres ahead, targeting 6 m/s. Each run ends at z = 170 m, after
68 simulated seconds, or after three seconds continuously below 0.3 m/s
once the four-second launch period has passed. No track classification
was edited in the game. The ordinary control replaces deep patches with
mud in a test scene only.

| Mode | Drivetrain settings | Launcher 30 mixed track | Launcher 31 finish |
| ---: | --- | --- | ---: |
| 0 | Standard | Bogged at z −78.3 m | 58.25 s |
| 1 | Low | Bogged at z −99.8 m | 57.84 s |
| 2 | Reduced pressure | Bogged at z −97.9 m | 58.26 s |
| 3 | Low and reduced pressure | Bogged at z 72.5 m | 57.59 s |
| 4 | Lock | Bogged at z −120.4 m | 58.28 s |
| 5 | Low and lock | Bogged at z −98.8 m | 57.64 s |
| 6 | Reduced pressure and lock | Bogged at z −102.1 m | 58.28 s |
| 7 | All three | z 164.0 m after 68 s | 57.63 s |

On ordinary mud alone the default vehicle previously bogged at z −56.6 m.
It now reaches the end in 58.22 s. These are scripted Linux results. The
speed target limits differences on the move. Try manual starts in ruts and
repeated passes before judging the useful range of each setting.

### Implementation choices

- Wheel forces use the contacted heightfield, position and load. Rolling
  resistance uses the previous completed contact before advancing the
  solver. Slip uses relative velocity at the point of contact. Ground slope,
  vehicle rotation and moving support can change it. A separate rigid
  support does not leave wheel ruts in soil underneath.
- Wheel inertia uses a cylinder approximation. Springs use dry mass per
  wheel and 115 mm nominal static sag. Jolt distributes the actual loads
  with the current centre of mass. The tyre pressure setting changes the
  footprint, bounded relative to radius. The model's nominal pressures,
  wheel masses and soil coefficients are tuning assumptions.
- The shared soil model uses patch pressure, moisture, packing, accumulated
  sliding and the remaining deformable layer. Packing increases support.
  Shearing wet material reduces it. The same saved node format stores
  permanent depth, packing and churn. Footprint and sliding object loads
  use the same soil response. No controller receives a traction bonus.
- [Project Chrono's terrain model](https://api.projectchrono.org/development/structchrono_1_1vehicle_1_1_s_c_m_deformable_terrain_1_1_node_info.html)
  separates pressure, sinkage and shear. [Instrumented tyre experiments](https://doi.org/10.1016/j.jterra.2014.09.003)
  support evaluating pressure and load together. We use a smaller empirical
  model, without an additional solver or a claim of measured vehicle fidelity.
- In [Jolt 5.3.0](https://github.com/jrouwe/JoltPhysics/tree/v5.3.0/Jolt/Physics/Vehicle)
  wheel slip already inhibits upshifts. RPM can prevent a downshift during
  a stall. After 45 consecutive ticks under power at low speed with at
  least two spinning contacts, request one lower forward gear. Braking,
  reversing or clutch disengagement resets the counter. The lock control
  uses progressive limited-slip torque redistribution, not a mechanical
  axle constraint. Three hull samples use each model's underbody dimensions.

## 19–20 · Verification and trade-offs

Run `python tests/build.py --mobility` to exercise the default ordinary,
default mixed and assisted mixed cases. Run the resulting mobility executable
with mode 0–7 to repeat a row. The existing deep pit test still traps the
4×4. The largest depression was 478 mm empty and 495 mm loaded. Other
checks cover boot prints from a player and an ordered guard, object settlement,
soil persistence, automatic controls, AI, replay, and shear versus compaction.

In a separate Linux comparison, both builds ran 5,600 drive ticks with all
aids, the same control algorithm and a terrain view update every other tick.
Two runs per build in old/new/new/old order gave these means.

| Diagnostic | Launcher 30 | Launcher 31 |
| --- | ---: | ---: |
| Simulation CPU wall time per tick | 2.56 ms | 2.99 ms |
| Terrain view per update | 0.61 ms | 0.67 ms |
| All wheels in contact after 400 ticks | 36.0% | 92.8% |
| End z | 116.16 m | 160.21 m |

Different paths and other builds running in parallel limit timing precision.
The new run covers more ground and processes more contacts. Report the
extra work alongside mobility improvements. These measurements cannot
establish a Windows FPS gain or a frame latency target.

## Verification

The Linux render and Vulkan suite passed. A reduced offscreen and
presentation smoke run on software Vulkan exercised FIFO and Mailbox and
verified the five-file benchmark ZIP with no validation errors. Windows
Vulkan and OpenGL builds cross-compiled with MinGW. Native Windows display
timing, Immediate mode and frame-rate targets still need a hardware run.
