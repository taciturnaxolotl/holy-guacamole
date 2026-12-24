# Holy Guacamole 🥑

<a href="https://certification.oshwa.org/us002836.html"><img height="75" align="right" src="https://cdn.hackclub.com/019f6b55-59f9-70f2-9f91-930d22f245d3/oshwa-badge.svg"/></a>

Holy Guacamole is a [meltybrain](https://robotcombatwiki.com/wiki/Melty_Brain) style combat robot which uses the kinetic energy of the body of the robot to be terrifyingly effective and quite durable. Holy Guacamole was originally designed for hackclub's [outpost](http://outpost.hackclub.com/) where I got to show the bot off at Opensauce 2026! It was a bit of a wild ride to get this bot designed and built in the 4 weeks before opensauce (which you can read about in [`JOURNAL.md`](JOURNAL.md)) and once I got there it competed in the [Robot Combat @ Opensauce](https://www.robotcombatevents.com/events/7451) event and lost rather miserably (I did go into a 3lb weight class which wasn't terribly smart as well) and uncovered quite a few issues with the initial bot design which led to the v2.3b design you see here now!

![Holy Guacamole in all its glory](cad/renders/hero.png)

| | |
|---|---|
| Class | 1 lb antweight |
| Size | Ø145 × 29 mm frame |
| Weapon | AR550 steel ring, 4.76 mm thick, 126 g |
| Frame | MJF PA11 nylon |
| Drive | PBB D2822 1100KV motors w/ Repeat AM32 dual ESC and Ø42 mm vytaflex wheels |
| Battery | 3S 380 mAh LiHV |
| Brain | Custom board with a RP2350, triple IMU array and ELRS|

The canonical repo for this is hosted on tangled over at [`dunkirk.sh/holy-guacamole`](https://tangled.org/dunkirk.sh/holy-guacamole)

## Mechanical

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="cad/renders/exploded-dark.webp">
  <img alt="Exploded view with the main parts labelled" src="cad/renders/exploded-light.webp">
</picture>

The steel ring has six ears on the inside which lock it into place on the frame halves with some squishy TPU pads and six bolts squishing the frame together.

![Section through the wheel axis](cad/renders/section.webp)

| Lower half + fancy wires | Underside |
|---|---|
| ![Inside the bot with the upper half and battery removed](cad/renders/internals.webp) | ![Underside of the bot](cad/renders/underside.webp) |

You can find all the parts in [`cad/parts`](cad/parts). And there is a fancy viewer in [`holy-guacamole.html`](cad/viewer/holy-guacamole.html). There is also an [Onshape document](https://cad.onshape.com/documents/a046eeb92ff2319e557090a2/w/6774deed54414bae93c63cc1/e/4d0675cbf797ff5c6c8f60bb?renderMode=0&uiState=6a4b13893c4a31ee1cf2e4f3) for v1!

## Carrier board

| Top | Bottom |
|---|---|
| ![Carrier board, top](cad/renders/board-top.webp) | ![Carrier board, bottom](cad/renders/board-bottom.webp) |

<details>
<summary>Schematics and copper layers</summary>

| | |
|---|---|
| ![top level schematic](https://l4.dunkirk.sh/i/9V5wneoi2zWS.svg) | ![power subsystem schematic](https://l4.dunkirk.sh/i/2hsbjTacNNWh.svg) |
| ![imu array schematic](https://l4.dunkirk.sh/i/YgQP8xBYWs_f.svg) | ![heading led schematic](https://l4.dunkirk.sh/i/xx49w-yISmpK.svg) |

| | | | |
|---|---|---|---|
| ![front copper](https://l4.dunkirk.sh/i/B3zZRVosO1XD.webp) | ![back copper](https://l4.dunkirk.sh/i/vYjFfVZuXrg_.webp) | ![inner 1 copper](https://l4.dunkirk.sh/i/HOcu8oD0EThD.webp) | ![inner 2 copper](https://l4.dunkirk.sh/i/nMP7O4GS9EUh.webp) |

</details>

## Firmware

The firmware is based around a two core design to split the heading estimation work and controls apart. The toolchain is all managed with [Nix](https://nixos.org) and everything should be in `firmware/`:

```bash
# build and flash
nix develop --command bash -c 'cmake -B build -DPICO_BOARD=seeed_xiao_rp2350 && cmake --build build -j'
picotool load -x build/holy_guacamole.uf2

# unit tests (fancy ik)
nix develop --command bash -c 'cmake -B build-tests -S tests && cmake --build build-tests && ctest --test-dir build-tests --output-on-failure'

# simulator (kinda jank but it mostly works)
nix develop --command bash -c 'cmake -B build-sim -S sim && cmake --build build-sim'
```

 There is also a USB testing dashboard in [`tools/dashboard/index.html`](tools/dashboard) which hopefully should be useful for quick checks of systems between matches and theoretically logs.

Everything else, from the board spec to what the simulators say about driving, is indexed in [`docs/`](docs).

<p align="center">
    <img src="https://raw.githubusercontent.com/taciturnaxolotl/carriage/main/.github/images/line-break.svg" />
</p>

<p align="center">
    <i><code>&copy; 2026-present <a href="https://dunkirk.sh">Kieran Klukas</a></code></i>
</p>

<p align="center">
  <a href="https://tangled.org/dunkirk.sh/holy-guacamole/blob/main/LICENSE.md"><img src="https://img.shields.io/static/v1.svg?style=for-the-badge&label=Hardware&message=CERN-OHL-S+v2&logoColor=d9e0ee&colorA=363a4f&colorB=b7bdf8"/></a>
  <a href="https://tangled.org/dunkirk.sh/holy-guacamole/blob/main/LICENSE.md"><img src="https://img.shields.io/static/v1.svg?style=for-the-badge&label=Firmware%20%26%20Docs&message=MIT&logoColor=d9e0ee&colorA=363a4f&colorB=b7bdf8"/></a>
</p>
