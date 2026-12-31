# FW01 · Fjell ground-test strip

The [Fjell source](../../assets/maps/fjell) uses the public terrain compiler.
The platform, asphalt and taxiway are part of the survey that physics and
the renderer read. The mission supplies the vehicle, test procedure and
observer. No runway-specific code runs during play.

## Authoring a runway

In [design.json](../../assets/maps/fjell/design.json), each entry of
`airports` specifies a name, centre east and south in kilometres from
the north-west survey corner, length in kilometres, then degrees from
east towards south. Fjell uses this record.

```json
["East valley", 25.984, 25.856, 2.0, 75]
```

The compiler grades the platform after erosion using the median height
of a 100 m wide rectangle with 40 m of overrun at each end. A geological
survey extends the flat area by another 1.5 grid steps for interpolation.
The earthworks blend into the original bed over 230 m. Final drainage
and the lake flood use the new bed. The compiler checks the runway axis
for height variation over 1 cm, checks for flooded ground across its
platform, and screens the approach centrelines within the survey at 8 m
intervals for up to 2 km at 3°. These are game terrain checks. They do
not certify a flight path or a stopping distance.

In [routes.json](../../assets/maps/fjell/routes.json), set `runways` to
`true` on one route preset to pave every runway along its graded axis.
Keep search, bend and crossfall at zero. Select width, shoulders, drainage,
vegetation clearances and the material columns from
[ground.json](../../assets/maps/fjell/ground.json). The Fjell runway uses
40 m of asphalt. Existing maps without this option keep their surfaces.
Use ordinary road guides for taxiways. The 16 m wide East apron guide in
[layers.json](../../assets/maps/fjell/layers.json) is editable in Creator.
Move the taxiway and mission start with the runway if the layout changes.

To bake an independent copy, run the public exporter from the project root.

```sh
python tools/build_package.py assets/maps/fjell build/export/fjell --cache build/cache/fjell
```

## Measured layout

The runway centre is (9,600, 4,352) m in the local X,Z frame. Ground
height is 112.10 m above the local datum (715.63 m survey elevation).
With s measured along the runway and r to the east side, the coordinate
pair in metres is

```text
X = 9600 + 0.258819045 s + 0.965925826 r
Z = 4352 + 0.965925826 s − 0.258819045 r
```

The runway extends from s = −1,000 to 1,000. The straight taxi lane sits
at r = 40 from s = 960 down to 600, then turns into the runway. A start
at s = 900 leaves 100 m before a brake marker at s = 800 and 200 m of
straight pavement after the marker. Use decreasing s for northbound taxi.
The compiler measured zero maximum fitted grade on both routes.

Against revision `3b0ece9`, grading changed 5,865 of 4,198,401 survey
heights. Water levels and rock types were unchanged. The original Fjell
survey has no forestry or habitat layer. Route corridors exclude procedural
rock placement and refinement. With any new vegetation or structures,
verify physical clearance again before using the strip.

An isolated C++ probe loaded the public package and sampled the ordinary
game ground and road queries at 1 m intervals. It checked 78,039 runway
points within 19 m of the centreline and 5,415 straight taxiway points
within 7 m. All were dry asphalt at 112.10 m with no local erosion offset.
These samples cover the pavement interior. They do not test turning onto
the runway or the aircraft suspension.

All 77 terrain tests passed. The eight [G10.5 mountain cases](mountain-references.md)
A through H produced byte-identical bed, water, rock and survey files under
the current compiler and revision `3b0ece9`. This comparison used the
stored fixtures and seeds. Other seeds and visual rerenders remain untested.

The platform calculation now operates on the affected rectangle. A Linux
NumPy microtest using the four Meridia airport guides, its 2,049² baked bed
and a uniform dry mask returned identical heights to the previous whole-grid
formula across five alternating pairs. Median time for this step fell from
1,256 ms to 1.82 ms during concurrent build activity. The comparison
excludes the rest of the bake and gives no frame-rate estimate.
