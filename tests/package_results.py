# Windows-Test.bat uses this to share only the current diagnostic run.
# Python's ZIP writer collects the expected logs while preserving the originals.
"""Bundle only the current Windows launcher's diagnostic files."""
from datetime import datetime
from pathlib import Path
import sys
from zipfile import ZIP_DEFLATED, ZipFile


def package(root: Path, benchmark: bool) -> Path:
    names = ["Windows-Test.log", "Performance.csv", "Frames.csv", "Traction.csv"]
    if benchmark:
        names.append("Benchmark.csv")
    started = (root / "build" / "test-start").stat().st_mtime_ns
    for name in names:
        if (root / name).stat().st_mtime_ns < started:
            raise ValueError(f"{name} belongs to an earlier run")
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    output = root / f"Windows-Test-{stamp}.zip"
    with ZipFile(output, "x", compression=ZIP_DEFLATED) as archive:
        for name in names:
            archive.write(root / name, name)
    return output


if __name__ == "__main__":
    try:
        result = package(Path.cwd(), sys.argv[1:] == ["benchmark"])
    except (OSError, ValueError) as error:
        sys.exit(f"Could not package results: {error}")
    print(f"Send this ZIP: {result}")
