# Developers use this to record repeatable workload comparisons.
# It runs the probe in fresh processes and uses check.py to validate each sample.
"""Record five validated pairs of fresh processes after one warm-up pair."""
import csv
from datetime import datetime, timezone
import hashlib
from pathlib import Path
import subprocess
import sys

from check import validate


def measure(binary, destination):
    digest = hashlib.sha256(binary.read_bytes()).hexdigest()
    rows = []
    for trial in range(6):
        modes = ["steady", "stall"] if trial % 2 else ["stall", "steady"]
        for mode in modes:
            args = [binary] if mode == "steady" else [binary, "--stall"]
            start = datetime.now(timezone.utc).isoformat()
            result = subprocess.run(args, check=True, capture_output=True, text=True, timeout=10)
            if result.stderr:
                raise SystemExit(result.stderr)
            row = validate(result.stdout)
            if trial:
                rows.append(dict(utc=start, binary_sha256=digest, trial=trial, mode=mode, **row))
    if hashlib.sha256(binary.read_bytes()).hexdigest() != digest:
        raise SystemExit("executable changed during measurement")
    with destination.open("x", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


if __name__ == "__main__":
    measure(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]))
