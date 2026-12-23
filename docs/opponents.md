# Real robots to fight in the simulator

The 3D simulator's first opponents were made up. These seven are based on real 1 lb
robots and designs, built from what their makers publish. Only the numbers are used: the shapes
in `firmware/sim3d/foes/` are plain boxes drawn from them, and no CAD is copied.

![The seven robots as the simulator sees them](opponents.webp)

```
cd firmware
build-sim3d/fights3d run 8 opponent=viper_bar    # or viper_wedge, viper_drum, ddt,
                                                # forked_vert, viper_lifter, helix
```

The first four are also on the [match page](driving.md), where you can drive against them.

| | Viper wedge | Viper bar | Viper drum | DDT |
|---|---|---|---|---|
| Weight | 313 g | 428 g | 446 g | *454 g* |
| Weapon | none | 53 g titanium bar, 139.7 mm | 42 g drum, 61.5 mm over the teeth | 105 g steel blade, 152 mm |
| Weapon motor | | 1100 Kv | 1100 Kv | Hacker A20L |
| Weapon speed | | *11,000 rpm* | *10,400 rpm* | 11,000 rpm |
| Weapon energy | | *60 J* | *14 J* | *139 J* |
| Drive | 524 rpm, 57 mm wheels | same | same | 22:1 motors, *50 mm wheels* |
| Top speed | *1.57 m/s* | *1.57 m/s* | *1.57 m/s* | *2.05 m/s* |

The other three each test something the first four do not: forks that reach under the
melty and feed it to the blade, being lifted, and a weapon with no safe side.

| | Forked vertical | Viper lifter | Helix |
|---|---|---|---|
| From | Azzaam Saqib's "Version 2" | FingerTech's lifter add-on | Kyle Davis's ring spinner |
| Real robot? | a design in progress | a kit on sale | designed in 2025; not known if built |
| Weight | 385 g budget | 427 g | *454 g* |
| Weapon | 40 g steel blade, *58 mm* | arm that lifts 190 mm, 2.45 N m servo | 10 inch steel ring, *140 g* |
| Weapon speed | 21,100 rpm | 0.16 s per 60 degrees | *5,600 rpm* |
| Weapon energy | 48.5 J | none | 128 J |
| Top speed | 3.7 m/s | *1.57 m/s* | *2.0 m/s* |
| On its back | drives on, weapon reversed | rights itself with the arm | drives on |

Upright numbers are published; *slanted* ones are worked out or guessed:

- **Weapon speeds** of the two Viper weapons are 85 to 90% of the motor's free speed
  on 3S (11.1 V).
- **Energies** treat each blade as a plain slab with the motor's bell and hub added.
  DDT's blade has its weight nearer the rim, so it really stores more.
- **Top speeds** are the drive motors' free speed on 3S.
- **DDT's** weight is the class limit; its wheels, body and blade height are guesses
  from one photo.
- **The Vipers' shape** is measured from FingerTech's STEP file of the bar version.
  It sits 5 degrees nose down on its wedge, and the bar leans down a little more, so
  the bar's front tip passes 34 mm above the floor. The melty's top is at 36 mm.
  Where the drum sits on the drum version is a guess.
- **The forked vertical's** fork length and spacing, body size and layout are guesses
  from a picture. The blade is 6 mm off the floor.
- **The lifter's arm** is read off a photo, and its servo is taken to turn the arm one
  to one. With the arm limited to 90 degrees it only gets off its back by reversing
  while it stands on end, so that is what its driver does.
- **Helix's published numbers disagree.** A ring that size holding 128 J turns at about
  5,600 rpm; the published 260 mph at the tip needs 8,700, which is more than its
  motors could turn it. The model keeps the energy. Its ring's height (8 to 13 mm above
  the floor), its body and its drive speed are guesses.
- **Weights inside each robot**, so how easily they turn and tip, are guesses.
- **How they are driven** is the simulator's own driver for a wedge, bar or drum.

FingerTech's pages state no licence for that file, so it must stay out of this
repository. It is linked from the horizontal spinner's page below.

## Results

500 matches on 2026-12-23, the all-in-one driver, after damage was rebuilt (see "Damage
by part" in [driving.md](driving.md)) and with full steering from 4,000 rpm:
`play_out=1 flat=4000`, seeds from 5001, commit 387727c. The range is where the true
rate lies 95 times in 100, as far as luck goes.

| Opponent | Wins | Share | Range | Losses where our electronics / motors / frame broke |
|---|---|---|---|---|
| Viper wedge | 45 of 50 | 90% | 79 to 96% | 5 / 0 / 0 of 5 |
| Viper lifter | 78 of 100 | 78% | 69 to 85% | 17 / 0 / 0 of 22 |
| Forked vertical | 72 of 100 | 72% | 63 to 80% | 26 / 0 / 0 of 28 |
| Viper drum | 30 of 50 | 60% | 46 to 72% | 20 / 0 / 0 of 20 |
| Viper bar | 27 of 50 | 54% | 40 to 67% | 20 / 0 / 2 of 23 |
| Helix | 33 of 100 | 33% | 25 to 43% | 33 / 0 / 22 of 67 |
| DDT | 1 of 50 | 2% | 0 to 10% | 10 / 45 / 6 of 49 |

- **Electronics lose the most matches**: they broke in 131 of the 214 losses. In 69 of
  those, walls, floor and roof did over half of the damage to them, not the opponent.
- **DDT goes for the wheels.** Its blade passes under our frame, and a motor broke in 45
  of its 49 wins. Its blade height is a guess, so this result leans on it.
- **Helix wins by cutting and by throwing us at walls**: arena knocks did over half of the
  damage in 28 of the 33 losses where our electronics broke. The frame broke in 22, which
  depends on a guess of how much nylon it can lose (`cut_life` in `match3d.c`).
- **The lifter hardly hurts us itself.** Most of the electronics it broke went on arena
  knocks (14 of 17).
- **How tough each part is** is still an estimate, so trust the order more than the shares.

Earlier counts, from before those fixes, gave the Viper bar 4 of 40 and the drum 38 of 40,
and are withdrawn. So is their finding that a melty with lighter wheels wins no more:
nobody has rerun it here.

**Which way we spin matters against Helix.** All of the above is with our robot
spinning counter-clockwise, and the real one spins clockwise. Over 88 matches each,
clockwise won 61 against Helix and counter-clockwise 29 (`spin=-1` and `spin=1`,
seeds from 1, 1001 and 2001). The Viper bar came out even, 44 and 45. That is with
Helix turning counter-clockwise, which is a guess.

## Sources

- FingerTech: [Viper](https://www.fingertechrobotics.com/proddetail.php?prod=ft-viper-robot),
  [horizontal spinner](https://www.fingertechrobotics.com/proddetail.php?prod=ft-viper-h-spinner-addon),
  [drum and teeth](https://www.fingertechrobotics.com/ft-clamping-drum-assy?prod=ft-clamping-drum-assy)
- Palm Beach Bots: [vertical spinner](https://palmbeachbots.com/products/fingertech-viper-vertical-spinner-add-on),
  [33:1 motor](https://palmbeachbots.com/products/fingertech-silver-spark-16mm-gearmotor-33-1)
- FingerTech: [lifter](https://www.fingertechrobotics.com/proddetail.php?prod=ft-viper-lifter-addon),
  [its servo](https://www.fingertechrobotics.com/proddetail.php?prod=FT-25KG-9V-servo)
- Azzaam Saqib: [Version 2](https://azzaamsaqib.github.io/work/combat-robots/)
- Kyle Davis: [Helix](https://github.com/KyleDavis2200/Helix)
- Jamison Go: [DDT](https://thevariableconstant.blogspot.com/p/ddt-1-lb.html)

## Others worth adding

Free to download, but their pages leave out the weapon's weight and speed, so
somebody has to open the files first. RobotCombatWiki lists
[many more](https://robotcombatwiki.com/wiki/3D_Printing).

| Robot | Kind | Licence |
|---|---|---|
| [Achilles](https://makerworld.com/en/models/65478) | undercutter | CC BY-NC 4.0 |
| [Bobot](https://makerworld.com/en/models/3476432-bobot-1lb-plastic-antweight-drum-spinner) | drum | CC BY-NC-SA 4.0 |
| [Rogue](https://repeat-robotics.com/products/rogue-plastic-antweight-horizontal-spinner), 440 g | undercutter | "open source", none named |
| [Sentinel](https://repeat-robotics.com/products/sentinel-plastic-antweight-vertical-spinner), 440 g | vertical spinner | "open source", none named |
