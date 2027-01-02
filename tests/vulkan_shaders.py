"""Build Vulkan shaders for Windows and offscreen tests.

Compile native GLSL using glslang. Derive C++ bindings from the same uniform
declarations so changes to frame, view or draw data cannot silently drift.
"""
from pathlib import Path
import re
import shutil
import subprocess
import os

root = Path(__file__).resolve().parents[1]
out = root / "build"
out.mkdir(exist_ok=True)
sdk = os.getenv("VULKAN_SDK")
compiler = shutil.which("glslangValidator") or shutil.which("glslang")
if sdk and os.name == "nt":
    for exe in ("glslangValidator.exe", "glslang.exe"):
        if (Path(sdk) / "Bin" / exe).is_file():
            compiler = str(Path(sdk) / "Bin" / exe)
            break
if not compiler:
    raise SystemExit("Install glslang-tools or the Vulkan SDK")


source = root / "src/range"
uniforms = (source / "uniforms.glsl").read_text(encoding="utf-8")


def params():
    """Match the three dynamic buffer ranges bound by the scene pipelines."""
    blocks = re.findall(r"layout\(std140,binding=(\d+)\) uniform Region\d+ \{(.*?)\};", uniforms, re.S)
    if [binding for binding, _ in blocks] != ["0", "10", "11"]:
        raise ValueError("Expected frame, view and draw blocks at bindings 0, 10 and 11")
    header = ["#pragma once", "namespace top::range::gpu {", "struct Params {"]
    types = {"bool": "int", "int": "int", "float": "float", "vec3": "Vec", "vec4": "Four"}
    sizes = []
    for binding, block in blocks:
        offset = 0
        for line in block.splitlines():
            field = line.partition("//")[0].strip()
            if not field:
                continue
            match = re.fullmatch(r"layout\(offset=(\d+)\) (\w+) (\w+)(?:\[(\d+)\])?;", field)
            if not match or int(match[1]) != offset:
                raise ValueError(f"uniforms.glsl binding {binding} expected offset {offset}, got {field}")
            _, kind, name, count = match.groups()
            cpp = types[kind]
            if count:
                if kind not in ("vec3", "vec4"):
                    raise ValueError(f"Expected padded vector array for {name}")
                name += f"[{count}]"
                cpp = "Four"
            header.append(f"    alignas(16) {cpp} {name}{{}};")
            offset += 16 * int(count or 1)
        sizes.append(offset)
    header += ["};", f"static_assert(sizeof(Params)=={sum(sizes)});",
               "inline constexpr std::array<uint32_t,3> paramBytes{" + ",".join(map(str, sizes)) + "};", "}"]
    return "\n".join(header) + "\n"


def compile_shader(path):
    subprocess.run([compiler, "-V", "--target-env", "vulkan1.3", str(path),
                    "-o", str(out / (path.name + ".spv"))], check=True)


header = params()
for stage, parts in (("ridge.vert", ["ridge.vert"]), ("ridge.frag", ["ridge.frag", "smoke.glsl", "volume.glsl"])):
    shader = out / stage
    sections = [uniforms] + [(source / part).read_text(encoding="utf-8") for part in parts]
    shader.write_text("\n".join(sections), encoding="utf-8")
    compile_shader(shader)
compile_shader(source / "branches.frag")
compile_shader(source / "crowns.comp")
(out / "ridge_params.hpp").write_text(header, encoding="utf-8")
