# Wheel tread mould (Ø42 × 12, VytaFlex 40 on a printed hub)

![Section through the closed mould](section.png)

The top is open: you pour into the gap all the way round the hub, and air leaves the same way. Three hoops on the hub hold the tread, so there is no fishing line to wind. **Nothing here has been cast or spun yet.**

![Mould parts: cup, hub and cap, with the push-out stand in front](mould.png)

**Print** the mould in PETG or PLA, 0.12–0.16 mm layers. Nothing needs support.

| File | Qty | Which way down |
|---|---|---|
| `mould_cup.step` | 1 | flat bottom on the bed; sand the bore smooth, layer lines copy onto the tread |
| `mould_cap.step` | 1 | nut pocket on the bed, plugs up |
| `mould_washer.step` | 1 | flat side on the bed, spigot up |
| `mould_stand.step` | 1 | plate on the bed |
| `../hub.step` | 2 + spares | motor side on the bed. The hoops bridge about 8 mm between posts. PLA+ is for fit checks and practice casts, PA11 for spinning fast |

**Hardware:** one M3 × 25 or M3 × 30 socket-head bolt and one M3 nut. The printed washer goes under the bolt head: a standard M3 washer is Ø7, the same as the hole in the cup.

Older mould parts and hubs don't fit these.

## Cast
1. Clear any strings from under the hoops. Scuff the hub, wipe it with isopropyl alcohol and let it dry. Keep mould release off it.
2. Put a urethane mould release (Universal Mold Release or Ease Release 200) on the cup and the cap and let it dry for 30 minutes. Don't use petroleum jelly: Smooth-On lists it for silicone, not urethane.
3. Drop the hub into the cup with the motor side up. The cone on its rim centres it, and its motor face should sit level with where the cup wall flares out. Scrape any first-layer lip off the inside of the hub's rim, then push the cap on: its six plugs drop between the hub's ribs and hold it central. The bolt is meant to be loose in its holes, it only clamps. Put the nut in the cap's pocket. Push the printed washer into the pocket under the cup, spigot first, put the bolt up through it, and tighten until you can't see light under the cap's edge.
4. Mix 10 mL per wheel (4.7 mL is tread, the rest stays in the cups). Mix for the full 3 minutes, scraping the cup, then pour into a second cup and mix again. Unmixed streaks stay soft and tacky.
5. Pour straight away: fresh VytaFlex 40 is about 2,000 cps, like thin honey, and it thickens through its 30-minute pot life. Go slowly round the gap in a few laps, so no part of it has to flow sideways.
6. When the hoops are just covered, run a toothpick or wire down between the hoops and the hub all the way round to push rubber under and let air out. Tap the mould on the bench for a minute, then top up to where the wall flares out. Look again after 5 minutes and top up if it has settled.

## Demould
1. Wait at least 16 hours at room temperature. A soft tread tears.
2. Undo the bolt and lift off the cap.
3. Stand the cup on the push-out stand with the post up its middle, and press the cup down with both hands. The post pushes on the hub, not on the rubber. The bore is 1° wider at the top, so the wheel comes free as soon as it moves.
4. Slice off anything standing above the hub's motor face, flush with it. The wheel well is only 1 mm away on that side.

Cast a spare or two. It's easier to scrap one with bubbles than to chase them.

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
