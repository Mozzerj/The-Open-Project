"""Prepare the pinned C API for the game and tests. Never load an SDK from a mod."""
import hashlib
import os
from pathlib import Path
import shutil
import tarfile
import tempfile
from urllib.request import urlopen
import zipfile

VERSION = "52.0.1"
WINDOWS = os.name == "nt"
PLATFORM = "windows" if WINDOWS else "linux"
NAME = f"wasmtime-v{VERSION}-x86_64-{PLATFORM}-c-api"
ARCHIVE = NAME + (".zip" if WINDOWS else ".tar.xz")
DIGEST = ("18fea985003c81a45cbd63d705d0009f53ec01675dce560dc8701db0ff020c02" if WINDOWS else
          "a700878350b2bd6ac51396504acb7c5ef89817dd8e72f9e8a7be5888396c65e2")
BUILD = Path(__file__).resolve().parents[1] / "build"
SDK = BUILD / NAME


def prepare():
    BUILD.mkdir(exist_ok=True)
    archive = BUILD / ARCHIVE
    if not archive.exists():
        url = f"https://github.com/bytecodealliance/wasmtime/releases/download/v{VERSION}/{ARCHIVE}"
        print(f"Preparing Wasmtime {VERSION}", flush=True)
        with tempfile.TemporaryDirectory(dir=BUILD) as temp:
            path = Path(temp) / ARCHIVE
            with urlopen(url, timeout=90) as response, path.open("wb") as out:
                shutil.copyfileobj(response, out)
            if hashlib.sha256(path.read_bytes()).hexdigest() != DIGEST:
                raise ValueError("Wasmtime SDK digest mismatch")
            path.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != DIGEST:
        raise ValueError(f"Bad cached SDK. Remove {archive} and rebuild.")
    if not (SDK / "ready").exists():
        if WINDOWS:
            with zipfile.ZipFile(archive) as source:
                source.extractall(BUILD)
        else:
            with tarfile.open(archive) as source:
                source.extractall(BUILD, filter="data")
        (SDK / "ready").write_text(DIGEST)
    if WINDOWS:
        shutil.copyfile(SDK / "lib/wasmtime.dll", BUILD / "wasmtime.dll")
    return SDK


if __name__ == "__main__":
    prepare()
