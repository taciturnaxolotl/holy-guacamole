# Wheel tread mould (Ø42 × 12, VytaFlex 40 over braided line on an MJF PA11 hub)

![Exploded mould: base, hub wound with line, two ring halves, lid](mould.png)

**Print** in PETG or PLA, 0.12–0.16 mm layers. Nothing needs support.

| File | Qty | Which way down |
|---|---|---|
| `mould_base.stl` | 1 | flat bottom on the bed |
| `mould_ring_half.stl` | 2 (same part) | plain end down, stepped end up; sand the inside smooth, layer lines copy onto the tread |
| `mould_lid.stl` | 1 | flipped, funnel side on the bed |

**Hardware:** 3 × M3 × 20 (lid to base), 2 × M3 × 10 (ring halves), 5 × M3 nuts. The nuts sit in traps, so one hex key does everything and the mould sits flat on the bench.

This replaces the older one-piece ring. The old base, ring and lid don't fit these parts.

## Wind the hub
1. Scuff the outside of the hub, wipe it with isopropyl alcohol and let it dry. Keep mould release off it.
2. Take about 1.2 m of braided fishing line (about 0.3 mm, 30 lb). Not mono, which stretches.
3. Poke one end into the hub through the small hole near the motor face, leaving a tail inside.
4. Wind 8 turns, one per notch in the rib tops, stepping up a notch each turn. Snug is enough. It should sit in the notches but not cut in, and the rubber has to flow under it.
5. Poke the other end in through the second hole. Pull both tails tight, knot them together inside the hub and put a dab of superglue or epoxy on the knot and both holes. The glue also stops rubber leaking in.

The line is what holds the tread on. In simulation the dovetails alone let an unbonded 40A tread go at 2000–2500 rpm, and no deeper channel or through-hole tried did the job at 4000 (`../../chassis/scripts/wheel_sim/README.md`).

## Cast
1. Bolt the ring halves together. Mould release (e.g. Ease Release 200) on the ring, base and lid. A thin smear of petroleum jelly on the split and on the base's step stops leaks.
2. Mix 7 cc per wheel (4.1 cc tread, the rest fills the funnel and vents). Mix for the full 3 minutes the instructions give, scraping the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky. Degas if you can.
3. **Before closing the mould, brush urethane into both dovetail grooves and under the line all the way round.** The grooves are undercut, so this is where air gets trapped.
4. Drop the ring on the base and the hub on the pin. Fit the lid, funnel anywhere, and tighten the three bolts evenly until the lid clamps the hub.
5. Pour slowly into the funnel, down one side. Tap the mould on the bench. Stop when rubber shows in all five vent wells, and top up the funnel as it settles.

## Demould
1. Wait for VytaFlex's stated demould time. A soft tread tears.
2. Undo the three lid bolts and twist a flat screwdriver in the slots under the lid.
3. Lift the ring and wheel off the base together, using the lower slots. The halves can't open while they sit on the base.
4. Undo the two ring bolts and pull the halves apart sideways, so nothing drags along the tread.
5. Trim the sprues flush with the tread's face, and any flash along the split.

Cast a spare or two. It's easier to scrap one with bubbles than to chase them.

## Check each wheel before it goes on
At 4000 rpm the bot's spin pushes the tread outboard at about 1000 g, the wheel's own spin throws it outward at about 2600 g, and the two together add about ±1900 g along the axle that reverses every wheel turn.
- **Rib roots:** look for bubbles at the dovetails and ribs. Those are what let a tread walk off. Bubbles elsewhere are cosmetic.
- **Axial push:** hold the hub and push the tread hard both ways along the axle. It must not creep or lift.
- **Squeeze:** pinch round the tread. Hard and soft spots mean voids.
- **Outboard gap:** with the wheel fitted, measure between the tread and the well's end wall. The CAD gap is 1.15 mm and the tread leans up to about 0.7 mm at 4000 rpm, so trim its outboard face if there is less than 0.9 mm.
- **Bearing seat:** no urethane on the stub.
- **Weigh:** the pair within about 0.2 g of each other (about 9.2 g each with the hub).

There is about 1.8 mm of urethane over the line. If line shows, retire the tread.

Narrow treads wear fast (9–10 mm T40s shredded in one fight; ~25 mm cast 40A lasted about 4), so keep spares at events.
