# Exercise the Windows distributor on any developer machine. Stand-ins isolate
# archive contents and rebuild behaviour from compilation and terrain baking.
import json
import shutil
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
            for path in ("assets", "tools/templates", "docs/authoring/sandbox"):
                shutil.copytree(ROOT / path, root / path)
            for path in ("tools/portable.json", "tools/Creator.html", "docs/PACKAGES.md",
                         "third_party/recast-1.6.0.zip", "third_party/cgltf/LICENSE.txt", "third_party/meshoptimizer/LICENSE.md", "third_party/quickjs-LICENSE.txt"):
                (root / path).parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(ROOT / path, root / path)
            for path in ("assets/Packages/bothnia/bothnia.map", "build/jolt-5.3.0/LICENSE",
                         "build/ridge.vert.spv", "build/ridge.frag.spv", "build/branches.frag.spv", "build/crowns.comp.spv",
                         "build/TheOpenProject.exe", "build/Server.exe", "build/Ridge.exe",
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
            private = ("Mods/custom", "Missions/custom", "profile.ini", "Saves/slot")
            for path in private:
                (game / path).parent.mkdir(exist_ok=True)
                (game / path).write_text("keep")
            with patch.object(package_game.subprocess, "run") as prepare:
                package_game.package(root)
                self.assertEqual(prepare.call_args.args[0][-1], "--prepare-navigation")
            with zipfile.ZipFile(build / "TheOpenProject.zip") as archive:
                self.assertIsNone(archive.testzip())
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
                                 (root / "docs/authoring/sandbox/scale.gltf").read_bytes())
                self.assertEqual(archive.read(sandbox), (root / "docs/authoring/sandbox/package.json").read_bytes())
                entries = json.loads(archive.read("assets/package.json"))["definitions"]
                effects = json.loads(archive.read("Templates/NightSignals/package.json"))["definitions"]
                self.assertEqual(effects["mission"]["preset"], "bothnia.explore")
                for name in ("metal_sparks","signal","aircraft_flare","illumination","trace_light"):
                    self.assertIn(name, entries)
                for name in ("island", "grid"):
                    self.assertTrue(entries[name]["preset_only"])


if __name__ == "__main__":
    unittest.main()
