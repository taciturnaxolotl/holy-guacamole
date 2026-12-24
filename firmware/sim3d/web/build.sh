#!/bin/sh
# Build the 3D match as one self-contained page: the match compiled to
# WebAssembly, MuJoCo's own WebAssembly build beside it, and the robot's CAD.
#   nix develop .#web --command sim3d/web/build.sh [output.html]
# Needs clang with the wasm32 target, wasm-ld, npm (it downloads MuJoCo, the
# version world3d.c is built against), and in Python: mujoco for its headers,
# trimesh and fast-simplification for the CAD.
set -eu
version=4.2.0
page=${1:-}
case $page in "" | /*) ;; *) page=$PWD/$page ;; esac
cd "$(dirname "$0")/../.."
page=${page:-$PWD/build-web/match-3d.html}
out=$PWD/build-web/parts-3d
mkdir -p "$out" "$(dirname "$page")"
if [ ! -f "$out/package/mujoco.wasm" ]; then
    (cd "$out" && npm pack --silent "@mujoco/mujoco@$version" && tar xzf "mujoco-mujoco-$version.tgz")
fi
headers=${MUJOCO_INCLUDE:-$(python3 -c 'import mujoco, os; print(os.path.join(os.path.dirname(mujoco.__file__), "include"))')}

# It lives in MuJoCo's memory, in a block the page allocates there. live.js
# checks that the two agree on where.
clang --target=wasm32 -O3 -nostdlib -ffreestanding -fno-math-errno -Wall -Wextra \
    -Isim3d/web/include -isystem "$headers" -Isrc -Isim -Isim3d -I. \
    -Wl,--no-entry -Wl,--allow-undefined -Wl,--import-memory -Wl,-s \
    -Wl,--global-base=917504 -Wl,-z,stack-size=262144 \
    -o "$out/match.wasm" sim3d/web/web3d.c sim3d/match3d.c sim3d/world3d.c \
    sim/pilot.c sim/opponent.c sim/camera.c brain/brain.c src/math/linalg.c \
    src/estimation/imu_geom.c src/estimation/meas_model.c src/estimation/ekf.c \
    src/estimation/accel_cal.c src/estimation/heading_ekf.c src/estimation/attitude.c \
    src/control/drift.c src/control/pid.c src/app/control_loop.c src/app/tricks.c \
    src/app/rc_command.c
python3 sim3d/web/robot.py "$out/robot.json"
python3 sim3d/web/pack.py "$out" "$page"
