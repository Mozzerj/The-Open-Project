# The Linux test build uses this to prepare the vehicle backend offline.
# It extracts the pinned archive and builds a static library with the local C++ toolchain.
"""Build the bundled MIT-licensed Jolt sources. No network or CMake required."""
import concurrent.futures
import os
from pathlib import Path
import subprocess
from jolt_wheels import extract

root = Path(__file__).resolve().parents[1]
out = root / "build/jolt-5.3.0"
out.mkdir(parents=True, exist_ok=True)
lib = out / "libJolt.a"
if extract(out, lib, __file__):
    def compile_one(path):
        obj = path.with_suffix(".o")
        subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-DNDEBUG",
                        "-O1", "-ffp-contract=off", "-pthread", "-I", out,
                        "-c", path, "-o", obj], check=True)
        return obj
    with concurrent.futures.ThreadPoolExecutor(max_workers=min(6, os.cpu_count() or 1)) as pool:
        objects = list(pool.map(compile_one, sorted((out/"Jolt").rglob("*.cpp"))))
    subprocess.run(["ar", "rcs", lib, *objects], check=True)
