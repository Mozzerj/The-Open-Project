"""Exercise the public package compiler in disposable author and install folders.
Use the same CLI as modders. Only the manifest parity check calls the staging API
directly so terrain tests can own the expensive generation of survey files.
"""
import base64
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "assets"
sys.path.insert(0, str(ROOT / "tools"))
import build_package


def write(path, obj):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(obj), encoding="utf-8")


def payload(folder):
    return {p.relative_to(folder).as_posix(): p.read_bytes()
            for p in folder.rglob("*") if p.is_file()}


class PackageBuild(unittest.TestCase):
    def setUp(self):
        work = tempfile.TemporaryDirectory()
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)
        self.src = self.root / "author copy"
        self.out = self.root / "install"

    def cli(self, *args, error=None):
        result = subprocess.run([sys.executable, "-B", build_package.__file__, *args],
                                cwd=self.root, capture_output=True, text=True, timeout=30)
        if error is None:
            self.assertEqual(result.returncode, 0, result.stderr)
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout)
            self.assertNotIn("Traceback", result.stderr)
            self.assertIn(error, result.stderr)

    def test_official_exports(self):
        packages = {"medicine": 1, "ground": 1, "tactics": 2, "core": 11, "bothnia": 33, "fjell": 4, "sandbox": 56,
                    "skarv": 13, "body_study": 5, "head_study": 11,
                    "flightstudy": 2, "a10study": 2, "c130study": 2, "flighttest": 21,
                    "estuary": 11, "citadel": 11, "amber": 12, "meadow": 11,
                    "outpost": 6, "signals": 7}
        packages.update({
            "climate": 4,
            "landscape": 5,
            "materials": 1,
            "particles": 41,
            "sound": 1,
            "people": 4,
            "equipment": 45,
            "inventory": 4,
            "arms": 2,
            "ammunition": 2,
            "awareness": 7,
            "behaviour": 6,
            "care": 1,
            "aviation": 2,
            "motorpool": 4,
            "interface": 2,
            "sides": 4,
            "structures": 10,
            "simulation_example": 8, "scenarios": 6
        })
        # Unlisted local projects may exist under assets and must stay private.
        profile = json.loads((ASSETS / "collection.json").read_bytes())
        folders = [ASSETS] + [ASSETS / path for path in profile["packages"] + profile["templates"]]
        self.assertEqual(len(folders), len(packages))
        observed = {}
        for folder in folders:
            expected = (folder / "package.json").read_bytes()
            manifest = json.loads(expected)
            with self.subTest(package=manifest["id"]):
                self.cli("--check", folder)
                out = self.out / manifest["id"]
                generated = []
                if (folder / "design.json").is_file():
                    generated.append(manifest["definitions"]["survey"]["path"])
                actual = build_package.stage_files(folder, out, generated=generated)
                self.assertEqual(actual, manifest)
                self.assertEqual((out / "package.json").read_bytes(), expected)
                self.assertFalse(any(out.rglob("definition.json")))
                self.assertFalse(any(out.rglob("source.json")))
                if actual["id"] == "flighttest":
                    # A distinct browser name alone does not prove that the
                    # pilot received the right aircraft, profile or trial.
                    definitions = actual["definitions"]
                    for mission, aircraft, profile_id in (("brakes", "flightstudy.f16c", "f16_profile"),
                                                          ("a10", "a10study.a10", "a10_profile"),
                                                          ("c130", "c130study.c130", "c130_profile")):
                        world = definitions[mission]["world"].removeprefix("flighttest.")
                        self.assertEqual(definitions[world]["vehicle"], aircraft)
                        self.assertEqual(definitions[mission]["module.profile"], f"flighttest.{profile_id}")
                        self.assertEqual(definitions[profile_id]["path"], f"missions/{mission}/profile.js")
                        self.assertTrue((out / definitions[profile_id]["path"]).is_file())
                    for mission, case in (("brakes", "finish"), ("intact", "baseline"), ("loss", "failures")):
                        self.assertEqual(definitions[mission]["module.trialcase"], f"flighttest.{case}")
                        self.assertTrue((out / definitions[case]["path"]).is_file())
                    self.assertEqual(definitions["brakes"]["module.recovery"], "flighttest.recovery")
                    self.assertTrue((out / definitions["recovery"]["path"]).is_file())
                observed[actual["id"]] = len(actual["definitions"])
        self.assertEqual(observed, packages)

    def test_dependency_tables(self):
        package = {"id": "clinic", "version": "1", "requires": {"medicine": "^1"},
                   "optional": {"ground": ">=1.2"}, "conflicts": {"other": "*"},
                   "recommends": {"tactics": "1"}, "definitions": {"care": {"preset": "medicine.trauma"}}}
        write(self.src / "package.json", package)
        self.cli(self.src, self.out)
        self.assertEqual(json.loads((self.out / "package.json").read_bytes()), package)
        package["optional"]["ground"] = "^1.x"
        write(self.src / "package.json", package)
        self.cli(self.src, self.root / "bad", error="invalid optional")

    def test_renamed_copy(self):
        original = ASSETS / "maps/sandbox"
        shutil.copytree(original, self.src)
        self.cli(original, self.out)
        other = self.root / "Mods" / "another name"
        self.cli(self.src, other, "--cache", self.root / "cache")
        self.assertEqual(payload(self.out), payload(other))
        self.assertEqual(set(payload(other)), {"package.json", "scale.gltf", "deathmatch.js", "Equipment.md"})

    def test_author_edits_win_and_refresh_is_explicit(self):
        write(self.src / "source.json", {"id": "trial", "version": "1"})
        record = self.src / "ammunition/ball/definition.json"
        ball = json.loads((ASSETS / "Packages/ammunition/ammunition/ball/definition.json").read_bytes())
        write(record, ball)
        self.cli("--check", self.src, error="stale")
        self.cli("--refresh", self.src)
        export = self.src / "package.json"
        stale = export.read_bytes()
        write(record, dict(ball, grams=14))
        write(self.src / "ammunition/light/definition.json",
              {"id": "light", "preset": "trial.ball", "grams": 9})
        write(self.src / "models/sample/definition.json",
              {"id": "sample", "kind": "model", "source": "art/local.glb"})
        (self.src / "art").mkdir()
        model = ASSETS / "vehicles/rescue.glb"
        shutil.copyfile(model, self.src / "art/local.glb")
        (self.src / "art/notes.txt").write_text("private")
        self.cli("--check", self.src, error="stale")
        self.cli(self.src, self.out)
        self.assertEqual(export.read_bytes(), stale)
        files = payload(self.out)
        self.assertEqual(set(files), {"art/local.glb", "package.json"})
        self.assertEqual(files["art/local.glb"], model.read_bytes())
        records = json.loads(files["package.json"])["definitions"]
        self.assertEqual(records["ball"]["grams"], 14)
        self.assertNotIn("model", records["ball"])
        self.assertEqual(records["light"], {"preset": "trial.ball", "grams": 9})
        self.cli("--refresh", self.src)
        self.cli("--check", self.src)
        self.assertEqual(export.read_bytes(), files["package.json"])

    def test_refresh_broken_export(self):
        shutil.copytree(ASSETS / "templates/Outpost", self.src)
        export = self.src / "package.json"
        original = json.loads(export.read_bytes())
        export.write_bytes(b'{"id":')
        self.cli("--check", self.src, error="package.json")
        self.assertEqual(export.read_bytes(), b'{"id":')
        self.cli("--refresh", self.src)
        self.assertEqual(json.loads(export.read_bytes()), original)
        self.cli("--check", self.src)

    def test_flat_split_round_trip_with_local_art(self):
        # The public model loader resolves buffers and images relative to the
        # glTF file. Keep that directory structure through both export modes.
        art = self.src / "art"
        source = json.loads((ASSETS / "maps/sandbox/scale.gltf").read_bytes())
        buffer = source["buffers"][0]
        data = base64.b64decode(buffer["uri"].split(",")[1])
        buffer["uri"] = "box.bin"
        source["images"] = [{"uri": "textures/sample.jpg"}]
        write(art / "box.gltf", source)
        (art / "box.bin").write_bytes(data)
        (art / "textures").mkdir()
        shutil.copyfile(ASSETS / "maps/skarv/rock.jpg", art / "textures/sample.jpg")
        write(self.src / "package.json", {"id": "demo", "version": "1", "definitions": {
            "box": {"kind": "model", "source": "art/box.gltf"},
            "sample": {"preset": "demo.box"}}})
        original = payload(self.src)
        self.cli(self.src, self.out)
        self.assertEqual(payload(self.out), original)
        split = self.root / "editable"
        self.cli("--split", self.src, split)
        self.assertTrue((split / "models/sample/definition.json").is_file())
        self.cli("--check", split)
        self.cli(split, self.root / "roundtrip")
        self.assertEqual(payload(self.root / "roundtrip"), original)
        self.assertEqual(payload(self.src), original)
        (art / "box.bin").unlink()
        missing = self.root / "incomplete"
        self.cli(self.src, missing, error="box.bin")
        self.assertFalse(missing.exists())
        for uri in ("box.bin?revision=1", "box.bin#data", "../box.bin"):
            with self.subTest(uri=uri):
                buffer["uri"] = uri
                write(art / "box.gltf", source)
                self.cli(self.src, missing, error=uri)
                self.assertFalse(missing.exists())

    def test_duplicate_definition_keeps_existing_export(self):
        shutil.copytree(ASSETS / "templates/Outpost", self.src)
        write(self.src / "other/duplicate/definition.json", {"id": "exercise"})
        before = payload(self.src)
        self.cli("--refresh", self.src, error="duplicate definition exercise")
        self.cli(self.src, self.out, error="duplicate definition exercise")
        self.assertEqual(payload(self.src), before)
        self.assertFalse(self.out.exists())

    def test_missing_resource_and_invalid_paths(self):
        write(self.src / "source.json", {"id": "demo", "version": "1"})
        self.out.mkdir()
        for path, reason in [("scripts/missing.js", "missing.js"), ("../file.js", "invalid package path"),
                             ("part\\file.js", "invalid package path"), ("source.json", "reserved")]:
            with self.subTest(path=path):
                write(self.src / "resources/main/definition.json",
                      {"id": "main", "kind": "resource", "path": path})
                self.cli(self.src, self.out, error=reason)
                self.assertEqual(list(self.out.iterdir()), [])

    def test_working_directories_are_preserved(self):
        shutil.copytree(ASSETS / "templates/Outpost", self.src)
        before = payload(self.src)
        self.cli(self.src, self.src / "export", error="overlapping")
        self.cli(self.src, self.out, "--cache", self.out / "cache", error="overlapping")
        self.cli(self.src, self.out, "--cache", self.src, error="overlapping")
        self.assertEqual(payload(self.src), before)
        self.assertFalse(self.out.exists())
        write(self.out / "notes.json", {"edits": True})
        work = payload(self.out)
        self.cli(self.src, self.out, error="new or empty")
        self.assertEqual(payload(self.out), work)


if __name__ == "__main__":
    unittest.main()
