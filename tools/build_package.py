"""One offline source assembler for authors, the game distributor and terrain tools.
Keep editing data separate from the small, existing runtime manifest. The C++
catalogue remains responsible for inheritance, cross-package links and gameplay.
"""
import argparse
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import struct
import sys
import tempfile

TOOLS = Path(__file__).resolve().parent
FILE_FIELDS = {"path", "source", "shadow", "lod.1", "lod.2", "lod.3", "lod.4"}


def _unique(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"duplicate key {key}")
        result[key] = value
    return result


def _read(path):
    try:
        data = json.loads(path.read_text(encoding="utf-8"), object_pairs_hook=_unique)
        if not isinstance(data, dict):
            raise ValueError("expected a JSON object")
        return data
    except ValueError as error:
        raise ValueError(f"{path}: {error}") from error


def _key(name):
    return (isinstance(name, str) and re.fullmatch(r"[a-z0-9_.-]{1,96}", name)
            and not name.startswith(".") and not name.endswith(".") and ".." not in name)


def package_path(root, name):
    # Accept portable, package-relative paths on every host, including Windows.
    if (not isinstance(name, str) or ":" in name or "\\" in name
            or any(p in ("", ".", "..") for p in name.split("/"))):
        raise ValueError(f"invalid package path {name!r}")
    path = root / name
    if not path.resolve().is_relative_to(root.resolve()):
        raise ValueError(f"outside package: {name}")
    return path


def _separate(*paths):
    roots = [path.resolve() for path in paths]
    for i, root in enumerate(roots):
        for other in roots[:i]:
            if root.is_relative_to(other) or other.is_relative_to(root):
                raise ValueError(f"overlapping source, output or cache: {root} and {other}")


def _pretty(obj):
    return (json.dumps(obj, ensure_ascii=False, allow_nan=False, indent=2) + "\n").encode()


def _validate(package, folder):
    if set(package) - {"id", "version", "authoring", "requires", "optional", "conflicts", "recommends", "members", "definitions"}:
        raise ValueError(f"{folder}: unknown package metadata")
    if not _key(package.get("id")) or "." in package["id"] or not _key(package.get("version")):
        raise ValueError(f"{folder}: invalid package id or version")
    for field in ("requires", "optional", "recommends", "conflicts", "members", "authoring"):
        values = package.get(field, {})
        def valid(value):
            if _key(value):
                return True
            return field not in ("authoring", "members") and isinstance(value, str) and bool(
                re.fullmatch(r"(?:[*]|(?:>=|\^)[0-9]+(?:\.[0-9]+){0,2})", value))
        if not isinstance(values, dict) or any(not _key(k) or not valid(v) for k, v in values.items()):
            raise ValueError(f"{folder}: invalid {field}")
    definitions = package.get("definitions")
    if not isinstance(definitions, dict) or not 0 < len(definitions) <= 4096:
        raise ValueError(f"{folder}: expected 1–4096 definitions")
    for key, fields in definitions.items():
        if not _key(key) or not isinstance(fields, dict) or len(fields) > 4096:
            raise ValueError(f"{folder}: invalid definition {key}")
        for field, value in fields.items():
            if (not _key(field) or not isinstance(value, (str, float, int))
                    or (isinstance(value, str) and (len(value.encode()) > 1024 or any(ord(c)<32 for c in value)))
                    or (not isinstance(value, str) and not -1e12 <= value <= 1e12)):
                raise ValueError(f"{folder}: invalid scalar {key}.{field}")


def _assemble(folder):
    source, export = folder / "source.json", folder / "package.json"
    include = []
    if source.is_file():
        package = _read(source)
        include = package.pop("include", [])
        if not isinstance(include, list) or not all(isinstance(v, str) for v in include):
            raise ValueError(f"{source}: expected an include list of relative paths")
        if "definitions" in package:
            raise ValueError(f"{source}: put definitions in individual folders")
        found = {}
        for path in sorted(folder.glob("*/*/definition.json")):
            if (path.parent / "source.json").is_file() or (path.parent / "package.json").is_file():
                continue
            fields = _read(package_path(folder, path.relative_to(folder).as_posix()))
            key = fields.pop("id", None)
            if not _key(key):
                raise ValueError(f"{path}: missing or invalid local id")
            if key in found:
                raise ValueError(f"{path}: duplicate definition {key} in {found[key][0]}")
            found[key] = (path, fields)
        package["definitions"] = {key: found[key][1] for key in sorted(found)}
    else:
        package = _read(export)
    _validate(package, folder)
    # Older campaign keys include the exact manifest bytes. Preserve them only
    # when the entire typed document matches. A stale export never wins an edit.
    encoded = _pretty(package)
    if export.is_file():
        try:
            previous = _read(export)
        except ValueError:
            # A malformed generated export must be recoverable from the source.
            previous = None
        if json.dumps(package, sort_keys=True) == json.dumps(previous, sort_keys=True):
            package, encoded = previous, export.read_bytes()
    if len(encoded) > 4*1024*1024:
        raise ValueError(f"{folder}: manifest exceeds the catalogue limit")
    return package, encoded, include


def read_package(folder):
    return _assemble(Path(folder))[0]


def _model_files(model):
    """Follow the same local buffers and images as src/content/model.cpp."""
    if model.suffix.lower() == ".glb":
        with model.open("rb") as stream:
            header = stream.read(20)
            if len(header) != 20 or header[:4] != b"glTF" or header[16:] != b"JSON":
                raise ValueError(f"{model}: invalid GLB header")
            data = json.loads(stream.read(struct.unpack_from("<I", header, 12)[0]))
    else:
        data = _read(model)
    for field in ("buffers", "images"):
        for asset in data.get(field, []):
            uri = asset.get("uri")
            if uri is None or (field == "buffers" and isinstance(uri, str) and uri.startswith("data:")):
                continue
            if not isinstance(uri, str) or "?" in uri or "#" in uri:
                raise ValueError(f"{model}: invalid local resource {uri}")
            yield package_path(model.parent, uri)


def _resources(folder, package, include, generated):
    paths = set(include)
    for fields in package["definitions"].values():
        # Inherited resource/model records may supply only the changed path.
        if fields.get("kind") in ("model", "resource") or "preset" in fields:
            paths.update(value for key, value in fields.items()
                         if key in FILE_FIELDS and isinstance(value, str) and value)
    for relative in list(paths):
        model = package_path(folder, relative)
        if model.suffix.lower() in {".gltf", ".glb"} and model.is_file():
            paths.update(path.relative_to(folder).as_posix() for path in _model_files(model))
    files = {}
    for relative in sorted(paths):
        item = package_path(folder, relative)
        if relative in generated:
            continue
        candidates = item.rglob("*") if item.is_dir() else [item]
        for path in candidates:
            name = path.relative_to(folder).as_posix()
            if path.is_dir() or path.name in {"package.json", "source.json", "definition.json", "collection.json"}:
                if item == path:
                    raise ValueError(f"{name}: reserved source file")
                continue
            if not package_path(folder, name).is_file():
                raise FileNotFoundError(f"{folder}: missing resource {name}")
            if files.setdefault(name.casefold(), name) != name:
                raise ValueError(f"{folder}: ambiguous file name {name}")
    return files.values()


def stage_files(folder, out, *, generated=(), patch=None):
    """Publish declared payloads and the flat runtime export. Never publish authoring folders."""
    folder, out = Path(folder), Path(out)
    _separate(folder, out)
    package, encoded, include = _assemble(folder)
    if patch:
        records = package["definitions"]
        for key, fields in patch.items():
            if key not in records:
                raise ValueError(f"unknown profile definition {key}")
            if fields is None:
                del records[key]
                continue
            for field, value in fields.items():
                if value is None:
                    records[key].pop(field)
                else:
                    records[key][field] = value
        _validate(package, folder)
        # Preserve the deployed serialization of collection overrides.
        encoded = json.dumps(package, indent=2, ensure_ascii=False).encode()
        if len(encoded) > 4*1024*1024:
            raise ValueError(f"{folder}: collection patch exceeds the catalogue limit")
    files = _resources(folder, package, include, generated)
    out.mkdir(parents=True, exist_ok=True)
    for name in files:
        target = package_path(out, name)
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(folder / name, target)
    package_path(out, "package.json").write_bytes(encoded)
    return package


def build(folder, out, cache, env=None):
    """Use the survey compiler only when the source contains editable terrain."""
    _separate(folder, out, cache)
    if (folder / "design.json").is_file():
        subprocess.run([sys.executable, TOOLS / "terrain/build_world.py", folder, out, cache],
                       check=True, env=env)
    else:
        stage_files(folder, out)


def collection(folder, out, cache, env=None, templates=None, prepare=None):
    """A collection explicitly chooses packages. Unlisted work stays private."""
    _separate(folder, out, cache)
    profile = _read(folder / "collection.json")
    names = set()
    overrides = dict(profile.get("overrides", {}))
    installed = {}
    for relative in profile["packages"]:
        source = package_path(folder, relative)
        name = source.name
        if name.casefold() in names:
            raise ValueError(f"duplicate collection folder {name}")
        names.add(name.casefold())
        if prepare and env is None and (source / "design.json").is_file():
            env = prepare()
        target = out / "Packages" / name
        if name in overrides:
            if (source / "design.json").exists():
                raise ValueError("Override a mission preset rather than a baked survey")
            stage_files(source, target, patch=overrides.pop(name))
        else:
            build(source, target, cache / name, env)
        package = _read(target / "package.json")
        if package["id"] in installed:
            raise ValueError(f"duplicate package {package['id']}")
        installed[package["id"]] = package
    if overrides:
        raise ValueError(f"unknown collection overrides {sorted(overrides)}")
    if templates:
        _separate(folder, out, cache, templates)
        for relative in profile.get("templates", []):
            source = package_path(folder, relative)
            if source.name.casefold() in names:
                raise ValueError(f"duplicate collection folder {source.name}")
            names.add(source.name.casefold())
            build(source, templates / source.name, cache / source.name, env)
    generated = []
    for fields in profile.get("patch", {}).values():
        if fields and "path" in fields and fields["path"].startswith("Packages/"):
            name = fields["path"]
            if not package_path(out, name).is_file():
                raise FileNotFoundError(name)
            generated.append(name)
    base = stage_files(folder, out, generated=generated, patch=profile.get("patch"))
    names = set(base["definitions"])
    for member, version in base.get("members", {}).items():
        child = installed.get(member, {})
        if child.get("version") != version or base["id"] not in child.get("requires", {}):
            raise ValueError(f"missing, incompatible or unbound member {member} {version}")
        duplicate = names.intersection(child["definitions"])
        if duplicate:
            raise ValueError(f"duplicate public definitions in {member}: {sorted(duplicate)}")
        names.update(child["definitions"])
    return base, profile


def split(folder, out):
    """Import an existing flat runtime package, retaining its exact export."""
    if (folder / "source.json").exists():
        raise ValueError(f"{folder} is already split")
    _separate(folder, out)
    package = read_package(folder)
    categories = _read(TOOLS / "categories.json")
    definitions = package.pop("definitions")
    for name, fields in definitions.items():
        parent = fields
        visited = set()
        while "preset" in parent and parent["preset"].startswith(package["id"] + "."):
            ref = parent["preset"].split(".", 1)[1]
            if ref in visited or ref not in definitions:
                raise ValueError(f"{name}: invalid preset chain at {ref}")
            visited.add(ref)
            parent = definitions[ref]
        kind = parent.get("kind", "")
        role = fields.get("role", parent.get("role", ""))
        group = categories.get(f"{kind}:{role}", categories.get(kind, "definitions"))
        if "id" in fields:
            raise ValueError(f"{name}: id reserved for split records")
        dest = out / group / name
        dest.mkdir(parents=True, exist_ok=True)
        (dest / "definition.json").write_bytes(_pretty(dict(id=name, **fields)))
    (out / "source.json").write_bytes(_pretty(package))
    stage_files(folder, out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    for option in ("split", "collection", "check", "refresh"):
        modes.add_argument("--" + option, action="store_true")
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--cache", type=Path)
    args = parser.parse_args()
    source, out = args.source, args.output
    if args.check or args.refresh:
        if out or not (source / "source.json").is_file():
            parser.error("use --check or --refresh on one split source directory")
        package, encoded, _ = _assemble(source)
        export = source / "package.json"
        if not export.is_file() or encoded != export.read_bytes():
            if args.check:
                raise ValueError(f"{export} is stale. Run with --refresh after reviewing the changes")
            with tempfile.NamedTemporaryFile(dir=source, delete=False) as tmp:
                tmp.write(encoded)
            os.replace(tmp.name, export)
        print(f"{package['id']}: {len(package['definitions'])} definitions match {export}")
        return
    if not out:
        parser.error("provide a separate output directory")
    cache = args.cache or out.parent / ".package-cache" / out.name
    _separate(source, out, cache)
    if out.exists() and (not out.is_dir() or any(out.iterdir())):
        parser.error("use a new or empty output directory to preserve existing files")
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent) as temp:
        staged = Path(temp) / "export"
        if args.split:
            split(source, staged)
        elif args.collection:
            collection(source, staged, cache)
        else:
            build(source, staged, cache)
        if out.exists():
            out.rmdir()
        staged.rename(out)


if __name__ == "__main__":
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
