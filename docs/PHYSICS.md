# Motorcycle physics, stock parts and static predictions

For the original TT code, start with [the vehicle physics specification](specs/physics.md).
This page keeps the catalog calculations as independent controls. TT's race converter
subtracts 2 mm from the rig radii, adds 70 kg on the three observed bikes, and derives
the lean target from model points. The uncorrected numbers below are the actual
outputs of `ttphysics` on US 1.00. The [race parameters](specs/physics.md#observed-stock-parameters-at-fuji)
are the inputs to use when reproducing a ride. The [native builder](specs/setup.md)
now supplies these for the entire stock catalog.

**Reuse GT4’s torque curve reader with TT’s data. Build a TT-specific chassis and
suspension setup before attempting a race step.** On all 132 stock bikes the GT4 car setup
reports zero mass and wheelbase. It also pushes both suspension settings to the top of their ranges.
The engine comparison is much closer.

[ttphysics](../tools/physics.cpp) reads any [supported ISO](FORMATS.md#supported-releases)
in place. The [catalog tests](../tests/test_physics.py) also cover the 135 European
bikes and 125 Japanese bikes. The
[build instructions](RESEARCH.md#check-motorcycle-physics) cover the whole catalog
and individual bikes. The original checks used the GT4 engine `498ed2ff` and the GT3 engine
`1226b6ae`. The inputs are TT.VOL's stock parts, bike geometry and settings script.
The GT4 control uses `stock_equipment`, `build_spec` and `spec_figures` with course
kind 0 and an empty `Program`. Defaults that require program data are zero.
The separate [PCSX2 road tests](REFERENCE.md) check speed and visible steering
response. The [program comparison](ENGINE_CHANGES.md) maps TT routines to both GT4 builds.

## The first road test

The [first comparison at Fuji](REFERENCE.md#third-gear-speed) used the two
Arcade variants listed first below. At a common tachometer transition, the
observed Honda/Aprilia speed ratio was 0.841. The model radii predict 0.843,
and the GT4 tire-size calculation predicts 0.710.

For a follow-up run, use the stock bike in manual third gear on a level straight
with the clutch engaged. Hold the throttle steady, away from a shift or wheelspin. Record synchronized rpm and
speed at several points near 6,000 rpm. Compare the slope as well as a single sample.

| Bike | Rear radius from bike model | Rear radius from GT4 tire size | Predicted km/h at 6,000 rpm, model / GT4 |
|---|---:|---:|---:|
| Aprilia RSV1000R Factory '05, `ttap0002` | 314.90 mm | 314.90 mm | 113.26 / 113.26 |
| Honda CB750F '81, `ttho0012` | 333.80 mm | 281.10 mm | 95.47 / 80.39 |
| Aprilia RSV1000R '05, `ttap0001` | 310.90 mm | 310.90 mm | 111.82 / 111.82 |
| Honda CB750F '79, `ttho0005` | 333.80 mm | 281.10 mm | 95.47 / 80.39 |

With the radii from the [original setup](specs/physics.md#geometry), the first
two third-gear predictions become **112.54 and 94.90 km/h**. A further check
should compare distance traveled with displayed speed and distinguish clutch
slip, rear slip and instrument filtering.

### Engine and gearing

- All 132 stock engines have strictly increasing curves with 2,537 samples in total.
  Every curve has a 6,000 rpm sample. The indicated rev limits span 6,000–16,000 rpm.
- 127 engines publish both peaks. GT4's estimated peak power is within 1 metric
  horsepower (PS) on 120. Median absolute error is 0.124 PS. The worst miss is
  4.145 PS on the Honda RC162 `ttho0010`. All 127 torque peaks agree to within
  0.10 kgf·m. This checks the figures a menu could show. For the running engine
  see [engine resistance](specs/physics.md#engine-and-resistance-before-input),
  [power delivery](specs/physics.md#power-reaches-the-road),
  [clutch and shifts](specs/physics.md#clutch-axle-and-gears) and
  [scooter transmission](specs/physics.md#scooter-transmission).
  [Standalone comparisons](specs/standalone.md) separate these calculations
  from the state supplied by the rest of the race.
- 69 bikes have 396 stored ratios across 18 five-speeds and 51 six-speeds. Another
  55 have six zero slots and the computed flag at `GEAR+0x25`. The bike settings
  script asks the native `buildGearRatioData` for ratios from the automatic setting.
- Eight scooters use kind 7, two ratio values and the only nonzero four-byte
  extensions at `+0x2D`. The script exposes a roller weight setting for scooters.
  The [Forza Z race trace](specs/physics.md#scooter-transmission) confirms the
  changing ratio. The static probe omits speed and force estimates for both
  scooters and computed gearboxes. [The race converter](specs/setup.md#engine-ratios-and-speed)
  implements both.

For stored gears, multiply the selected ratio by the final drive and, when the
kind at `+0x29` is 1, the extra reduction at `+0x1E`. Each word is in thousandths.
This follows GT4's [converter](../engine/gt4r/src/gt4r/sim/convert.cpp). 127 bikes
specify the extra reduction. The other five are BMWs with both fields zero.

With total reduction G and rear radius R in metres, road speed in km/h is
`rpm × 2πR × 0.06 / G`. Ideal thrust in newtons is `engine torque in N·m × G / R`.
For the base Aprilia, first gear gives `2.270 × 2.500 × 1.935 = 10.981125`. The 6,000 rpm
curve sample of 9.76 kgf·m gives 64.04 km/h and 3,381 N before losses. The reported
speed at the rev limit assumes sufficient power to reach it. Acceleration needs
rider mass, tire forces, pitch, wheel inertia and drag.

## Steering, tires and lean

The stock `STEER` data is identical across the catalog, as is `BRAKE`. The bikes
differ in their geometry. In the [bike rig](RIDER_FIT.md), `+0x2C/+0x30` are exact
opposites on every bike and give candidate steering limits of ±15° to ±42°. For the
stored pose, let (y, z) be the normalized steering axis, R the front radius and d
the fork offset at `+0x1C`. Rake from vertical is `atan2(z, y)`. The trail on a
horizontal plane through the front tire contact is `(R × z − d) / y`. The medians
are 25.07° and 98.09 mm. The base Aprilia gives 26.48°, 119.71 mm and ±27°. These describe
the stored pose. See [the handlebar dynamics](specs/physics.md#handlebar-dynamics)
for the separate input and wheel-angle rules.

GT4's tire sizes match the rig to within 0.01 mm on 110 front and 105 rear wheels.
On the 31 bikes with at least one disagreement, compare the two contact heights
before correcting pitch, using `abs((front Y − front R) − (rear Y − rear R))`.
The rig leaves the smaller gap on 23 bikes, with a median gap of 3.89 mm against
8.29 mm for GT4. Eight bikes favor GT4. TT takes the rig dimensions into the
race setup and applies the deduction above.

The model's `+0x50/+0x5C` look like tire half-widths. Doubling each matches the
stock tire section width to within 0.01 mm on 117 front and 114 rear wheels.
[The contact experiment](../src/tt/bike_physics.cpp) compares a thin disk with
a circular tread profile whose section radius is that half-width. The axle height
above the road at lean φ is `(R − section) × cos(φ) + section`. Both profiles have
the same upright radius. The test holds steering centered and suspension fixed,
solves pitch for simultaneous front and rear contact and measures the lower foot
target above the plane.

| Roll | Aprilia thin disk | Aprilia round tread | Median lift from changing profile, all bikes |
|---:|---:|---:|---:|
| 25° | 271.54 mm | 279.52 mm | 7.56 mm |
| 35° | 206.03 mm | 221.43 mm | 14.59 mm |
| 45° | 134.27 mm | 159.20 mm | 23.62 mm |

At 45° the profile choice alone moves the Aprilia target by almost 25 mm. A foot
target differs from the boot sole or the lowest point on the bike. These distances
cannot establish the scrape angle. The two profiles are sensitivity tests.
The [actual contact term](specs/physics.md#suspension-and-attitude) halves
the rig's `+0x50/+0x5C` values again and uses the body and ground up axes.
The [clearance calculation](specs/physics.md#lean-clearance) is a separate step.

The five TT road compounds share the last 88 bytes of their 90-byte records. Their
first two bytes are 9/100 (normal), 20/105 (sports), 3/113 (racing hard), 6/117
(racing medium) and 18/120 (racing soft). The stock pairs are 76 normal and 56
racing medium. The byte values alone cannot establish lateral grip or camber thrust.

## Chassis and suspension

The first 80 bytes of `CHASSIS` repeat the model geometry in a different order.
Reading the GT4 layout at `+0x50` gives plausible bike masses of 72–263 kg and 127
nonzero wheelbases. The mass at `+0x56` matches the second mass at `+0x5C` 125 times.
Five second values are zero. The Suzuki RG250 Gamma gives 146 vs 131 kg and the
Yamaha Grand Majesty gives 210 vs 194 kg. The converter begins with the
intermediate spec halfword `+0x20` and adds the rider-related constants later.
The spec builder uses `+0x56` for both `S+20` and `S+3A`. It selects 146 and 210 kg.

`projects-tt/setting/setting.adc` provides an independent map of the settings.
The catalog run checks the arguments to the native methods in `_tmp_setting.ad`
around lines 109–181. These are setting indices, separate from byte offsets.

| Control | Front read / write | Rear read / write |
|---|---|---|
| Spring rate | 18 / 18 | 19 / 19 |
| Preload | 20 / 20 | 21 / 21 |
| Compression | 0 / 0,1 | 4 / 4,5 |
| Rebound | 2 / 2,3 | 6 / 6,7 |

The sliders take their level counts from range entries 42–45 for front and rear
springs, then front and rear preload. Spring adjustment is gated by the racing
machine check. The last four bytes of `SUSPENSION` are 1,1,10,10 on the 76 bikes
with fixed spring ranges and 10,10,10,10 on the other 56. The third byte in the
rear spring triplet at `+0x37` falls outside its range on all 132. Direct GT4
spring defaults are unreliable.

**Preload levels.** Read the first two triplets at `+0x00` and `+0x06` as
signed bounds and a one-based default index. For both ends of every bike, a
ten-level linear scale puts the stored index 6 exactly at zero. On the Aprilia
the endpoints are −20 and +16, so each step is 4. GT4's unsigned clamp instead
selects +16. [The original setup](specs/setup.md#part-rows-and-settings)
confirmed the interpolation and a later overwrite. Neither preload slider
changes the final road parameters. The front rebound control is also bypassed.

## Reference conditions from the TT Mode script

Manual inspection of `projects-tt/ttmode/ttmode.adc` with the pinned script reader
identifies two settings to hold fixed in a comparison.

- `FormEditRoot.ad` initializes model steering to zero and targets −25° roll.
  The inclination slider targets −35°, and the upright inclination slider targets
  zero. The control tick limits the target to ±35° and eases the displayed angle
  toward it. Wait for the pose to settle. This is a viewer control. It establishes
  no race lean limit or handling time constant.
- `LicenseDetailRoot.ad` calls `SetupRidersForLicense` in `garage_util.ad`.
  After player and ghost setup, `SetDefaultRidingFormToAll` in `rider_util.ad`
  applies the `WITH` preset to slots 0–3. Free run starts from the selected riding
  profile and lacks that reset in its setup helper. Record the profile, height and
  control mode for each run. Hold them fixed when comparing suspension or tires.

[Riding Form changes roll feedback](specs/physics.md#how-riding-form-changes-the-bike).
TT reads the swing, lateral slide and downward slide settings when it builds
the machine. Both gain words match over 17,703 slider combinations.
[The same Tsukuba turn](specs/physics.md#a-controlled-turn) compares all four
presets and two edits to WITH. With the same controls at tick 600, changing
swing from 9° to 19° changes roll from 24.455° to 25.793°. Changing the arm
setting alone leaves roll, steer, speed, yaw rate, fork and hip motion unchanged.
The Dirt profile also activates [inside-leg movement](specs/rider-knee.md#dirt-leg-movement)
on a paved course.
