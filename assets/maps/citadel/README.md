# Citadel Lake

Open this map directory in Creator. Edit the summit ribs in design.json, the
lakeside cove and gravel apron in layers.json, and local faulting in strata.json.
The shared survey compiler bakes those edits before play. Keep the lake seed
inside the flooded basin and leave the south landing clear after a rebuild.

## Shaping a shore

Select the lake seed in Creator. Bank reach controls the width of the edit
on either side of the original waterline. Bank relief breaks up steep rock
along the local geological strike. Shelf strength flattens patches of gentler
ground. Here the reach is 20 m, relief is 2.8 m and shelf strength is 0.75.
Set reach to zero to remove the shaping step. Protect survey points that must
stay fixed, then rebuild to check the new waterline. These edits change the
physical bed. Keep campaigns using Citadel 1 with their original map package.

In ground.json the rise limits carry gravel and exposed rock below the surface.
In habitats.json the shore rule selects gentle, sheltered ground for wet soil
and reeds. In layers.json the southern cove adds five local sculpt strokes
and three gravel patches. The two apron polygons select the bank habitat
for larger stones, scattered tufts and small spruces. Adjust these polygons
independently of the lake contour. Directional fetch records the distance
across water for each wind direction at build time. The mission can vary
wind without moving the bank.

The map reuses Skarv’s rock.jpg unchanged. Greg Zaal photographed
[Rock Face](https://polyhaven.com/a/rock_face) and Dario Barresi processed it.
[CC0 1.0](https://polyhaven.com/license). The 29 December 2026 source and
edits are recorded in the [asset credits](../../README.md). The compiler packs
the 256 px derivative into 128 px luminance and two gradients. None of the
reference landscape photographs are included.
