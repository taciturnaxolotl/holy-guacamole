# holy guacamole v3.4h (2026-11-16): chassis + rev-2 carrier + harness

Units are mm. The spin axis is z, and the origin is the centre of the frame's bottom face. +y = N (switch / USB end), −y = S (ESC / receiver end), +x = E motor. The frame, ring and reference parts are all in bot coordinates, so they drop into one assembly without moving anything.

**Status:**
- **Mass:** about 455 g (limit 454), from `check_v33.py`. Needs 3.4 g of balance trim at r44 (2026-12-30, with the hub that seats on the motor bell).
- **Fit:** every assembly, service and tool sweep passes, with no overlaps.
- **Printing:** 0 trapped-powder cavities, and both halves are one solid each.
- **FEA (`fea_v33.py`, 4000 rpm + impacts, allow 30 MPa):** ring-supported worst case FoS 1.03, same as v3.4g (1.00). The bearing end walls peak at 13.9 MPa (FoS 2.2). The bolts-only bound shows one 31.7–36.9 MPa node on the ring lip at the 150° ear; the next node down is 27.7 MPa, matching v3.4g, so it reads as a re-mesh spike, not a change from the wheels.
- **Harness:** collision-checked against the frame, the parts, the plug bodies and each other. The only contacts are deliberate: the ESC power leads have a 0.05 mm snap in the ledge channels, and the motor-lead strands touch where the twist starts.

**Board:** rev 2 placement with J7 beside J6 (since v3.4g). The PCB STEP is a placement reference: the board on `main` has since gained its silkscreen and ground fill, which change no outline or part position. The LED keepout layers get re-added board-side from `harness/harness.js`.

## Layout
| path | what |
|---|---|
| [`parts/`](parts) | everything you make or order, with the ordering guide: `frame/` (both halves and the plates, with cut DXFs), `ring/`, `liners/`, `wheel/` (hub, tread, bearing, and the casting mould) |
| [`drawings/`](drawings) | printable drawing set (PDF): dimensions, sections, parts list, wiring, assembly steps, mould |
| [`reference/`](reference) | bodies for fit checks and renders: motors, wheels, hubs and bearings in place, TPU liners in place, battery, ESC envelope, PCB + parts, receiver, switch, LEDs, USB-C, XT30 courtyards. `vendor/` has the bought-part models the generator imports |
| [`board/`](board) | the rev 2 carrier's outline and keepouts (`board_outline.dxf`, `keepout.dxf`) and the placement notes the board scripts follow |
| [`harness/`](harness) | `harness.js` (route source of truth), the sampler and the collision checker, sampled points |
| [`scripts/`](scripts) | the generator, checks and FEA |
| [`viewer/`](viewer) | `holy-guacamole.html`, the offline 3D viewer: wiring view, section, explode, build animation (v3.4h). Rebuild it from `viewer/src/` |
| [`renders/`](renders) | README stills, rendered from the parts and the KiCad board. The scripts are in `renders/src/`. `drawing.jpg` and `wiring.jpg` (+ SVG) come from the older viewer pipeline |
| [`CHANGELOG.md`](CHANGELOG.md) | what changed in each chassis version |

The full-assembly STEP is not kept: it is the `parts/frame`, `parts/ring` and `reference` parts in one file.

## Z table
| z | what |
|---|---|
| −0.33…0.58 | bottom plate (0.91) in a 0.6 pocket (R63.5) |
| 0.9…2.5 | rev-2 carrier 40×76×1.6, up from below into the ledge recesses; 4× M2 into M2×3 heat-sets at (±16.6, +34.5), (±17.0, −34.5) |
| 0…7.2 | N and S end ledges (abs y ≥ 29.9); S-ledge wire groove x −4.5…13.5, z 2.7…7.3 |
| 7.2…25.2 | GNB 3S 380 HV pack, 55×16×18 as measured (sold as 55×17×20), 18 side upright, at x ±8, y −23.2…+31.6; 0.9 foam each side, 3.2 foam on top to the plate |
| 7.25…27.25 | Repeat AM32 dual ESC 28×20 on edge on the S ledge, FET side 0.8 off the S wall (y −38.7…−36.7) |
| 12.1…16.9 | AR550 ring; split plane = 16.9 |
| 16.9…29.0 | upper half. Battery ribs x ±8.75…10.75 (SE rib stops at y −19.2); L-shelves at z 25.5 with windows over J6 / J7 |
| 23.2…24.6 | receiver tray across the S pocket |
| 28.4…29.33 | top plate |

## Harness (see `harness/harness.js`)
- **Battery → J6:** XT30, 45 mm leads, into the solder cups from above. They leave the pack near the bottom and climb the S gap, which takes up the slack.
- **J7 ↔ switch:** through the N-stop notch to the switch tabs.
- **J1 → ESC power:** 20 AWG through the ledge snap channels.
- **Motors → ESC:** the motor's own ~70 mm silicone leads, twisted, fold in the side corridors and go into 2 mm bullets. The bullets lie between the ESC and the S-ledge face (y −32.1), then short ESC pigtails take over.
- **J4 → ESC signal and J5 → receiver:** GH-4 cables, both in the S groove.
- **LEDs → J2:** both TinySLEDs through a Y-splice. The bottom lead runs under the S beam in the 1.5 mm gap.
- **XIAO USB-C → port:** FPC under the N ledge.
- **Balance lead:** 28 mm, just long enough. It goes over the pack's SE corner and between the SE rib and J6. The XH-4P plug (12.3 × 5.7 × 9.8) stands on edge beside the pack, N of J6. Stop the top foam 13 mm short of the pack's S end so it doesn't press on the wires. Nothing in the frame holds the plug: seat it a little low, since its top is only 0.2 under the plate in CAD, and tape or foam it to the pack, or it will be thrown at the motor when the robot spins up.

## Open
- **Bring-up:** AM32 current limit 4–5 A/ch to start. Spin-test 3 min with a thermocouple on the FETs.
- **Your call:** plate material and tooth choice.
- **Not yet checked:** the W rib span over J7 (the FEA only loads the E rib).
- **Before the full MJF order:** fit coupons for the ESC slot and shoes, LED pockets, XT30 windows, J1 snap channels and insert bores.
