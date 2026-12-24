# Spatial profiling uses this to gather repeatable query timings.
# It runs the spatial executable and records samples after warm-up.
"""Record five validated spatial runs after one discarded process."""
import csv
from datetime import datetime, timezone
import hashlib
from pathlib import Path
import subprocess
import sys


def measure(binary, destination):
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    samples = []
    expected = {}
    for trial in range(6):
        start = datetime.now(timezone.utc).isoformat()
        result = subprocess.run([binary], check=True, capture_output=True, text=True, timeout=120)
        lines = result.stdout.splitlines()
        if result.stderr or len(lines) != 7 or lines[-1] != "PASS spatial equivalence and dependent stages":
            raise ValueError("incomplete spatial run")
        for i, line in enumerate(lines[:-1]):
            data = {key: int(value) for key, value in (item.split("=") for item in line.split())}
            frame = i // 2
            workers = 4 * (i % 2)
            if data["frame"] != frame or data["workers"] != workers:
                raise ValueError("unexpected workload")
            if not 1 <= data["query_threads"] <= max(1, workers):
                raise ValueError("invalid worker count")
            if min(data[k] for k in ("build_us", "full_us", "indexed_us")) <= 0:
                raise ValueError("missing timing")
            work = (data["hits"], data["checksum"])
            if work[0] < 4096 or expected.setdefault(frame, work) != work:
                raise ValueError("inconsistent results")
            if trial:
                samples.append(dict(trial=trial, utc=start, binary_sha256=digest, **data))
    if hashlib.sha256(binary.read_bytes()).hexdigest() != digest:
        raise ValueError("binary changed")
    with destination.open("x", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(samples[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(samples)


if __name__ == "__main__":
    measure(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]))
