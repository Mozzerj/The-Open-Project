# Artists use this offline converter to produce rigid models for RigidAsset.
# It reads flat glTF accessors and packs indexed positions and materials into TOP1.
"""Bake rigid named Blender glTF primitives into indexed, millimetre-scale parts."""
import json
import struct
import sys
from pathlib import Path


def pack(source, destination):
    doc = json.loads(source.read_text())
    if doc["asset"]["version"] != "2.0" or doc.get("extensionsRequired"):
        raise ValueError("Expected uncompressed glTF 2.0")
    buffers = [(source.parent / b["uri"]).read_bytes() for b in doc["buffers"]]

    def read(index, shape):
        a = doc["accessors"][index]
        v = doc["bufferViews"][a["bufferView"]]
        if a["type"] != shape or "sparse" in a:
            raise ValueError("Unsupported accessor")
        layout = struct.Struct("<" + {5121:"B",5123:"H",5125:"I",5126:"f"}[a["componentType"]] *
                               {"VEC3":3,"SCALAR":1}[shape])
        start = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        data = buffers[v["buffer"]]
        return [layout.unpack_from(data, start + i*v.get("byteStride", layout.size)) for i in range(a["count"])]

    parts = {}
    for node in doc["nodes"]:
        if any(k in node for k in ("matrix","rotation","translation","scale","children","skin")):
            raise ValueError("Apply transforms and export flat parts in their pivot space")
        if "mesh" not in node:
            continue
        vertices, indices = {}, []
        for p in doc["meshes"][node["mesh"]]["primitives"]:
            if p.get("mode",4) != 4:
                raise ValueError("Triangles required")
            name = doc["materials"][p["material"]]["name"]
            kind, tint = name.split("_")
            positions = read(p["attributes"]["POSITION"], "VEC3")
            for (i,) in read(p["indices"], "SCALAR"):
                point = tuple(round(x*1000) for x in positions[i])
                vertex = struct.pack("<hhh", *point) + bytes.fromhex(tint) + bytes([int(kind)])
                indices.append(vertices.setdefault(vertex,len(vertices)))
        if len(indices)%3 or len(vertices)>65535 or len(node["name"])>15:
            raise ValueError("Invalid rigid mesh")
        parts[node["name"]] = (vertices,indices)
    with destination.open("wb") as out:
        out.write(struct.pack("<4sI",b"TOP1",len(parts)))
        for name,(vertices,indices) in sorted(parts.items()):
            out.write(struct.pack("<16sII",name.encode(),len(vertices),len(indices)))
            out.write(b"".join(vertices))
            out.write(struct.pack("<%dH"%len(indices),*indices))
            print(name,len(indices)//3,"triangles")


if __name__ == "__main__":
    pack(*map(Path,sys.argv[1:]))
