"""Build isolated M08 vehicle variants against bundled Jolt and check handling.

Run after the normal Jolt build. Keep the game adapter untouched. Fleet state
must repeat within each model, while different models have road tolerances.
"""
import math
import os
from pathlib import Path
import subprocess as sp
import sys

from compare_fleet import compare

root = Path(__file__).resolve().parents[1]
out = root / "build/hybrid"
jolt = root / "build/jolt-5.3.0"
win = os.name == "nt"
models = {"stock": "", "contact": "TOP_HYBRID_CONTACTS", "hybrid": "TOP_HYBRID_VEHICLES"}


def compile_unit(name, source, flag=""):
    obj = out / (name + (".obj" if win else ".o"))
    if win:
        cmd = ["cl", "/nologo", "/std:c++20", "/O2", "/EHsc", "/DNDEBUG",
               f"/I{jolt}", "/c", source, f"/Fo{obj}"]
    else:
        cmd = [os.environ.get("CXX", "g++"), "-std=c++20", "-pthread", "-Wall", "-Wextra",
               "-Wpedantic", "-Werror", "-O2" if flag or name == "stock" else "-O1",
               "-DNDEBUG", "-isystem", jolt, "-c", source, "-o", obj]
    if flag:
        cmd.append(("/D" if win else "-D") + flag)
    sp.run(cmd, check=True, cwd=root, stdout=sys.stderr)
    return obj


def link(name, harness, adapter):
    target = out / (name + (".exe" if win else ""))
    if win:
        cmd = ["cl", "/nologo", harness, adapter, jolt / "Jolt.lib", f"/Fe{target}", "Psapi.lib"]
    else:
        cmd = [os.environ.get("CXX", "g++"), "-pthread", harness, adapter, jolt / "libJolt.a", "-o", target]
    sp.run(cmd, check=True, cwd=root, stdout=sys.stderr)
    return target


def handling(text):
    rows = [line.split() for line in text.splitlines()]
    expected = [(str(n), str(mode)) for n in [4, 8] for mode in range(3)]
    if [tuple(row[:2]) for row in rows] != expected:
        raise ValueError("Missing handling workload")
    values = [list(map(float, row[2:])) for row in rows]
    if any(len(row) != 3 or any(not math.isfinite(x) or x <= 0 for x in row) for row in values):
        raise ValueError("Invalid handling result")
    return values


def check(reference, candidate):
    for i, (baseline, trial) in enumerate(zip(reference, candidate)):
        for name, a, b in zip(("acceleration", "braking", "turn"), baseline, trial):
            if abs(b-a) > .05*a:
                raise ValueError(f"Handling row {i+1} {name} outside 5%: {a} -> {b}")


def main():
    out.mkdir(parents=True, exist_ok=True)
    road = compile_unit("handling", "tests/acceptance/handling.cpp")
    fleet = compile_unit("fleet", "tests/acceptance/fleet.cpp")
    binaries = {}
    for name, flag in models.items():
        adapter = compile_unit(name, "src/range/vehicle.cpp", flag)
        exe = link(name + "-handling", road, adapter)
        raw = sp.check_output([exe], cwd=root, text=True)
        (out / (name + ".handling")).write_text(raw)
        values = handling(raw)
        if name == "stock":
            reference = values
        else:
            check(reference, values)
        print(name, "handling and replay passed", file=sys.stderr)
        binaries[name] = link(name + "-fleet", fleet, adapter)
    logs = {name: [] for name in models}
    for name in [*models, *reversed(models)]:
        path = out / f"{name}-{len(logs[name])+1}.log"
        with path.open("w") as log:
            sp.run([binaries[name]], cwd=root, stdout=log, check=True)
        logs[name].append(path)
    for name, paths in logs.items():
        compare(paths, header=name == "stock")


if __name__ == "__main__":
    main()
