# Exercise the Windows distributor on any developer machine. Stand-ins isolate
# archive contents and rebuild behaviour from compilation and terrain baking.
import json
import shutil
import sys
import tempfile
import unittest
import zipfile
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
            for path in ("assets", "tools/templates"):
                shutil.copytree(ROOT / path, root / path)
            for path in ("tools/portable.json", "tools/Creator.html", "docs/PACKAGES.md",
                         "third_party/quickjs-LICENSE.txt"):
                (root / path).parent.mkdir(exist_ok=True)
                shutil.copyfile(ROOT / path, root / path)
            for path in ("assets/Packages/bothnia/bothnia.map", "build/jolt-5.3.0/LICENSE",
                         "build/ridge.vert.spv", "build/ridge.frag.spv", "build/branches.frag.spv",
                         "build/TheOpenProject.exe", "build/Server.exe", "build/Ridge.exe",
                         "build/lan/x64-windows/share/gns/copyright"):
                (root / path).parent.mkdir(parents=True, exist_ok=True)
                (root / path).touch()
            with self.assertRaisesRegex(FileNotFoundError, "GameNetworkingSockets"):
                package_game.package(root)
            dll = build / "lan/x64-windows/bin/GameNetworkingSockets.dll"
            dll.parent.mkdir()
            dll.touch()
            package_game.package(root)
            private = ("Mods/custom", "Missions/custom", "profile.ini", "Saves/slot")
            for path in private:
                (game / path).parent.mkdir(exist_ok=True)
                (game / path).write_text("keep")
            package_game.package(root)
            with zipfile.ZipFile(build / "TheOpenProject.zip") as archive:
                self.assertIsNone(archive.testzip())
                for path in private:
                    self.assertEqual((game / path).read_text(), "keep")
                    self.assertNotIn(path, archive.namelist())
                for path in ("TheOpenProject.exe", "Server.exe", dll.name, "Licenses/gns/copyright",
                             "assets/Packages/bothnia/bothnia.map"):
                    self.assertIn(path, archive.namelist())
                self.assertNotIn("Ridge.exe", archive.namelist())
                entries = json.loads(archive.read("assets/package.json"))["definitions"]
                for name in ("island", "grid"):
                    self.assertTrue(entries[name]["preset_only"])


if __name__ == "__main__":
    unittest.main()
