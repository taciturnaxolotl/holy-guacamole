# Wheel sims (2026-12-23, mould filling and groove hub added 2026-12-26)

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

### Softer rubber for more grip
Same hub and mould, 0.45 mm mesh, friction 0.3. The softer grades' stiffness is guessed, scaled down in proportion to hardness.

| Rubber | Gap left to the lip at 4000 rpm | At 5000 rpm |
|---|---|---|
| VytaFlex 40 | 0.44 mm | |
| VytaFlex 30 | 0.31 mm | 0.02 mm |
| VytaFlex 20 | 0.05 mm | touches |

So 30 is worth a trial cast and 20 is not. It should wear faster; how much more it grips is not known.

### Other ways to hold it (`cage_fea.py`, friction 0.5)
| Hub | Result |
|---|---|
| Three hoops + flange (current) | holds to 5000 |
| Three hoops, no flange | holds to 5000, about the same lean; the flange stays because it centres the hub in the mould |
| Two wider hoops + flange | holds to 5000, but one side lifts 1.0 mm and grows 1.2 mm at 4000 |
| Flange alone | lets go by 2000 |
| Flange + 5 turns of line over a smooth hub | slides off toward the motor by 2000 |

### Keyhole grooves across the rim (`groove_fea.py`)
A reference wheel that has reportedly worked well holds its tread in V-shaped grooves that are narrow at the surface and round underneath. Scaled to our Ø42 wheel and VytaFlex 40, with no bond and no friction:

| Hub | Grooves (mouth / round part) | Last speed it holds | Lets go |
|---|---|---|---|
| Ø38, about as in the picture | 22, 1.4 / 2.2 mm | 3000 rpm | 3250 |
| Ø35 | 20, 1.6 / 2.6 | 3000 | 3250 |
| Ø32.4 | 18, 1.6 / 2.8 | 3000 | 3250 |
| Ø32.4 | 18, 2.0 / 3.4 | 3250 | 3500 |
| Ø35, big bulbs | 20, 1.4 / 3.0 | 4000 | 4250 |
| **Ø32.4, our three hoops, same assumptions** | | **5000** | not reached |

At 3000 rpm the rubber between the grooves already lifts 0.7 to 1.1 mm (hoops: 0.2). Only the wheel's own spin is applied to the grooves. The loads along the axle would lower their limits further. A slower-spinning wheel or a stiffer rubber would suit them better. We don't know the reference wheel's size, rubber or speed.

![Groove hub as cast and at 3000 rpm](img/groove.png)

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

## Hoops: are they strong enough (`hoop_fea.py`, 2026-12-26)
A piece of the hub with its hoops, on a rigid rim. Spin loads come from the tread sim. The hit is 100 N on the tread, spread through the rubber.

| Hoops | At 4000 rpm: peak / across layers | Per 100 N hit: peak / across layers |
|---|---|---|
| 12 posts, as first cast | 7.4 / 4.3 MPa | 37 / 17 MPa |
| 12 posts, bottom 0.4 mm of each hoop lost to sagging | 10.9 / 6.4 | 44 / 19 |
| **18 posts (now)** | **3.6 / 2.1** | **24 / 17** |
| 18 posts, same sagging | 4.8 / 3.2 | 24 / 14 |

18 posts weigh the same, because they replace rubber, and leave 4.4 mm to bridge instead of 7.6.

- **Spinning, PLA+:** printed PLA breaks at about 42 MPa and its [safe repeated load is about a tenth of that](https://eprints.whiterose.ac.uk/146276/1/3D-printed%20PLA_plain%20Fatigue_IJFatigue.pdf), 4 MPa at 2 million cycles, taken as the peak in each cycle. The hoops see one cycle per wheel turn, about 11,000 a minute. With 12 posts that curve gives about 8 minutes at 4000 rpm, with 18 more than 3 hours. In PLA+ the hub's ribs are the weak part, at 27 MPa peak.
- **Spinning, PA11:** it [breaks at about 46–51 MPa in every direction](https://pmc.ncbi.nlm.nih.gov/articles/PMC8271651). No fatigue data for MJF PA11 found; [MJF PA12](https://iris.unibs.it/bitstream/11379/556537/1/PA12%20fatigue%20-%20IJF%20-%20Revision01%20-%2020220405%20-%20IRIS.pdf) lasts a million cycles at 28 MPa, or 19 at a sharp notch. The hoops are far below that.
- **Hits:** 18 posts reach PA11's strength at about 200 N, and 12 posts at about 130 N. The tread gives about 2.3 mm per 100 N, so 200 N is roughly the whole bot dropping 10 cm onto one wheel. Harder hits can bend or break a hoop. PA11 bends a long way before it breaks, PLA+ cracks. The ribs reach PA11's strength sooner, at about 140 N on the side of the rim or 170 N on its outer edge, so the hoops are no longer the weakest part.

These are linear, and the rim is taken as rigid. The hottest 0.05 mm³ at sharp corners is left out. Repeatability between meshes is about 10%.

## A thicker tread (2026-12-26)
Hoop size as now, Ø42 wheel, friction 0.3, worst moment of each wheel turn. Rubber over the hoops is what bulges, so that sets the limit, not the total thickness.

| Hub | Rubber total / over the hoops | Lean at 4000 rpm | Gap to the frame lip at 4000 | Weight for the pair |
|---|---|---|---|---|
| **Ø32.4 (now)** | **4.8 / 2 mm** | **0.35 mm** | **0.44 mm** | |
| Ø31.4 | 5.3 / 2.5 | 0.50 | 0.30 | not worked out |
| Ø30.4 | 5.8 / 3 | 0.68 | 0.12 | not worked out |
| Ø28.4 | 6.8 / 4 | 1.14 | touches by 0.32 | about +4 g |
| Ø24.4 | 8.8 / 6 | 2.58 | touches by 1.67, lets go by 5000 | about +6 g |
| Ø28.4, hoops left where they are | 6.8 / 2 | 0.35 | 0.43 | about +4 g |

Moving the hoops in to leave 4 mm over them makes the tread about 45% softer in a hit. A smaller hub with the hoops left where they are is no softer, only heavier.

## Mould: does it fill, and does it trap air
**Air (`pour_sim.py`, OpenFOAM):** one slice through the gap, fed at a set rate. Rising from the gate, the rubber closes round each hoop and leaves no air shut in larger than a mesh cell or two (0.15 mm). Poured in from the top, it bridges the gap and shuts air in beside the hoops. A slice exaggerates that, because in the real ring air can also escape sideways.

![Rubber poured from the top and rising from the gate](img/fill.png)

**Time (`fill_time.py`):** the basin filled in one go, then rubber creeping both ways round the ring.

| Rubber | Far side full to 9 / 10.8 of 11 mm | Near side peaks at |
|---|---|---|
| fresh, 2 Pa·s | 1.4 / 1.8 min | 3.9 mm over the fill line, collar is 7 |
| 4 Pa·s | 2.7 / 3.5 min | 3.9 |
| 10 Pa·s | 6.5 / 8.5 min | 3.9 |

Those runs used 11.7 mL and an open top. The pair needs 11 mL up to the fill line, so a refilled basin overflowed when it was cast (2026-12-30); the caps are now lids with a 0.25 mm gap. By a slot-flow estimate, 2 mL too much puts 1.5 to 2 mL past the two lids, whose gutters hold 2 mL each, and 8 mL too much spills over the block. The pot life is 30 minutes. A gate about twice as deep overflows the collar on the near side, so the gates are small. Thickening during the fill, surface tension and the meeting line on the far side are left out.

## Limits
- The tread was simulated as a straight Ø42 cylinder. The mould's 1° draft makes the real one up to 0.2 mm thinner toward the outboard side, so slightly lighter.
- Only slices of the hooped tread were run, not a full ring, and the rubber is taken as filling every gap round the hoops.
- The 18 posts (or ribs), hub flex under the tread, floor contact and heating are left out of the tread model.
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
    python3 groove_fea.py 19 22 1.4 2.2 0.25   # <hub radius> <grooves> <mouth> <bulb> <mesh>
    python3 hoop_fea.py 16.2 17.6 1.4 18       # <hub radius> <hoop inner radius> <hoop thickness> <posts> [sag]
    python3 fill_time.py
    python3 pour_sim.py <work dir> run         # needs OpenFOAM (apt install openfoam), about 10 min
    python3 no_line.py channel A 0.5          # or: no_line.py holes 0.4
    python3 wall_check.py ../../parts/wheel/hub.step   # needs trimesh shapely networkx rtree
    python3 figures.py <hub_fea work dir> <old hub .step> <old tag> <new tag>   # remakes img/, mould.png and section.png; add `fill` (pour_sim output in <work dir>/pour) or `groove` for those
