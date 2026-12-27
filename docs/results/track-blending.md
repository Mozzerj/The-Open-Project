# Wet track blending · 27 December 2026

Bothnia 11 follows the [wet surface review](wet-surfaces.md). The reference
menu remains separate. Choose a fresh free-roam mission after rebuilding.
Keep old packages and saves together with their original builds.

## Implementation in review order

| Phase | Result |
| --- | --- |
| A · 1–10 | Isolated 5327781 and Bothnia 10. Used the same camera scripts, resolution and weather clock. Compared the track from ground level, prone, raised above the road and after traffic. |
| B · 11–20 | Removed stacked lane darkening in the retained-water path. Kept the legacy distance cue for dry profiles. Moisture and water share one darkening factor. |
| C · 21–30 | Shifted road edge and terrain blend weights using the existing relief samples. Kept full coverage at the endpoints. Snow exposes high grains and shallow liquid leaves raised clumps visible. |
| D · 31–40 | Added optional irregular wear. Broader stretches alternate with broken grooves and displaced lips. Terrain contacts and mesh generation use the same cut. Existing sparse compression still records later traffic. |
| E · 41–50 | Baked two drainage values per varied span. Reused the regional reservoir, local depression, packing and shear. Added configurable loss of traction and support on wet, disturbed ground. |
| F · 51–60 | Redistributed the existing three bits of visible water depth towards shallow films. Weighted coverage by the height of exposed grains. Filtered roughness with distance. Direct highlights use shadowed sunlight. |
| G · 61–70 | Expanded four cached static probes from eight to 32 directions. Included tree crowns, solid landmarks and nearby terrain. Shared the result between the surrounding image and optics. |
| H · 71–80 | Combined close grain, parallax and larger material variation. Reused existing texture samples and instanced cover. Adjusted the public winter preset after inspecting the first captures. |
| I · 81–90 | Rejected empty contact corners before material lookups. Tested authoring, weather, traffic, saves, seams, vehicle contacts, mod equivalence and offscreen rendering. Native acceptance remains open. |

## Ownership and costs

See the [authoring fields](../PACKAGES.md#surface-settings). The same
compiler handles official and third-party routes. The two additional
floating-point values cost eight bytes per in-memory road span. A positive
rut variation enables the additional pair in the survey. The centreline
grade estimates drainage at each station. There is no global water grid
at wheel resolution. This approximates water retention without simulating
the movement of liquid between neighbouring ruts.

The regional simulation keeps full water and ice values. The renderer
still approximates mixed ice and water with the dominant phase in each
sample. A packed mod can supply its own relief. Its height affects shading
only. A physical obstruction requires a corresponding change to the bed.

Each renderer retains four small skyline arrays. The additional 24 floats
per probe cost 384 bytes in total and increase the frame uniform by 96 bytes.
The arrays update on crossing 24 m grid boundaries and reset with the forest.
Their world samples approximate the horizon and nearby skyline. They do
not reproduce individual branches, moving vehicles or people. Wet ground
uses a broad approximation of reflected sky instead of rerunning the cloud
noise for each puddle. No additional scene render, screen-space tracing,
quality adaptation or persistent terrain layer was added.

## Simulation checks

- The compiler test checks that adjacent spans agree at a trough and that
  both surrounding outlets drain more readily. Invalid settings are rejected.
- Ten high-slip loads at the spawn test point increased the drag coefficient
  from 0.081 on fresh wet soil to 0.376 on churned wet soil. Drying reduced
  it to 0.043. Full ground frost restored support without deleting the rut.
  This checks a material response. It does not establish a universal vehicle
  bogging threshold or the balance of a long convoy mission.
- The annual 144-cell test measured relative water balance error below
  0.000001. Snow, thaw, checkpoint recovery and LAN baseline tests passed.
- The BTR reversed, resumed forward motion after 63 ticks and completed
  1,500 ticks with 12,000 contacts. The maximum measured clearance was
  0.054 m. Other vehicles still need representative driving tests.
- The sweep visited 262,144 cells and checked 34,816 edge pairs. The
  sampled road bed discrepancy was zero with peak groove depth 83 mm.
  Four edited tiles used 1,232 bytes in the sparse save fixture.

## Rendering checks

The reference was built separately from commit 5327781. Both clients
used GCC C++20 with O1 and assertions disabled, software Vulkan on
llvmpipe LLVM 19.1.7 with four workers, six logical CPUs, 1280 × 720
and 10 km view distance. The [view test](../../tests/forest.cpp) warms
each camera then waits for each of five completed draws. Nine views
give 45 samples per pass. Loading, mission simulation, interactive
presentation and most page preparation are outside the timer.

The first experimental run rose from 266 to 281 ms median and from
486 to 588 ms P95 during other CPU work. We then simplified the reflected
sky, tuned surface thresholds and ran a separate sequence without builds
in parallel. The second version 11 run supplied the same surfaces through
[the packed mod fixture](../../tests/terrain_mod.py). The two reference
runs bracket both candidates. Per-run and pooled figures follow.

| Build | Median | P95 | Worst | PiP median | Ground median |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10 first | 323.23 ms | 615.96 ms | 635.98 ms | 615.96 ms | 312.53 ms |
| 11 official | 350.90 ms | 671.32 ms | 679.30 ms | 637.01 ms | 428.63 ms |
| 11 packed mod | 282.05 ms | 519.76 ms | 548.49 ms | 519.76 ms | 276.01 ms |
| 10 repeat | 288.49 ms | 540.05 ms | 591.01 ms | 540.05 ms | 280.02 ms |
| 10 pooled | 311.54 ms | 567.62 ms | 635.98 ms | 565.33 ms | 298.08 ms |
| 11 pooled | 299.24 ms | 637.01 ms | 679.30 ms | 552.34 ms | 341.85 ms |

The pooled median fell 3.9%, while P95 rose 12.2% and the ground
median rose 14.7%. The two candidate runs varied greatly even though
all 12 images matched exactly. These results leave the performance
budget open. The PiP fixture tracked 42,033,152 page bytes and
18,149,872 upload bytes, slightly below the previous 42,045,440 and
18,153,616. The moving contact fixture retained six tiles and the
same 30,888 save bytes on both versions.

The Vulkan shaders compiled and ran. The OpenGL shaders passed an
offline link check. Native Windows builds, frame pacing during motion,
the 1080p GPU budget, long convoys, actual network play and interactive
OpenGL remain unverified. In the next scheduled hardware comparison,
check sustained turns in the BTR, repeated optics transitions and
ground highlights in motion at fixed quality and time of day.

## Visual review

![Previous and current track, then two other lighting and camera views](track-blending.jpg)

The first two rows show Bothnia 10 on the left and 11 on the right,
first on foot and then from above. The last row shows 11 with the
menu lighting settings on the left and looking in the opposite direction
under mission lighting on the right. All six are game renderer captures.

The grooves break up more and reveal gravel. Standing water catches the
sky along the track, but the foreground remains dark in shade. The
[menu reference](wet-surfaces.jpg) still shows a stronger golden reflection
and more pronounced banks. Changing the lighting alone does not recreate
its terrain or viewing angle. Keep the menu until visual acceptance.
