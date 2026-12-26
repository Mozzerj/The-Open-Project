# Linux developers run this after tests/build.py. Build the pinned LAN transport
# and exercise the actual dedicated executable with two separate client processes.
import os
import json
import select
from pathlib import Path
import subprocess as sp
import tempfile
import time

root = Path(__file__).resolve().parents[1]
build = root / "build"
source = Path(os.environ.get("GNS_SOURCE", build / "gns-1.4.1"))
out = Path(os.environ.get("GNS_BUILD", build / "gns-build"))
if not source.exists():
    sp.run(["git", "clone", "--depth=1", "--branch=v1.4.1",
            "https://github.com/ValveSoftware/GameNetworkingSockets.git", source], check=True)
if sp.check_output(["git", "-C", source, "rev-parse", "HEAD"]).strip() != b"505c697d0abef5da2ff3be35aa4ea3687597c3e9":
    raise RuntimeError("Unexpected GameNetworkingSockets revision")
sp.run(["cmake", "-S", source, "-B", out, "-DBUILD_SHARED_LIB=OFF", "-DBUILD_STATIC_LIB=ON",
        "-DBUILD_TESTS=ON", "-DCMAKE_BUILD_TYPE=Release"], check=True)
sp.run(["cmake", "--build", out, "--target", "GameNetworkingSockets_s", "-j3"], check=True)
server, client = build / "Server", build / "lan_test"
check = build / "participant_test"
recovery = build / "recovery"
for target, file in [(check, "tests/participants.cpp"), (server, "src/range/server.cpp"), (client, "tests/lan.cpp"), (recovery, "tests/recovery.cpp")]:
    sp.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O1", "-pthread", "-Wall", "-Wextra",
            "-Wpedantic", "-Werror", "-DSTEAMNETWORKINGSOCKETS_STATIC_LINK", "-DTOP_NETWORK",
            "-isystem", source / "include", file, build / "vehicle.o", build / "jolt-5.3.0/libJolt.a",
            build / "mission_script.o", build / "quickjs-ng-0.19.0/libqjs.a",
            out / "src/libGameNetworkingSockets_s.a", "-lprotobuf", "-lcrypto", "-o", target],
           cwd=root, check=True)

sp.run([check], cwd=root, check=True)
with tempfile.TemporaryDirectory() as tmp:
    # Keep real profiles, mods and existing player saves out of the test.
    work = Path(tmp)
    (work / "assets").symlink_to(root / "assets", target_is_directory=True)
    mod = work / "Mods" / "Trial"
    mod.mkdir(parents=True)
    (mod / "package.json").write_text(json.dumps({
        "id": "trial", "version": "1", "requires": {"core": "1"},
        "definitions": {
            "team": {"preset": "core.team", "member.00.id": 31, "member.01.id": 45},
            "weather": {"preset":"core.winter", "calendar_year":2028, "calendar_month":2, "calendar_day":29,
                        "weather_side":4, "initial_snow_mm":25},
            "session": {"preset": "core.grid", "roster": "trial.team", "network_slots": "31 45",
                        "snapshot_ticks": 4, "smoothing_ticks": 4, "environment":"trial.weather", "hours_per_second":1}
        }
    }))
    for mission in ["core.grid", "core.island", "trial.session"]:
        expected = {b"31", b"45"} if mission == "trial.session" else {b"1", b"2"}
        with sp.Popen([server, mission], cwd=work, stdout=sp.PIPE) as host:
            try:
                if not select.select([host.stdout], [], [], 30)[0] or b"ready" not in host.stdout.readline():
                    raise RuntimeError("Host could not start")
                with sp.Popen([client, mission], cwd=work, stdout=sp.PIPE) as first:
                    other = sp.check_output([client, mission], cwd=work, timeout=30)
                    one = first.communicate(timeout=30)[0]
                    if first.returncode or {one.split()[2], other.split()[2]} != expected:
                        raise RuntimeError("Expected two different authorised characters")
                    print(one.decode(), other.decode())
                time.sleep(.4)
                sp.run([client, mission], cwd=work, timeout=30, check=True)
                if mission == "core.grid":
                    mismatch = sp.run([client, "core.island"], cwd=work, timeout=30)
                    if mismatch.returncode != 1:
                        raise RuntimeError("Expected mismatched mission to disconnect")
            finally:
                host.terminate()
                if host.wait(timeout=10):
                    raise RuntimeError("Server stopped unexpectedly")

    # Keep the recovery markers in this test's disposable session.
    with sp.Popen([recovery, "host"], cwd=work, stdout=sp.PIPE) as host:
        try:
            if not select.select([host.stdout], [], [], 30)[0] or b"ready" not in host.stdout.readline():
                raise RuntimeError("Recovery host could not start")
            sp.run([recovery, "guest"], cwd=work, timeout=30, check=True)
            if host.wait(timeout=10):
                raise RuntimeError("Recovery host failed")
        finally:
            if host.poll() is None:
                host.terminate()
