# The portable build uses this to stage the player and offline creator.
# It copies compiled assets and embeds the preset manifest before writing a clean archive.
"""Assemble a clean portable archive. Never include the player's local mods or settings."""
import json
import os
import shutil
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def package(root):
    build = root / "build"
    with tempfile.TemporaryDirectory(dir=build) as staging:
        folder = Path(staging)
        (folder / "build").mkdir()
        (folder / "Mods").mkdir()
        (folder / "Missions").mkdir()
        shutil.copytree(root / "tools/templates", folder / "Templates")
        shutil.copyfile(root / "third_party/quickjs-LICENSE.txt", folder / "quickjs-LICENSE.txt")
        shutil.copyfile(build / "Ridge.exe", folder / "TheOpenProject.exe")
        if os.getenv("TOP_LAN_ROOT"):
            deps = Path(os.environ["TOP_LAN_ROOT"])
            shutil.copyfile(build / "Server.exe", folder / "Server.exe")
            for dll in (deps / "bin").glob("*.dll"):
                shutil.copyfile(dll, folder / dll.name)
            for license_file in (deps / "share").glob("*/copyright"):
                dest = folder / "Licenses" / license_file.parent.name
                dest.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(license_file, dest / "copyright")
        for shader in ("ridge.vert.spv", "ridge.frag.spv", "branches.frag.spv"):
            shutil.copyfile(build / shader, folder / "build" / shader)
        shutil.copytree(root / "assets", folder / "assets")
        shutil.copyfile(build / "jolt-5.3.0/LICENSE", folder / "Jolt-LICENSE.txt")
        template = (root / "tools/Creator.html").read_text(encoding="utf-8")
        base = json.loads((folder / "assets/package.json").read_text(encoding="utf-8"))
        presets = json.dumps(base).replace("<", r"\u003c")
        (folder / "Creator.html").write_text(template.replace("/*PRESETS*/{}", presets), encoding="utf-8")
        shutil.copyfile(root / "docs/PACKAGES.md", folder / "README.md")
        shutil.make_archive(str(build / "TheOpenProject"), "zip", folder)
        shutil.copytree(folder, build / "Game", dirs_exist_ok=True)


if __name__ == "__main__":
    package(ROOT)
