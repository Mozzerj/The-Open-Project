# Interaction markers · 24 December 2026

Master v0.3 §§4–5 require direct object and body interaction. The owner
approved world anchors, small previews in both directions and smooth
scrolling across existing actions. See the [arm](../ridge-care.jpg)
and [soldier equipment](../range-interaction.jpg) frames.

## Design evidence

[Unreal's widget spaces](https://dev.epicgames.com/documentation/en-us/unreal-engine/widget-components-in-unreal-engine)
illustrate the trade-off between an occludable mesh and a screen overlay.
[Godot's camera projection](https://docs.godotengine.org/en/4.0/classes/class_camera3d.html#class-camera3d-method-unproject-position)
describes projecting a world point and rejecting points behind the camera.
Ridge already has posed hit volumes and checks visibility. A camera-facing
quad at a projected world point keeps type legible without another UI
dependency or separate collision model.

- **session.hpp** shares the 2.15 m focus ray across medical eligibility,
  equipment permissions and case selection. The existing ground query
  still checks each item's reach and visibility.
- **interaction_view.hpp** follows the exact posed section. When the centre
  is obscured it uses the visible hit. The single case has a lid anchor
  supplied by the range scene. The ground marker follows the visible item
  nearest the viewing axis. The panel still lists all accessible items.
- **interaction.hpp** reads both neighbours from the actual cyclic list.
  With two actions, both directions lead to the same other action. A single
  action or active treatment hides both previews. Space uses the logical
  selection immediately, even during the 125 ms transition.
- **shaders.hpp** projects the marker with the main camera and keeps the
  labels upright. The marker requires visibility, but its text can extend
  over adjacent scenery. The text switches sides near the right edge.
  **renderer.hpp** caches the labels independently of movement and progress.
  No new persistent state, replay command, access permission or treatment
  rule was introduced.

## Verification

Run `python3 tests/build.py --render` on Linux. The range tests move a
forearm behind partial and full cover, check pack access, both wheel
directions, fractional input, wraparound, selection retention and reset.
The offscreen tests cover a camera turn at the case, a dropped rifle,
the casualty, an injured guard, scrolling, treatment and replay. The
optional frame outputs 42 and 47–50 show equipment, treatment, progress,
the case and a dropped rifle respectively.

For a matched comparison, the original cf31837 graphics test was built
against both implementations with GCC 14.2, C++20, -O2, 1280×720, no image
exports. Linux AMD EPYC 9V74, EGL surfaceless, Mesa 25.0.7 llvmpipe. Both
builds passed twice, in prior/current/prior/current order.

| Build | Wall time in seconds | Peak RSS in KiB |
| --- | --- | --- |
| cf31837 | 13.73 and 11.45 | 415408 and 425232 |
| World markers | 10.44 and 12.86 | 430584 and 420152 |

These whole-test ranges overlap. Other builds shared the host. This
measures neither GPU frame time nor Windows performance. The expanded
test runs additional frames and is excluded from that comparison.
Next, check [native wheel input and text](../WINDOWS.md#treatment-selection)
with the Windows launcher.
