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

**The three newest**, 12 matches each on 2026-12-23 (`play_out=1`, seeds 4040 to 4051),
the all-in-one driver: 11 won against the forked vertical, 10 against the lifter and 2
against Helix. Fuller counts will follow the changes to the damage model.

The first four:

40 matches each on 2026-12-23, seeds 201 to 240, the all-in-one driver. "Quicker"
is half the wheel and rotor inertia and 8 A per motor instead of 5
(`wheels=0.5 amps=8`).

| Opponent | Wins | Wins, quicker melty |
|---|---|---|
| Viper wedge | 31 | 33 |
| Viper drum | 38 | 34 |
| Viper bar | 4 | 4 |
| Viper bar, 3 mm lower (`blade_z=-0.003`) | 8 | |
| Viper bar, 3 mm higher | 4 | |
| DDT | 3 | 5 |
| *Made-up wedge* | 17 | |
| *Made-up drum* | 31 | |
| *Made-up bar* | 10 | |

The table is from before the simulator's tyre, seed and count-out fixes, and before the
opponents' drivers were improved. With both, and the match page's rules, the auto driver won 17
of 32: Viper drum 8 of 8, Viper wedge 5, DDT 3, Viper bar 1 (`play_out=1`, seeds 2000 to 2007).

- **Bars are the problem**, whether made up or real. In nearly every loss the melty
  broke. DDT ended 17 of the 40 matches within 6 s.
- **The made-up wedge was too hard**: it does 2.7 m/s and weighs 454 g, against
  1.57 m/s and 313 g for a Viper.
- **The quicker melty won no more**: 76 of 160 both ways. It did not cross the floor
  faster on average either, so this says nothing about a robot that does.
- How much damage each part survives decides the bar matches. All results on this page
  are from before damage was rebuilt: see "Damage by part" in [driving.md](driving.md).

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
