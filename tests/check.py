# The test runner and timing scripts use this to reject inconsistent probe results.
# It launches the probe and validates work counts before timings can be compared.
"""Validate workload and telemetry on Linux or Windows."""
from pathlib import Path
import subprocess
import sys

EXPECTED = {"updates_per_run": 1584000, "near_samples": 16755, "far_samples": 0}
MEASURED = {"world_bytes", "peak_bytes", "near_us", "far_us"}


def validate(line):
    label, *fields = line.split()
    values = {}
    for item in fields:
        key, value = item.split("=")
        if key in values:
            raise ValueError("duplicate metric")
        values[key] = int(value)
    if label != "PASS" or set(values) != set(EXPECTED) | MEASURED:
        raise ValueError("invalid or missing telemetry")
    if any(values[key] != expected for key, expected in EXPECTED.items()):
        raise ValueError("workload changed")
    if any(values[key] <= 0 for key in MEASURED):
        raise ValueError("measurement unavailable")
    return values


def check(binary):
    for args, code, message in [
        ([], 0, ""),
        (["--stall"], 0, ""),
        (["--omit-one"], 1, "work mismatch at tick 3001"),
        (["--unknown"], 2, "usage:"),
        (["--omit-one", "extra"], 2, "usage:"),
    ]:
        result = subprocess.run([binary, *args], capture_output=True, text=True, timeout=10)
        if result.returncode != code or not result.stderr.startswith(message):
            raise SystemExit(f"unexpected result: {result}")
        if code:
            if result.stdout:
                raise SystemExit("failed run published metrics")
        else:
            if result.stderr:
                raise SystemExit(result.stderr)
            validate(result.stdout)
            for invalid in [
                result.stdout.replace("peak_bytes=", "missing="),
                result.stdout.replace("near_samples=16755", "near_samples=0"),
                result.stdout + " far_us=1",
            ]:
                try:
                    validate(invalid)
                except ValueError:
                    continue
                raise SystemExit("accepted invalid measurements")
        print((result.stderr or result.stdout).strip())


if __name__ == "__main__":
    check(Path(sys.argv[1]).resolve(strict=True))
