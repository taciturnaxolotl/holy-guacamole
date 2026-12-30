# Drawings

[`holy-guacamole-drawings.pdf`](holy-guacamole-drawings.pdf): 19 letter-size pages, black on white. Print at 100%.

| Sheet | What's on it |
|---|---|
| 1, 2 | main dimensions, pictorial, basic data |
| 3 | sections |
| 4, 5 | exploded view, parts list |
| 6 | wiring diagram (landscape) |
| 7, 8 | board circuit, where the connectors are |
| 9 | wire list, connector pins |
| 10 to 12 | where the wires run |
| 13 to 15 | assembly, 12 steps |
| 16, 17 | weapon ring, bolt joint, wheel, screws, tools |
| 18, 19 | wheel mould and casting |

## Rebuild
The views come from the STEP files, so rerun this after a CAD change. Text, tables and the wiring are typed in and need editing by hand. `check.py` catches the main numbers that no longer match.

```sh
pip install cadquery numba shapely reportlab pillow pymupdf
cd src
python geom.py     # reads the STEP files and the board, about a minute
python check.py    # sizes, quantities and wire lengths against the CAD
python sheets.py ../holy-guacamole-drawings.pdf
```

`python sheets.py 6 test.pdf` draws one sheet. The lettering is [Routed Gothic](https://webonastick.com/fonts/routed-gothic/) (SIL Open Font License, in `src/fonts`).
