# The regression runner uses this to catch excess retained storage.
# It measures the spatial test binary across changing query workloads.
"""Measure retained output capacity across sparse, clustered and dispersed scenes."""
import csv
from datetime import datetime, timezone
import hashlib
from pathlib import Path
import subprocess
import sys


def run(binary):
    result = subprocess.run([binary, "--reuse"], check=True, capture_output=True,
                            text=True, timeout=120)
    lines = result.stdout.splitlines()
    if result.stderr or len(lines) != 5 or lines[-1] != "PASS spatial reuse":
        raise ValueError("incomplete reuse test")
    frames = []
    for i, line in enumerate(lines[:-1]):
        data = {key: int(value) for key, value in (item.split("=") for item in line.split())}
        if data["frame"] != i or min(data["elapsed_us"], data["peak_bytes"]) <= 0:
            raise ValueError("invalid frame or missing measurement")
        if data["capacity_bytes"] < data["hits"] * 4 or data["hits"] < 4096:
            raise ValueError("missing work or invalid capacity")
        frames.append(data)
    work = [(row["hits"], row["checksum"]) for row in frames]
    if work[0] != work[3] or work[1] != work[2] or work[1][0] <= work[0][0]:
        raise ValueError("unexpected workload transition")
    if frames[2]["resized_lists"]:
        raise ValueError("stable cluster did not reuse buffers")
    return frames


def check_retention(frames):
    if frames[3]["capacity_bytes"] > 2 * frames[0]["capacity_bytes"]:
        raise ValueError("dispersed scene retained crowd-sized buffers")


def measure(baseline, candidate, destination):
    binaries = {"baseline": baseline, "candidate": candidate}
    digests = {name: hashlib.sha256(path.read_bytes()).hexdigest()
               for name, path in binaries.items()}
    samples = []
    expected = {}
    for trial in range(6):
        for name in (list(binaries) if trial % 2 else list(reversed(binaries))):
            start = datetime.now(timezone.utc).isoformat()
            frames = run(binaries[name])
            if name == "candidate":
                check_retention(frames)
            for row in frames:
                work = (row["hits"], row["checksum"])
                if expected.setdefault(row["frame"], work) != work:
                    raise ValueError("results differ across runs")
                if trial:
                    samples.append(dict(trial=trial, version=name, utc=start,
                                        binary_sha256=digests[name], **row))
    for name, path in binaries.items():
        if hashlib.sha256(path.read_bytes()).hexdigest() != digests[name]:
            raise ValueError("binary changed")
    with destination.open("x", newline="", encoding="utf-8") as output:
        writer = csv.DictWriter(output, fieldnames=list(samples[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(samples)


if __name__ == "__main__":
    measure(*(Path(arg).resolve(strict=True) for arg in sys.argv[1:3]), Path(sys.argv[3]))
