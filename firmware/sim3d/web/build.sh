#!/bin/sh
# Build live3d.js: the 3D match compiled for the browser, with MuJoCo's own
# WebAssembly build beside it, for build_replay.py to put in the page.
#   nix develop .#web --command sim3d/web/build.sh [output directory]
# Needs clang with the wasm32 target, wasm-ld, npm (it downloads MuJoCo, the
# version world3d.c is built against) and Python's mujoco for its headers.
set -eu
version=4.2.0
out=${1:-build-web/live3d}
mkdir -p "$out"
out=$(cd "$out" && pwd)
cd "$(dirname "$0")/../.."
if [ ! -f "$out/package/mujoco.wasm" ]; then
    (cd "$out" && npm pack --silent "@mujoco/mujoco@$version" && tar xzf "mujoco-mujoco-$version.tgz")
fi
headers=${MUJOCO_INCLUDE:-$(python3 -c 'import mujoco, os; print(os.path.join(os.path.dirname(mujoco.__file__), "include"))')}

# It lives in MuJoCo's memory, in a block the page allocates there: BLOCK in
# live.js checks that the two agree on where.
clang --target=wasm32 -O3 -nostdlib -ffreestanding -fno-math-errno -Wall -Wextra \
    -Isim3d/web/include -isystem "$headers" -Isrc -Isim -Isim3d -I. \
    -Wl,--no-entry -Wl,--allow-undefined -Wl,--import-memory -Wl,-s \
    -Wl,--global-base=917504 -Wl,-z,stack-size=262144 \
    -o "$out/match.wasm" sim3d/web/web3d.c sim3d/match3d.c sim3d/world3d.c \
    sim/pilot.c sim/opponent.c sim/camera.c brain/brain.c src/math/linalg.c \
    src/estimation/imu_geom.c src/estimation/meas_model.c src/estimation/ekf.c \
    src/estimation/accel_cal.c src/estimation/heading_ekf.c \
    src/control/drift.c src/control/pid.c src/app/control_loop.c
python3 sim3d/web/pack.py "$out"
