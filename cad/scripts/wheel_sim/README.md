# Wheel sims (2026-12-23)

Large-strain FEA of the cast tread, linear FEA of the hub, and closed-form load checks. These are simulations. Nothing here has been spun yet.

## Loads at 4000 rpm
The wheel turns at about 11,000 rpm on its own axle while the bot spins, so the bot's ~1000 g is only part of the load.

| Load on the tread | Size | Direction |
|---|---|---|
| Bot spin | ~1000 g | outboard along the axle, steady |
| Wheel's own spin | ~2600 g | outward from the axle, steady |
| The two combined (Coriolis) | ±1900 g | along the axle, reverses every wheel turn |

The last one is also what bends the hub: about 1.3 N·m of gyroscopic moment from the wheel alone. The MR128 sees about 275 N axial and 114 N radial, using a guessed 25 g motor bell. That is within its rating, with little left for impacts.

## Tread: does it stay on, and does it clear the frame
The current tread is 40A, 4.8 mm thick, and flows round three printed hoops on the hub. Outboard is toward the well's end wall. "Lip" is a 1 mm lip on the frame at the top and bottom face of each wheel well, which reaches further in than the wall.

| Current tread, no bond to the hub | Outboard lean | Gap left to the lip | Growth in radius |
|---|---|---|---|
| 4000 rpm | 0.37 mm | 0.42 mm | up to 0.4 mm |
| 4500 rpm | 0.47 mm | 0.32 mm | up to 0.5 mm |
| 5000 rpm | 0.59 mm | 0.20 mm | up to 0.6 mm |

Those are the worst slices of the ring at a friction of 0.5. With no friction at all it still holds to 5000 rpm and grows up to 0.9 mm, with 4 mm of room in the well. These are from a 0.3 mm mesh; 0.45 mm gives the same to within 0.05 mm.

![Previous and current tread at 4000 rpm](img/tread.png)

### Other ways to hold it (`cage_fea.py`, friction 0.5)
| Hub | Result |
|---|---|
| Three hoops + flange (current) | holds to 5000 |
| Three hoops, no flange | holds to 5000, about the same lean; the flange stays because it centres the hub in the mould |
| Two wider hoops + flange | holds to 5000, but one side lifts 1.0 mm and grows 1.2 mm at 4000 |
| Flange alone | lets go by 2000 |
| Flange + 5 turns of line over a smooth hub | slides off toward the motor by 2000 |

### Earlier treads, no bond
| Tread | Holds to | Gone by |
|---|---|---|
| 40A, dovetails only | 1500–2000 rpm | 2000–2500 |
| 50A, dovetails only | 2500–3000 | 3000–3500 |
| 40A, dovetails + 8 turns of line, 2.5 mm thick (2026-12-22) | 5000, but touches the frame lip at rest and by 0.9 mm at 4000 | not reached |

Ranges span friction coefficients of 0 to 0.5. The 2026-12-22 clearance figures were measured to the end wall and missed the lip. `no_line.py` has the undercut channels and rim slots that didn't work.

## Hub: stress at 4000 rpm
| Hub | Reversing | Steady | Strength |
|---|---|---|---|
| Five 3 × 3 mm spokes, PA11 | 49 MPa | 26 MPa | ~52 |
| 2026-12-22, line-wound, PA11 | 16 | 9 | ~52 |
| **Current, hoops, PA11** | **17** | **10** | ~52 |

Printed PLA+ sees about the same stress against a strength of about 27 MPa, and softens at about 55 °C with the hub bolted to the motor, so it is for fit checks and low speed only.

![Reversing stress in the previous and current hub](img/hub_stress.png)

A hard landing on the wheel edge, 100 N, gives about 28–33 MPa (43–52 on the previous hub). The same 100 N on a hoop between two posts gives up to 33 MPa in the hoop.

`wall_check.py` looks for walls under three lines of a 0.4 mm nozzle. The only ones left are the first and last 0.3 mm of each hoop, where the corners are cut off.

## Limits
- The tread was simulated as a straight Ø42 cylinder. The mould's 1° draft makes the real one up to 0.2 mm thinner toward the outboard side, so slightly lighter.
- Only slices of the hooped tread were run, not a full ring, and the rubber is taken as filling every gap round the hoops.
- The 12 posts (or ribs), hub flex under the tread, floor contact and heating are left out of the tread model.
- Rubber stiffness comes from Smooth-On's 100% modulus figures.
- Hub peaks ignore the hottest 0.3 mm³, which sits on sharp corners.
- Fatigue is not modelled.

## Run
Needs `cadquery gmsh scipy jax pypardiso` and `ccx`.

    python3 cage_fea.py current 0.3 0.5          # current tread: <case> <mesh mm> <friction>
    python3 run_axisym.py 40A+cord_new 0.4 0.5   # earlier treads
    python3 run_ring3d.py 40A 0 2 3000 4000      # <grade> <bonded> <cord> rpm...
    python3 hub_fea.py ../../parts/wheel/hub.step 1800 1.05 1.4 pa11   # <step> <E MPa> <g/cc> <mesh mm> <tag>
    python3 wheel_loads.py
    python3 no_line.py channel A 0.5          # or: no_line.py holes 0.4
    python3 wall_check.py ../../parts/wheel/hub.step   # needs trimesh shapely networkx rtree
    python3 figures.py <hub_fea work dir> <old hub .step> <old tag> <new tag>   # remakes img/, mould.png and section.png
