#!/bin/sh
# Build sim.wasm from the firmware and simulator sources and put it inside a
# single self-contained page. Needs clang with the wasm32 target and wasm-ld.
#   nix develop .#web --command sim/web/build.sh [output.html]
set -eu
out=${1:-}
case $out in "" | /*) ;; *) out=$PWD/$out ;; esac
cd "$(dirname "$0")"
out=${out:-../../../build-web/driving-sim.html}
mkdir -p "$(dirname "$out")"
src=../../src
wasm=$(mktemp)
trap 'rm -f "$wasm"' EXIT
clang --target=wasm32 -O3 -nostdlib -ffreestanding -fno-math-errno -Wall -Wextra \
    -Iinclude -I"$src" -I.. -I../.. -Wl,--no-entry -Wl,--allow-undefined -Wl,-s \
    -o "$wasm" web.c \
    ../match.c ../pilot.c ../camera.c ../../brain/brain.c ../plant.c ../opponent.c ../imu_synth.c \
    "$src"/math/linalg.c "$src"/estimation/imu_geom.c "$src"/estimation/meas_model.c \
    "$src"/estimation/ekf.c "$src"/estimation/accel_cal.c "$src"/estimation/heading_ekf.c \
    "$src"/control/drift.c "$src"/control/pid.c "$src"/app/control_loop.c
python3 - "$wasm" index.html "$out" <<'PY'
import base64, sys
wasm, page, out = sys.argv[1:]
b64 = base64.b64encode(open(wasm, 'rb').read()).decode()
html = open(page).read()
assert html.count('@@WASM@@') == 1
open(out, 'w').write(html.replace('@@WASM@@', b64))
print(f'{out}: {len(html) + len(b64)} bytes')
PY
