"""Compile the same pinned navigation backend for Build.bat and regression tests.
Unmodified Recast/Detour v1.6.0 (6dc1667f580357e8a2154c28b7867bea7e8ad3a7)
from github.com/recastnavigation/recastnavigation. See License.txt in the zip.
"""
from pathlib import Path
import os
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
archive = root / "third_party/recast-1.6.0.zip"
out = root / "build" / archive.stem
out.mkdir(exist_ok=True, parents=True)
windows = os.name == "nt"
lib = out / ("navigation.lib" if windows else "libnavigation.a")
adapter = root / "src/game/ai/navmesh.cpp"
if not lib.exists() or any(p.stat().st_mtime > lib.stat().st_mtime for p in
        (archive, Path(__file__), adapter, adapter.with_suffix(".hpp"), root / "src/range/math.hpp")):
    with zipfile.ZipFile(archive) as package:
        package.extractall(out)
    sources = sorted(out.glob("*/Source/*.cpp")) + [adapter]
    objects = [p.stem + (".obj" if windows else ".o") for p in sources]
    flags = (["cl", "/nologo", "/std:c++20", "/O2", "/EHsc", "/DNDEBUG", "/c"] if windows else
             [os.environ.get("CXX","g++"), "-std=c++20", "-O2", "-DNDEBUG", "-c"])
    subprocess.run([*flags, "-IRecast/Include", "-IDetour/Include", *sources], cwd=out, check=True)
    temporary = "pending.lib" if windows else "pending.a"
    (out / temporary).unlink(missing_ok=True)
    cmd = ["lib.exe", "/nologo", "/OUT:"+temporary] if windows else ["ar","rcs",temporary]
    subprocess.run([*cmd,*objects], cwd=out, check=True)
    (out / temporary).replace(lib)
