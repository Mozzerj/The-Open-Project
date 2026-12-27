"""Apply the shared wheel bounds check to the extracted Jolt 5.3 build.
Both native builds use the same source. Leave the upstream archive untouched.
"""
from pathlib import Path
import sys
import zipfile

def extract(folder, library, builder):
    archive = Path(__file__).resolve().parents[1] / "third_party/Jolt-5.3.0.zip"
    inputs = (archive, Path(__file__), Path(__file__).with_name("wheel_bounds.hpp"), Path(builder))
    if library.exists() and all(p.stat().st_mtime <= library.stat().st_mtime for p in inputs):
        return False
    with zipfile.ZipFile(archive) as source:
        source.extractall(folder)
    prepare(folder)
    return True


def prepare(folder):
    path = Path(folder) / "Jolt/Physics/Collision/Shape/HeightFieldShape.cpp"
    source = path.read_text()
    start = source.index("void HeightFieldShape::sCastConvexVsHeightField(")
    end = source.index("void HeightFieldShape::sCastSphereVsHeightField(", start)
    visitor = source[start:end]
    if "WheelBounds" in visitor:
        raise RuntimeError("Re-extract clean Jolt sources before patching")
    for old, new in [
        ("// Create sub shape id for this part", """if (mWheel.Misses(inV0, inV1, inV2, mCollector.GetPositiveEarlyOutFraction()))
                return;
            // Create sub shape id for this part"""),
        ("		const HeightFieldShape *", "		WheelBounds mWheel;\n        const HeightFieldShape *"),
        ("visitor.mShape2 = shape;", """visitor.mShape2 = shape;
    visitor.mWheel.Init(inShapeCast, inShapeCastSettings, inScale);"""),
    ]:
        if visitor.count(old)!=1:
            raise RuntimeError("Recheck wheel bounds for this Jolt version")
        visitor = visitor.replace(old,new)
    header = Path(__file__).with_name("wheel_bounds.hpp").read_text()
    prefix = source[:start].replace("#include <Jolt/Jolt.h>",
        "#include <Jolt/Jolt.h>\n#include <Jolt/Physics/Collision/Shape/CylinderShape.h>")
    path.write_text(prefix + header + "\n" + visitor + source[end:])


if __name__ == "__main__":
    folder = Path(sys.argv[1])
    if extract(folder, folder / "Jolt.lib", Path(__file__).with_name("build-jolt.bat")):
        (folder / "Jolt.lib").unlink(missing_ok=True)
