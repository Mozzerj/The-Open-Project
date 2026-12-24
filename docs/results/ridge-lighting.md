# Ridge lighting trial · launcher 23

The range is the acceptance scene. Keep Finland, winter assets and the BTR-80
on hold until the owner checks motion and lighting on the affected Windows GPU.

## Scope and evidence

The owner approved steps 1–10. Master v0.3 sections 1, 2 and 8, correction
C03 and the [world](../architecture/WORLD.md) and
[presentation](../architecture/PRESENTATION.md) boundaries apply. The
mission provides time at the last completed tick. Drawing, camera movement,
exposure and shadow coverage never change simulation, collision or soil.

1. **Isolation.** Run the same 640 × 360 test before play on WGL and as a
   required check on EGL. Hold a wall and ground fixed. Compare a plain
   surface, concrete and mud. Cross the old shadow origin boundary at
   z = 16 by 0.2 mm. Count red-channel changes of at least three codes
   inside the crop. Reproject 4,096 fixed ground locations into two views
   0.22 radians apart and take the mean absolute red difference. This
   includes pixel resampling error. It cannot identify every source of
   perceived motion. Even the plain floor showed a large discontinuity.
2. **Filtering.** Keep the eight existing maps, world coordinates and
   trilinear mipmaps. Compute gradients before material selection and
   widen the footprint by 1.8×. A trial with 8× anisotropy and a 1.35×
   footprint raised the mud error to 1.370 on llvmpipe. The selected
   setting trades some distant sharpness for stability. Integrate the
   72 mm grey paint across pixel footprints on both sides of its edge.
   Yellow paint retains separate geometry. Compare
   [anisotropic filtering](https://learn.microsoft.com/en-gb/windows/uwp/graphics-concepts/anisotropic-texture-filtering).
3. **Linear light.** Decode authored base colour after sampling, add
   illumination in RGBA16F, resolve once with fixed exposure, a smooth
   highlight shoulder and sRGB encoding. Both optical projections share
   that target. Reticles, inventory and prompts remain display referred.
   The colour atlas still filters encoded source bytes. Legacy effects
   retain artistic intensity values. See [HDR](https://learnopengl.com/Advanced-Lighting/HDR).
4. **Shadows.** Two 1536² depth layers span 48 and 320 metres. Snap each
   centre in light space, fix depth origin, correct filter taps for
   receiver slope and blend at the edges. Camera yaw never changes the
   grid. Moving casters and sun changes refresh both layers. See
   [Microsoft's stable projection guidance](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps)
   and [cascade filtering](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps).
5. **Materials.** Direct light uses GGX, Smith masking and Schlick Fresnel.
   Roughness presets cover ice, mud, paint, rubber and matte surfaces.
   No measured material scans, metal maps or reflection probes.
   [Filament](https://google.github.io/filament/Filament.html) informed
   the separation of diffuse colour, specular response and exposure.
6. **Sky and time.** Default noon is repeatable. The optional dusk grid
   begins at 17 solar hours and advances one hour per 90 simulation
   seconds. Use an idealised equinox path and approximate extinction,
   Rayleigh and forward aerosol scattering. The path is not calibrated
   for Finland. See [Bruneton's atmosphere reference](https://ebruneton.github.io/precomputed_atmospheric_scattering/atmosphere/functions.glsl.html).
7. **Ambient.** Integrate a broad upper hemisphere from horizon and zenith
   colours. Estimate ground return in the lower hemisphere. Smoke consumes
   the same solar light. This approximation can overlight enclosed spaces.
8. **Local light.** Keep existing shed and transient lights. The running
   truck supplies two downward-aimed beams from its body transform, including
   for an external viewer. Beams have a finite range and inverse-square
   falloff with a near-field limit. Local sources do not cast shadows and
   can leak through walls.
9. **Air.** Apply exponential height fog and sample sunlight visibility at
   eight positions through the first 96 m of the view ray at low sun.
   No temporal jitter or history buffer. Thin shafts can be missed.
10. **Acceptance.** Run `python3 tests/build.py --render` on Linux and
    [the Windows drill](../WINDOWS.md#lighting-and-motion) on the target.
    The graphics test also requires a genuine blocker shadow, a uniform
    clear floor, moving caster removal, optical agreement and repeatability.

## Linux measurements

Mesa 25.0.7 llvmpipe, same camera and sample points before and after.

| Surface | Boundary pixels before → after | Turn mean before → after |
| --- | ---: | ---: |
| Plain | 421 → 1 | 0.009 → 0.026 |
| Concrete | 373 → 1 | 0.114 → 0.076 |
| Mud | 138 → 1 | 0.782 → 0.407 |

The wall sample rose from 61 to 67. The survey stripe measured 82.5 and
82.1 against 72 beside it. The road measured 117 at noon, 84 at half
exposure, 65 at 17.5 hours, 5 at night and 221 at night with headlights.
These are red codes out of 255. Returning to noon reproduced 117.

The two depth maps cost about 18 MiB with four-byte depth storage,
compared with 16 MiB before. HDR colour and depth add about 23.7 MiB at
1920 × 1080. The second shadow pass and full-screen resolve add GPU work.
Software rendering does not establish native frame cost or reproduce the
reported Windows darkness. Collect the log and inspect motion before
closing those issues.

## Cost and rebuild checks

A temporary 640 × 360 EGL comparison used the default grid, stationary
truck, no body, ten yaw steps of 0.045 radians per batch and synchronous
readback. GCC -O0, Mesa llvmpipe, four raster workers, two warmup frames,
three batches per process, baseline/new/new/baseline. Median batch mean
was 27.3 ms/frame at 98bb3a9 and 27.5 ms/frame here. Ranges overlapped
(22.9–31.4 and 23.6–31.3 ms). With the default worker count a single pair
gave 19.8 and 25.9 ms/frame. Concurrent build activity, software shading,
readback and cached shadows limit this comparison. It cannot predict
moving vehicle, dusk or Windows frame rates.

Recompile the vehicle adapter whenever World changes. Linking a separately
built test against a stale vehicle.o crashed during validation. The same
test passed after recompiling the adapter. Both standard launch paths
already rebuild it. The bundled Jolt library itself is unchanged.

## Launcher 24

The owner still saw moving ground and uneven lighting beside the truck.
A Linux camera sweep in the same range found that removing the survey
paint reduced the maximum red-channel swing from 5.90 to 1.00 codes.
Flattening the concrete texture gave 5.99 and bypassing shadows gave
5.90. This isolates one contributor on Linux. Windows may have others.

1. **Ground.** Use the existing texture array and mip chain. One fixed
   stripe profile repeats along each horizontal world axis every five
   metres. The renderer packs the row into layer eight at load time.
   Material 19 now marks survey concrete. The extra mesh cuts around each
   stripe and the distance fade are gone. Yellow lanes retain their geometry.
   Static grid triangle count fell from 47,500 to 12,902. Collision, ground
   heights and soil simulation are unchanged.
2. **Lighting.** Compute flat normals from the three posed vertices when
   uploading a triangle. The first-person pass transforms the normal with
   the same camera basis as the mesh. Surfaces facing sideways receive
   more horizon light. Sun direction, depth maps, fixed exposure and display
   conversion stay shared. This addresses a possible source of driver
   differences without assuming the Windows cause has been identified.
3. **Validation.** Run the same checks on EGL and WGL. At 640 × 360,
   sample 81 positions across the line about ten metres from the eye.
   At each position compare the highest and lowest red value over nine
   yaw angles. Require the largest difference to stay below 2.5 and
   require visible stripe contrast. A separate armed view samples six
   5 × 5 patches of the actual range, including the truck and the shadow
   of a nearby obstacle. The screen position checks depend on that layout.

| Linux llvmpipe test | Launcher 23 | Launcher 24 |
| --- | ---: | ---: |
| Turn spread, 640 × 360 | 3.16 | 1.61 |
| Wider sweep maximum, 1280 × 720 | 5.90 | 3.15 |
| Truck rear / side | 52 / 93 | 61 / 98 |
| Wall / sight | 52 / 41 | 57 / 47 |
| Shadow / open concrete | 75 / 122 | 75 / 122 |

The wider isolated sweep sampled a 1.4 × 1.6 m patch at 10 mm intervals
around x = −51.3 and z = 30. The two tests have different footprints.
A passing result allows small variation and does not prove that all
motion artefacts have disappeared. Send the Windows log even if the
tests pass when the view still looks wrong.

A temporary moving truck check at 640 × 360 used the armed view,
four llvmpipe workers, a changing hull position and synchronous readback.
Two runs per version, each with three warmup frames and 37 measured frames,
averaged 70.3 and 72.7 ms/frame before, 38.5 and 42.4 after. The smaller
grid cuts shadow-pass work. Lit vertices now take 52 bytes each and the
renderer retains CPU staging space for the largest upload. These timings
include concurrent build activity and cannot predict Windows frame rates.

## Launcher 25

The Windows recording showed the blue container turning bright turquoise
at close range, a very bright rifle and moving ground bands. In a private
copy of launcher 24, multiplying the interpolated position and colour by
reciprocal clip W reproduced those symptoms on Linux. The original source
has no such explicit multiply. This experiment establishes a plausible
failure mode. It does not identify a driver fault or prove the Windows cause.

1. Use the pixel centre, active lens, camera basis and reciprocal clip W
   to reconstruct the point once. In Ridge the clip W of a mesh vertex
   equals its forward depth. The shader scales the camera ray by that
   depth. This applies to first-person geometry and both world projections.
   See the Khronos references for [fragment coordinates](https://wikis.khronos.org/opengl/GLSL_Predefined_Variables)
   and [interpolation qualifiers](https://wikis.khronos.org/opengl/Type_Qualifier).
2. Keep face tint, material ID and normal constant per triangle. Interpolate
   cloth coordinates and the amount of soil wear smoothly. Keep screen
   coordinates and particle offsets separate. No exposure, shadow bias,
   material preset, texture, simulation or collision changes.
3. Check the same shaded and sunlit ground points across a turn and
   translation. Require stable shade and a visible contrast so disabling
   shadows fails the check.
4. Face the vented container at x = −8.46 m. Approach from 3.6, 1.8,
   0.9 and 0.45 m. Average green over the central 6 × 6 pixels below the
   vent. Require less than 12 codes of variation and a plausible absolute
   level at every distance.
5. Run the same 640 × 360 checks before Windows play and in Linux EGL.
   Compare the log and the actual view. A REVIEW result still allows play.

| Check | Fault injected into 24 | Launcher 25 Linux |
| --- | ---: | ---: |
| Door green, far to near | 56 / 68 / 86 / 180 | 76 / 75 / 74 / 74 |
| Ground shadow minimum contrast | 0 | 48 |
| Shadow brightness spread | 1 | 1 |
| Survey stripe spread | 4.57 | 1.61 |
| Truck rear / side | 59 / 76 | 61 / 98 |
| Rifle sight red | 174 | 47 |

Fault injection was confined to a temporary diagnostic build. The unmodified
launcher 24 already passed the earlier Linux checks. The wider 1280 × 720
turn still measured 3.15 codes at worst with launcher 25. No further
reduction in that Linux measurement is claimed.

A temporary repeat of the moving truck comparison above used 8c3004a
and this candidate on Mesa llvmpipe with four raster workers. Both drew
12,902 static triangles and the armed view with the moving truck. Baseline
runs were 42.3 and 53.4 ms/frame. Candidate runs were 45.2 and 48.1.
The timing ranges overlap. Native Windows performance remains unverified.
