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
sp.run(["python3", "tests/build_navigation.py"], cwd=root, check=True)
server, client = build / "Server", build / "lan_test"
check = build / "participant_test"
recovery = build / "recovery"
for target, file in [(check, "tests/participants.cpp"), (server, "src/range/server.cpp"), (client, "tests/lan.cpp"), (recovery, "tests/recovery.cpp")]:
    sp.run([os.environ.get("CXX", "g++"), "-std=c++20", "-O1", "-pthread", "-Wall", "-Wextra",
            "-Wpedantic", "-Werror", "-DSTEAMNETWORKINGSOCKETS_STATIC_LINK", "-DTOP_NETWORK",
            "-isystem", source / "include", file, build / "vehicle.o", build / "model.o", build / "recast-1.6.0/libnavigation.a", build / "jolt-5.3.0/libJolt.a",
            build / "mission_script.o", build/"wasmtime-v52.0.1-x86_64-linux-c-api/lib/libwasmtime.so", "-Wl,-rpath,"+str(build/"wasmtime-v52.0.1-x86_64-linux-c-api/lib"), build / "quickjs-ng-0.19.0/libqjs.a",
            out / "src/libGameNetworkingSockets_s.a", "-lprotobuf", "-lcrypto", "-o", target],
           cwd=root, check=True)

sp.run([check], cwd=root, check=True)
with tempfile.TemporaryDirectory() as tmp:
    # Keep real profiles, mods and existing player saves out of the test.
    work = Path(tmp)
    (work / "assets").symlink_to(root / "assets", target_is_directory=True)
    mod = work / "Mods" / "Trial"
    mod.mkdir(parents=True)
    # Load the same public simulation provider in both processes. Keep native
    # behaviour on the two baseline missions.
    (mod / "weather.js").write_text("(a,n)=>{for(let i=0;i<n*8;i+=8)a[i+7]=1-a[i]}")
    (mod / "package.json").write_text(json.dumps({
        "id": "trial", "version": "1", "requires": {"core": "1"},
        "definitions": {
            "snow_code": {"kind": "resource", "path":"weather.js"},
            "partition": {"kind":"simulation_provider","contract":"snow","api":1,"program":"trial.snow_code"},
            "team": {"preset": "core.team", "member.00.id": 31, "member.01.id": 45},
            "weather": {"preset":"core.winter", "calendar_year":2028, "calendar_month":2, "calendar_day":29,
                        "weather_side":4, "initial_snow_mm":25},
            "tractor": {"preset": "core.utility", "part.drive.track_pitch_m": 2.84,
                        "hitch_x": 0, "hitch_y": 0, "hitch_z": -3},
            "trailer": {"preset": "core.utility", "drawbar_x": 0, "drawbar_y": 0, "drawbar_z": 3},
            "yard": {"preset": "core.grid_world",
                     "vehicle.01.definition": "trial.tractor", "vehicle.01.x": -45, "vehicle.01.z": 55,
                     "vehicle.02.definition": "trial.trailer", "vehicle.02.x": -45, "vehicle.02.z": 49,
                     "vehicle.02.tow": "01"},
            "session": {"preset": "core.grid", "world": "trial.yard", "roster": "trial.team", "network_slots": "31 45",
                        "network_visibility": "friendly", "player_handover": True, "snapshot_ticks": 4, "smoothing_ticks": 4, "environment":"trial.weather", "hours_per_second":1,
                        "provider.navigation":"core.foot_navigation", "nav_preload":"0 0",
                        "simulation.snow":"trial.partition","campaign_offline_environment":True}
        }
    }))
    def profile(name):
        return dict(os.environ, HOME=str(work/name))
    # A lost shutdown notification leaves the previous grant active for
    # 500 authority steps. Also keep the short normal reconnect test.
    settle = 6 if os.getenv("TOP_TEST_LOSS") else .4
    for mission in ["core.grid", "core.island", "trial.session"]:
        expected = {b"31", b"45"} if mission == "trial.session" else {b"1", b"2"}
        with sp.Popen([server, mission], cwd=work, stdout=sp.PIPE) as host:
            try:
                if not select.select([host.stdout], [], [], 30)[0] or b"ready" not in host.stdout.readline():
                    raise RuntimeError("Host could not start")
                if mission == "trial.session":
                    # Keep manifests identical while changing a single public program.
                    code = mod / "weather.js"
                    original = code.read_bytes()
                    try:
                        code.write_bytes(original + b"\n// edited")
                        mismatch = sp.run([client, mission], cwd=work, env=profile("mismatch"), timeout=30)
                        if mismatch.returncode != 1:
                            raise RuntimeError("Server accepted changed simulation source")
                        print("PASS mismatched simulation program refused")
                    finally:
                        code.write_bytes(original)
                with sp.Popen([client, mission], cwd=work, env=profile("one"), stdout=sp.PIPE) as first:
                    other = sp.check_output([client, mission], cwd=work, env=profile("two"), timeout=30)
                    one = first.communicate(timeout=30)[0]
                    if first.returncode or {one.split()[2], other.split()[2]} != expected:
                        raise RuntimeError("Expected two different authorised characters")
                    print(one.decode(), other.decode())
                time.sleep(settle)
                fresh = sp.run([client, mission], cwd=work, env=profile("three"), timeout=30)
                if fresh.returncode != 1:
                    raise RuntimeError("Fresh profile took a reserved character")
                resumed = sp.check_output([client, mission], cwd=work, env=profile("one"), timeout=30)
                if resumed.split()[2] != one.split()[2]:
                    raise RuntimeError("Return did not restore original slot")
                print("PASS reserved return", resumed.decode())
                if mission == "trial.session":
                    time.sleep(settle)
                    args = [client, mission, "exchange"]
                    with sp.Popen(args, cwd=work, env=profile("one"), stdout=sp.PIPE) as a:
                        b = sp.check_output(args, cwd=work, env=profile("two"), timeout=30)
                        result = a.communicate(timeout=30)[0]
                        if a.returncode or {result.strip(), b.strip()} != {b"handover 31 45", b"handover 45 31"}:
                            raise RuntimeError("Reciprocal character exchange failed")
                        print("PASS modded reciprocal handover")
                if mission == "core.grid":
                    mismatch = sp.run([client, "core.island"], cwd=work, env=profile("one"), timeout=30)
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
            sp.run([recovery, "guest"], cwd=work, env=profile("recovery"), timeout=30, check=True)
            if host.wait(timeout=10):
                raise RuntimeError("Recovery host failed")
        finally:
            if host.poll() is None:
                host.terminate()

    # Restart the real authority with a fresh transport. Only simulation
    # progress survives. A second launch must admit the returning guest.
    for restart in (False, True):
        if restart:
            time.sleep(1.1)  # Cross the whole-second offline clock boundary.
        with sp.Popen([server, "trial.session", "test"], cwd=work, stdout=sp.PIPE) as host:
            try:
                if not select.select([host.stdout], [], [], 30)[0]:
                    raise RuntimeError("Campaign launch timed out")
                if restart and b"Resumed campaign host-test" not in host.stdout.readline():
                    raise RuntimeError("Dedicated checkpoint unavailable")
                if b"ready" not in host.stdout.readline():
                    raise RuntimeError("Campaign host failed")
                sp.run([client, "trial.session"], cwd=work, env=profile("campaign"), timeout=30, check=True)
            finally:
                host.terminate()
                if host.wait(timeout=10):
                    raise RuntimeError("Campaign shutdown failed")
    sp.run([server, "trial.session", "test", "duplicate"], cwd=work, check=True, timeout=30)
