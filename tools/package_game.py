# The portable build uses this to stage the player and offline creator.
# It copies compiled assets and embeds the preset manifest before writing a clean archive.
"""Assemble a clean portable archive. Never include the player's local mods or settings."""
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

if __package__:
    from . import build_package, world_project
else:
    import build_package
    import world_project

ROOT = Path(__file__).resolve().parents[1]


def terrain_python(build):
    # Keep offline authoring dependencies out of the player and global Python.
    target = build / f"terrain-python-{sys.version_info.major}.{sys.version_info.minor}"
    env = dict(os.environ, PYTHONPATH=str(target), PYTHONUTF8="1")
    if subprocess.call([sys.executable, "-c", "import numpy, scipy.ndimage, PIL.Image, io; "
                        "b=io.BytesIO(); PIL.Image.new('RGBA',(4,4)).save(b,'DDS',pixel_format='DXT5'); "
                        "assert b.getvalue()[84:88]==b'DXT5'"],
                       env=env, stderr=subprocess.DEVNULL):
        subprocess.run([sys.executable, "-m", "pip", "install", "--only-binary=:all:",
                        "--target", str(target), "--upgrade", "numpy", "scipy", "Pillow"], check=True)
    return env


def stage_assets(root, folder, templates=None):
    """Share the public collection compiler across release, diagnostics and creators."""
    source = root / "assets"
    return build_package.collection(source, folder / "assets", root / "build/terrain",
                                    templates=templates, prepare=lambda: terrain_python(root / "build"))


def diagnostic(root, mode):
    """Run from the project root to keep shaders, logs and ZIP ownership unchanged."""
    build = root / "build"
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        _, profile = stage_assets(root, Path(tmp))
        assets = Path(tmp) / "assets"
        rescue = mode == "rescue"
        if rescue:
            mode = "benchmark"
        mission = profile["rescue_mission" if rescue else "benchmark_mission"]
        args = [mode, str((assets / "package.json").relative_to(root)), mission]
        if mode == "benchmark":
            digest = hashlib.sha256()
            for file in sorted(assets.rglob("*")):
                if file.is_file():
                    digest.update(file.relative_to(assets).as_posix().encode() + b"\0")
                    with file.open("rb") as stream:
                        content = hashlib.sha256()
                        while chunk := stream.read(1024 * 1024):
                            content.update(chunk)
                        digest.update(content.digest())
            print("Machine", os.environ.get("PROCESSOR_IDENTIFIER", "unknown"), "logical", os.cpu_count())
            print("Workload", "release", "rescue-v1" if rescue else "driving-v1", "assets", digest.hexdigest(),
                  "1920x1080", "Vulkan", flush=True)
        subprocess.run([build / "Ridge.exe", *args], cwd=root, check=True)


def package(root):
    build = root / "build"
    with tempfile.TemporaryDirectory(dir=build) as staging:
        folder = Path(staging)
        (folder / "build").mkdir()
        (folder / "Mods").mkdir()
        (folder / "Missions").mkdir()
        with zipfile.ZipFile(root / "third_party/recast-1.6.0.zip") as recast:
            (folder / "recast-LICENSE.txt").write_bytes(recast.read("License.txt"))
        shutil.copyfile(root / "third_party/quickjs-LICENSE.txt", folder / "quickjs-LICENSE.txt")
        shutil.copyfile(build / "wasmtime.dll", folder / "wasmtime.dll")
        shutil.copyfile(build / "wasmtime-v52.0.1-x86_64-windows-c-api/LICENSE", folder / "wasmtime-LICENSE.txt")
        deps = build / "lan/x64-windows"
        if not (deps / "bin/GameNetworkingSockets.dll").is_file():
            raise FileNotFoundError("Missing GameNetworkingSockets runtime. Run Build.bat.")
        if not (deps / "bin/SDL3.dll").is_file():
            raise FileNotFoundError("Missing SDL3 joystick runtime. Run Build.bat.")
        for name in ("TheOpenProject.exe", "Server.exe"):
            shutil.copyfile(build / name, folder / name)
        for dll in (deps / "bin").glob("*.dll"):
            shutil.copyfile(dll, folder / dll.name)
        for license_file in (deps / "share").glob("*/copyright"):
            dest = folder / "Licenses" / license_file.parent.name
            dest.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(license_file, dest / "copyright")
        for licence in ("cgltf/LICENSE.txt", "meshoptimizer/LICENSE.md"):
            dest = folder / "Licenses" / licence
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(root / "third_party" / licence, dest)
        for shader in ("ridge.vert.spv", "ridge.frag.spv", "branches.frag.spv", "crowns.comp.spv"):
            shutil.copyfile(build / shader, folder / "build" / shader)
        shutil.copyfile(build / "jolt-5.3.0/LICENSE", folder / "Jolt-LICENSE.txt")
        template = (root / "tools/Creator.html").read_text(encoding="utf-8")
        base, release = stage_assets(root, folder, folder / "Templates")
        # Load both player and dedicated catalogues before publishing the build.
        subprocess.run([folder / "Server.exe", "--prepare-navigation"], cwd=folder, check=True)
        presets = json.dumps(base).replace("<", r"\u003c")
        packages = {}
        for path in (folder / "assets/Packages").glob("*/package.json"):
            package = json.loads(path.read_bytes())
            packages[package["id"]] = package
        dependencies = {}
        pending = set(base.get("members", {})) | set(base.get("requires", {}))
        while pending:
            name = min(pending)
            pending.remove(name)
            if name != base["id"] and name not in dependencies:
                dependencies[name] = packages[name]
                pending.update(packages[name].get("requires", {}))
        embedded = json.dumps(dependencies).replace("<", r"\u003c")
        (folder / "Creator.html").write_text(template.replace("/*DEPENDENCIES*/{}", embedded)
                                             .replace("/*PRESETS*/{}", presets), encoding="utf-8")
        shutil.copyfile(root / "docs/PACKAGES.md", folder / "README.md")
        shutil.copyfile(root / "docs/CONTENT_STANDARD.md", folder / "CONTENT_STANDARD.md")
        # Editable sources stay outside the runtime catalogue and player workspaces.
        world_project.stage_template(root / "assets/templates/WorldStart", folder / "Templates/WorldStart")
        world_project.stage_templates(root, folder / "Templates/Worlds")
        shutil.copyfile(root / "Creator.bat", folder / "Creator.bat")
        # Authors get the exact compiler used above. Playing requires no Python.
        (folder / "tools/terrain").mkdir(parents=True)
        for name in ("build_package.py", "categories.json", "world_creator.py", "world_project.py"):
            shutil.copyfile(root / "tools" / name, folder / "tools" / name)
        for script in (root / "tools/terrain").glob("*.py"):
            if not script.name.startswith("test_"):
                shutil.copyfile(script, folder / "tools/terrain" / script.name)
        shutil.make_archive(str(build / "TheOpenProject"), "zip", folder)
        # Only this subtree is build-owned. Retire removed packages on incremental builds.
        previous = build / "Game/assets/Packages"
        if previous.exists():
            shutil.rmtree(previous)
        shutil.copytree(folder, build / "Game", dirs_exist_ok=True)
        # Retire old stock files only if they still match the original fixtures.
        for path in release.get("retire_files", []):
            old = build_package.package_path(build / "Game/assets", path)
            original = build_package.package_path(root / "assets", path)
            if old.is_file() and original.is_file() and old.read_bytes() == original.read_bytes():
                old.unlink()


if __name__ == "__main__":
    if sys.argv[1:] in (["preview"], ["rescue"], ["benchmark"], ["benchmark", "meridia"]):
        diagnostic(ROOT, sys.argv[1])
    elif len(sys.argv) == 1:
        package(ROOT)
    else:
        sys.exit("Expected preview, rescue or benchmark")
