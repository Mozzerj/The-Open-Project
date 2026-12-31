"""Creator map projects are public editable packages, never a private save format.

Creator and the distributor use the same folder operations. A private fork
keeps working files. A release exposes only selected sources and their inputs.
No terrain imports, renderer or bake is needed to open or copy a project.
"""
from contextlib import contextmanager
import os
from pathlib import Path
import re
import shutil
import stat
import tempfile

if __package__:
    from . import build_package as package
else:
    import build_package as package


def validate_id(name: str):
    """Portable folder and package ID, with room for qualified definition names."""
    if (not isinstance(name, str) or not re.fullmatch(r"[a-z0-9][a-z0-9_-]{0,47}", name)
            or re.fullmatch(r"core|aux|con|nul|prn|com[1-9]|lpt[1-9]", name)):
        raise ValueError("Use a non-reserved ID of 1–48 lower-case letters, digits, _ or -, starting with a letter or digit")
    return name


def _plain(path):
    # Reject Windows junctions too, including on Python versions before 3.12.
    info = path.lstat()
    if (not (stat.S_ISDIR(info.st_mode) or stat.S_ISREG(info.st_mode))
            or getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT):
        raise ValueError(f"Expected a regular file or folder, no links: {path}")


def _check_path(path):
    for part in reversed((path, *path.parents)):
        if os.path.lexists(part):
            _plain(part)


@contextmanager
def _create(destination):
    """Publish the complete directory on the destination filesystem in one rename."""
    _check_path(destination)
    if destination.exists():
        raise FileExistsError(f"Choose an unused folder: {destination}")
    destination.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=destination.parent) as temp:
        work = Path(temp) / "project"
        yield work
        if os.path.lexists(destination):
            raise FileExistsError(f"Destination already exists: {destination}")
        work.rename(destination)


def templates(root: Path):
    """Installed Creator and the checkout offer the same collection of surveys."""
    root = Path(root)
    assets = root / "assets"
    profile = assets / "collection.json"
    if profile.is_file():
        folders = [package.package_path(assets, name) for name in package._read(profile)["packages"]]
    else:
        folders = sorted((root / "Templates/Worlds").glob("*"))
    return [p for p in folders if (p / "design.json").is_file()]


def _definitions(folder):
    # Match the public assembler's exclusion of nested packages.
    for path in folder.glob("*/*/definition.json"):
        if not any((path.parent / name).is_file() for name in ("source.json", "package.json")):
            yield path


def _inputs(folder, manifest, include):
    """Declare editable survey inputs explicitly so unlisted drafts stay private."""
    survey = manifest["definitions"]["survey"]["path"]
    yield from package._resources(folder, manifest, include, {survey})
    if (folder / "source.json").is_file():
        yield "source.json"
        for path in _definitions(folder):
            yield path.relative_to(folder).as_posix()
    for name in ("design.json", "ground.json", "layers.json", "routes.json", "airfields.json",
                 "settlements.json", "habitats.json", "erosion.json", "formations.json",
                 "strata.json", "cliff.json", "atlas.json",
                 "shore.png", "relief.jpg", "creator.json", "README.md", "LICENSE", "LICENSE.md"):
        if (folder / name).is_file():
            yield name
    if (folder / "strata.json").is_file():
        cfg = package._read(folder / "strata.json")
        if "boulder" in cfg:
            yield cfg["boulder"]["mesh"]
        if "photo" in cfg:
            yield cfg["photo"]
        if "scan" in cfg:
            for key in ("albedo", "height", "normal", "roughness", "ao"):
                yield cfg["scan"][key]


def stage_templates(root: Path, destination: Path):
    """Ship source templates outside the installed runtime catalogue."""
    for folder in templates(root):
        stage_template(folder, Path(destination) / folder.name)


def stage_template(folder: Path, target: Path):
    """Use the same source allowlist for the starter and the selected worlds."""
    package._separate(folder, target)
    _check_path(folder)
    for name in ("source.json", "package.json", "strata.json"):
        if os.path.lexists(folder / name):
            _plain(folder / name)
    manifest, encoded, include = package._assemble(folder)
    with _create(target) as work:
        for name in sorted(set(_inputs(folder, manifest, include))):
            source = package.package_path(folder, name)
            _check_path(source)
            output = package.package_path(work, name)
            output.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source, output)
        (work / "package.json").write_bytes(encoded)


def _rename(work, identity, title):
    manifest = package.read_package(work)
    original = manifest["id"]
    if identity == original or any(identity in manifest.get(k, {}) for k in
                                   ("requires", "members", "optional", "conflicts", "recommends")):
        raise ValueError("Choose a new ID distinct from the source and its dependencies")
    definitions = manifest["definitions"]
    path = definitions.get("survey", {}).get("path")
    if not isinstance(path, str) or Path(path).name != path or not path.endswith(".map"):
        raise ValueError("A map project needs a local survey resource")
    references = {f"{original}.{key}": f"{identity}.{key}" for key in definitions}
    titles = {d["map_name"] for d in definitions.values()
              if d.get("survey") == f"{original}.survey" and "map_name" in d}

    def update(key, record):
        # Match catalogue references, without renaming files, display text or foreign IDs.
        for field, value in record.items():
            if not isinstance(value, str) or field in package.FILE_FIELDS or field in (
                    "name", "map_name", "mode_name", "mode_description", "id"):
                continue
            if field.startswith(("stock.", "issue.", "feed.")):
                record[field] = re.sub(r"\S+", lambda m: references.get(m[0], m[0]), value)
            else:
                record[field] = references.get(value, value)
        if key == "survey":
            record["path"] = identity + ".map"
        if record.get("survey") == f"{identity}.survey":
            record["map_name"] = title
        if "world" in record and "name" in record:
            for old in titles:
                if record["name"].startswith(old + " / "):
                    record["name"] = title + record["name"][len(old):]
                    break

    def metadata(record):
        record["id"] = identity
        for field, ref in record.get("authoring", {}).items():
            record["authoring"][field] = references.get(ref, ref)

    source = work / "source.json"
    if source.is_file():
        header = package._read(source)
        metadata(header)
        source.write_bytes(package._pretty(header))
        for path in _definitions(work):
            fields = package._read(path)
            update(fields["id"], fields)
            if fields != dict(id=fields["id"], **definitions[fields["id"]]):
                path.write_bytes(package._pretty(fields))
        encoded = package._assemble(work)[1]
    else:
        metadata(manifest)
        for key, fields in definitions.items():
            update(key, fields)
        package._validate(manifest, work)
        encoded = package._pretty(manifest)
    (work / "package.json").write_bytes(encoded)


def duplicate(source: Path, destination: Path, title: str):
    """Fork into an unused folder, retaining editable records, art and private files."""
    source, destination = Path(source), Path(destination)
    identity = validate_id(destination.name)
    if not isinstance(title, str) or not title.strip():
        raise ValueError("Give the map a title")
    package._separate(source, destination)
    _check_path(source)

    def reject_links(directory, names):
        for name in names:
            _plain(Path(directory) / name)
        return ()

    with _create(destination) as work:
        shutil.copytree(source, work, ignore=reject_links, copy_function=shutil.copyfile)
        for filename in ("design.json", "ground.json"):
            package._read(work / filename)
        _rename(work, identity, title.strip())
    return destination


def starter():
    root = Path(__file__).resolve().parents[1]
    template = root / "assets/templates/WorldStart"
    if not template.is_dir():
        template = root / "Templates/WorldStart"
    return template


def new_project(destination: Path, title: str):
    """The starter is itself an editable World 2 package, using the same fork operation."""
    return duplicate(starter(), destination, title)
