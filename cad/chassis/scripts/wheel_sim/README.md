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
| **Current: 40A, 2.5 × 11.4 mm, 8 turns** | **5000** | not reached |

![Tread cross-sections at speed](img/tread.png)

Ranges span friction coefficients of 0 to 0.5; the last two rows used 0.5. A tread perfectly bonded to the hub holds to 5000 rpm in every grade tried.

The lean is the rubber shearing sideways, so more line barely helps; a thinner tread does. Current tread against its 1.15 mm CAD gap to the well end wall:

| Speed | Worst slice, unbonded | Gap left | Full 3D ring, unbonded | Full 3D ring, bonded |
|---|---|---|---|---|
| 4000 rpm | 0.67 mm | 0.48 mm | 0.52 mm | 0.25 mm |
| 4500 rpm | 0.86 mm | 0.29 mm | – | – |
| 5000 rpm | 1.09 mm | 0.06 mm | 0.85 mm | 0.39 mm |

The 3D ring uses a coarse mesh. MJF is ±0.3 mm on the wall, so 4000 rpm is covered with about 0.18 mm for casting error. Measure the real gap (see `../../../fab/wheel_mould/README.md`).

## Hub: stress at 4000 rpm
| Hub | Reversing | Steady | Strength |
|---|---|---|---|
| Old, five 3 × 3 mm spokes, PA11 | 49 MPa | 26 MPa | ~52 |
| Old, PLA+ | 51 | 28 | ~27 printed |
| Current, six 1.6 × 9 mm ribs, PA11 | 14 | 8 | ~52 |
| Current, PLA+ | 15 | 9 | ~27 printed |

![Reversing stress in the old and new hub](img/hub_stress.png)

PLA+ is for fit checks and low speed only: it softens at about 55 °C and the hub bolts to the motor. A hard landing on the wheel edge can still overload the hub: 100 N there gives about 49 MPa (77–87 on the old one).

## Limits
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
    python3 figures.py <hub_fea work dir> <old hub .step> <old tag> <new tag>   # remakes img/
