"""Creator source round-trips, release allowlisting and one real World 2 bake.

Use disposable author and installation folders with the public compiler.
No changes to the checkout or the player's Mods folder are needed.
"""
import json
from pathlib import Path
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
sys.path.insert(0, str(ROOT / "tools/terrain"))
import build_package
import build_world
import world_project as project


class WorldProjects(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.work = Path(temp.name).resolve()

    def test_starter_compiles_and_reuses_watershed(self):
        fresh = project.new_project(self.work / "first", "First")
        copy = project.duplicate(fresh, self.work / "second", "Second")
        self.assertEqual(build_world.source_keys(fresh)[2], build_world.source_keys(copy)[2])
        self.assertTrue((copy / "worlds/world/definition.json").is_file())
        self.assertEqual(json.loads((copy / "package.json").read_bytes()), build_package.read_package(copy))
        out = self.work / "published"
        build_package.build(copy, out, self.work / "cache")
        self.assertEqual({p.name for p in out.iterdir()}, {"package.json", "second.map"})
        self.assertTrue((out / "second.map").read_bytes().startswith(b"World 2\n"))
        defs = build_package.read_package(out)["definitions"]
        self.assertEqual(defs["explore"]["world"], "second.world")
        self.assertEqual(defs["world"]["survey"], "second.survey")
        self.assertEqual(defs["world"]["map_name"], "Second")
        self.assertEqual(defs["world"]["preset"], "core.island_world")

    def test_deployed_sources_match_all_selected_survey_inputs(self):
        project.stage_templates(ROOT, self.work / "Templates/Worlds")
        offered = {p.name: p for p in project.templates(ROOT)}
        installed = {p.name: p for p in project.templates(self.work)}
        self.assertEqual(offered.keys(), installed.keys())
        self.assertIn("bothnia", installed)
        self.assertNotIn("sandbox", installed)
        for name, source in offered.items():
            with self.subTest(name=name):
                target = installed[name]
                self.assertEqual(build_world.source_keys(source), build_world.source_keys(target))
                self.assertEqual(build_package.read_package(source), build_package.read_package(target))
                self.assertFalse(list(target.rglob("*.map")))
                project.duplicate(target, self.work / ("test_" + name), "Test world")
        fork = self.work / "test_bothnia"
        defs = build_package.read_package(fork)["definitions"]
        self.assertEqual(defs["world"]["forest"], "test_bothnia.woods")
        source_woods = build_package.read_package(offered["bothnia"])["definitions"]["woods"]
        self.assertEqual(defs["woods"]["broadleaf_calendar"], source_woods["broadleaf_calendar"])
        self.assertNotIn("broadleaf", defs["woods"])
        self.assertEqual(defs["flight"]["name"], "Test world / Rescue Flight")
        self.assertEqual(defs["training_field"]["map_name"], "Training Airfield")
        self.assertEqual((fork / "shore.png").read_bytes(), (offered["bothnia"] / "shore.png").read_bytes())
        self.assertEqual((fork / "creator.json").read_bytes(), (offered["bothnia"] / "creator.json").read_bytes())

    def test_private_files_stay_private_and_stale_exports_lose(self):
        assets = self.work / "assets"
        source = project.new_project(assets / "maps/sample", "Test")
        project.new_project(assets / "maps/other", "Other")
        (assets / "collection.json").write_text('{"packages":["maps/sample"]}')
        (source / "package.json").write_text("outdated")
        (source / "draft.txt").write_text("private")
        (source / "sample.map").write_text("old")
        (source / "data.bin").write_bytes(b"\x00\xff")
        header = json.loads((source / "source.json").read_bytes())
        header.update(include=["data.bin"], authoring={"scene": "sample.world"})
        (source / "source.json").write_text(json.dumps(header))
        private = project.duplicate(source, self.work / "local", "Local")
        self.assertEqual((private / "draft.txt").read_text(), "private")
        self.assertEqual(build_package.read_package(private)["authoring"]["scene"], "local.world")
        self.assertEqual((source / "package.json").read_text(), "outdated")
        release = self.work / "Game/Templates/Worlds"
        project.stage_templates(self.work, release)
        self.assertEqual(list(release.iterdir()), [release / "sample"])
        target = release / "sample"
        self.assertFalse((target / "draft.txt").exists())
        self.assertFalse((target / "sample.map").exists())
        self.assertEqual((target / "data.bin").read_bytes(), b"\x00\xff")
        self.assertEqual(json.loads((target / "package.json").read_bytes()), build_package.read_package(source))

    def test_flat_project_preserves_external_links_and_display_text(self):
        source = project.new_project(self.work / "solo", "Solo")
        data = build_package.read_package(source)
        (source / "source.json").unlink()
        data["definitions"]["explore"].update({"mode_description": "solo.world",
            "stock.1": "2 solo.world core.atlas", "mode_name": "solo.explore"})
        (source / "package.json").write_text(json.dumps(data))
        copy = project.duplicate(source, self.work / "other", "My world")
        mission = build_package.read_package(copy)["definitions"]["explore"]
        self.assertEqual(mission["mode_description"], "solo.world")
        self.assertEqual(mission["mode_name"], "solo.explore")
        self.assertEqual(mission["stock.1"], "2 other.world core.atlas")
        self.assertEqual(mission["world"], "other.world")

    def test_invalid_existing_and_overlapping_targets(self):
        for value in ("", "../new", "new/world", "other.map", "Upper", "aux", "nul", "core", "å"):
            with self.subTest(value=value), self.assertRaises(ValueError):
                project.validate_id(value)
        target = self.work / "copy"
        target.mkdir()
        with self.assertRaises(FileExistsError):
            project.new_project(target, "Replace")
        self.assertFalse(list(target.iterdir()))
        fresh = project.new_project(self.work / "first", "First")
        with self.assertRaises(ValueError):
            project.duplicate(fresh, fresh / "child", "Nested")
        (fresh / "design.json").write_text("{")
        with self.assertRaises(ValueError):
            project.duplicate(fresh, self.work / "broken", "Broken")
        self.assertEqual(set(self.work.iterdir()), {target, fresh})

    def test_links_are_rejected_even_inside_opaque_directories(self):
        fresh = project.new_project(self.work / "first", "First")
        nested = fresh / "work"
        nested.mkdir()
        try:
            (nested / "alias").symlink_to(fresh / "ground.json")
        except OSError:
            self.skipTest("Link creation unavailable")
        with self.assertRaisesRegex(ValueError, "links"):
            project.duplicate(fresh, self.work / "copied", "Copy")
        self.assertFalse((self.work / "copied").exists())


if __name__ == "__main__":
    unittest.main()
