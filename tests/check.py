"""Run against a compiled probe on Linux or Windows."""
from pathlib import Path
import subprocess
import sys

binary = Path(sys.argv[1]).resolve(strict=True)
for args, code, message in [
    ([], 0, "PASS updates_per_run=1584000"),
    (["--omit-one"], 1, "work mismatch at tick 3001"),
    (["--unknown"], 2, "usage:"),
    (["--omit-one", "extra"], 2, "usage:"),
]:
    result = subprocess.run([binary, *args], capture_output=True, text=True, timeout=10)
    output = result.stderr if code else result.stdout
    if result.returncode != code or not output.startswith(message):
        raise SystemExit(f"unexpected result: {result}")
    print(output.strip())
