# Developers and the Windows diagnostic launcher use this regression runner.
# It calls the platform compiler, graphics tests and workload validators from the repository root.
"""Build and test from any directory. Use a VS developer prompt on Windows."""
from pathlib import Path
import argparse
import os
import subprocess
import sys
import tempfile

import measure_reuse
import measure_m01

root = Path(__file__).resolve().parents[1]
windows = os.name == "nt"
out = root / "build"
out.mkdir(exist_ok=True)


def run(*args, timeout=120):
    subprocess.run(args, cwd=root, check=True, timeout=timeout)


def build(name, source, *libraries):
    print(f"Building {name}", flush=True)
    target = out / (name + (".exe" if windows else ""))
    libraries += (out / "recast-1.6.0" / ("navigation.lib" if windows else "libnavigation.a"),)
    libraries += (out / ("model.obj" if windows else "model.o"),)
    if name in ("mission_browser","content","weather","track","ground","regions","participants","providers", "rotorcraft", "deathmatch", "navigation", "decisions", "perception", "atmosphere", "volumetrics", "fleet", "handling", "service", "damage", "components", "campaign", "crowds", "disclosure", "authority", "baseline", "isolation", "range_test", "content_parity", "mobility", "scenic", "gr05_ground", "range_vk", "characters", "menu_vulkan", "forest", "village", "live_convoy", "terrain_seams", "lake", "landscape_vk", "Ridge"):
        if windows:
            libraries += (out/"mission_script.obj", out/"quickjs-ng-0.19.0/qjs.lib", out/"vehicle.obj", out/"jolt-5.3.0/Jolt.lib")
        else:
            libraries += (out/"mission_script.o", out/"wasmtime-v52.0.1-x86_64-linux-c-api/lib/libwasmtime.so", "-Wl,-rpath,"+str(out/"wasmtime-v52.0.1-x86_64-linux-c-api/lib"), out/"quickjs-ng-0.19.0/libqjs.a", out/"vehicle.o", out/"jolt-5.3.0/libJolt.a")
    if windows:
        run("cl", "/nologo", "/std:c++20", "/EHsc", "/O2", "/W4", source,
            f"/Fo{out / name}.obj", f"/Fe{target}", "Psapi.lib", *libraries)
    else:
        # Optimising the full Vulkan client can exceed two minutes on a shared host.
        # Only extend compilation. Keep the runtime limits on the checks below.
        run(os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-Wall",
            "-pthread", "-Wextra", "-Wpedantic", "-Werror", source, "-o", target, *libraries,
            timeout=480 if "-lvulkan" in libraries else 120)
    return target


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--regressions-only", action="store_true",
                        help="skip Ridge when the native Windows launcher already ran it")
    parser.add_argument("--vulkan", "--render", action="store_true",
                        help="compile SPIR-V and run the Linux Vulkan 1.3 graphics checks")
    parser.add_argument("--island", action="store_true",
                        help="stream survey cells and drive the 622 m Koivu route")
    parser.add_argument("--mobility", action="store_true",
                        help="compare default and assisted Finland drives on fresh soil")
    parser.add_argument("--m01", action="store_true", help="run only the paired diagnostic isolation tests")
    parser.add_argument("--m02", action="store_true", help="run only bounded memory and queue acceptance")
    parser.add_argument("--m03", action="store_true", help="session isolation, identity and publication sweep")
    parser.add_argument("--m04", action="store_true", help="controller and action authority acceptance")
    parser.add_argument("--m05", action="store_true", help="replication permissions and delta recovery")
    parser.add_argument("--m08", action="store_true", help="shared gameplay contracts and parity")
    parser.add_argument("--m07", action="store_true", help="campaign persistence and regional snow")
    parser.add_argument("--m06", action="store_true", help="ordered spatial contacts and visibility")
    args = parser.parse_args()
    if args.vulkan and windows:
        parser.error("Use tests/Windows-Test.bat for the native graphics test")
    run(sys.executable, "tests/build_navigation.py")
    if windows:
        run("cl", "/nologo", "/std:c++20", "/EHsc", "/bigobj", "/O2", "/c", "src/content/model.cpp", f"/Fo{out / 'model.obj'}")
    else:
        run(os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-c", "src/content/model.cpp", "-o", out/"model.o")
    if (args.m01 or args.m02 or args.m03 or args.m04 or args.m05 or args.m06 or args.m07 or args.m08) and sum(vars(args).values()) != 1:
        parser.error("Run milestone checks separately")
    if not (args.m01 or args.m03 or args.m04 or args.m05 or args.m06 or args.m07 or args.m08):
        run(build("retention", "tests/acceptance/retention.cpp"))
    if args.m02:
        sys.exit(0)
    run(sys.executable, "tests/test_benchmark_results.py")
    run(sys.executable, "tests/test_crown_coverage.py")
    incident_test = build("incidents", "tests/acceptance/incidents.cpp",
                          *(("User32.lib", "Gdi32.lib") if windows else ("-l:libcairo.so.2",)))
    with tempfile.TemporaryDirectory() as scratch:
        subprocess.run([incident_test], cwd=scratch, check=True, timeout=120)
    regressions_only = args.regressions_only
    if not regressions_only:
        if windows:
            run("cmd", "/c", r"tests\build-quickjs.bat")
            subprocess.run(["cmd", "/c", "tests\\build-jolt.bat"], cwd=root, check=True)
        else:
            run(sys.executable, "tests/build_quickjs.py")
            subprocess.run([sys.executable, "tests/build_jolt.py"], cwd=root, check=True)
            run(os.environ.get("CXX", "g++"), "-std=c++20", "-O2", "-DNDEBUG", "-pthread",
                "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-isystem", out/"jolt-5.3.0",
                "-c", "src/range/vehicle.cpp", "-o", out/"vehicle.o")
        if args.m08:
            run(build("providers","tests/acceptance/providers.cpp"))
            run(build("components","tests/acceptance/components.cpp"))
            run(build("damage","tests/acceptance/damage.cpp"))
            run(build("service","tests/acceptance/service.cpp"))
            run(build("handling","tests/acceptance/handling.cpp"))
            run(build("fleet","tests/acceptance/fleet.cpp"))
            run(build("vehicle_visual","tests/acceptance/vehicle_visual.cpp"))
            run(build("atmosphere","tests/acceptance/atmosphere.cpp"))
            run(build("volumetrics","tests/acceptance/volumetrics.cpp"))
            run(build("vehicle_draw","tests/acceptance/vehicle_draw.cpp"))
            run(build("content_parity","tests/content_parity.cpp"))
            run(build("range_test","tests/range.cpp"))
            run(build("campaign","tests/acceptance/campaign.cpp"))
            sys.exit(0)
        if args.m07:
            run(sys.executable,"tests/campaign_storage.py")
            run(build("snow","tests/acceptance/snow.cpp"))
            run(build("campaign","tests/acceptance/campaign.cpp"))
            sys.exit(0)
        if args.m05:
            run(build("disclosure", "tests/acceptance/disclosure.cpp"))
            sys.exit(0)
        if args.m04:
            run(build("authority", "tests/acceptance/authority.cpp"))
            sys.exit(0)
        if args.m03:
            run(build("runtime", "tests/runtime.cpp"))
            run(build("entities", "tests/entities.cpp"))
            run(build("publication", "tests/acceptance/publication.cpp"))
        if args.m01:
            libraries = ("User32.lib", "Gdi32.lib") if windows else ("-l:libcairo.so.2",)
            measure_m01.measure(build("baseline", "tests/acceptance/baseline.cpp", *libraries))
            sys.exit(0)
        if args.m03:
            run(build("isolation", "tests/acceptance/isolation.cpp"))
            sys.exit(0)
        # This probe inspects the Jolt adapter directly and links it only once.
        jolt = out / "jolt-5.3.0"
        flags = ("/DNDEBUG", f"/I{jolt}", jolt/"Jolt.lib") if windows else (
            "-DNDEBUG", "-isystem", jolt, jolt/"libJolt.a")
        run(build("heightfield", "tests/heightfield.cpp", *flags))
        if args.m06:
            run(build("extents", "tests/acceptance/extents.cpp"))
            run(build("sight", "tests/acceptance/sight.cpp"))
            run(build("crowds", "tests/acceptance/crowds.cpp"))
            sys.exit(0)
        run(build("range_test", "tests/range.cpp"))
        run(build("content_parity", "tests/content_parity.cpp"))
    run(build("isolation", "tests/acceptance/isolation.cpp"))
    run(build("authority", "tests/acceptance/authority.cpp"))
    run(build("disclosure", "tests/acceptance/disclosure.cpp"))
    run(build("models", "tests/models.cpp"))
    run(build("content", "tests/content.cpp"))
    run(build("mission_browser", "tests/acceptance/mission_browser.cpp"))
    # Player builds already supply SDL3. Headless-only builders can still
    # verify bindings, calibration and takeover without loading device code.
    sdl = out / "lan/x64-windows"
    if windows and (sdl / "lib/SDL3.lib").is_file():
        os.environ["PATH"] = str(sdl / "bin") + os.pathsep + os.environ["PATH"]
        run(build("flight_input", "tests/flight_input.cpp", "/DTOP_SDL", f"/I{sdl / 'include'}", sdl / "lib/SDL3.lib"))
    else:
        run(build("flight_input", "tests/flight_input.cpp"))
    run(build("rotorcraft", "tests/rotorcraft.cpp"))
    run(build("deathmatch", "tests/deathmatch.cpp"))
    run(build("navigation", "tests/navigation.cpp"))
    run(build("decisions", "tests/decisions.cpp"))
    run(build("perception", "tests/perception.cpp", *(("Gdi32.lib","User32.lib") if windows else ("-l:libcairo.so.2",))))
    run(build("road_network", "tests/road_network.cpp"))
    run(build("site_details", "tests/site_details.cpp"))
    run(build("site_ground", "tests/site_ground.cpp"))
    run(build("forest_projection", "tests/acceptance/forest_projection.cpp"))
    if args.island:
        run(build("island_stream", "tests/island_stream.cpp"))
        run(build("landscape", "tests/landscape.cpp"))
    if args.island or args.mobility:
        mobility = build("mobility", "tests/mobility.cpp")
    if args.island:
        run(mobility, "0", "island")
    if args.mobility:
        run(mobility, "0", "ordinary")
        run(mobility, "0")
        run(mobility, "7")
    run(build("yard_test", "tests/yard.cpp"))
    run(build("runtime", "tests/runtime.cpp"))
    run(build("entities", "tests/entities.cpp"))
    run(build("movement", "tests/movement.cpp"))
    spatial = build("spatial", "tests/spatial.cpp")
    run(spatial)
    measure_reuse.check_retention(measure_reuse.run(spatial))
    print("PASS spatial reuse and capacity recovery", flush=True)
    run(sys.executable, "tests/check.py", build("probe", "src/probe.cpp"))
    if windows and not regressions_only:
        sdk = Path(os.environ["VULKAN_SDK"])
        run(sys.executable, "tests/vulkan_shaders.py")
        build("Ridge", "src/range/windows.cpp", "/bigobj", "/Ibuild",
              f"/I{sdk / 'Include'}", sdk / "Lib/vulkan-1.lib", "User32.lib", "Gdi32.lib", "XAudio2.lib", "Ole32.lib", "Shell32.lib")
    if args.vulkan:
        run(build("menu_layout","tests/acceptance/menu_layout.cpp"))
        run(sys.executable, "tests/vulkan_shaders.py")
        graphics = ("-Ibuild", "-lvulkan", "-l:libcairo.so.2")
        scenic = build("scenic", "tests/scenic.cpp", *graphics)
        ground = build("gr05_ground", "tests/gr05_ground.cpp", *graphics)
        run(ground, timeout=480)
        vk = build("range_vk", "tests/range_vk.cpp", *graphics)
        subprocess.run([vk, out / "ridge-vk.ppm"], cwd=root, check=True, timeout=480)
        run(build("characters", "tests/characters.cpp", *graphics))
        # Exercise the Windows SDK empty near and far macros on the Linux Vulkan build.
        menu = build("menu_vulkan", "tests/menu_vulkan.cpp", "-Dnear=", "-Dfar=", *graphics)
        subprocess.run([menu], cwd=root, check=True, timeout=180)
        if args.island:
            sweep = build("landscape_vk", "tests/landscape.cpp", "-DTOP_LANDSCAPE_GPU", *graphics)
            subprocess.run([sweep], cwd=root, check=True, timeout=480)
            # Cover the shipped regional tree path as well as the source survey.
            sys.path.insert(0, str(root / "tools"))
            from package_game import stage_assets
            trees = build("forest", "tests/forest.cpp", *graphics)
            convoy = build("live_convoy", "tests/live_convoy.cpp")
            village = build("village", "tests/village.cpp")
            seams = build("terrain_seams", "tests/terrain_seams.cpp")
            lake = build("lake", "tests/lake.cpp")
            with tempfile.TemporaryDirectory(dir=out) as tmp:
                stage_assets(root, Path(tmp))
                manifest = Path(tmp).relative_to(root) / "assets/package.json"
                subprocess.run([convoy], cwd=tmp, check=True, timeout=120)
                subprocess.run([village], cwd=tmp, check=True, timeout=120)
                # Check the capture tool with an installed mission and no extra packages.
                mods = Path(tmp) / "Mods"
                mods.mkdir(exist_ok=True)
                run(scenic, manifest, mods, "bothnia.explore", Path(tmp) / "yard.ppm", "640",
                    "-8199", "-41.12", "820", "-2.72", "-0.075", "1")
                run(seams, manifest)
                subprocess.run([lake, mods, "citadel.explore"], cwd=tmp, check=True, timeout=120)
                subprocess.run([trees, manifest, out / "forest-"], cwd=root, check=True, timeout=480)
    print("PASS additional tests" if regressions_only else "PASS automated suite", flush=True)
