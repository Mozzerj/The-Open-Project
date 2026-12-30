# Menu scenes

[Winter Convoy](../assets/maps/bothnia/missions/convoy/definition.json) is the default.
The [shared package guide](CONTENT_STANDARD.md) covers source editing, builds and validation.

## Night lighting

Use the same environment definition as a playable mission. Set `calendar_year`,
`calendar_month` and `calendar_day` for lunar motion. Mission `hour` is local
mean solar time. `hours_per_second` advances the calendar, including across
midnight. Zero holds the sky still. Without a calendar the moon is absent.

| Environment field | Range | Default |
| --- | --- | --- |
| `latitude_deg` | −90 to 90, north positive | 0 |
| `longitude_deg` | −180 to 180, east positive | 0 |
| `moon_gain` | 0 to 4, zero disables the moon | 1 |

These fields require a calendar. `azimuth_rad` rotates the sky relative to
the map. The brighter the lunar phase and the higher its altitude, the
stronger the light. The greater of environment overcast and local front
cover attenuates it. The existing seasonal daylight schedule still governs
twilight. The lunar orbit is an approximation for gameplay.

Winter Convoy inherits Bothnia’s 60.2° N, 20.4° E location. Its January 7
evening uses a waxing moon. Set the date to January 18 at the same hour
in a local copy to compare a moon below the horizon. Headlights and flares
remain independent of the moon.


## Winter Convoy

Winter Convoy is the default after building the game. The Bothnia
package defines a 13-second scene on Meridia. Its [manifest](../assets/maps/bothnia/package.json)
inherits a map and the public background preset. Its [script](../assets/scripts/winter_convoy.js)
drives two uncrewed carriers away from a fixed rear camera. Four bursts
from one off-screen PKM-style source alternate between vehicles. The
synthesised report uses the ordinary shot volume, distance and echo path.
Every third bullet starting with the first carries a visible tracer. Both stock examples use
the threshold hull damage provider to keep the vehicles mobile. Select
`provider.vehicle_damage` = `components` to let individual parts fail.

The camera requests terrain through Landscape. This shot requests 650 m
of visible scenery. Map collision, driving and AI use the full mission
world independently of visual detail. The first visible pages get up to
three seconds of warm-up on the existing loader. Remaining pages stream
normally. The menu holds a single local RangeState. Each wrap creates a
fresh state and VM, keeping immutable assets and the renderer. The loader
and live scene retire before gameplay. There is no replay or replay cache.

Old six-field background.ini files with Random follow the packaged default.
A named scene, live and motion switches, and other preferences are preserved.
Selecting Random again saves it explicitly with a v2 marker.

Home shows a loading message while the still covers startup. If a live
mission fails, the Windows warning names the scene, step and error. Details
append to build/menu.log under the game directory when writable. Toggle
Live scene off and on to retry, or choose a different scene in Settings.

## Winter Ambush

The 20-second winter_track loop starts with the carrier behind the camera.
It drives forwards past the viewer. The flare rises at 4.6 s, fire starts at
6.59 s, braking starts at 6.85 s and reverse is requested at 10 s. The rear
lights brighten under braking. The fallback is a packaged still.

The Windows player uses one full-window label layout for Home, Play, Content,
Settings and Loading. Home and Settings can run over the live scene. Play
and Content pause the scene and audio and composite over the retained image.
Loading uses the selected still once available, freeing the renderer for play.
The still and live paths share typography, selection colours and input bounds.
The separate Creator tool continues to open from Home.
Settings saves the choice in background.ini. Defaults are the mission ID from assets/default-background.txt,
live playback, motion on, 83% per dimension, 60 updates/s and 30%
ambience. The sheet of controls stays at window resolution. Turn Live scene
off for the still alone. Disable Motion to hold the current live pose. The global
mute also silences the menu. Returning from a browser resumes the same view. Switching scenes or launching a mission releases it.
Only the loader prepares the first view. Normal live ticks run while visible.
The UI caps elapsed time at 50 ms per update to avoid catch-up bursts.
Saved rate choices take precedence. No network, campaign or progress writes.

## Authoring a background mission

Start with [the manifest](../assets/package.json) and
[Winter Ambush](../assets/scripts/winter_ambush.js). Use an enabled local
package with a unique ID. Put this manifest and a watch.js file together.

```json
{
  "id":"watch","version":"1","requires":{"core":"1"},
  "definitions":{
    "program":{"kind":"resource","path":"watch.js"},
    "dawn":{"preset":"core.winter_track","name":"Daybreak","hour":7,
            "script":"watch.program","burst.01":"","burst.02":"","burst.03":""}
  }
}
```

```js
mission.onStart(() => {
    mission.camera(-3, 1.6, 0, 0.13, -0.05);
    mission.drive(0, 0, 1);
    mission.after(1, () => mission.drive(0.4, 0, 0));
    mission.after(6, () => mission.drive(0, 0, 1));
});
```

Reload packages and select watch.dawn in Settings. Replace the preview
resource with a matching still. Old menu_scene records and standalone track()
scripts need migration. Inherit the new mission preset, move world properties
to a world record, lighting to an environment and use mission callbacks for
the camera and driver. The source files are never converted in place.

- Set `background` to true, `campaign_slots` to false and `network_slots`
  to an empty string. Choose a normal world, roster, environment and
  script. A background stays out of Play. Use `actors` to enable its roster.
- Set `loop_s` between 1 and 60. The sandbox uses normal 100 Hz mission
  timers. Legacy `record_s` and `still_s` no longer control live playback.
- Set `mission.camera(x,y,z,yaw,pitch)` on start. Coordinates are metres,
  angles are radians. A later call cuts to the new pose. For a vehicle
  without a driver use `mission.drive(pedal,steering,brake,vehicle=0)` at start and
  on changes. The optional fourth argument is the zero-based placement
  index. Occupied driving controls take priority. Use 0–1 throttle or −1 for reverse, −1 to 1 steering and
  0–1 brake. Camera and direct drive require a background host.
- Optional track.light, track.lamps, track.motor and track.wind use seconds
  and a fraction. Start at zero and increase up to 64 keys. The older
  track.person poses a decorative figure. Use roster IDs for actual AI.

## Shared crew and route commands

These commands work in normal missions and background missions. Use
`mission.seat(actor, vehicle, seat)` at startup with a persistent roster ID
and zero-based vehicle and seat indices. The primary vehicle comes first,
followed by the sorted named placements. A duplicate or invalid seat fails.
For later boarding use the normal character interactions.

`mission.vehicleRoute(actor, [[x,z], ...], speed, leader = 0, gap = 4)`
orders a driver along 1–64 local world points. Use signed target m/s,
a leading driver's roster ID and clearance in metres. A new order replaces
the previous route. Reverse uses the normal reverse pedal. The controller
slows at the end and brakes for obstacles. The leader governs spacing.
Each follower needs its own points. A missing leader stops the follower.
Explicit controls take precedence. Use `mission.patrol`, `move` and `hold`
for foot orders. These are waypoint controls with braking. They do not
plan detours, navigate arbitrary road networks or choose combat targets.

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
  speed_mps for travel and a streak emitter for the tracer. Choose
  `report` of `rifle` (default) or `machine_gun`. Set `tracer_every`
  from 1 to 32 for the spacing between tracers. The default is 1.
  Non-tracer rounds still collide and cause damage. Set tick to the
  first launch and interval_ticks to the spacing. Both use 100 ticks/s.
  Optional vehicle selects a zero-based fleet index. Each XYZ triple in aim is a vehicle-local target in metres. Positive Z
  points forward. The regular projectile integrator tests the vehicle and road
  at 100 Hz until contact or expiry. Gravity and the body's actual movement
  can shift the hit time. Impacts emit sounds and effects without persistent
  damage. Decorative foliage does not intercept shots.
- Set volume from 0 to 2 and echo_m from 0 to 500 for the extra reflected
  sound path. Zero disables the echo. The regular mixer handles stereo
  location, propagation delay, air absorption and impact sounds.
- Up to eight groups of 32 shots are supported. Malformed coordinates,
  incomplete triples and out-of-loop launch times fail loading. Keep
  simultaneous voices and lights within the mixer and renderer budgets.
  Leave time for the final sounds and trails before wrapping.

Moving cameras, vehicles, people and changing lights require redraws.
Hover changes can reuse the last full image between live frames. A separate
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

## Historical Winter Ambush verification before live simulation · 27 December 2026

Use `build/menu_vulkan 1920 1 capture 0 5.85 6.84 8.05 8.19 12.3 19 20`
to capture the loop in increasing time order. Frame numbers start at zero in
build/shot-*.ppm. Frame 4 supplies the still. The player never runs this tool.

### Mission recorder versus 290ae65

Two local runs per version, 640×360, GCC -O1, Mesa llvmpipe LLVM 19.1.7.
Same eight sample times listed above. For the five lit samples per run the
median waited render time was 362.7 ms before and 353.0 ms after. Readiness
ranged from 2.34–2.89 s before and 2.35–2.41 s after. Peak process RSS was
473–474 MiB before and 474–490 MiB after. These short software-renderer runs
do not establish a hardware speedup. The 1080p impact used 72 calls in both
versions, with 1,083,482 and 1,083,484 triangles respectively. The new loop
retained seven contacts from eleven rounds. Compare 14.05 s for the smooth
track under headlights. Mesh silhouettes and angular stones are unchanged.

### Previous input recording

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
