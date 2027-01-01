# Wheel tread mould (two Ø42 × 12 wheels, VytaFlex 40 on printed hubs)

![Section along the split](section.png)

The block breaks in half, so nothing has to slide out of a tight bore. You pour once, into the basin in the middle. The rubber runs through a gate low on each tread and rises round the hoops, and air leaves through a 0.25 mm gap round the lid on each tread.

- **It can't run over.** The walls round the wheels are as tall as the basin, so rubber you pour past full finds its own level inside the block. Even all 20 mL you mix settles 17 mm below the rim.
- **The seam holds at the top.** Each end has a screw above the rubber and one below it, and a fifth sits under the basin. The basin's own seam opens only toward the wheels, so a leak there stays in the block.

The block changed on 2026-12-30. The first casts in the older one filled under the hoops and came out fairly easily, but it overflowed, and leaked where the top of the seam gaped. **Nothing has been cast in this one yet, and no wheel has been spun.**

![Mould closed, and opened with both hubs and caps lifted out](mould.png)

**Print** the mould in PETG or PLA, 0.12–0.16 mm layers. Nothing needs support.

| File | Qty | Which way down |
|---|---|---|
| `mould_half.step` | 2 | flat bottom (the side with the big round pockets) on the bed, basin up. Both halves are the same part. Use a brim if the corners lift. Rub the split face on sandpaper laid on something flat until it's scratched all over: that face is the seal. Sand the round walls smooth, layer lines grip the rubber and copy onto the tread |
| `mould_cap.step` | 2 | nut pocket on the bed, plugs up. New on 2026-12-30: a lid over the tread, and a pocket in the middle for the hub's boss. It fits older hubs too. Sand the underside of the lid smooth |
| `mould_washer.step` | 2 | flat side on the bed, spigot up. Same washer as before |
| `../hub.step` | 2 + spares | motor side on the bed. The boss that faces the motor sticks out 1.75 mm, so an FDM print needs support under the rim and ribs. The hoops bridge about 4.5 mm between posts. Hubs from before 2027-01-01 cast fine but make the wheel too long for the frame (19.85 or 15.85 mm end to end; this one is 17.6). PLA+ is for fit checks and practice casts, PA11 for spinning fast |

**Hardware, all M3:** two × 30 socket-head bolts for the wheels, five × 20 for the block, nine nuts. Two 9 mm bits of 1.75 mm filament line the halves up. The printed washers go under the wheel bolts' heads: a standard M3 washer is Ø7, the same as the hole in the block.

To cast one wheel, fit the hub and cap on that side only and block the other gate with tape or clay. Mix 10 mL and pour about 7.5 mL into the basin.

## Cast
1. Clear any strings from under the hoops. Scuff the hubs, wipe them with isopropyl alcohol and let them dry. Keep mould release off them.
2. **Put a urethane mould release** (Universal Mold Release or Ease Release 200) on every mould face the rubber can touch: round walls, basin, gates, split faces and caps. Let it dry for 30 minutes. Urethane sticks hard to bare printed plastic. Don't use petroleum jelly: Smooth-On lists it for silicone, not urethane.
3. Push a nut into the pocket on the split face of each half. These are for opening the mould later.
4. Push a bit of filament into the small hole at each end of one half (run a 2 mm drill through first if it's tight), and close the halves on them. Fit the five × 20 bolts, two at each end and one low in the middle. Tighten them a little each in turn until the seam closes all the way up. Hold the block up to a light: none should show through the seam. Run tape along the outside of it.
5. Drop the hubs in with the motor side up. Push the caps on: their plugs drop between the hub's ribs. Put a nut in each cap, a printed washer in each pocket underneath, and tighten the long bolts from below. The caps must sit on the hubs' rims, not on the block: check that a strip of paper slides into the gap all round each lid.
6. Mix 20 mL for the pair (about 14 mL goes in the mould, the rest stays in the cups). Mix for the full 3 minutes, scraping the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky.
7. Straight away, on a level bench, pour into the basin in a thin stream **up to the groove round its walls, once**. That's 14 mL. The treads, gates and basin need 11, and the other 3 make sure they fill.
8. Leave it. Fresh rubber should be round the far side in about 2 minutes, or 4 to 9 if it has thickened. Rubber showing round the lids is normal. If the basin drops below the tops of the lids' edges and no rubber shows round a lid, add a few mL.

## Demould
1. Wait at least 16 hours at room temperature. A soft tread tears.
2. Take out the long bolts and washers. Peel off the tape and take out the five × 20 bolts. Leave the caps on.
3. Screw a × 20 bolt into the middle hole at each end, from the side that has one. The hidden nuts are there. Their tips push on the opposite half. Turn them half a turn each in step, and the block opens. Once there is a gap, peel the halves off sideways. If it sticks, or an ear starts to bend, stop turning and help it along: put a wide flat screwdriver in the slot at the top of each end and twist, a little at each end in turn.
4. Pull each cap off its wheel. The rubber in the gutter should come away with it, tearing at the thin fin round the tread's edge. Trim what's left of the fin with scissors.
5. Cut the plug off each tread with a sharp blade, flush with the running surface, and trim the thin line where the halves met.
6. Slice off any rubber standing above the hub's rim on the motor side, flush with it. The wheel well is only 1 mm away on that side.

**Wheel stuck in the old one-piece cup?** Sacrifice the cup: saw or snip it from the rim down on two opposite sides, stopping short of the rubber, then crack it apart with pliers.

## Fit it to the motor
![The hub on the motor, before and now](seat.png)

The hub goes over the raised boss round the motor's shaft and sits flat on the bell. Three M2 × 8 button-head screws, with thread lock, reach 2.8 mm into the bell, which is 3 mm thick there. Longer ones could reach the windings.

**Check one bare hub in the frame before casting.** The bearing's seat is printed Ø11.8 on purpose, so ream or file it to 12 first. With the bearing pushed up to the hub's shoulder, it should drop into its seat. The gap from the hub's outer rim to the well's end wall should be about 2.3 mm (2.1 to 2.5). If it isn't, the motor is not 23.5 mm from plate to bell: change `MOTOR_L` in `wheel_v33.py`, and the hub follows.

## Check each wheel before it goes on
At 4000 rpm the bot's spin pushes the tread outboard at about 1000 g, the wheel's own spin throws it outward at about 2600 g, and the two together add about ±1900 g along the axle that reverses every wheel turn.
- **Hoops:** look for bubbles or gaps along them. The rubber under and between the hoops is what holds the tread on.
- **Axial push:** hold the hub and push the tread hard both ways along the axle. It must not creep or lift.
- **Squeeze:** pinch round the tread. Hard and soft spots mean voids.
- **Frame lip:** each half has a 1 mm lip at the face of the wheel well. With the wheel fitted, check there is at least 0.7 mm between it and the tread's sloped outer corner (1.0 in CAD; the tread leans about 0.4 mm at 4000 rpm).
- **Bearing seat:** no urethane on the stub.
- **Weigh:** the pair within about 0.2 g of each other (about 10.5 g each with the hub).

There is 2 mm of rubber over the hoops. If a hoop shows, retire the tread.

Narrow treads wear fast (9–10 mm T40s shredded in one fight; ~25 mm cast 40A lasted about 4), so keep spares at events.
