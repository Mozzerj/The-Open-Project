"""Build and test from any directory. Use a VS developer prompt on Windows."""
from pathlib import Path
import argparse
import os
import subprocess
import sys

import measure_reuse

root = Path(__file__).resolve().parents[1]
windows = os.name == "nt"
out = root / "build"
out.mkdir(exist_ok=True)


def run(*args):
    subprocess.run(args, cwd=root, check=True, timeout=120)


def build(name, source, *libraries):
    print(f"Building {name}", flush=True)
    target = out / (name + (".exe" if windows else ""))
    if windows:
        run("cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/W4", source,
            f"/Fo{out / name}.obj", f"/Fe{target}", "Psapi.lib", *libraries)
    else:
        run(os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-Wall",
            "-pthread", "-Wextra", "-Wpedantic", "-Werror", source, "-o", target)
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--regressions-only", action="store_true",
                        help="skip Yard when the native Windows launcher already ran it")
    regressions_only = parser.parse_args().regressions_only
    if not regressions_only:
        run(build("yard_test", "tests/yard.cpp"))
    run(build("runtime", "tests/runtime.cpp"))
    run(build("entities", "tests/entities.cpp"))
    run(build("movement", "tests/movement.cpp"))
    spatial = build("spatial", "tests/spatial.cpp")
    run(spatial)
    measure_reuse.check_retention(measure_reuse.run(spatial))
    print("PASS spatial reuse and capacity recovery", flush=True)
    run(sys.executable, "tests/check.py", build("probe", "src/probe.cpp"))
    if windows and not regressions_only:
        build("Yard", "src/yard/windows.cpp", "User32.lib", "Gdi32.lib")
    print("PASS additional tests" if regressions_only else "PASS automated suite", flush=True)
