# Menu scenes

The Windows player presents Home and Settings over the selected background.
Settings saves the choice in background.ini. Defaults are a random enabled
scene, live playback, motion on, 83% per dimension, 30 updates/s and 30%
ambience. The sheet of controls stays at window resolution. Turn Live scene
off for the still alone. Disable Motion to hold a live frame. The global
mute also silences the menu. Play and Content suspend playback. Returning
resumes the same view. Switching scenes or launching a mission releases it.
No preview owns a session, mission scripts, save, AI or vehicle simulation.

## Authoring

Copy winter_track from [the stock manifest](../assets/package.json) into the
definitions of a normal local package. Use a distinct ID, declare the core
dependency for borrowed resources and enable the package in Content. Reload
packages and select the ID in Settings. A scene uses the same record links
as other package definitions. Use a resource for the preview (WIC-readable,
up to 4096 pixels per dimension), terrain atlas and tree set. Omit vehicle
and track.vehicle for an empty road. The included JPEG is a Vulkan frame
without UI. No frame readback runs during normal menu playback.

This first environment is a bounded track preset. Its surface is presentation
geometry, independent of a playable map. Trees, tyre placement and vegetation
sample the same height function. Road width is a half-width in metres.
The seed controls distribution. Extent spans 32–160 m forward. Snow, wind,
overcast and idle are fractions. Flakes are limited to 4096. The optional
overcast field on game environments also enables the cloud shader. The
stock scenery does not alter Meridia, gameplay contact or persistent ruts.

Tracks are whitespace-separated keys in seconds. Start at zero, increase
strictly and stay within loop_s. A maximum of 64 keys per track is allowed.
Camera, vehicle and person keys use time, x, y, z, yaw and pitch in metres
and radians. The person uses a root position and yaw. The vehicle uses a
body position. Its wheels follow the terrain. Light multiplies exposure.
Wind and motor drive audio, motor also controls exhaust. These three tracks
use time and a fraction. Playback interpolates linearly, holds the last key
then wraps. Repeat the opening pose at the end for a seamless moving shot.

An optional sequence resource links a local JavaScript file. It runs once
in a separate QuickJS context with no game or host bindings. It emits keys
that replace matching tracks, with the same validation. Limits are 64 KiB
of source and output each, 8 MiB heap and a 100 ms interrupt deadline.

```js
track("motor", [[0, .4], [50, .65], [100, .4]])
track("wind", [[0, .2], [60, .5], [100, .2]])
```

Moving cameras, moving vehicles, people or changing light require full scene
updates. Prefer fixed views and ambient changes. The stock scene retains
opaque colour and depth and updates only particles and resolve. A separate
composition pass combines the cached UI and background. The menu owns the
device across sessions. Only one renderer uses it at a time. A still covers
worker preparation and scene failure. Check build/menu.log for errors.

## Checks and rollback

Run python tests/build.py --vulkan for the headless check. Run
build/menu_vulkan 1920 31 for a 1080p capture in build/menu.ppm and
30 ambient frames. Append scripted to exercise a moving person and changing
exposure. The test checks cancellation, script interruption, loop and pause,
UI placement and, for a fixed view, byte equality against a fresh draw.
Use the same compiler, shader outputs, driver and resolution for comparisons.

On Windows, build with Build.bat, open the game, switch Live scene off and
on, change scale, switch away and return, then start and leave a mission.
Check that labels remain sharp, ambient audio stops in the browser and
there is no stale frame on return. Try Play during preparation as well.
For recovery set the fifth field of background.ini to 0 with the game closed.
Disable a faulty local package through Content. Existing saves are unaffected.

## Implementation evidence · 26 December 2026

Baseline 6539292 used a painted native menu with no live background.
The source catalogue alone took 10.89–12.81 ms across three Linux loads.
This excludes the Windows window, installed map bake, GPU startup and WIC
decoding. There was no equivalent live frame in that build.

The RmlUi 6.1 probe in tests/menu_layout_probe.cpp measured about 2.2 µs
per idle layout/dispatch and 8.0 µs while moving selection over 1,000 updates
each with a no-op render interface. It produced 600 geometry compilations
during movement. This does not measure GPU text quality or an integrated
backend. The player keeps native text in a cached sheet for these two pages.
No new UI dependency ships. Larger UI work still needs a backend decision.

Linux, GCC C++20 -O2, Mesa llvmpipe LLVM 19.1.7, 1920×1080 offscreen,
stock scene, 1,045 trees. With the same particles and camera, a warmed
full redraw took 1,078 ms for 1,373,502 triangles. Retaining opaque colour
and depth reduced the background update to 929 triangles in two calls.
The last update matched the redraw byte for byte. Across 30 updates with
a wait per frame, median was 35.28 ms, p95 85.16 ms and maximum 222.57 ms.
These exclude the separate label composition, OS presentation and sound.
First ready took 5.69 s on this run. Peak process RSS including the software
driver and capture was 645,964 KiB. Shader compilation and scheduling vary.
Do not extrapolate FPS or VRAM on a desktop GPU from these numbers.

The offscreen test also verified native overlay orientation and reuse at
a different resolution, the dynamic character path, interrupted JavaScript
and worker cancellation. The development capture matched the optimised
first frame exactly before JPEG encoding. Package and benchmark helper
checks passed. A Windows cross-target syntax pass used Zig Clang, libc++
and a declaration shim for floating-point from_chars. Native MSVC, WIC,
XAudio2, window composition, repeated session handover, timing on target
hardware and sustained memory remain unverified.

The full Linux Vulkan graphics regression passed, including headless
presentation, resize, lighting, foliage, optics and flight. The baseline
took 88.69 s and 1,065,924 KiB peak RSS. The first changed run took
94.09 s and 1,053,784 KiB. With the final shader it took 111.35 s and
989,960 KiB. The last wall time is 25.6% higher than baseline. This is
a potential regression requiring isolation, including shader compilation,
machine load and the added near-ground texture sample. The suite does
not exercise menu playback. Do not claim a gameplay performance gain.
