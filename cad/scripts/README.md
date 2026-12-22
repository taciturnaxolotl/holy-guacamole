# CAD scripts

cadquery → gmsh → CalculiX. Run everything from this folder: the generator writes its `v33m_*` scratch files here (ignored by git), and the checks and FEA read them from here.

```sh
python3 generate/concept_v33.py generate/topo_v33_0.12.npz mjf
python3 generate/hw_v33.py          # fasteners and the detailed ESC
python3 check/check_v33.py          # then printcheck_v33, tools_v33, fit_audit
python3 fea/fea_v33.py <E MPa> <allow MPa> <rho t/mm3> <label>
```

| folder | what |
|---|---|
| `generate/` | `concept_v33.py` makes the chassis, on the plan from `topo_v33.py`. `ring_fea.py` is the ring's 2D shape (`ring2d`, imported by the generator) and its tooth-hit FEA sweep. `wheel_v33.py` writes the wheel and mould into `../parts/wheel/`, `liner_variants.py` the ear liners into `../parts/liners/`, and `export_dxf.py` the cut files next to their STEPs |
| `check/` | mass and overlaps, printability and assembly, tool access, fit gaps, and the cut DXFs |
| `fea/` | frame, ring ears, skin and modes, with their shared mesher `mesh34.py` |
| `wheel_sim/` | tread and hub FEA, load checks and results |

After a change, copy the kept parts out of the scratch files:

```sh
for p in lower upper top bot; do cp v33m_$p.step ../parts/frame/$p.step; done
cp v33m_ring.step ../parts/ring/ring.step
for f in ../reference/*.step; do cp v33m_$(basename $f) $f; done
```
