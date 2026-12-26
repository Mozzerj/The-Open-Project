# Developers run this after build.py --m05. A disposable public mod grows
# the core roster while the acceptance binary compares identical recipients.
from contextlib import contextmanager
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SIZES = (3, 32, 100, 200, 256)


@contextmanager
def trial_rosters():
    definitions = {}
    for count in SIZES:
        team = {"preset": "core.team"}
        for index in range(3, count):
            member = dict(id=index + 1, behaviour="guard", x=index % 15,
                          z=70 + index // 15, yaw=0, issue=index, faction="core.hostile")
            for key, value in member.items():
                team[f"member.x{index:03}.{key}"] = value
        definitions[f"t{count}"] = team
        definitions[f"m{count}"] = dict(preset="core.grid", roster=f"trial.t{count}")

    with tempfile.TemporaryDirectory() as directory:
        mod = Path(directory) / "Trial"
        mod.mkdir()
        package = dict(id="trial", version="1", requires={"core": "1"}, definitions=definitions)
        (mod / "package.json").write_text(json.dumps(package), encoding="utf-8")
        yield directory


def run():
    binary = ROOT / "build" / ("disclosure.exe" if os.name == "nt" else "disclosure")
    with trial_rosters() as directory:
        for repeat in range(5):
            for count in (SIZES if repeat % 2 == 0 else reversed(SIZES)):
                subprocess.run([binary, f"trial.m{count}", directory], cwd=ROOT, check=True)


if __name__ == "__main__":
    run()
