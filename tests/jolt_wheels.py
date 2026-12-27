"""Extract the pinned upstream Jolt sources for both native builds."""
from pathlib import Path
import sys
import zipfile

def extract(folder, library, builder):
    archive = Path(__file__).resolve().parents[1] / "third_party/Jolt-5.3.0.zip"
    inputs = (archive, Path(__file__), Path(builder))
    if library.exists() and all(p.stat().st_mtime <= library.stat().st_mtime for p in inputs):
        return False
    with zipfile.ZipFile(archive) as source:
        source.extractall(folder)
    return True


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    if extract(folder, folder / "Jolt.lib", Path(__file__).with_name("build-jolt.bat")):
        (folder / "Jolt.lib").unlink(missing_ok=True)
