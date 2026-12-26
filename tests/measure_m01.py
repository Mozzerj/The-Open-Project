# tests/build.py and developers run paired M01 probes here. Separate processes
# isolate allocator history and temporary directories protect real player logs.
"""Compare before/after startup-independent session loops on identical input."""
import csv
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(binary, mode, pattern):
    with tempfile.TemporaryDirectory() as tmp:
        result = subprocess.run([binary, ROOT / "assets/package.json", "core.grid", mode, pattern],
                                cwd=tmp, stdout=subprocess.PIPE, text=True, check=True, timeout=120)
        fields = result.stdout.splitlines()[-1].split()
        if fields[:4] != ["PASS", mode, pattern, "12000"] or len(fields) != 6:
            raise ValueError("Wrong workload or incomplete verification")
        if mode == "csv":
            with (Path(tmp) / "Frames.csv").open(newline="") as stream:
                rows = csv.DictReader(stream)
                count = 0
                for count, row in enumerate(rows, 1):
                    if (int(row["frame"]) != count or row["ticks"] != "1" or
                            not row["tick1_ms"] or row["tick2_ms"] or None in row):
                        raise ValueError("Incorrect frame or tick output")
                if count != 12000:
                    raise ValueError("Incomplete capture")
        written = sum(p.stat().st_size for p in Path(tmp).glob("*.csv"))
        return (*map(int, fields[-2:]), written)


def measure(binary, repeats=5):
    for pattern in ("constant", "alternating"):
        modes = ["play", "replay", "overlay", "csv"]
        series = {mode: [] for mode in modes}
        for i in range(repeats):
            for mode in modes[::1 if i % 2 == 0 else -1]:
                series[mode].append(run(binary, mode, pattern))
        for mode, samples in series.items():
            delta = [b[1] - a[1] for a, b in zip(series["play"], samples)]
            print(pattern, mode, "runs", repeats, "median KiB growth", statistics.median(x[0] for x in samples),
                  "median loop us", statistics.median(x[1] for x in samples),
                  "median CSV bytes", statistics.median(x[2] for x in samples),
                  "paired extra us", statistics.median(delta), "paired range", min(delta), max(delta),
                  flush=True)
    run(binary, "replay", "reset")
    print("PASS M01 state, reset, replay, capture isolation and workload checks")


if __name__ == "__main__":
    measure(Path(sys.argv[1]).resolve())
