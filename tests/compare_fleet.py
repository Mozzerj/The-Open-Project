"""Compare complete M08 fleet logs from the same toolchain and emit CSV for review.

The acceptance harness records suspension and soil signatures outside timed steps.
Reject missing workloads or changed results before comparing performance.
"""
import csv
from pathlib import Path
import sys


def read(path):
    expected = ["rough", "mud", "obstacle"] + [
        f"{size} {phase}" for size in (1, 5, 20, 50, 150)
        for phase in ("parked", "wake", "one", "all", "settle", "rest", "restart")
    ]
    runs = []
    for line in Path(path).read_text().splitlines():
        if not line or line.startswith("  mean_us"):
            continue
        fields = line.split()
        key = " ".join(fields[:2]) if fields[0].isdigit() else fields[0]
        if key == "rough":
            runs.append({})
        if not runs or key in runs[-1]:
            raise ValueError(f"Unexpected or repeated row in {path}: {line}")
        runs[-1][key] = dict(field.split("=", 1) for field in fields if "=" in field)
    if not runs or any(list(run) != expected for run in runs):
        raise ValueError(f"Incomplete fleet results in {path}")
    return runs


def compare(paths, header=True):
    groups = [read(path) for path in paths]
    reference = groups[0][0]
    rows = []
    for path, runs in zip(paths, groups):
        for number, run in enumerate(runs, 1):
            for key, row in run.items():
                for field in ("state", "moving" if " " in key else "z"):
                    if row[field] != reference[key][field]:
                        raise ValueError(f"{path} run {number} {key} changed {field}")
                rows.append([Path(path).name, number, key, row["state"],
                             row.get("moving", row.get("z"))] +
                            [row[k] if " " in key else "" for k in metrics])
    writer = csv.writer(sys.stdout, lineterminator="\n")
    if header:
        writer.writerow(["file", "run", "workload", "state", "moving_or_z", *metrics])
    writer.writerows(rows)


metrics = ("first_us", "p50", "p95", "p99", "consecutive_misses", "cpu_mean_us")
if __name__ == "__main__":
    if len(sys.argv) < 3:
        sys.exit("Usage: compare_fleet.py reference.log candidate.log [additional.log ...]")
    compare(sys.argv[1:])
