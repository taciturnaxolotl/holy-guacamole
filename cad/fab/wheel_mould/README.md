# Wheel tread mould (Ø42 × 12, VytaFlex 40 over braided line on an MJF PA11 hub)

![Exploded mould: base, hub wound with line, one-piece ring and lid, with the push-out stand beside it](mould.png)

**Print** in PETG or PLA, 0.12–0.16 mm layers. Nothing needs support.

| File | Qty | Which way down |
|---|---|---|
| `mould_base.step` | 1 | flat bottom on the bed |
| `mould_ring.step` | 1 | plain end down, stepped end up; sand the inside smooth, layer lines copy onto the tread |
| `mould_lid.step` | 1 | flipped, funnel side on the bed |
| `mould_pusher.step` | 1 | flange on the bed |

**Hardware:** 3 × M3 × 20 and 3 × M3 nuts. The nuts sit in traps, so one hex key does everything and the mould sits flat on the bench.

The ring's bore tapers 0.5°, from Ø42 at the base to Ø41.8 at the lid, so the wheel comes free as soon as it moves. Older mould parts don't fit these ones.

## Wind the hub
1. Scuff the outside of the hub, wipe it with isopropyl alcohol and let it dry. Keep mould release off it.
2. Take about 1.2 m of braided fishing line (about 0.3 mm, 30 lb). Not mono, which stretches.
3. Poke one end into the hub through the small hole near the motor face, leaving a tail inside.
4. Wind 8 turns, one per notch in the rib tops, stepping up a notch each turn. Snug is enough. It should sit in the notches but not cut in, and the rubber has to flow under it.
5. Poke the other end in through the second hole. Pull both tails tight, knot them together inside the hub and put a dab of superglue or epoxy on the knot and both holes. The glue also stops rubber leaking in.

The line is what holds the tread on. In simulation the dovetails alone let an unbonded 40A tread go at 2000–2500 rpm, and no deeper channel or through-hole tried did the job at 4000 (`../../chassis/scripts/wheel_sim/README.md`).

## Cast
1. Put a urethane mould release (Universal Mold Release or Ease Release 200) on the ring, base and lid and let it dry for 30 minutes. Don't use petroleum jelly: Smooth-On lists it for silicone, not urethane.
2. Mix 7 cc per wheel (4 cc tread, the rest fills the funnel and vents). Mix for the full 3 minutes the instructions give, scraping the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky. Degas if you can.
3. **Before closing the mould, brush urethane into both dovetail grooves and under the line all the way round.** The grooves are undercut, so this is where air gets trapped.
4. Drop the ring on the base and the hub on the pin. Fit the lid, funnel anywhere, and tighten the three bolts evenly until the lid clamps the hub. Run tape round the outside where the ring meets the base, in case it weeps.
5. Pour slowly into the funnel, down one side. Tap the mould on the bench. Stop when rubber shows in all five vent wells, and top up the funnel as it settles.

## Demould
1. Wait at least 16 hours at room temperature. A soft tread tears.
2. Undo the three bolts, twist a flat screwdriver in the slots under the lid and lift it off. Snip the sprues if they hold on.
3. Pry the ring up off the base with the lower slots. If the wheel stays on the base pin, keep lifting the ring straight off it and skip step 4.
4. Stand the wheel on the push-out stand, bearing stub down inside it, so only the hub's rim touches. Press the ring down with both hands until the wheel is free. Don't push on the rubber. It only comes out this way round, because the bore narrows toward the lid.
5. Trim the sprues flush with the tread's face.

Cast a spare or two. It's easier to scrap one with bubbles than to chase them.

## Check each wheel before it goes on
At 4000 rpm the bot's spin pushes the tread outboard at about 1000 g, the wheel's own spin throws it outward at about 2600 g, and the two together add about ±1900 g along the axle that reverses every wheel turn.
- **Rib roots:** look for bubbles at the dovetails and ribs. Those are what let a tread walk off. Bubbles elsewhere are cosmetic.
- **Axial push:** hold the hub and push the tread hard both ways along the axle. It must not creep or lift.
- **Squeeze:** pinch round the tread. Hard and soft spots mean voids.
- **Outboard gap:** with the wheel fitted, measure between the tread and the well's end wall. The CAD gap is 1.15 mm and the tread leans up to about 0.7 mm at 4000 rpm, so trim its outboard face if there is less than 0.9 mm.
- **Bearing seat:** no urethane on the stub.
- **Weigh:** the pair within about 0.2 g of each other (about 9.1 g each with the hub).

There is about 1.8 mm of urethane over the line. If line shows, retire the tread.

Narrow treads wear fast (9–10 mm T40s shredded in one fight; ~25 mm cast 40A lasted about 4), so keep spares at events.
