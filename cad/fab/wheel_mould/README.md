# Wheel tread mould (Ø42 × 12, VytaFlex 40 over braided line on an MJF PA11 hub; v3.4h, was × 9)

**Parts**
- `mould_base.stl` locates the hub on its bore pin and seals the rim face.
- `mould_ring.stl` forms the tread OD (Ø42). A 1.5 mm counterbore in its bottom drops over the base's boss (0.15 mm clearance per side).
- `mould_lid.stl` seals the top. A 0.6 mm step on its underside sets the tread back from the hub's outboard face. A 1.5 mm skirt drops over the ring OD (0.15 mm clearance), and its bore fits the hub's bearing stub (0.25 mm), so the hub is centred at both ends. It has a Ø4 pour hole under a Ø8 funnel well and two Ø2 vents under Ø6 overflow wells (0.64 cc of overflow in all).
- Base and lid have three clamp tabs: 3 × M3 × 30 through-bolts with wing nuts. The lid bears on the hub rim, so tightening them presses the hub onto the base and seals both faces.

**Print:** PETG or PLA on FDM, 0.12–0.16 mm layers, and sand the ring bore smooth. Layer lines transfer straight onto the tread. Print the ring counterbore down and the lid upside down (flat top on the bed, skirt up), so nothing needs support.

**Cast:**
1. Put mould release (e.g. Ease Release 200) on the mould parts only. Don't get any on the hub: the tread needs the urethane to grip it as well as the cord, the two dovetails and the 12 ribs. Scuff the hub's outside and wipe it with isopropyl alcohol, then let it dry.
2. Wind 8 separate turns of braided fishing line (about 0.3 mm, 30 lb) round the hub over the 12 ribs, about 0.75, 2, 3.5, 5.25, 6.75, 8.5, 10 and 10.9 mm from the can face. Pull it snug and tie off with a knot that can't slip, between two ribs and below the rib tops. Leave gaps between turns so the urethane can flow through. Use braid, not mono, which stretches. In simulation the dovetails alone let an unbonded 40A tread go at 2000 to 2500 rpm; the cord is what holds it.
3. Assemble base, hub, ring and lid, and tighten the three bolts evenly until the lid seats on the ring.
4. Mix about 6 cc per wheel (4.2 cc tread plus overflow; about 4.3 g of VytaFlex 40 per tread). Mix for the full 3 minutes the instructions give, scraping the sides and bottom of the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky. Degas if you can.
5. Pour slowly into the funnel well, down one side. Stop when resin rises in both vent wells, and top up the funnel as it settles.
6. Demould at VytaFlex's stated demould time. Unbolt, lift the lid, and slide the ring off axially.
7. Trim the sprues flush.
8. Cast a spare or two: small treads are cheap, and it is easier to scrap one with bubbles than to chase them.

**Check each wheel before it goes on** (from Discord experience on ant and beetle meltys; at 4000 rpm the bot's spin gives the treads about 1000 g along the axle, toward the outboard bearing, which is about 43 N on each 4.3 g tread. The wheel's own spin at about 11,000 rpm adds about 2600 g outward, and the two together add a sideways load of about ±1900 g that reverses every wheel turn):
- **Rib roots:** look through the tread at the dovetails and ribs. Bubbles there are what let a tread walk off; bubbles elsewhere are cosmetic.
- **Axial push:** hold the hub and push the tread hard along the axle both ways with your thumbs. It must not creep or lift.
- **Squeeze:** pinch round the tread; hard and soft spots mean voids.
- **Outboard gap:** with the wheel fitted, measure between the tread's outboard face and the well's end wall. The CAD gap is 1.15 mm (the lid's step sets the tread back 0.6 mm from the hub face). The tread leans up to about 0.7 mm that way at 4000 rpm, so trim its outboard face if there is less than 0.9 mm.
- **Bearing seat:** no urethane skin in the stub or the bearing seat.
- **Weigh:** the pair within about 0.2 g of each other (about 9.0 g each with the hub).

There is about 1.5 mm of urethane over the line. If line shows, retire the tread.

Expect wear: narrow treads go fastest (9–10 mm T40s shredded in a fight; ~25 mm cast 40A lasted about 4). Keep spares at events, and if a hub gets hot enough to soften after long spins with braking, that is the thing to fix next.
