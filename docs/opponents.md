# Real robots to fight in the simulator

The 3D simulator's first opponents were made up. These four are 1 lb robots that
exist, built from what their makers publish. Only the numbers are used: the shapes
in `firmware/sim3d/foes/` are plain boxes drawn from them, and no CAD is copied.

![The four robots as the simulator sees them](opponents.webp)

```
cd firmware
build-sim3d/fights3d run 8 opponent=viper_bar    # or viper_wedge, viper_drum, ddt
```

| | Viper wedge | Viper bar | Viper drum | DDT |
|---|---|---|---|---|
| Weight | 313 g | 428 g | 446 g | *454 g* |
| Weapon | none | 53 g titanium bar, 139.7 mm | 42 g drum, 61.5 mm over the teeth | 105 g steel blade, 152 mm |
| Weapon motor | | 1100 Kv | 1100 Kv | Hacker A20L |
| Weapon speed | | *11,000 rpm* | *10,400 rpm* | 11,000 rpm |
| Weapon energy | | *60 J* | *14 J* | *139 J* |
| Drive | 524 rpm, 57 mm wheels | same | same | 22:1 motors, *50 mm wheels* |
| Top speed | *1.57 m/s* | *1.57 m/s* | *1.57 m/s* | *2.05 m/s* |

Upright numbers are published; *slanted* ones are worked out or guessed:

- **Weapon speeds** of the two Viper weapons are 85 to 90% of the motor's free speed
  on 3S (11.1 V).
- **Energies** treat each blade as a plain slab with the motor's bell and hub added.
  DDT's blade has its weight nearer the rim, so it really stores more.
- **Top speeds** are the drive motors' free speed on 3S.
- **DDT's** weight is the class limit; its wheels, body and blade height are guesses
  from one photo.
- **The Viper bar's height** is a guess too. Photos show it lying over the top of the
  robot. In the model its front tip passes about 6 mm above the melty's top
  plate when both sit flat. `blade_z=-0.008` lowers it 8 mm, which makes it hit.
- **Weights inside each robot**, so how easily they turn and tip, are guesses.
- **How they are driven** is the simulator's own driver for a wedge, bar or drum.

FingerTech publishes STEP files of whole Vipers, which would settle the Viper's
shape. Their pages state no licence, so the files must stay out of this repository.

## Sources

- FingerTech: [Viper](https://www.fingertechrobotics.com/proddetail.php?prod=ft-viper-robot),
  [horizontal spinner](https://www.fingertechrobotics.com/proddetail.php?prod=ft-viper-h-spinner-addon),
  [drum and teeth](https://www.fingertechrobotics.com/ft-clamping-drum-assy?prod=ft-clamping-drum-assy)
- Palm Beach Bots: [vertical spinner](https://palmbeachbots.com/products/fingertech-viper-vertical-spinner-add-on),
  [33:1 motor](https://palmbeachbots.com/products/fingertech-silver-spark-16mm-gearmotor-33-1)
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
