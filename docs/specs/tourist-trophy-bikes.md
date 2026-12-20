# Tourist Trophy's bikes in a race

Tourist Trophy's bikes are rows of the same spec database as Gran Turismo 4's cars
(`specdb/TT_*`, converted by `src/gt4r/formats/db/specdb_tourist_trophy.cpp`). A bike's spec has
no track: +0x1C and +0x1E (the front and rear track, mm) are 0 on every bike. The session
(`src/gt4r/sim/session.cpp`) uses that to tell a bike from a car.

## What runs now

The bikes run on Gran Turismo 4's own two-wheeler: the car rules with wheel layout 1 (below), the
converter's parts that Tourist Trophy changes for a bike taken from its own (next section). On Laguna
Seca the Honda FTR '05 rides at 80 to 100 km/h, shifts, steers, leans and brakes. Not yet right:

- At rest the bike falls over.
- The converter's steering-head and suspension-travel parts for a bike (below) are not carried: they
  write fields Gran Turismo 4's parameter block does not have.

## The converter

Tourist Trophy's converter is 0x3089F8 (Gran Turismo 4's 0x361908). Its parameter block is Gran
Turismo 4's grown: the fields up to +0x50 are at the same places; the driveline's tire radii are at
+0x2D0 / +0x2D4 (Gran Turismo 4's +0x2C4 / +0x2C8); the flags at +0x10C3 are Gran Turismo 4's +0x1077.

Where the spec's byte +0x02 is 1 (0x2FEBB0), it reads the bike row: row 0 of its special-car table at
0x583140 (Gran Turismo 4's table at 0x6205C8, each row grown from 0x78 bytes to 0xA8). The row
routine (0x2FE978) always returns row 0, whatever it is passed, and on its first call works out the
fields from +0x80 on (0x2FEA08, then +0xA4 = 1). Nothing else writes the row, so every bike shares one
geometry in the race; the spec's own wheelbase and tires only place the drawn model.

- Row fields: +0x00 / +0x04 / +0x08 the front tire's rim radius, radius and width; +0x0C / +0x10 /
  +0x14 the rear's. +0x18, +0x1C, +0x20 .. +0x3C points of the frame (m), +0x6C, +0x70, +0x74, +0x78,
  +0x7C further constants.
- Derived: +0x84 the length of (+0x18, +0x1C); +0x80 = atan2(-(+0x2C - +0x24), -(+0x28 - +0x20)),
  the steering head's angle; with its cosine c and sine s, +0x8C = (+0x34 - +0x38 c) - +0x3C s,
  +0x88 = (+0x30 + +0x38 s) - +0x3C c, +0x94 = +0x74 c, +0x9C = +0x70 c, +0x90 = +0x1C - +0x8C. On
  SCUS-97502 v1.00 the wheelbase +0x90 is about 1.38 m.
- Tires (0x2EDE60, Gran Turismo 4's 0x34BA30): after the spec's, each axle's width and radius are
  the row's, the sidewall the radius less the rim's.
- Wheelbase: the row's +0x90 in place of the spec's +0x1A (no special row's +0x74).
- P + 0x50: -(+0x1C x the rear share + +0x8C x the front share) (Gran Turismo 4's special car: its
  row's +0x14 and +0x70).
- Ballast: as Gran Turismo 4's, and its height: the spec's signed byte +0x09 x 0.01 x the ballast's
  mass / the total mass.
- Ride heights: the spec's (+0x9A / +0x9C mm, no byte fallback), then both the rear tire's radius
  less the row's +0x18. The center of gravity from them as Gran Turismo 4's.
- Roll center (P + 0x10AC, Gran Turismo 4's +0x1060): on wheel layout kind 1 the spec's byte +0x27
  counts 5 mm (else 1 mm), plus the ballast's height when there is ballast; on kind 1 both ride
  heights and the center of gravity are raised by it, P + 0x54 is its negative, and the load
  transfer's height is the center of gravity's alone.
- Steering head (from 0x309918): P + 0x58 is the row's +0x6C (else the spec's byte +0x28 in degrees),
  and fields past Gran Turismo 4's (+0x1048 .. +0x1050, +0x1134, +0x368, +0x36C, +0x3DC, +0x3E0) take
  the head's angle, its cosine and sine, +0x88 and +0x18. Not carried.
- Suspension travel (0x307C90, a bike): the static travel is the row's +0x10 - +0x18 - P + 0x54
  less the spec's byte +0x92 + axle (mm), held under the ride height. Not carried.

`src/gt4r/sim/bike/` is a stand-in model written from physics (GT4R_TT_BIKES=standin), kept for
comparison. GT4R_BIKE_PROBE logs each step's phases on the bikes and the first runaway value.

## The program's race step

Measured on `CORE.TT` (SCUS-97502 v1.00) against Gran Turismo 4's `CORE.GT4` (SCUS-97328 v1.01):
functions paired by their instructions with immediates and call targets masked, then through the
calls of paired functions.

- The race step is 0x2F2140 (Gran Turismo 4's 0x34DB30). It runs the same phases in the same
  order, each through the same timer wrapper (0x2F04D8 = 0x34C190). It adds two calls after
  phase 22: 0x32F518 and 0x32EF68.
- Gran Turismo 4 already has a two-wheeler. Wheel layout 1 (the table at 0x620478, the same rows
  at 0x582FF0 in `CORE.TT`) is kind 1: two wheels, axles 0 and 1, both on the middle line
  (side 2), camber thrust 2 on both. A bike's spec byte +0x02 is 1, so its layout is that one.
  Its lean uses the two-wheeler rows of 0x6205C8 (P + 0x33, `rules_steer.h`).
- The bike's routines are Gran Turismo 4's, changed. Each row: Tourist Trophy's address and size,
  Gran Turismo 4's, how alike they are (the share of masked instructions in common).

| Phase or routine | TT | GT4 | Alike |
| --- | --- | --- | --- |
| step, phase 4 (preparation) | 0x2FB528, 380 | 0x357700 | |
| step, phase 5 (driver's input) | 0x2EC158, 1224 | 0x349FD0 | |
| step, phase 9 (aids) | 0x2EF510, 204 | 0x3F79A0 | |
| step, phase 10 (dynamics) | 0x2F8158, 992 | 0x3535B0 | |
| dynamics: 0x351850 | 0x2F6070, 588 | 152 | 0.17 |
| dynamics: 0x351EB0 | 0x2F6948, 264 | 248 | 0.97 |
| dynamics: 0x351FA8 | 0x2F6A50, 688 | 624 | 0.85 |
| dynamics: 0x3519B8 | 0x2F6458, 1032 | 1040 | 0.86 |
| dynamics: 0x352408 (camber thrust) | 0x2F6EF0, 1332 | 1084 | 0.68 |
| dynamics: 0x36D2F8 | 0x315B38, 592 | 592 | 0.99 |
| dynamics: 0x36D818 (tire forces) | 0x316058, 3520 | 3232 | 0.90 |
| dynamics: 0x36E4B8 | 0x316E18, 1176 | 1176 | 0.98 |
| dynamics: Tourist Trophy's own | 0x2FDF60 1156, 0x2F59C0 440, 0x2F7870 940 | none | |
| step, phases 16..19 (chassis) | 0x2E5B50, 188 | 0x344530 | |
| chassis: terrain | 0x312918, 332 | 0x36A490, 232 | 0.65 |
| chassis: suspension | 0x312C40, 1772 | 0x36A758, 1732 | 0.66 |
| chassis: attitude | 0x3137C0, 2584 | 0x36B0C8, 2492 | 0.54 |
| chassis: bump nudge | 0x3141D8, 1084 | 0x36BA88, 1068 | 0.85 |
| chassis: pad rumble | 0x315548, 1056 | 0x36CEE8, 796 | 0.37 |
| chassis: body axes | 0x302AA0, 1032 | 0x35D350, 864 | 0.55 |
| chassis: wheel spin, drawn points | 0x2E51D0, 1184 | 0x344040, 992 | 0.69 |
| step: ground under the wheels | 0x2E57F0, 0x2E5A18 | 0x344420, 0x344458 | |
| step: road bumps | 0x311A40, 816 | 0x369888 | |

`RigidBody::Update` (0x2DE668) and `RigidBodyManager::Update` (0x2E0B98) step a list of bodies and
drop each one whose update returns 0; with the `DynamDoll` ground and wall detectors they are the
rider's fall, not the riding.

## Plan

Run the bikes on Gran Turismo 4's own two-wheeler (the car rules with layout 1), then change each
routine where Tourist Trophy's differs, from the most alike up. `sim/bike/` stays the bikes' motion
until that runs.
