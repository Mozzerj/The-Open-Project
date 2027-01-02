"""Exercise Creator's host against real public folders and its recovery protocol.

Use small temporary workspaces. No changes to live maps, profiles or saves.
"""
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
from world_creator import Projects, EDITABLE, version
from world_project import stage_template


class Workspace(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.host = Projects(self.root)
        self.host.templates["bothnia"] = ROOT / "assets/maps/bothnia"
        self.data = self.host.run(dict(action="copy", source="bothnia", template=True,
                                       id="kuusela", title="Kuusela"))
        self.project = self.host.path("kuusela")
        self.request = dict(id="kuusela", version=self.data["version"],
                            files={k: v for k, v in self.data["files"].items() if k in EDITABLE})

    def test_editor_conflicts_and_draft(self):
        source = self.project / "design.json"
        before = source.read_bytes()
        self.request["files"]["creator.json"]["bookmarks"] = [{"name": "Test", "km": [1, 2]}]
        self.host.run(dict(action="draft", **self.request))
        self.assertEqual(self.host.open(self.project)["draft"], self.request["files"])
        self.assertEqual(before, source.read_bytes())
        saved = self.host.run(dict(action="save", **self.request))
        self.assertNotEqual(saved["version"], self.request["version"])
        self.assertEqual(saved["version"].split(".")[0], self.request["version"].split(".")[0])
        self.assertIsNone(self.host.open(self.project)["draft"])
        self.assertEqual(before, source.read_bytes())
        with self.assertRaisesRegex(ValueError, "changed on disk"):
            self.host.run(dict(action="save", **self.request))
        (self.project / "note.bin").write_bytes(b"mod extension")
        with self.assertRaisesRegex(ValueError, "changed on disk"):
            self.host.run(dict(action="draft", **self.request) | {"version": saved["version"]})

    def test_world_water_draft_save_and_export(self):
        key = "worlds/world/definition.json"
        original = self.data["files"][key]
        old = (self.project / "package.json").read_bytes()
        self.request["files"][key] = dict(original, terrain="unrelated")
        with self.assertRaisesRegex(ValueError, "Only water settings"):
            self.host.run(dict(action="save", **self.request))
        for field, value in (("wave_height_m", .16), ("wave_scale", -1), ("water_motion", "invalid"),
                             ("ripple_rate", True), ("water_reflection", 1.1)):
            self.request["files"][key] = dict(original, **{field: value})
            with self.assertRaisesRegex(ValueError, field):
                self.host.run(dict(action="save", **self.request))
        edited = dict(original, water_motion="weather", wave_height_m=.04, wave_scale=.84)
        self.request["files"][key] = edited
        self.host.run(dict(action="draft", **self.request))
        self.assertEqual(self.host.open(self.project)["draft"][key], edited)
        self.assertEqual((self.project / "package.json").read_bytes(), old)
        self.host.run(dict(action="save", **self.request))
        self.assertEqual(self.host.open(self.project)["files"][key], edited)
        manifest = json.loads((self.project / "package.json").read_text())
        self.assertEqual(manifest["definitions"]["world"], {k: v for k, v in edited.items() if k != "id"})
        self.assertEqual((self.host.previous(self.project) / "package.json").read_bytes(), old)

    def test_recovery_and_preservation(self):
        (self.project / "private.bin").write_bytes(b"\0\1")
        self.request["version"] = version(self.project)
        files = self.request["files"]
        files["layers.json"]["features"][0]["custom"] = True
        files["design.json"]["seed"] += 1
        files["habitats.json"]["editor"] = "test"
        self.host.run(dict(action="save", **self.request))
        self.assertEqual((self.project / "private.bin").read_bytes(), b"\0\1")
        for name, body in files.items():
            self.assertEqual(json.loads((self.project / name).read_bytes()), body)
        self.assertEqual(version(self.host.previous(self.project)), self.request["version"])
        # Simulate power loss between publishing the two directories.
        import shutil
        shutil.rmtree(self.host.previous(self.project))
        self.project.rename(self.host.previous(self.project))
        reopened = Projects(self.root).open(self.project)
        self.assertEqual(reopened["files"]["design.json"], files["design.json"])

    def test_rename_failure_and_paths(self):
        real = Path.rename
        def move(source, dest):
            if source.name == "next":
                raise OSError("busy")
            return real(source, dest)
        self.request["files"]["design.json"]["seed"] += 1
        with patch.object(Path, "rename", move), self.assertRaisesRegex(OSError, "busy"):
            self.host.run(dict(action="save", **self.request))
        self.assertEqual(version(self.project), self.request["version"])
        for invalid in ["../oops", "bad/name", "A", "CON", ".", None]:
            with self.assertRaises(ValueError):
                self.host.path(invalid)
        self.request["files"]["../secret.json"] = {}
        with self.assertRaises(ValueError):
            self.host.run(dict(action="save", **self.request))

    def test_real_build_and_failed_compile_keeps_preview(self):
        # Keep the test small so it also exercises the no-cache public entry.
        project = self.host.run(dict(action="new", id="tiny", title="Test"))
        path = self.host.path("tiny")
        out = self.host.output(path)

        def launch_build():
            return self.host.run(dict(action="build", id="tiny", version=version(path)))

        self.assertEqual(project["status"], "unbuilt")
        # The installed host sees an assembled manifest plus editable split
        # water sources. Save and build an actual override on a fresh mod.
        key = "worlds/world/definition.json"
        files = {k: v for k, v in project["files"].items() if k in EDITABLE}
        files["creator.json"] = {}
        files[key] = dict(project["files"][key], water_motion="calm", wave_height_m=0)
        self.host.run(dict(action="save", id="tiny", version=project["version"], files=files))
        self.assertEqual(launch_build()["status"], "current")
        world = json.loads((out / "Map/package.json").read_bytes())["definitions"]["world"]
        self.assertEqual(world["water_motion"], "calm")
        self.assertEqual(world["wave_height_m"], 0)
        self.assertEqual(len(self.host.bed(path).splitlines()), 262)
        with patch("world_creator.subprocess.run", side_effect=AssertionError("unnecessary compile")):
            self.assertIn("Already current", launch_build()["log"])
        (path / "creator.json").write_text('{"nextId":99}')
        self.assertEqual(self.host.open(path)["status"], "current")
        self.assertEqual(self.host.prepare_view(path, [0.9, 1.024], 90), "view_tiny.explore")
        exe = self.root / "TheOpenProject.exe"
        exe.touch()
        preview = dict(action="preview", id="tiny", status="current", pin=[0.9, 1.024], heading=90)
        with patch("world_creator.subprocess.Popen") as launch:
            self.host.run(preview)
            launch.assert_called_once_with([exe, "--world-preview", out, "view_tiny.explore"], cwd=self.root)
            launch.return_value.poll.return_value = None
            with self.assertRaisesRegex(ValueError, "active 3D preview"):
                launch_build()
            launch.return_value.poll.return_value = 0
        previous = {p: p.read_bytes() for p in out.rglob("*") if p.is_file()}
        self.assertEqual(self.host.open(path)["status"], "current")
        d = json.loads((path / "design.json").read_bytes())
        d["geology"]["default"] = "does-not-exist"
        (path / "design.json").write_text(json.dumps(d))
        self.assertEqual(self.host.open(path)["status"], "stale")
        with self.assertRaisesRegex(ValueError, "Build status changed"):
            self.host.run(preview)
        with self.assertRaises(ValueError):
            launch_build()
        self.assertEqual(previous, {p: p.read_bytes() for p in out.rglob("*") if p.is_file()})
        self.assertEqual(self.host.open(path)["status"], "stale")
        (path / "design.json").write_text(json.dumps(project["files"]["design.json"]))
        self.assertEqual(launch_build()["status"], "current")

    def test_optional_settlements_survive_draft_release_and_fork(self):
        project = self.host.run(dict(action="new", id="village", title="Village"))
        path = self.host.path("village")
        name = "settlements.json"
        self.assertNotIn(name, project["files"])
        files = {k: v for k, v in project["files"].items() if k in EDITABLE}
        files["creator.json"] = {}
        files[name] = dict(version=1,
                           finishes={"lime": dict(texture="terrain.plaster", repeat_m=2.5)},
                           buildings={"shed": dict(width_m=6, depth_m=6, height_m=3, wall_finish="lime")},
                           properties={}, settlements=[])
        request = dict(id=path.name, version=project["version"], files=files)
        self.host.run(dict(action="draft", **request))
        self.assertEqual(self.host.open(path)["draft"][name], files[name])
        self.assertFalse((path / name).exists())
        saved = self.host.run(dict(action="save", **request))
        self.assertNotEqual(project["version"].split(".")[0], saved["version"].split(".")[0])
        self.assertEqual(self.host.open(path)["files"][name], files[name])
        target = self.root / "Templates/Worlds/village"
        stage_template(path, target)
        fork = Projects(self.root).run(dict(action="copy", template=True, source="village",
                                            id="other", title="Other"))
        self.assertEqual(fork["files"][name], files[name])
        self.assertEqual((self.host.path("other") / name).read_bytes(), (path / name).read_bytes())

    def test_road_and_airfield_round_trip(self):
        project = self.host.run(dict(action="new", id="mod_field", title="Mod field"))
        path = self.host.path("mod_field")
        out = self.host.output(path)
        files = {k:v for k,v in project["files"].items() if k in EDITABLE}
        files["creator.json"] = {}
        files["design.json"]["airports"] = [["Grass",1,1,.6,0]]
        files["airfields.json"] = dict(version=1, fields=[
            dict(airport="Grass",runway=dict(width_m=17,lights_m=120))])
        files["routes.json"]["access"]["width_m"] = 4
        files["layers.json"] = dict(version=1,features=[
            dict(kind="road",id="Spur",preset="access",points=[[.5,.3],[1.,.3]])])
        saved = self.host.run(dict(action="save",id=path.name,files=files,version=project["version"]))
        self.host.run(dict(action="build",id=path.name,version=saved["version"]))
        self.assertEqual(self.host.open(path)["files"]["airfields.json"],files["airfields.json"])
        content = (out/"Map/mod_field.map").read_bytes()
        self.assertIn(b'route_section 17 ',content)
        self.assertIn(b'beacon ',content)
        self.assertFalse((out/"Map/profiles").exists())
        routes = self.host.run(dict(action="profiles",id=path.name))["routes"]
        self.assertEqual(routes[0]["id"],"Spur")
        self.assertAlmostEqual(routes[0]["length_m"],500.)
        stamp = (out.parent/"Bake/watershed/Bed.npy").stat().st_mtime_ns
        files["airfields.json"]["fields"][0]["runway"]["lights_m"] = 0
        saved = self.host.run(dict(action="save",id=path.name,files=files,version=saved["version"]))
        with self.assertRaisesRegex(ValueError,"current map"):
            self.host.run(dict(action="profiles",id=path.name))
        self.host.run(dict(action="build",id=path.name,version=saved["version"]))
        self.assertEqual(stamp,(out.parent/"Bake/watershed/Bed.npy").stat().st_mtime_ns)
        self.assertNotIn(b'beacon ',(out/"Map/mod_field.map").read_bytes())

    def test_pin_transform_uses_compiled_snapshot(self):
        out = self.host.output(self.project)
        (out / "Map").mkdir(parents=True)
        (out / "Map/package.json").write_bytes((self.project / "package.json").read_bytes())
        (out / "stamp").write_text('{"focus":[0,-10240],"half":16384}')
        for pin, target in [([8.15, 6.92], (-8234, 776)), ([9.6, 6.75], (-6784, 606))]:
            self.host.prepare_view(self.project, pin, -80)
            view = json.loads((out / "View/package.json").read_bytes())
            mission = view["definitions"]["explore"]
            self.assertEqual((mission["spawn_x"], mission["spawn_z"]), target)
            self.assertEqual(mission["world"], "kuusela.world")
            self.assertEqual(mission["environment"], "kuusela.maritime")
            self.assertFalse(mission["campaign_slots"] or mission["network_slots"])
        for pin in [[-1, 2], [40, 8], [0, float("nan")], ["bad", 1]]:
            with self.assertRaises(ValueError):
                self.host.prepare_view(self.project, pin, 0)

    def test_preview_weather_selection_and_dependencies(self):
        out = self.host.output(self.project)
        (out / "Map").mkdir(parents=True)
        (out / "stamp").write_text('{"focus":[0,-10240],"half":16384}')
        package = json.loads((self.project / "package.json").read_bytes())
        package["requires"].update(climate="^2", old="1", unrelated="1")
        package["optional"] = {"mist": ">=3", "fronts": "2", "spare": "1"}
        scene = package["definitions"]["explore"]
        scene.update({"environment": "old.coast", "provider.weather": "disabled",
                      "provider.volumetrics": "disabled", "provider.medical": "unrelated.kit"})

        def preview():
            (out / "Map/package.json").write_text(json.dumps(package))
            self.host.prepare_view(self.project, [8, 7], 0)
            return json.loads((out / "View/package.json").read_bytes())

        view = preview()
        mission = view["definitions"]["explore"]
        self.assertEqual(mission["environment"], "old.coast")
        self.assertEqual(mission["provider.weather"], "disabled")
        self.assertEqual(mission["provider.volumetrics"], "disabled")
        self.assertEqual(view["requires"], {"core": "1", "kuusela": package["version"], "old": "1"})
        self.assertNotIn("optional", view)
        self.assertNotIn("provider.medical", mission)

        providers = {"provider.weather": "climate.maritime", "provider.volumetrics": "mist.clouds",
                     "extend.weather.01": "fronts.drizzle", "extend.weather.02": "fronts.shower"}
        scene.update(providers)
        view = preview()
        for key, value in providers.items():
            self.assertEqual(view["definitions"]["explore"][key], value)
        self.assertEqual(view["requires"], {"core": "1", "kuusela": package["version"], "climate": "^2"})
        self.assertEqual(view["optional"], {"mist": ">=3", "fronts": "2"})

    def test_conflicting_recovery_is_retained(self):
        self.host.run(dict(action="draft", **self.request))
        (self.project / "map-notes").write_text("external edit")
        view = self.host.open(self.project)
        self.assertIsNone(view["draft"])
        self.assertTrue(view["conflict"])
        self.request["version"] = view["version"]
        self.host.run(dict(action="save", **self.request))
        archived = list(self.host.draft(self.project).parent.glob("*.conflict.json"))
        self.assertEqual(len(archived), 1)
        self.assertEqual(json.loads(archived[0].read_bytes())["files"], self.request["files"])

    def test_shipped_locations(self):
        d = self.data["files"]["design.json"]
        for key, point in [("sites", [-8234, 776]), ("airports", [-6784, 606])]:
            coords = next(v[1:3] for v in d[key] if v[0] == "Kuusela")
            self.assertEqual([v*1000-d["half_extent"]-o for v,o in zip(coords,d["focus"])], point)


if __name__ == "__main__":
    unittest.main()
