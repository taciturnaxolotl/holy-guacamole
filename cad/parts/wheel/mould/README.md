# Wheel tread mould (two Ø42 × 12 wheels, VytaFlex 40 on printed hubs)

![Section along the split](section.png)

The block breaks in half, so nothing has to slide out of a tight bore: the first wheel cast in the old one-piece cup got stuck. You pour once, into the basin in the middle. The rubber runs through a gate low on each tread and rises round the hoops. The caps are lids over the treads: air leaves through a 0.25 mm gap round each lid's edge, and rubber you pour past full stays in the basin or in the gutter on top of the lid, not on the wheel. The first casts in this block filled under the hoops and came out fairly easily, but the caps had no lid then and the rubber overflowed, and some leaked out where the top of the seam gaped. The clamp round the basin is there to close that. **The lids and the clamp haven't been cast with yet, and no wheel has been spun.**

![Mould closed, and opened with both hubs and caps lifted out](mould.png)

**Print** the mould in PETG or PLA, 0.12–0.16 mm layers. Nothing needs support.

| File | Qty | Which way down |
|---|---|---|
| `mould_half.step` | 2 | flat bottom (the side with the big round pockets) on the bed, basin up. Both halves are the same part. Sand the round walls smooth, layer lines grip the rubber and copy onto the tread |
| `mould_cap.step` | 2 | nut pocket on the bed, plugs up. New on 2026-12-30: a lid over the tread, and a pocket in the middle for the hub's boss. It fits older hubs too. Sand the underside of the lid smooth |
| `mould_clamp.step` | 1 | either flat face on the bed. New on 2026-12-30: a ring round the basin that squeezes the top of the seam shut. It fits blocks printed before that date too |
| `mould_washer.step` | 2 | flat side on the bed, spigot up. Same washer as before |
| `../hub.step` | 2 + spares | motor side on the bed. The boss that sits on the motor sticks out 4 mm, so an FDM print needs support under the rim and ribs. The hoops bridge about 4.5 mm between posts. Hubs without the boss stand 4 mm off the motor's bell: use them for practice casts only. PLA+ is for fit checks and practice casts, PA11 for spinning fast |

**Hardware, all M3:** two × 30 socket-head bolts for the wheels, three × 20 for the block, two × 16 or × 20 for the clamp, nine nuts. The printed washers go under the wheel bolts' heads: a standard M3 washer is Ø7, the same as the hole in the block.

To cast one wheel, fit the hub and cap on that side only and block the other gate with tape or clay. Fill the basin a little over halfway.

## Cast
1. Clear any strings from under the hoops. Scuff the hubs, wipe them with isopropyl alcohol and let them dry. Keep mould release off them.
2. **Put a urethane mould release** (Universal Mold Release or Ease Release 200) on every mould face the rubber can touch: round walls, basin, gates, split faces and caps. Let it dry for 30 minutes. Urethane sticks hard to bare printed plastic. Don't use petroleum jelly: Smooth-On lists it for silicone, not urethane.
3. Push a nut into the pocket on the split face of each half. These are for opening the mould later.
4. Close the halves. The cones at the ends line them up. Fit the two × 20 bolts at the ends, level with the wheels, and tighten until the faces round the wheels touch. Put two nuts in the pockets inside the clamp, drop it over the basin, and tighten its two screws against the basin wall, a little each in turn, until the seam at the top closes. Snug is enough. Fit the third × 20 bolt low in the middle last. **On a block printed before 2026-12-30, only turn that one finger-tight:** the halves have a gap there, so tightening it can lever the top of the seam open. The gap near the bottom and at the ears is meant to be there. Run tape along the outside of the seam. Hold the block up to a light: no light should show through the seam round the wheels or the basin.
5. Drop the hubs in with the motor side up. Push the caps on: their plugs drop between the hub's ribs. Put a nut in each cap, a printed washer in each pocket underneath, and tighten the long bolts from below. The caps must sit on the hubs' rims, not on the block: check that a strip of paper slides into the gap all round each lid.
6. Mix 20 mL for the pair (about 13 mL goes in the mould, the rest stays in the cups). Mix for the full 3 minutes, scraping the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky.
7. Straight away, fill the basin to the brim in a thin stream, on a level bench, then wait. The two treads, the gates and the bottom of the basin take 11 mL, and the basin holds 10, so it needs a top-up. Fresh rubber should be round the far side in about 2 minutes, or 4 to 10 if it has thickened.
8. When the basin has dropped by about half, top it up by 2 to 3 mL, then **stop when rubber shows in the gap all round both lids**. A little more does no harm. Don't refill to the brim: that much would push past the lids and over the block.

## Demould
1. Wait at least 16 hours at room temperature. A soft tread tears.
2. Take out the long bolts and washers. Loosen the clamp and lift it off, peel off the tape and take out the three × 20 bolts. Leave the caps on.
3. Screw two of the × 20 bolts into the hole below the clamp hole at each end, from the side that has one. The hidden nuts are there. Their tips push on the opposite half. Turn them half a turn each in step, and the block opens. Once there is a gap, peel the halves off sideways. If it sticks, or an ear starts to bend, stop turning and help it along: put a wide flat screwdriver in the slot at the top of each end and twist, a little at each end in turn.
4. Pull each cap off its wheel. The rubber in the gutter should come away with it, tearing at the thin fin round the tread's edge. Trim what's left of the fin with scissors.
5. Cut the plug off each tread with a sharp blade, flush with the running surface, and trim the thin line where the halves met.
6. Slice off any rubber standing above the hub's rim on the motor side, flush with it. The wheel well is only 1 mm away on that side.

**Wheel stuck in the old one-piece cup?** Sacrifice the cup: saw or snip it from the rim down on two opposite sides, stopping short of the rubber, then crack it apart with pliers.

## Fit it to the motor
![The hub on the motor, before and now](seat.png)

The hub goes over the raised boss round the motor's shaft and sits flat on the bell. Three M2 × 8 button-head screws, with thread lock, reach 2.8 mm into the bell, which is 3 mm thick there. Longer ones could reach the windings. Before tightening, check that no light shows between hub and bell. If it does, the recess needs clearing out.

## Check each wheel before it goes on
At 4000 rpm the bot's spin pushes the tread outboard at about 1000 g, the wheel's own spin throws it outward at about 2600 g, and the two together add about ±1900 g along the axle that reverses every wheel turn.
- **Hoops:** look for bubbles or gaps along them. The rubber under and between the hoops is what holds the tread on.
- **Axial push:** hold the hub and push the tread hard both ways along the axle. It must not creep or lift.
- **Squeeze:** pinch round the tread. Hard and soft spots mean voids.
- **Frame lip:** each half has a 1 mm lip at the face of the wheel well. With the wheel fitted, check there is at least 0.6 mm between it and the tread's sloped outer corner (0.8 in CAD; the tread leans about 0.4 mm at 4000 rpm).
- **Bearing seat:** no urethane on the stub.
- **Weigh:** the pair within about 0.2 g of each other (about 10.1 g each with the hub).

There is 2 mm of rubber over the hoops. If a hoop shows, retire the tread.

Narrow treads wear fast (9–10 mm T40s shredded in one fight; ~25 mm cast 40A lasted about 4), so keep spares at events.
