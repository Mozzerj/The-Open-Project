# Movement profiling uses this to compare sustained trajectories.
# It launches the movement binary and records its samples for comparison.
"""Compare identical sustained trajectories, preserving per-tick samples."""
import csv
from datetime import datetime, timezone
import hashlib
from math import ceil
from pathlib import Path
from statistics import mean
import subprocess
import sys

FIELDS = ("ns", "hits", "allocations", "frees", "live_bytes", "crossings", "checksum")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def collect(binary):
    result = subprocess.run([binary, "--measure"], check=True, text=True,
                            capture_output=True, timeout=120)
    lines = result.stdout.splitlines()
    if result.stderr or len(lines) != 449 or lines[-1] != "PASS movement, altitude and allocation accounting":
        raise ValueError("incomplete movement run")
    samples = []
    for line in lines[:-1]:
        values = list(map(int, line.split(",")))
        if len(values) != len(FIELDS) or min(values) < 0:
            raise ValueError("invalid sample")
        row = dict(zip(FIELDS, values))
        if not row["ns"] or row["hits"] < 768 or row["live_bytes"] < 4 * row["hits"]:
            raise ValueError("missing measurements")
        samples.append(row)
    return samples[64:]


def summary(rows):
    times = sorted(r["ns"] for r in rows)
    quantiles = [times[ceil(len(times) * p / 100) - 1] for p in (50, 95, 99, 100)]
    return dict(zip(("p50_ns", "p95_ns", "p99_ns", "max_ns"), quantiles),
                over_10ms=sum(t > 10000000 for t in times),
                allocations=sum(r["allocations"] for r in rows),
                frees=sum(r["frees"] for r in rows),
                mean_bytes=round(mean(r["live_bytes"] for r in rows)),
                peak_bytes=max(r["live_bytes"] for r in rows))


def measure(baseline, candidate, destination):
    binaries = {"baseline": baseline, "candidate": candidate}
    hashes = {name: digest(path) for name, path in binaries.items()}
    summaries, samples = [], []
    reference = None
    for trial in range(1, 5):
        for name in (list(binaries) if trial % 2 else list(reversed(binaries))):
            start = datetime.now(timezone.utc).isoformat()
            rows = collect(binaries[name])
            work = [(r["hits"], r["crossings"], r["checksum"]) for r in rows]
            if reference is None:
                reference = work
            if work != reference:
                raise ValueError("trajectory or neighbour results changed")
            summaries.append(dict(trial=trial, version=name, utc=start, sha256=hashes[name],
                                  **summary(rows)))
            for tick, row in enumerate(rows, start=64):
                samples.append(dict(trial=trial, version=name, tick=tick, **row))
    for name, path in binaries.items():
        if digest(path) != hashes[name]:
            raise ValueError("binary changed")
        print(name, summary([r for r in samples if r["version"] == name]))
    destination.mkdir()
    for filename, rows in (("runs.csv", summaries), ("ticks.csv", samples)):
        with (destination / filename).open("x", newline="", encoding="utf-8") as output:
            writer = csv.DictWriter(output, fieldnames=list(rows[0]), lineterminator="\n")
            writer.writeheader()
            writer.writerows(rows)


if __name__ == "__main__":
    measure(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:3]), Path(sys.argv[3]))
