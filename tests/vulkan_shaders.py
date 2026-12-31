# Both Windows and headless builds call this before compiling the Vulkan client.
# It extracts the shared GLSL, invokes the shader compiler and generates matching layout data.
"""Compile the shared Ridge shaders and generate their matching std140 C++ block."""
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


def sources(name):
    return re.findall(r'R"GLSL\((.*?)\)GLSL"', (root / "src/range" / name).read_text(), re.S)


vertex, fragment = sources("shaders.hpp")
fragment += sources("smoke_shader.hpp")[0]
fragment += sources("volume_shader.hpp")[0]
varyings = ["surfaceDetail", "surfaceNormal", "particleInfo", "passCoord", "colour", "kind", "compressed", "filmDetail", "terrainNormal"]
textures = ["shadowMap", "sheet", "opaqueDepth", "turbulence", "medium", "curlField", "terrainMaps", "radiance", "treeMaps"]
fields = {}
uniform = re.compile(r'^uniform (\w+) ([^;]+);', re.M)


def extract(match):
    typ, names = match.groups()
    if typ.startswith("sampler"):
        if names=="lakeMap":
            return "layout(binding=13) "+match[0]
        if names=="stoneMaps":
            return "layout(binding=12) "+match[0]
        return f"layout(binding={textures.index(names)+1}) " + match[0]
    for name in names.split(","):
        if fields.setdefault(name, typ) != typ:
            raise ValueError(name)
    return ""


vertex, fragment = (uniform.sub(extract, src) for src in (vertex, fragment))
# Bind frame arrays once across lenses, view fields across batches and
# the two small draw selectors independently. One generator owns both ABIs.
block = ""
header = ["#pragma once", "namespace top::range::gpu {", "struct Params {"]
total = 0
sizes = []
def group(name):
    if name in ("mode", "layer"):
        return 2
    if "[" in name:
        return 0
    return 1


for part, binding in enumerate((0, 10, 11)):
    block += f"layout(std140,binding={binding}) uniform Region{part} {{\n"
    offset = 0
    for name, typ in fields.items():
        if group(name) != part:
            continue
        block += f"layout(offset={offset}) {typ} {name};\n"
        cpp = {"bool": "int", "int": "int", "float": "float", "vec3": "Vec", "vec4": "Four"}[typ]
        if "[" in name:
            offset += 16 * int(name.split("[")[1][:-1])
            cpp = "Four"
        else:
            offset += 16
        header.append(f"    alignas(16) {cpp} {name}{{}};")
    total += offset
    sizes.append(str(offset))
    block += "};\n"
header += ["};", f"static_assert(sizeof(Params)=={total});",
           "inline constexpr std::array<uint32_t,3> paramBytes{" + ",".join(sizes) + "};", "}"]
for stage, src in [("vert", vertex), ("frag", fragment)]:
    src = src.replace("#version 330 core", "#version 450\n" + block)
    for i, name in enumerate(varyings):
        src = re.sub(r"^((?:flat |smooth |noperspective )?(?:in|out) \w+ " + name + ";)",
                     rf"layout(location={i}) \1", src, flags=re.M)
    src = src.replace("out vec4 outputColour;", "layout(location=0) out vec4 outputColour;")
    if stage == "vert":
        src = src.replace("gl_VertexID", "gl_VertexIndex").replace("void main()", "void project()")
        # Offscreen row zero is the lower edge. Flip only when presenting.
        src += "\nvoid main(){project(); gl_Position.z=(mode==1||mode==4||mode==6||mode==7) ? .08 : .5*(gl_Position.z+gl_Position.w);}\n"
    path = out / ("ridge." + stage)
    path.write_text(src)
    subprocess.run([compiler, "-V", "--target-env", "vulkan1.3", str(path), "-o", str(path)+".spv"], check=True)
# The depth-only pass needs the same alpha test without binding the active shadow map as a sampler.
path = out / "branches.frag"
path.write_text("#version 450\nlayout(location=0) in vec4 surfaceDetail;\n"
                "layout(location=5) flat in int kind;\n"
                "layout(binding=9) uniform sampler2DArray treeMaps;\n"
                "void main(){if(kind>=41 && texture(treeMaps,surfaceDetail.xyz).a<.5) discard;}\n")
subprocess.run([compiler, "-V", "--target-env", "vulkan1.3", str(path), "-o", str(path)+".spv"], check=True)
path = root / "src/range/crowns.comp"
subprocess.run([compiler, "-V", "--target-env", "vulkan1.3", str(path), "-o", str(out / "crowns.comp.spv")], check=True)
(out / "ridge_params.hpp").write_text("\n".join(header)+"\n")
