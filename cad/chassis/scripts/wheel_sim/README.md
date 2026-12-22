# Wheel sims (2026-12-22)

Large-strain FEA of the cast tread, linear FEA of the hub, and closed-form load checks. These are simulations. Nothing here has been spun yet.

## Loads at 4000 rpm
The wheel turns at about 11,000 rpm on its own axle while the bot spins, so the bot's ~1000 g is only part of the load.

| Load on the tread | Size | Direction |
|---|---|---|
| Bot spin | ~1000 g | outboard along the axle, steady |
| Wheel's own spin | ~2600 g | outward from the axle, steady |
| The two combined (Coriolis) | ±1900 g | along the axle, reverses every wheel turn |

The last one is also what bends the hub: about 1.2 N·m of gyroscopic moment from the wheel alone. The MR128 sees about 264 N axial and 110 N radial, using a guessed 25 g motor bell. That is within its rating, with little left for impacts.

## Tread: speed where it leaves the hub
| Tread, no bond to the hub | Holds to | Gone by |
|---|---|---|
| Old, 40A, dovetails only | 1500–2000 rpm | 2000–2500 |
| Old shape, 50A, dovetails only | 2500–3000 | 3000–3500 |
| Old shape, 40A + 5 turns of braid | 4000–4500, but leans 0.9–1.1 mm outboard into a 0.55 mm gap | 4500–5000 |
| Old shape, 50A + 5 turns of braid | 5000 | not reached |
| **Current: 40A, 2.5 × 11.4 mm, 8 turns** | **5000, but rubs the well above about 4500** | not reached |

![Tread cross-sections at speed](img/tread.png)

Ranges span friction coefficients of 0 to 0.5; the last two rows used 0.5. A tread perfectly bonded to the hub holds to 5000 rpm in every grade tried.

The lean is the rubber shearing sideways, so more line barely helps; a thinner tread does. Current tread against its 1.15 mm CAD gap to the well end wall:

| Speed | Worst slice, unbonded | Gap left | Full 3D ring, unbonded | Full 3D ring, bonded |
|---|---|---|---|---|
| 4000 rpm | 0.67 mm | 0.48 mm | 0.60 mm | 0.25 mm |
| 4500 rpm | 0.86 mm | 0.29 mm | – | – |
| 5000 rpm | 1.20 mm | none, it rubs | 0.91 mm | 0.39 mm |

The 3D ring uses a coarse mesh. MJF is ±0.3 mm on the wall, so 4000 rpm is covered with about 0.18 mm for casting error. Measure the real gap (see `../../../fab/wheel_mould/README.md`).

### Without the line
Nothing tried holds the 40A tread clear of the wall at 4000 rpm unless the urethane bonds to the hub (`no_line.py`):

| Hub feature, no line | Result |
|---|---|
| Five layouts of 2 mm deep undercut channels, incl. one with a 2 mm tread | all let go by 3000 rpm, some at 2000 |
| Slots through the rim, 40% of it cut away | at 4000 rpm the tread leans 1.5–2.1 mm into the 1.15 mm gap |
| Slots through the rim, 60% cut away | 1.1–1.4 mm lean, and little rim left |

The slot rows are idealised (rubber held rigidly inside the rim), so real ones would do worse. 40A is simply too soft: a free ring of it runs away above about 3500 rpm.

## Hub: stress at 4000 rpm
| Hub | Reversing | Steady | Strength |
|---|---|---|---|
| Old, five 3 × 3 mm spokes, PA11 | 49 MPa | 26 MPa | ~52 |
| Old, PLA+ | 51 | 28 | ~27 printed |
| Current, six 1.6 × 9 mm ribs, PA11 | 16 | 9 | ~52 |
| Current, PLA+ | 17 | 10 | ~27 printed |

![Reversing stress in the old and new hub](img/hub_stress.png)

PLA+ is for fit checks and low speed only: it softens at about 55 °C and the hub bolts to the motor. A hard landing on the wheel edge can still overload the hub: 100 N there gives about 36–43 MPa (77–87 on the old one), and about 53 MPa right beside a line tie-off hole, which is at PA11's strength.

`wall_check.py` looks for walls under three lines of a 0.4 mm nozzle. The old screw-head recesses broke through the edge of the boss, so that wall couldn't print. They now have 1.3 mm all round. The only thin walls left are the dovetail lips, which are one line wide.

## Limits
- The tread was simulated as a straight Ø42 cylinder. The mould's 0.5° draft makes the real one up to 0.1 mm thinner toward the outboard side, so slightly lighter.
- The 12 tread ribs, hub flex under the tread, floor contact and heating are left out of the tread model.
- Rubber stiffness comes from Smooth-On's 100% modulus figures.
- Hub peaks ignore the hottest 0.3 mm³, which sits on sharp corners.
- Fatigue is not modelled.

## Run
Needs `cadquery gmsh scipy jax pypardiso` and `ccx`.

    python3 run_axisym.py 40A+cord_new 0.4 0.5   # <case> <mesh mm> <friction>
    python3 run_ring3d.py 40A 0 2 3000 4000    # <grade> <bonded> <cord> rpm...
    python3 hub_fea.py ../../step/wheel_hub.step 1800 1.05 1.4 pa11   # <step> <E MPa> <g/cc> <mesh mm> <tag>
    python3 wheel_loads.py
    python3 no_line.py channel A 0.5          # or: no_line.py holes 0.4
    python3 wall_check.py ../../../fab/wheel_mould/wheel_hub.stl   # needs trimesh shapely networkx rtree
    python3 figures.py <hub_fea work dir> <old hub .step> <old tag> <new tag>   # remakes img/ and mould.png
