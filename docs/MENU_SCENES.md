# Menu scenes

## Winter Ambush

The 20-second winter_track loop starts with the carrier behind the camera.
It drives forwards past the viewer. The flare rises at 4.6 s, fire starts at
6.59 s, braking starts at 6.85 s and reverse is requested at 10 s. The rear
lights brighten under braking. The still uses the 8.19 s impact.

The Windows player uses one full-window label layout for Home, Play, Content,
Settings and Loading. Home and Settings can run over the live scene. Play
and Content pause the scene and audio and composite over the retained image.
Loading uses the selected still once available, freeing the renderer for play.
The still and live paths share typography, selection colours and input bounds.
The separate Creator tool continues to open from Home.
Settings saves the choice in background.ini. Defaults are a random enabled
scene, live playback, motion on, 83% per dimension, 30 updates/s and 30%
ambience. The sheet of controls stays at window resolution. Turn Live scene
off for the still alone. Disable Motion to hold the authored still_s pose. The global
mute also silences the menu. Returning from a browser resumes the same view. Switching scenes or launching a mission releases it.
No preview owns a session, mission scripts, save or AI.

## Authoring

Copy winter_track from [the stock manifest](../assets/package.json) into the
definitions of a normal local package. Use a distinct ID, declare the core
dependency for borrowed resources and enable the package in Content. Reload
packages and select the ID in Settings. A scene uses the same record links
as other package definitions. Use a resource for the preview (WIC-readable,
up to 4096 pixels per dimension), terrain atlas and tree set. For an empty road omit the vehicle, its tracks, tail and bursts. The included JPEG is a Vulkan frame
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

### Recorded driving

Set one track.vehicle key for the spawn, with the chassis facing local +Z.
Give track.drive two to 64 rows of four values. These can also come from
the same sequence script as any other track.

| Value | Meaning |
|---|---|
| Seconds | Start at zero. Use distinct 10 ms ticks up to the lesser of 60 s and loop_s. |
| Pedal | 0 to 1 for throttle, or −1 to hold the standard reverse control |
| Steering | −1 to 1 |
| Brake | 0 to 1 |

Hold each input until the next row. The last row ends recording and its pose
holds until the loop restarts. Allow time to settle, stop and clear the camera.
For example, this starts on the brake, drives straight and stops.

```js
track("drive", [[0,0,0,1],[1,.4,0,0],[4,0,0,1],[6,0,0,1]])
```

The loader starts the selected vehicle with closed doors and releases the
parking brake. VehiclePhysics steps at 100 Hz on the track triangles, including
the shoulders and an 18 m run-up behind the camera. Stay on the track.
Trees, loose scenery and the appearance of snow and mud supply no obstacle
or soft-soil simulation here. No mission or persistent map is loaded.
Wheel motion, suspension and steering replay from the same samples used to
locate the body for impact tests. Recheck the drive after changing the chassis,
terrain or solver. Without track.drive, ordinary pose tracks still work.

Optional track.lamps scales headlamp and rear lamp power. Link tail to a
streak emitter and set tail_x, tail_y, tail_z in local metres, mirrored at
±X. Set brake_gain from 1 to 10. Set exhaust_x, exhaust_y, exhaust_z to
the outlet. Recorded RPM scales the motor envelope for audio and exhaust.

An optional sequence resource links a local JavaScript file. It runs once
in a separate QuickJS context with no game or host bindings. It emits keys
that replace matching tracks, with the same validation. Limits are 64 KiB
of source and output each, 8 MiB heap and a 100 ms interrupt deadline.

```js
track("motor", [[0, .4], [50, .65], [100, .4]])
track("wind", [[0, .2], [60, .5], [100, .2]])
```

## Timed lighting and fire

A mod can inherit the stock example. Put the following in a local package
manifest. Enable it through Content and choose patrol.watch under Scene.

```json
{
  "id":"patrol","version":"1","requires":{"core":"1"},
  "definitions":{
    "short":{"preset":"core.incoming","tick":815,"aim":"0 0.4 1  0 3 0"},
    "watch":{"preset":"core.winter_track","name":"Watch",
             "burst.01":"patrol.short","burst.02":"","burst.03":"","still_s":8.19}
  }
}
```

Re-export the still and replace the preview link if the composition changes.
These fields use the same catalogue compiler as the stock scene.

- Set headlights to use the selected vehicle's lamps. Bind effects and audio
  as a pair to use the public emitter, impact material and spatial sound profiles.
  Use wind_x and wind_z in m/s for drift. The wind track sets ambient sound.
- Each flare.* links a normal flare_launch. With flare_shadows enabled at
  night the dominant flare can borrow the directional shadow cascades.
  Its shadow direction is parallel across the shot. Actual light falloff
  uses position and range. This is a distant-light approximation.
- Each burst.* links a scene_burst. Use world x, y, z for the source,
  speed_mps for travel and a streak emitter for the tracer. Set tick to the
  first target arrival and interval_ticks to the spacing. Both use 100 ticks/s.
  Each XYZ triple in aim is a vehicle-local target in metres. Positive Z
  points forward. One ray per round at load time tests the vehicle's shape
  at arrival. A miss continues 20 m. Choose clear lines of fire as scenery
  only occludes the rendered streak. No ballistics, AI, damage or saves run.
- Set volume from 0 to 2 and echo_m from 0 to 500 for the extra reflected
  sound path. Zero disables the echo. The regular mixer handles stereo
  location, propagation delay, air absorption and impact sounds.
- Up to eight groups of 32 shots are supported. Malformed coordinates,
  incomplete triples and out-of-loop arrival times fail loading. Keep
  simultaneous voices and lights within the mixer and renderer budgets.
  Leave time for the final sounds and trails before wrapping.

Moving cameras, vehicles, people and changing lights require redraws.
When the camera, vehicle, exposure and lighting settle the scene retains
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

## Winter Ambush verification · 27 December 2026

Use `build/menu_vulkan 1920 1 capture 0 5.85 6.84 8.05 8.19 12.3 19 20`
to capture the loop in increasing time order. Frame numbers start at zero in
build/shot-*.ppm. Frame 4 supplies the still. The player never runs this tool.

On the recorded drive based on adf22a2, the Linux GCC -O1 scene constructor
including scenery and physics took 266 ms in one local run before renderer
startup. The 1,601 samples used 710,844 bytes of vector storage. At 8 s the
vehicle was at Z −14.0 m with eight wheel contacts, returning to Z +7.2 m
at 16 s. Seven of eleven rounds hit. The opening and wrap matched byte for
byte at 1080p on llvmpipe. The impact at 8.19 s submitted 1,083,482 triangles
in 72 draws. Expect full redraws during the drive and flare. The earlier
cached idle cost below does not represent these frames.

### Previous pose-driven composition

The first Linux check compared the earlier dusk package at 1559307 against
the new menu integrated with vehicle revision 46e7814. GCC 14.2, C++20 -O1,
shared EPYC 9V74, Vulkan llvmpipe LLVM 19.1.7. At 640×360 the seven cached
updates after startup retained 929 triangles and two draws in both scenes.
Median waited time was 8.92 ms before and 4.79 ms after. The runs shared
hardware with other jobs. These timings cannot establish a speedup.

| 1080p offscreen frame | Submitted triangles | Draws |
|---|---:|---:|
| Quiet cached loop | 929 | 2 |
| Moving carrier before flare | 433,794 | 29 |
| Flare at 26 s | 1,067,732 | 71 |
| Impacts at 29.39 s | 1,067,032 | 74 |

Full motion is substantially more expensive than the former stationary
composition. Skipping the two unused night shadow passes reduced the
pre-flare moving frame from 1,126,942 to 433,794 submitted triangles.
Moving flare shadows still require caster work. The menu uses the player's
fixed background resolution and update rate. Native GPU timings, MSVC,
WIC, XAudio2, focus changes and sustained Windows playback remain unverified.

## Historical evidence · 26 December 2026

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
