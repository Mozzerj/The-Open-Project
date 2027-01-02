"""Local project service for Creator.html, shared by source and portable builds.

Only the bundled page is served. The browser sends project IDs and editable
records. Paths, compiler, preview executable and package roots stay host-owned.
"""
import base64
import hashlib
import io
import json
import math
import os
from pathlib import Path
import secrets
import shutil
import subprocess
import sys
import tempfile
import webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer

import build_package
import world_project

ROOT = Path(__file__).resolve().parents[1]
EDITABLE = {"design.json", "layers.json", "erosion.json", "strata.json", "habitats.json",
            "creator.json", "routes.json", "airfields.json", "settlements.json"}
READABLE = EDITABLE | {"ground.json"}
WATER_RANGES = {"wave_scale": (0, 2), "wave_height_m": (0, .15), "ripple_rate": (0, 5),
                "foam": (0, 1), "water_roughness": (.04, 1), "water_reflection": (0, 1),
                "water_absorption": (.05, 10)}
LIMIT = 16 * 1024 * 1024


def read_json(path):
    return build_package._read(path) if path.is_file() else {}


def water_sources(folder, requested=None):
    """Only allow water controls on existing local survey definitions."""
    if not (folder / "source.json").is_file():
        return {}
    records = {}
    for path in world_project._definitions(folder):
        name = path.relative_to(folder).as_posix()
        if requested is not None and name not in requested:
            continue
        source = read_json(path)
        if source.get("survey") == folder.name + ".survey":
            records[name] = source
    return records


def water_edit(name, original, data):
    """Reject invalid changes before publishing either the record or its export."""
    result = original.copy()
    for key in original | data:
        # Keep source spelling when JavaScript round-trips 1.0 as 1.
        if (key in original and key in data and original[key] == data[key]
                and isinstance(original[key], bool) == isinstance(data[key], bool)):
            continue
        if key != "water_motion" and key not in WATER_RANGES:
            raise ValueError(f"Only water settings can change in {name}")
        if key not in data:
            del result[key]
            continue
        value = data[key]
        if key == "water_motion":
            if value not in ("legacy", "weather", "glass", "calm", "breeze", "moderate", "chop"):
                raise ValueError(f"{name} needs a valid water_motion")
        else:
            low, high = WATER_RANGES[key]
            if type(value) not in (int, float) or not low <= value <= high:
                raise ValueError(f"{name} needs {key} from {low} to {high}")
        result[key] = value
    return result


def source_files(folder):
    # Walk once, including opaque assets and extensions in the version check.
    world_project._check_path(folder)
    for path in sorted(folder.rglob("*")):
        world_project._plain(path)
        if path.is_file():
            yield path.relative_to(folder).as_posix(), path


def revision(folder):
    digest = hashlib.sha256()
    for name, path in source_files(folder):
        if name == "creator.json":
            continue
        digest.update(name.encode() + b"\0")
        content = hashlib.sha256()
        with path.open("rb") as src:
            for block in iter(lambda: src.read(262144), b""):
                content.update(block)
        digest.update(content.digest())
    return digest.hexdigest()


def version(folder):
    state = folder / "creator.json"
    return revision(folder) + "." + (hashlib.sha256(state.read_bytes()).hexdigest() if state.exists() else "")


class Projects:
    def __init__(self, root):
        self.root = root.resolve()
        self.player = None
        tools = Path(__file__).resolve().parent
        compiler = hashlib.sha256()
        for path in [tools / "build_package.py", tools / "categories.json", *sorted((tools / "terrain").glob("*.py"))]:
            if not path.name.startswith("test_"):
                compiler.update(path.name.encode() + b"\0" + path.read_bytes())
        self.compiler = compiler.hexdigest()
        self.worlds = build_package.package_path(self.root, "Projects/Worlds")
        self.worlds.mkdir(exist_ok=True, parents=True)
        self.cache = build_package.package_path(self.root, "Cache/Creator")
        self.cache.mkdir(exist_ok=True, parents=True)
        # A power interruption between the two directory renames is recoverable.
        for previous in build_package.package_path(self.root, "Projects/Previous").glob("*"):
            target = self.path(previous.name)
            if not target.exists() and not previous.is_symlink() and (previous / "design.json").is_file():
                previous.rename(target)
        self.templates = {p.name: p for p in world_project.templates(self.root)}

    def path(self, name):
        return build_package.package_path(self.worlds, world_project.validate_id(name))

    def choices(self):
        models = []
        for name, path in self.templates.items():
            data = read_json(path / "creator.json")
            defs = build_package.read_package(path)["definitions"]
            label = next((d["map_name"] for d in defs.values() if "survey" in d and "map_name" in d), name)
            models.append(dict(id=name, title=label, suggestedId=data.get("suggestedId", ""),
                               suggestedTitle=data.get("suggestedTitle", "")))
        projects = []
        for path in sorted(self.worlds.iterdir()):
            if path.is_dir() and not path.is_symlink() and (path / "design.json").is_file():
                try:
                    self.path(path.name)
                    projects.append(path.name)
                except ValueError:
                    continue
        return dict(templates=models, projects=projects)

    def open(self, folder):
        if not (folder / "design.json").is_file():
            raise ValueError("Expected a project with design.json in Projects/Worlds")
        stamp = version(folder)
        manifest = build_package.read_package(folder)
        if manifest["id"] != folder.name:
            raise ValueError(f"Name the project folder {manifest['id']} to match the package ID.")
        files, images = {}, {}
        # Hand the browser an assembled view. Keep source.json, includes,
        # definitions and files intact on disk, including unrecognised data.
        for name in READABLE:
            path = folder / name
            if path.is_file():
                files[name] = read_json(path)
        files["package.json"] = manifest
        files.update(water_sources(folder))
        for name in ("shore.png", "relief.jpg"):
            path = folder / name
            if path.is_file() and path.stat().st_size <= LIMIT:
                images[name] = base64.b64encode(path.read_bytes()).decode()
        try:
            draft = read_json(self.draft(folder))
        except ValueError:
            # A damaged recovery record must never prevent opening the source.
            draft = {"version": None}
        return dict(id=folder.name, version=stamp, status=self.status(folder, stamp), files=files, images=images,
                    draft=draft.get("files") if draft.get("version") == stamp else None,
                    conflict=bool(draft and draft.get("version") != stamp))

    def draft(self, folder):
        return build_package.package_path(self.worlds.parent, "Recovery/" + folder.name + ".json")

    def write(self, folder, query):
        # Save the entire applied edit set together. Avoid reformatting unchanged
        # JSON, which would also invalidate the compiler's byte-level cache.
        stamp = version(folder)
        if stamp != query["version"]:
            raise ValueError("Source changed on disk. Reopen the project before saving.")
        changes = query["files"]
        if not isinstance(changes, dict) or not {"design.json", "layers.json", "creator.json"} <= set(changes):
            raise ValueError("Expected the complete set of editable map files")
        extra = set(changes) - EDITABLE
        water = water_sources(folder, extra) if extra else {}
        if extra != water.keys():
            raise ValueError("Expected the complete set of editable map files")
        updates = {}
        for name, data in changes.items():
            if not isinstance(data, dict):
                raise ValueError(f"Expected an object in {name}")
            if name in water:
                data = water_edit(name, water[name], data)
                if data != water[name]:
                    updates[name] = build_package._pretty(data)
                continue
            path = folder / name
            if (not path.exists() or data != read_json(path)) and (path.exists() or name != "layers.json" or data["features"]):
                updates[name] = build_package._pretty(data)
        draft = self.draft(folder)
        if draft.exists():
            try:
                conflict = read_json(draft).get("version") != stamp
            except ValueError:
                conflict = True
            if conflict:
                draft.rename(draft.with_suffix("." + secrets.token_hex(4) + ".conflict.json"))
        if query["action"] == "draft":
            draft.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=draft.parent) as temp:
                path = Path(temp) / "edit"
                path.write_bytes(build_package._pretty({"version": stamp, "files": changes}))
                path.replace(draft)
            return dict(version=stamp)
        if updates:
            previous = self.previous(folder)
            if previous.exists():
                shutil.rmtree(previous)
            previous.parent.mkdir(parents=True, exist_ok=True)
            with tempfile.TemporaryDirectory(dir=self.worlds.parent) as tmp:
                staged = Path(tmp) / "next"

                def reuse(source, destination):
                    try:
                        os.link(source, destination)
                    except OSError:
                        shutil.copy2(source, destination)

                shutil.copytree(folder, staged, copy_function=reuse)
                for name, data in updates.items():
                    # Never write through a link into the previous version.
                    (staged / name).unlink(missing_ok=True)
                    (staged / name).write_bytes(data)
                if updates.keys() & water.keys():
                    # Source records and their compatibility export go live together.
                    encoded = build_package._assemble(staged)[1]
                    (staged / "package.json").unlink(missing_ok=True)
                    (staged / "package.json").write_bytes(encoded)
                if stamp != version(folder):
                    raise ValueError("Source changed while saving. Reopen to review your changes.")
                folder.rename(previous)
                try:
                    staged.rename(folder)
                except OSError:
                    previous.rename(folder)
                    raise
            stamp = version(folder)
        draft.unlink(missing_ok=True)
        return dict(version=stamp, status=self.status(folder, stamp))

    def previous(self, folder):
        return build_package.package_path(self.worlds.parent, "Previous/" + folder.name)

    def output(self, folder):
        return build_package.package_path(self.cache, folder.name + "/Built")

    def status(self, folder, stamp):
        output = self.output(folder)
        if not output.exists() and output.with_name("Previous").is_dir():
            output.with_name("Previous").rename(output)
        record = read_json(output / "stamp")
        if not record:
            return "unbuilt"
        survey = build_package.package_path(output / "Map", record["survey"])
        if not (output / "Map/package.json").is_file() or not survey.is_file() or survey.stat().st_size != record["size"]:
            return "unbuilt"
        # Ignore the editor sidecar but include source assets and the public compiler.
        if stamp.split(".")[0] != record["source"] or self.compiler != record["compiler"]:
            return "stale"
        return "current"

    def build(self, folder, query):
        stamp = version(folder)
        if stamp != query["version"]:
            raise ValueError("Source changed on disk. Reopen before building.")
        status = self.status(folder, stamp)
        if status == "current":
            return dict(status=status, unchanged=True, log="Already current · No bake or package copy")
        out = self.output(folder)
        out.parent.mkdir(parents=True, exist_ok=True)
        manifest = build_package.read_package(folder)
        survey = manifest["definitions"]["survey"]["path"]
        if manifest["id"] != folder.name or Path(survey).name != survey or not survey.endswith(".map"):
            raise ValueError("Check the project ID and survey filename")
        design = read_json(folder / "design.json")
        env = dict(os.environ, PYTHONUTF8="1")
        tools = Path(__file__).resolve().parent
        deps = "terrain-python-" + str(sys.version_info.major) + "." + str(sys.version_info.minor)
        for base in (self.root / "build", self.root.parent):
            if (base / deps).is_dir():
                env["PYTHONPATH"] = str(base / deps)
                break
        with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
            staged = Path(tmp) / "Built"
            cmd = [sys.executable, tools / "build_package.py", folder, staged / "Map",
                   "--cache", out.parent / "Bake"]
            # Keep verbose child logs off the UI and away from unbounded RAM.
            with tempfile.TemporaryFile() as log:
                result = subprocess.run(cmd, cwd=self.root, env=env, stdout=log, stderr=subprocess.STDOUT)
                log.seek(max(0, log.tell() - 4096))
                lines = log.read().decode("utf-8", errors="replace").strip().splitlines()
            if result.returncode:
                if any("ModuleNotFoundError" in line for line in lines):
                    raise ValueError("Check terrain dependencies with this Python: numpy, scipy and Pillow. " +
                                     next(line for line in lines if "ModuleNotFoundError" in line))
                detail = next((s for s in reversed(lines) if "Error:" in s and "CalledProcessError" not in s), None)
                raise ValueError(detail or "\n".join(lines[-4:]) or "Terrain compilation failed")
            if version(folder) != stamp:
                raise ValueError("Source changed during compilation. Reopen and rebuild.")
            prepared = build_package.read_package(staged / "Map")
            if prepared != manifest:
                raise ValueError("Compiled package differs from editable definitions")
            path = build_package.package_path(staged / "Map", survey)
            with path.open("rb") as file:
                if file.readline(32).strip() not in (b"World 2", b"World 2B"):
                    raise ValueError("The compiler did not produce a supported survey")
            record = dict(source=stamp.split(".")[0], compiler=self.compiler, survey=survey,
                          size=path.stat().st_size, half=design["half_extent"], step=design["step"],
                          focus=design.get("focus", [0, 0]))
            # Publish matching diagnostic profiles with this exact build. A failed
            # recompile can change Bake, but must never change the current preview.
            shutil.copyfile(out.parent / "Bake/profiles", staged / "profiles")
            (staged / "stamp").write_bytes(build_package._pretty(record))
            previous = out.with_name("Previous")
            if previous.exists():
                shutil.rmtree(previous)
            if out.exists():
                out.rename(previous)
            try:
                staged.rename(out)
            except OSError:
                if previous.exists():
                    previous.rename(out)
                raise
            if previous.exists():
                shutil.rmtree(previous, ignore_errors=True)
        return dict(status="current", log=" · ".join(s for s in lines if s.startswith(("Baking", "Reusing"))) or "Built")

    def bed(self, folder):
        # Bound the transfer to the human-readable height prefix. Neither the
        # World 2 body nor World 2B's binary tiles travel through the browser.
        out = self.output(folder)
        msg = read_json(out / "stamp")
        n = 1 + 2 * msg["half"] // msg["step"]
        if not 2 <= n <= 2049:
            raise ValueError("Invalid height grid")
        file = build_package.package_path(out / "Map", msg["survey"])
        with file.open("rb") as src:
            rows = io.BytesIO()
            for i in range(5 + n):
                row = src.readline(n * 26 + 129)
                if not row.endswith(b"\n"):
                    raise ValueError(f"Invalid survey row {i + 1}")
                rows.write(row)
        return rows.getvalue()

    def prepare_view(self, folder, point, heading):
        """Build a transient ordinary mission beside, never inside, the map export."""
        out = self.output(folder)
        info = read_json(out / "stamp")
        half = info["half"]
        if (not isinstance(point, list) or len(point) != 2 or
                not all(isinstance(v, (int, float)) and 0 <= v <= half / 500 for v in point)
                or not isinstance(heading, (int, float)) or not -180 <= heading <= 180):
            raise ValueError("Choose an in-bounds preview pin and a heading between −180° and 180°")
        x, z = (round(v * 1000 - half - origin, 3) for v, origin in zip(point, info["focus"]))
        if max(abs(x), abs(z)) > 100000:
            raise ValueError("Pin exceeds the mission coordinate range of ±100 km")
        package = build_package.read_package(out / "Map")
        defs = package["definitions"]
        name = package["id"]
        matches = [key for key, rec in defs.items() if rec.get("survey") == name + ".survey"]
        if not matches:
            raise ValueError("No world definition references this package's survey")
        world = name + "." + ("world" if "world" in matches else matches[0])
        template = world_project.starter()
        mission = build_package.read_package(template)["definitions"]["explore"].copy()
        # Inherit the map's own free-roam presentation without importing a
        # mission's actors, game mode, scripts or session settings.
        scene = next((rec for rec in defs.values() if rec.get("world") == world and rec.get("noclip")), {})
        mission.update(world=world, name="Creator / Local preview", spawn_x=x, spawn_z=z,
                       heading_rad=math.radians(heading), campaign_slots=False, network_slots="", network_roster="")
        view_id = "view_" + name
        view = dict(id=view_id, version="1", requires={"core": "1", name: package["version"]},
                    definitions={"explore": mission})
        # A replacement supplies its own sky. Disabled weather still needs the
        # map's environment for the calendar, moon and authored exposure.
        for key, value in scene.items():
            if key in ("hour", "hours_per_second"):
                mission[key] = value
                continue
            if key == "environment" and scene.get("provider.weather", "disabled") != "disabled":
                continue
            if key not in ("environment", "provider.weather", "provider.volumetrics") and not key.startswith("extend.weather."):
                continue
            mission[key] = value
            # The View is a separate package. Copy only the direct declarations
            # needed by the copied links, leaving validation to the catalogue.
            if isinstance(value, str) and "." in value:
                owner = value.split(".", 1)[0]
                for group in ("requires", "optional"):
                    if owner in package.get(group, {}) and owner not in view["requires"]:
                        view.setdefault(group, {})[owner] = package[group][owner]
        with tempfile.TemporaryDirectory(dir=out.parent) as tmp:
            src = Path(tmp) / "Source"
            src.mkdir()
            (src / "package.json").write_bytes(build_package._pretty(view))
            build_package.stage_files(src, out / "View")
        return view_id + ".explore"

    def launch(self, folder, query):
        current = self.status(folder, version(folder))
        if current == "unbuilt":
            raise ValueError("Build a map before launching a 3D preview")
        if current != query["status"]:
            raise ValueError("Build status changed on disk. Reopen the project first.")
        game = self.root if (self.root / "TheOpenProject.exe").is_file() else self.root / "build/Game"
        exe = game / "TheOpenProject.exe"
        if not exe.is_file():
            raise ValueError("Build the game first. Creator needs TheOpenProject.exe to open 3D.")
        mission = self.prepare_view(folder, query["pin"], query["heading"])
        self.player = subprocess.Popen([exe, "--world-preview", self.output(folder), mission], cwd=game)
        return dict(mission=mission)

    def run(self, query):
        action = query["action"]
        if action == "list":
            return self.choices()
        folder = self.path(query["id"])
        if action in ("preview", "build") and self.player and self.player.poll() is None:
            raise ValueError("Close the active 3D preview before rebuilding or launching another")
        if action == "preview":
            return self.launch(folder, query)
        if action == "build":
            return self.build(folder, query)
        if action == "profiles":
            if self.status(folder, version(folder)) != "current":
                raise ValueError("Build the current map before inspecting routes or settlements")
            return read_json(self.output(folder) / "profiles")
        if action == "bed":
            return self.bed(folder)
        if action in ("draft", "save"):
            return self.write(folder, query)
        if action in ("new", "copy") and folder.name in self.templates:
            raise ValueError("That ID belongs to a bundled terrain. Choose another project ID.")
        if action == "new":
            world_project.new_project(folder, query["title"])
        elif action == "copy":
            name = query["source"]
            source = self.templates[name] if query["template"] else self.path(name)
            world_project.duplicate(source, folder, query["title"])
        elif action != "open":
            raise ValueError("Unknown Creator action")
        return self.open(folder)


def serve(root):
    projects = Projects(root)
    token = secrets.token_hex(32)
    html = root / "Creator.html"
    if not html.exists():
        html = root / "tools/Creator.html"
    page = html.read_text(encoding="utf-8").replace("/*PROJECT_SESSION*/null", json.dumps(token), 1).encode()

    class Local(BaseHTTPRequestHandler):
        # No file server, CORS, form submissions, remote bindings or arbitrary launches.
        protocol_version = "HTTP/1.0"

        def setup(self):
            super().setup()
            self.connection.settimeout(15)

        def reply(self, data, mime="application/json", status=200):
            if not isinstance(data, bytes):
                data = json.dumps(data, allow_nan=False).encode()
            self.send_response(status)
            self.send_header("Content-Type", mime)
            self.send_header("X-Content-Type-Options", "nosniff")
            self.send_header("X-Frame-Options", "DENY")
            self.send_header("Cache-Control", "no-store")
            self.send_header("Content-Length", str(len(data)))
            self.end_headers()
            self.wfile.write(data)

        def do_GET(self):
            if self.headers.get("Host") == address and self.path == "/":
                self.reply(page, "text/html; charset=utf-8")
            else:
                self.send_error(404)

        def do_POST(self):
            if (self.headers.get("Host") != address or self.headers.get("Origin") != "http://" + address
                    or self.path != "/project" or self.headers.get("X-Creator") != token
                    or self.headers.get_content_type() != "application/json"):
                self.send_error(403)
                return
            try:
                limit = int(self.headers.get("Content-Length", "-1"))
                if not 0 < limit <= LIMIT:
                    raise ValueError("Expected a project request up to 16 MiB")
                query = json.loads(self.rfile.read(limit), object_pairs_hook=build_package._unique)
                if query["action"] == "close":
                    self.server.finished = True
                    self.reply({})
                else:
                    result = projects.run(query)
                    self.reply(result, "application/octet-stream" if isinstance(result, bytes) else "application/json")
            except (KeyError, TypeError, AttributeError, IndexError, ArithmeticError, ValueError, OSError, RuntimeError) as exc:
                self.reply(dict(error=str(exc)), status=400)

    # Serialize project operations, including source publication and cache writes.
    with HTTPServer(("127.0.0.1", 0), Local) as server:
        server.finished = False
        address = "127.0.0.1:" + str(server.server_port)
        print("Creator open at http://" + address + "/  (Ctrl+C to stop)", flush=True)
        if __name__ == "__main__":
            webbrowser.open("http://" + address + "/")
        while not server.finished:
            server.handle_request()


if __name__ == "__main__":
    try:
        serve(ROOT)
    except KeyboardInterrupt:
        pass
