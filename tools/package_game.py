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
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def terrain_python(build):
    # Keep offline authoring dependencies out of the player and global Python.
    target = build / f"terrain-python-{sys.version_info.major}.{sys.version_info.minor}"
    env = dict(os.environ, PYTHONPATH=str(target), PYTHONUTF8="1")
    if subprocess.call([sys.executable, "-c", "import numpy, scipy.ndimage, PIL.Image"],
                       env=env, stderr=subprocess.DEVNULL):
        subprocess.run([sys.executable, "-m", "pip", "install", "--only-binary=:all:",
                        "--target", str(target), "--upgrade", "numpy", "scipy", "Pillow"], check=True)
    return env


def bake_maps(root, destination):
    """Turn each official survey into the same two files a mod author exports."""
    tools = root / "tools/terrain"
    for manifest in sorted((root / "docs/authoring").glob("*/package.json")):
        design = manifest.parent
        if not (design / "design.json").is_file():
            continue
        inputs = [design / name for name in ("design.json", "shore.png", "ground.json")]
        inputs.extend(tools / name for name in ("author.py", "grid.py", "materials.py"))
        if (design / "habitats.json").is_file():
            inputs.append(design / "habitats.json")
        if (design / "routes.json").is_file():
            inputs.extend([design / "routes.json", tools / "roads.py"])
        key = hashlib.sha256(b"".join(hashlib.sha256(p.read_bytes()).digest() for p in inputs)).hexdigest()
        cache = root / "build/terrain" / design.name
        cache.mkdir(parents=True, exist_ok=True)
        terrain = cache / "survey.map"
        stamp = cache / "digest"
        if not (terrain.is_file() and stamp.is_file() and stamp.read_text() == key):
            print("Baking terrain", design.name, flush=True)
            env = terrain_python(root / "build")
            with tempfile.TemporaryDirectory(dir=cache) as tmp:
                scratch = Path(tmp)
                subprocess.run([sys.executable, tools / "author.py", design, scratch], env=env, check=True)
                subprocess.run([sys.executable, tools / "materials.py", design, scratch, scratch / "out"],
                               env=env, check=True)
                stamp.unlink(missing_ok=True)
                (scratch / "out" / survey_name(manifest)).replace(terrain)
                stamp.write_text(key)
        else:
            print("Reusing terrain", design.name)
        folder = destination / design.name
        folder.mkdir(parents=True)
        shutil.copyfile(terrain, folder / survey_name(manifest))
        shutil.copyfile(manifest, folder / "package.json")


def survey_name(manifest):
    name = json.loads(manifest.read_text(encoding="utf-8"))["definitions"]["survey"]["path"]
    if Path(name).name != name or not name.endswith(".map"):
        raise ValueError(f"Expected a local .map filename in {manifest}")
    return name


def stage_assets(root, folder):
    """Use the identical asset tree for the release benchmark and offline distribution."""
    shutil.copytree(root / "assets", folder / "assets")
    bake_maps(root, folder / "assets/Packages")
    base = json.loads((folder / "assets/package.json").read_text(encoding="utf-8"))
    # The diagnostic launcher keeps its fixtures. Ship reusable presets
    # for creators while only instantiating playable release missions.
    release = json.loads((root / "tools/portable.json").read_text(encoding="utf-8"))
    definitions = base["definitions"]
    for name in release["mission_presets"]:
        definitions[name]["preset_only"] = True
    for name, path in release["resources"].items():
        if not (folder / "assets" / path).is_file():
            raise FileNotFoundError(path)
        definitions[name]["path"] = path
    for name, fields in release["remove_fields"].items():
        for field in fields:
            definitions[name].pop(field)
    for name in release["remove_definitions"]:
        definitions.pop(name)
    for path in release["exclude"]:
        (folder / "assets" / path).unlink()
    (folder / "assets/package.json").write_text(json.dumps(base, indent=2), encoding="utf-8")
    return base, release


def benchmark(root, release):
    """Run from the project root to keep shaders, logs and ZIP ownership unchanged."""
    build = root / "build"
    with tempfile.TemporaryDirectory(dir=build) as tmp:
        assets = root / "assets"
        args = ["benchmark"]
        if release:
            _, profile = stage_assets(root, Path(tmp))
            assets = Path(tmp) / "assets"
            args = ["benchmark-release", str((assets / "package.json").relative_to(root)),
                    profile["benchmark_mission"]]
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
        print("Workload", "release" if release else "reference", "assets", digest.hexdigest(),
              "1920x1080", "Vulkan", flush=True)
        subprocess.run([build / "Ridge.exe", *args], cwd=root, check=True)


def package(root):
    build = root / "build"
    with tempfile.TemporaryDirectory(dir=build) as staging:
        folder = Path(staging)
        (folder / "build").mkdir()
        (folder / "Mods").mkdir()
        (folder / "Missions").mkdir()
        shutil.copytree(root / "tools/templates", folder / "Templates")
        shutil.copyfile(root / "third_party/quickjs-LICENSE.txt", folder / "quickjs-LICENSE.txt")
        deps = build / "lan/x64-windows"
        if not (deps / "bin/GameNetworkingSockets.dll").is_file():
            raise FileNotFoundError("Missing GameNetworkingSockets runtime. Run Build.bat.")
        for name in ("TheOpenProject.exe", "Server.exe"):
            shutil.copyfile(build / name, folder / name)
        for dll in (deps / "bin").glob("*.dll"):
            shutil.copyfile(dll, folder / dll.name)
        for license_file in (deps / "share").glob("*/copyright"):
            dest = folder / "Licenses" / license_file.parent.name
            dest.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(license_file, dest / "copyright")
        for shader in ("ridge.vert.spv", "ridge.frag.spv", "branches.frag.spv"):
            shutil.copyfile(build / shader, folder / "build" / shader)
        shutil.copyfile(build / "jolt-5.3.0/LICENSE", folder / "Jolt-LICENSE.txt")
        template = (root / "tools/Creator.html").read_text(encoding="utf-8")
        base, release = stage_assets(root, folder)
        presets = json.dumps(base).replace("<", r"\u003c")
        (folder / "Creator.html").write_text(template.replace("/*PRESETS*/{}", presets), encoding="utf-8")
        shutil.copyfile(root / "docs/PACKAGES.md", folder / "README.md")
        shutil.make_archive(str(build / "TheOpenProject"), "zip", folder)
        # Only this subtree is build-owned. Retire removed packages on incremental builds.
        previous = build / "Game/assets/Packages"
        if previous.exists():
            shutil.rmtree(previous)
        shutil.copytree(folder, build / "Game", dirs_exist_ok=True)
        # Retire old stock files only if they still match the original fixtures.
        for path in release["exclude"]:
            old = build / "Game/assets" / path
            if old.is_file() and old.read_bytes() == (root / "assets" / path).read_bytes():
                old.unlink()


if __name__ == "__main__":
    if sys.argv[1:] in (["benchmark"], ["benchmark", "meridia"]):
        benchmark(ROOT, len(sys.argv) == 3)
    elif len(sys.argv) == 1:
        package(ROOT)
    else:
        sys.exit("Expected benchmark and optional meridia")
