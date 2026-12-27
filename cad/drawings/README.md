# Drawings

[`holy-guacamole-drawings.pdf`](holy-guacamole-drawings.pdf): ten 11 × 17 in sheets, black on white, meant to be printed.

| Sheet | What's on it |
|---|---|
| 1 | general arrangement, main dimensions |
| 2 | sections through the axles and front to back |
| 3 | exploded view and parts list |
| 4 | wiring diagram |
| 5 | board connectors, pinouts, wire schedule |
| 6 | where each wire runs |
| 7, 8 | assembly, 12 steps |
| 9 | weapon ring, bolt joint, wheel, fastener schedule |
| 10 | tread mould and casting |

## Rebuild
The views are hidden-line drawings of the STEP files, so rerun this after a CAD or board change. The text, tables and wiring diagram are typed in, `check.py` compares the main numbers with the CAD.

```sh
pip install cadquery numba shapely reportlab pillow
cd src
python geom.py     # reads the STEP files and the board, about a minute
python check.py    # sizes, quantities and wire lengths against the CAD
python sheets.py ../holy-guacamole-drawings.pdf
```

`python sheets.py 4 test.pdf` draws one sheet. The lettering is [Routed Gothic](https://webonastick.com/fonts/routed-gothic/) (SIL Open Font License, in `src/fonts`).
