# The Linux test build uses this to prepare the vehicle backend offline.
# It extracts the pinned archive and builds a static library with the local C++ toolchain.
"""Build the bundled MIT-licensed Jolt sources. No network or CMake required."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
archive = root / "third_party/Jolt-5.3.0.zip"
out = root / "build/jolt-5.3.0"
out.mkdir(parents=True, exist_ok=True)
lib = out / "libJolt.a"
if not lib.exists() or lib.stat().st_mtime < max(archive.stat().st_mtime, Path(__file__).stat().st_mtime):
    with zipfile.ZipFile(archive) as source:
        source.extractall(out)
    def compile_one(path):
        obj = path.with_suffix(".o")
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-DNDEBUG",
                        "-O1", "-ffp-contract=off", "-pthread", "-I", out,
                        "-c", path, "-o", obj], check=True)
        return obj
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        objects = list(pool.map(compile_one, sorted((out/"Jolt").rglob("*.cpp"))))
    subprocess.run(["ar", "rcs", lib, *objects], check=True)
