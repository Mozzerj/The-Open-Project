# Exercise the Windows distributor on any developer machine. Stand-ins isolate
# archive contents and rebuild behaviour from compilation and terrain baking.
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from unittest.mock import patch
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))
import package_game


class Distribution(unittest.TestCase):
    def test_clean_rebuild(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            build = root / "build"
            game = build / "Game"
            shutil.copytree(ROOT / "assets", root / "assets")
            # Avoid a terrain bake here. Use a compiled map with the same declared filename.
            profile = root / "assets/collection.json"
            release = json.loads(profile.read_text())
            release["packages"] = [p for p in release["packages"] if p.startswith("Packages/")] + ["maps/sandbox", "maps/bothnia"]
            profile.write_text(json.dumps(release))
            # Keep the original survey inputs for Creator. Only the terrain bake is stubbed.
            compile_package = package_game.build_package.build

            def stage_fixture(source, out, cache, env):
                if (source / "design.json").is_file():
                    return package_game.build_package.stage_files(source, out)
                return compile_package(source, out, cache, env)

            for stub in (patch.object(package_game.build_package, "build", stage_fixture),
                         patch.object(package_game, "terrain_python", return_value={})):
                stub.start()
                self.addCleanup(stub.stop)
            # Neither a personal source nor an unlisted package belongs in the archive.
            personal = root / "assets/local/unlisted"
            personal.mkdir(parents=True)
            (personal / "source.json").write_text('{"id":"personal","version":"1"}')
            (personal / "draft.txt").write_text("work in progress")
            for path in ("Creator.bat", "tools/world_project.py", "tools/world_creator.py",
                         "tools/build_package.py", "tools/categories.json", "tools/terrain/build_world.py", "tools/terrain/airfields.py",
                         "tools/Creator.html", "docs/PACKAGES.md", "docs/CONTENT_STANDARD.md",
                         "third_party/recast-1.6.0.zip", "third_party/cgltf/LICENSE.txt", "third_party/meshoptimizer/LICENSE.md", "third_party/quickjs-LICENSE.txt"):
                (root / path).parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(ROOT / path, root / path)
            for path in ("assets/maps/bothnia/bothnia.map", "build/jolt-5.3.0/LICENSE",
                         "build/ridge.vert.spv", "build/ridge.frag.spv", "build/branches.frag.spv", "build/crowns.comp.spv",
                         "build/wasmtime.dll", "build/wasmtime-v52.0.1-x86_64-windows-c-api/LICENSE", "build/TheOpenProject.exe", "build/Server.exe", "build/Ridge.exe",
                         "build/lan/x64-windows/share/gns/copyright"):
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).touch()
            with self.assertRaisesRegex(FileNotFoundError, "GameNetworkingSockets"):
                package_game.package(root)
            dll = build / "lan/x64-windows/bin/GameNetworkingSockets.dll"
            dll.parent.mkdir()
            dll.touch()
            with self.assertRaisesRegex(FileNotFoundError, "SDL3"):
                package_game.package(root)
            (dll.parent / "SDL3.dll").touch()
            with patch.object(package_game.subprocess, "run") as prepare:
                package_game.package(root)
                self.assertEqual(prepare.call_args.args[0][-1], "--prepare-navigation")
            self.assertTrue((game / "SDL3.dll").is_file())
            self.assertTrue((game / "wasmtime.dll").is_file())
            self.assertTrue((game / "wasmtime-LICENSE.txt").is_file())
            self.assertTrue((game / "Templates/Simulation/providers/decision/rule.js").is_file())
            self.assertEqual((game / "assets/default-background.txt").read_text().strip(), "bothnia.convoy")
            # Inspect the live temporary tree before the launcher removes it.
            for mode in ("preview", "benchmark", "rescue"):
                def check_launch(args, cwd, check):
                    self.assertTrue(check)
                    self.assertEqual(cwd, root)
                    self.assertEqual(args[:2], [build / "Ridge.exe", "benchmark" if mode == "rescue" else mode])
                    self.assertEqual(args[3], "bothnia.flight" if mode == "rescue" else "bothnia.explore")
                    manifest = cwd / args[2]
                    self.assertEqual(manifest.read_bytes(), (game / "assets/package.json").read_bytes())
                    self.assertTrue((manifest.parent / "Packages/bothnia/bothnia.map").is_file())
                    self.assertFalse((manifest.parent / "maps/meridia.map").exists())
                    self.assertFalse((manifest.parent / "scripts/range.js").exists())

                with patch.object(package_game.subprocess, "run", side_effect=check_launch) as run:
                    package_game.diagnostic(root, mode)
                    run.assert_called_once()
                    self.assertFalse((root / run.call_args.args[0][2]).exists())
            # Load from the portable layout alone, with no imports or sources from the checkout.
            subprocess.run([sys.executable, "-I", "-c", """
import sys
sys.path.insert(0, "tools")
import world_creator
host = world_creator.Projects(world_creator.ROOT)
host.run(dict(action="new", id="personal", title="Created offline"))
host.run(dict(action="copy", template=True, source="bothnia", id="workshop", title="Test fork"))
"""], cwd=game, check=True)
            self.assertTrue((game / "Projects/Worlds/workshop/shore.png").is_file())
            private = ("Mods/custom", "Missions/custom", "profile.ini", "Saves/slot",
                       "Projects/Worlds/personal/notes", "Cache/Creator/draft")
            for path in private:
                (game / path).parent.mkdir(parents=True, exist_ok=True)
                (game / path).write_text("keep")
            with patch.object(package_game.subprocess, "run") as prepare:
                package_game.package(root)
                self.assertEqual(prepare.call_args.args[0][-1], "--prepare-navigation")
            with zipfile.ZipFile(build / "TheOpenProject.zip") as archive:
                self.assertIsNone(archive.testzip())
                self.assertFalse(any("unlisted" in key or "draft.txt" in key or "body_study" in key
                                     for key in archive.namelist()))
                self.assertFalse(any(Path(name).name in {"source.json", "definition.json", "collection.json"}
                                     for name in archive.namelist()
                                     if not name.startswith(("Templates/WorldStart/", "Templates/Worlds/"))))
                self.assertFalse(any(name.startswith(("Projects/", "Cache/Creator/")) for name in archive.namelist()))
                self.assertNotIn("Templates/Worlds/bothnia/bothnia.map", archive.namelist())
                for name in ("CONTENT_STANDARD.md", "Templates/Outpost/scripts/mission.d.ts",
                             "Creator.bat", "tools/world_creator.py", "tools/world_project.py",
                             "Templates/WorldStart/ground.json", "Templates/WorldStart/worlds/world/definition.json",
                             "Templates/Worlds/bothnia/source.json", "Templates/Worlds/bothnia/creator.json",
                             "Templates/Worlds/bothnia/airfields.json", "Templates/WorldStart/routes.json",
                             "tools/terrain/airfields.py",
                             "tools/build_package.py", "tools/terrain/build_world.py", "tools/categories.json"):
                    self.assertIn(name, archive.namelist())
                for path in private:
                    self.assertEqual((game / path).read_text(), "keep")
                    self.assertNotIn(path, archive.namelist())
                for path in ("TheOpenProject.exe", "Server.exe", dll.name, "Licenses/gns/copyright",
                             "Templates/NightSignals/package.json", "assets/Packages/bothnia/bothnia.map"):
                    self.assertIn(path, archive.namelist())
                self.assertNotIn("Ridge.exe", archive.namelist())
                sandbox = "assets/Packages/sandbox/package.json"
                self.assertEqual(archive.read("assets/characters/woodland.glb"),
                                 (root / "assets/characters/woodland.glb").read_bytes())
                self.assertEqual(archive.read("assets/Packages/sandbox/scale.gltf"),
                                 (root / "assets/maps/sandbox/scale.gltf").read_bytes())
                self.assertEqual(archive.read(sandbox), (root / "assets/maps/sandbox/package.json").read_bytes())
                entries = json.loads(archive.read("assets/Packages/particles/package.json"))["definitions"]
                entries.update(json.loads(archive.read("assets/Packages/scenarios/package.json"))["definitions"])
                effects = json.loads(archive.read("Templates/NightSignals/package.json"))["definitions"]
                self.assertEqual(effects["mission"]["preset"], "bothnia.explore")
                for name in ("metal_sparks","signal","aircraft_flare","illumination","trace_light"):
                    self.assertIn(name, entries)
                for name in ("island", "grid"):
                    self.assertTrue(entries[name]["preset_only"])


if __name__ == "__main__":
    unittest.main()
