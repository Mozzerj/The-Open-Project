# Reuse M05 public packages to compare complete guest updates in alternating
# process order. Each crowds binary prints 50-sample means in microseconds.
import argparse
import math
from pathlib import Path
import os
import statistics
import subprocess
from measure_m05 import ROOT, trial_rosters


def run():
    parser = argparse.ArgumentParser()
    default = ROOT / "build" / ("crowds.exe" if os.name == "nt" else "crowds")
    parser.add_argument("--current", type=Path, default=default)
    parser.add_argument("--reference", type=Path)
    args = parser.parse_args()
    binaries = [args.current.resolve()]
    if args.reference:
        binaries.insert(0, args.reference.resolve())
    results = {}
    with trial_rosters() as directory:
        for i in range(6):
            for mission in ("core.grid", "trial.m3", "trial.m32", "trial.m100", "trial.m200"):
                for binary in binaries[::(-1 if i % 2 else 1)]:
                    rows = subprocess.check_output([binary, mission, directory], cwd=ROOT, text=True)
                    for line in rows.splitlines():
                        count, moving, prepare, gather, encode, update = map(float, line.split())
                        if count != (3 if mission == "core.grid" else int(mission[7:])):
                            raise ValueError("Wrong roster")
                        key = mission, int(moving), "current" if binary == binaries[-1] else "reference"
                        results.setdefault(key, []).append(prepare + gather + encode + update)
    print("mission moving binary median p95 p99 max (us per update, block means)")
    for key, times in results.items():
        if len(times) != 60:
            raise ValueError("Missing samples")
        times.sort()
        print(*key, round(statistics.median(times), 2),
              *(round(times[math.ceil(q * len(times)) - 1], 2) for q in (.95, .99, 1)))


if __name__ == "__main__":
    run()
