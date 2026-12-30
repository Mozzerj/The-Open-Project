# The Linux regression runner builds the same vendored engine as the Windows player.
# Use the local C compiler for QuickJS and the project's C++ compiler for its adapter.
from pathlib import Path
import os
import subprocess
import zipfile

root = Path(__file__).resolve().parents[1]
import sys
sys.path.insert(0, str(root / "tools"))
from wasmtime_sdk import prepare
sdk = prepare()
archive = root / "third_party/quickjs-ng-0.19.0.zip"
out = root / "build" / archive.stem
lib = out / "libqjs.a"
if not lib.exists() or lib.stat().st_mtime < max(archive.stat().st_mtime, Path(__file__).stat().st_mtime):
    with zipfile.ZipFile(archive) as package:
        package.extractall(out)
    units = ["dtoa", "libregexp", "libunicode", "quickjs"]
    subprocess.run([os.environ.get("CC", "cc"), "-std=c11", "-D_GNU_SOURCE", "-DNDEBUG",
                    "-O2", "-c", *(s + ".c" for s in units)], cwd=out, check=True)
    subprocess.run(["ar", "rcs", lib, *(s + ".o" for s in units)], cwd=out, check=True)
subprocess.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-Wall", "-Wextra", "-Werror",
                "-DTOP_WASMTIME", "-isystem", sdk/"include", "-isystem", out, "-c", root/"src/range/mission_script.cpp", "-o", out.parent/"mission_script.o"], check=True)
