#!/bin/sh
# Physics developers use this to compare candidate vehicle backends.
# It builds the standalone comparison programs against their local dependencies.
# Optional Jolt v5.3 comparison. Run from repo root with a clean build/props.
set -eu
root=$(cd "$1" && pwd)
mkdir -p build/vehicle-study
sed -e 's/Vec3(1,.5f,.016f)/Vec3(2.2f,.09f,.03f)/' -e 's/\.94f/2.1f/g' tests/hinge-probe.sh >build/vehicle-study/rail.sh
for n in 1 2 4; do
    echo "4.4 m side rail, 8 rad/s, $n substeps"
    if ! sh build/vehicle-study/rail.sh "$root" "$n" 8; then
        if [ "$n" = 4 ]; then exit 1; fi
        echo "Rejected at $n substeps"
    fi
done
echo "4.4 m rail, 16 rad/s, 4 substeps, initial angle -0.02"
sed "s/-.005f\*RATE/-.02f/" build/vehicle-study/rail.sh > build/vehicle-study/fast.sh
sh build/vehicle-study/fast.sh "$root" 4 16
g++ -std=c++17 -DNDEBUG -I"$root" -I"$root/UnitTests" "$root"/UnitTests/*.cpp \
    "$root/UnitTests/Physics/WheeledVehicleTests.cpp" build/props/lib.a -pthread -o build/vehicle-study/wheels
build/vehicle-study/wheels
