# Skarv · Alpine Survey

This fictional 8.192 km square is a public World 2 source package. Build.bat
includes it automatically. Choose **Play → Skarv / Alpine Survey**. The
winter mission starts near the meadow south of Skarvvatnet with a vehicle
and free camera enabled. Follow the lake road north or take the eastern
pass. The survey labels identify terrain features and waypoints. They
do not create buildings or settlements.

Winter binds `skarv.lake_weather` in package.json. Fly up through the cloud
layer at 620–1,130 m above the local datum. See [volumetric weather](../../PACKAGES.md#volumetric-weather)
to change the cloud base, coverage, valley mist and wind independently of the terrain.

Open tools/Creator.html → World editor and select this directory. Edit
[the source](../../PACKAGES.md#world-editor-and-shared-map-build) on a
copy. For a mod, change the ID, qualified references and survey filename
in package.json. Keep a separate output directory and cache per map.
To run just the compiler and export a labelled 3,200 px sheet from the
project root with Python, NumPy, SciPy and Pillow, use

```sh
python tools/terrain/build_world.py docs/authoring/skarv build/skarv/out build/terrain/skarv
python tools/terrain/atlas.py docs/authoring/skarv build/terrain/skarv build/skarv/atlas.png --size 3200
```

Load build/skarv/out/skarv.map with **Inspect compiled .map**. To refresh
the optional source backdrop copy build/terrain/skarv/watershed/relief.jpg
here after a successful bake. The paper map uses 50 m contours and shows
the fitted routes over the main survey. The heights are local to this
fictional region. No reference elevation data or photographs ship with it.

- design.json owns the seed, bedrock, ridge guides, basins and valleys.
- erosion.json controls glacial scour, transport, sediment and frost.
- layers.json adds the island, moraine, incised stream, protection, surface
  edits, local erosion and roads. routes.json defines the alignment limits.
- ground.json and habitats.json select materials and vegetation. package.json
  binds these to the mission, world, seasonal settings and public core presets.
- atlas.json only describes the printed sheet. [Measurements](../../results/g105.md)
  include road fit, terrain comparisons, rebuild times and known limits.
