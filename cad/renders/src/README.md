# README renders

Classic CAD-style stills: flat matte shading, dyed black frame and plates, green TPU ear liners, no lines, transparent background. They come straight from `../../parts` and `../../reference`, the
harness samples and the KiCad board, so re-run this after any CAD or board change.

Needs [uv](https://docs.astral.sh/uv/) and KiCad 10 with its 3D models. Blender comes in as the `bpy` Python package, so there is
no separate install. Run everything from this folder:

```sh
mkdir -p build

# 1. fasteners and the detailed ESC, which only exist as STL
(cd build && uv run --python 3.12 --with cadquery python ../../../scripts/generate/hw_v33.py)

# 2. the board, with copper, mask, silkscreen and parts
kicad-cli pcb export glb -f --include-pads --include-tracks --include-zones --include-silkscreen --include-soldermask \
  --subst-models -o build/board.glb ../../../hardware/guac.kicad_pcb

# 3. meshes and edges from the STEP parts, whole and sectioned
uv run --python 3.13 --with 'cadquery-ocp<7.10' --with numpy python tessellate.py
uv run --python 3.13 --with 'cadquery-ocp<7.10' --with numpy python tessellate.py build --cut

# 4. render, then crop, add callouts, and write ../hero.png and ../*.webp
for s in hero underside exploded internals section board-top board-bottom; do
  uv run --python 3.13 --with bpy --with numpy python render.py $s
done
uv run --with pillow python finish.py
```

The exploded view has callouts, so it is saved twice, for GitHub's light and dark themes. `--color grey` or `--color green` changes the
frame and plates, `--edges` draws the CAD edges and `--grid` the ground grid (a transparent grid only suits a dark page).

The wires follow the collision-checked harness samples, smoothed. For tidiness the motor leads skip their slack loops, `internals`
leaves out the leads of the parts it hides (battery, top LED), and `section` has no wires.

For a quick look, add `--scale .5 --samples 24` to `render.py`. Colours, cameras and the exploded offsets are all in `render.py`,
and the callout text is in `finish.py`.
