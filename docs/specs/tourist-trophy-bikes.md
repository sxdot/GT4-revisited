# Tourist Trophy's bikes in a race

Tourist Trophy's bikes are rows of the same spec database as Gran Turismo 4's cars
(`specdb/TT_*`, converted by `src/gt4r/formats/db/specdb_tourist_trophy.cpp`). A bike's spec has
no track: +0x1C and +0x1E (the front and rear track, mm) are 0 on every bike. The session
(`src/gt4r/sim/session.cpp`) uses that to tell a bike from a car.

## What runs now

The bikes run on Gran Turismo 4's own two-wheeler: the car rules with wheel layout 1 (below), the
converter's parts that Tourist Trophy changes for a bike taken from its own (next section). On Laguna
Seca the Honda FTR '05 rides at 80 to 100 km/h, shifts, steers, leans and brakes. Not yet right:

- The rider's spring and damping take the table's middle rows (below).
- The tire's sidewall: the original's block has 0.106 m at P + 0x2E8 / + 0x2EC on the FTR '05 in a race (its
  radius less an 18-inch rim's), the converter here 0.028 (the row's radius less the row's rim). ❓ What writes
  the larger value is not found; the suspension's rest and the wheels' loads agree with either.
- No rider is drawn: the bike files have none (info +0x34 is 0); the rider is a figure of its own.

## The bike as drawn

A race bike's body (`car/open/<model>`) draws its steering head, fork and swingarm in frames the race sets each frame
from the hubs and the steering, and its wheels in them: [model.md](../formats/model.md) "A bike's moving parts"
(callbacks 20, 21 and 22 of Tourist Trophy's car callback 0x41D438, set by 0x41B548; the wheels by callbacks 48 and 49).
The frames' bounds are the bike file's own geometry, not the bike row's, so each bike's fork travel, steering lock and
swingarm swing are its own; the hubs come from the simulation (`race/car_pose.h` `bike_frames`).

The place it is drawn at (0x2E51D0) is the swingarm's pivot: the center of gravity less P + 0x50 along the bike, plus P + 0x54 (what the
roll center raises it by, negative) up it. The hubs from there (0x37B830): up the bike (0x2E6A90) h = the axle's offset (its suspension
block's +0x0C) less the travel, less P + 0x54, and then (h - the block's +0x58) x its +0x54 + its +0x58, so the front hub moves along the
fork's slope; along it (0x2E6B38) the axle's distance from the center of gravity (P + 0x10 in front, + 0x14 behind) less P + 0x50. The
swingarm is turned toward the rear hub from there, so a hub a car's way (half the wheelbase behind, the roll center's height left in)
holds it against one end of its bounds.

## The converter

Tourist Trophy's converter is 0x3089F8 (Gran Turismo 4's 0x361908). Its parameter block is Gran
Turismo 4's grown: the fields up to +0x50 are at the same places; the driveline's tire radii are at
+0x2D0 / +0x2D4 (Gran Turismo 4's +0x2C4 / +0x2C8); the flags at +0x10C3 are Gran Turismo 4's +0x1077.

Where the spec's byte +0x02 is 1 (0x2FEBB0), it reads the bike row: row 0 of its special-car table at
0x583140 (Gran Turismo 4's table at 0x6205C8, each row grown from 0x78 bytes to 0xA8). The row
routine (0x2FE978) always returns row 0, whatever it is passed, and on its first call works out the
fields from +0x80 on (0x2FEA08, then +0xA4 = 1). The row on the disc is only its starting content: the
spec builder (0x3A0BF8) writes each bike's own geometry over it and clears +0xA4 before the bike is
converted, and the race's conductor (0x2F1878) does so again before the car's set-up. 0x2FE840 takes it
from the bike's `CHASSIS` row, 0x2FE6E8 from the bike file's block (and fills +0x40 .. +0x68, the
rider's, from that block's +0x88 on). From the `CHASSIS` row (C, its floats at +0x08 .. +0x4C):

| Row | From |
|---|---|
| +0x00 / +0x04 / +0x08 | C +0x40 - C +0x44 / 2; C +0x40 - w; C +0x44 |
| +0x0C / +0x10 / +0x14 | C +0x48 - C +0x4C / 2; C +0x48 - w; C +0x4C |
| +0x18, +0x1C | C +0x08, +0x0C |
| +0x20 and +0x30; +0x24 and +0x34 | C +0x10; C +0x14 |
| +0x28, +0x2C, +0x38, +0x3C | C +0x18, +0x1C, +0x20, +0x24 |
| +0x6C, +0x70, +0x74, +0x78, +0x7C | -C +0x30, C +0x2C, +0x28, +0x3C, +0x38 |

with w the settings block's (0x5832A8) byte +0x2A x 0.1 mm (20: 2 mm). Every field agrees with the
original's memory for the Honda FTR '05 on Laguna Seca. In GT4R: `Spec::bike`, `tt_bike_row.h`.

- Row fields: +0x00 / +0x04 / +0x08 the front tire's rim radius, radius and width; +0x0C / +0x10 /
  +0x14 the rear's. +0x18, +0x1C, +0x20 .. +0x3C points of the frame (m), +0x6C, +0x70, +0x74, +0x78,
  +0x7C further constants.
- Derived: +0x84 the length of (+0x18, +0x1C); +0x80 = atan2(-(+0x2C - +0x24), -(+0x28 - +0x20)),
  the steering head's angle; with its cosine c and sine s, +0x8C = (+0x34 - +0x38 c) - +0x3C s,
  +0x88 = (+0x30 + +0x38 s) - +0x3C c, +0x94 = +0x74 c, +0x9C = +0x70 c, +0x90 = +0x1C - +0x8C, the
  wheelbase (1.389 m on the FTR).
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
  heights and the center of gravity are raised by it, P + 0x54 is its negative. The
  load transfer along the bike (P + 0x38) is half the center of gravity's height over the hubs (less the
  rear tire's radius P + 0x2D4; over the ground with the settings word 0x583328 set, which it is not) by
  the wheelbase and the sprung share: the part of the ground's forces under the hubs is the pitch's (0x3137C0).
- The pitch's tire terms (P + 0x138 / + 0x13C, Gran Turismo 4's +0x12C / +0x130) take the static block's
  byte +0x09 on wheel layout kind 1, +0x07 otherwise.
- The steering ratios (Gran Turismo 4's P + 0x10C / + 0x110) are both 1 on a bike: its half track is 0.
- Steering head (from 0x309918): the lock P + 0x58 is the row's +0x6C (else the spec's byte +0x28 in
  degrees). The head's angle is the spec's byte +0x29 in degrees, or the row's +0x80 where it is 0;
  P + 0x1048 holds it, +0x104C its cosine, +0x1050 its sine (Gran Turismo 4's +0x1004, the steering's
  camber, there the sine of the byte +0x29). Where the angle is the row's, the front suspension block's
  +0x54 is 1 / cos squared, its +0x58 the row's +0x88, the rear block's +0x54 1 and +0x58 the row's
  +0x18. The trail P + 0x1134 is the front tire's radius (the axle of the layout's group 0) x tan
  (the angle) less the row's +0x38 over the cosine. P + 0x1138 = 1, +0x113C = pi / 4 from the
  converter; the set-up replaces both on a bike (next item).
- The most a bike leans (0x2FEBE8, after the set-up): P + 0x113C the angle, +0x1138 its tangent. The
  angle is the settings block's byte +0x61 in degrees (46), or less where a part touches the road first.
  The bike file's info +0x30 lists those points (x across, y up: 0 to 10 a bike). With H = P + 0x3C + P +
  0x54, h half the front tire's width and x the point's distance from the middle: a point within h is
  passed over; for the others three rounds of a = atan2 (H + y - h, x - h / sin a) from a = pi / 2, less
  the byte +0x62 x 0.1 degrees (4.5). 29 of the disc's 132 race bikes are held under 46 degrees, the
  lowest at 38.0 (ttho0017).
- Springs and dampers (0x3079A0, Gran Turismo 4's 0x360B60): the ratio r is the spec's byte +0x8C + axle
  x 0.01 over a lever, on wheel layout kind 1 the head angle's cosine (P + 0x104C) in front and 1 behind.
  The spring's rate takes r squared (Gran Turismo 4's r once); the dampers' speeds are x the lever / the
  byte's share, and their forces x r (Gran Turismo 4's are not scaled). The FTR's rates are 28,809 N/m in
  front and 12,985 behind.
- Suspension travel (0x307C90, a bike): t is the row's +0x10 - +0x18 - P + 0x54 less the spec's byte
  +0x92 + axle (mm), held to the ride height. The bump limit is the static position less the ride height
  plus t; the knee is the spec's s16 +0x66 + 0x18 x axle (mm) above it, 0 where the ride height is less
  than the two together. The offset, static position and droop are as Gran Turismo 4's.

`src/gt4r/sim/bike/` is a stand-in model written from physics (GT4R_TT_BIKES=standin), kept for
comparison. GT4R_BIKE_PROBE logs each step's phases on the bikes and the first runaway value;
GT4R_BIKE_PARAMS=<file> writes the first bike's parameter block as the converter built it.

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

## The steering head in the race

Tourist Trophy's block is Gran Turismo 4's with fields put in: from +0x54 on its fields are 4 bytes
later (the lock +0x58 is Gran Turismo 4's +0x54, the steering curves +0x5C, +0x98, +0xD4), each
axle's suspension block is 0x74 bytes (at +0x314 and +0x388; Gran Turismo 4's 0x58 at +0x308 and
+0x360), and the car record's fields from +0x104 are 0x20 bytes later (the roll +0x58C is Gran
Turismo 4's +0x56C, the ground's roll +0x598 its +0x578, the steering command +0x488 its +0x468).
The race reaches P through the car record's +0x10.

The race's switches for the bikes are words the program copies at a race's start (0x2FF088, from
DynamicsConductor::vf26) out of its physics settings block at 0x5832A8 (lui / addiu at 0x2FF4B0 /
0x2FF4C0); nothing else writes the block. Each is a byte of it:

| Byte | Word | What it switches |
| --- | --- | --- |
| +0x58 | 0x583258 | each hub's sideways speed less the roll rate x the ride height x up.z (Gran Turismo 4's 0x620784) |
| +0x59 | 0x58325C | a two-wheeler's front hub's sideways speed plus the yaw rate x the trail x cos (the roll) (Gran Turismo 4's 0x620788 with its row's lean) |
| +0x5C | 0x583264 | a two-wheeler's sideways speed x cos (the roll less the ground's) (0x303110) |
| +0x5E | 0x58326C | a wheel of camber kind 2: its hub's speed along x (r - w / 2 x (1 - cos (the lean))) / r, r its tire's radius, w its width |
| +0x66 | 0x58327C | the steer factor's form (below) |

On SCUS-97502 v1.00 +0x5E is 1 and +0x66 is 1; +0x58, +0x59 and +0x5C are 0, so the trail is worked
out but the race leaves it out.

Readers of the steering head (followed through the car record's +0x10):

- Phase 7 (0x2EFBD0, Gran Turismo 4's 0x3F7EA8): a two-wheeler's front wheel (0x2EFB40, Gran
  Turismo 4's 0x3F7E20) steers by the command x 0x2FEB48 (c the head's cosine P + 0x104C, d the
  roll less the ground's, k = cos d, the car record's +0x6A8 as the body axes 0x302AA0 leave it):
  where the command x d is 0 or below, c x (3 - 2k) (Gran Turismo 4's 0x35A008 with its row's
  angle); above 0, by the switch +0x66: 0 the same, 1 c x k, else 1.
- The steering camber P + 0x1050: the camber thrust (0x2F6EF0) and the attitude (0x3137C0), as Gran
  Turismo 4's +0x1004.
- Phase 5, the rider's steering (0x2EB130 by 0x2EC048 -> 0x2EB7D8 -> 0x2EAFE8; also 0x4313B8): next
  section.
- The trail: the hubs' speeds only (0x302EC0, by its switch).
- P + 0x113C: the aids (0x304BC0, by 0x3046A0 from phase 9). P + 0x1138: 0x2FDF60, a dynamics
  routine of Tourist Trophy's own.

GT4R carries phase 7's factor, the steering camber, the trail and the four hub switches (sim/
tt_bike_row.h, rules_steer, rules_speeds); the tires' widths in the race are the bike row's.

The spec builder (0x3A0E74, Tourist Trophy's static block at 0x583868, Gran Turismo 4's 0x620CD8):
for a bike the yaw, pitch and roll inertia bytes +0x24 .. +0x26 are multiplied by 10 (kept as
bytes), then the pitch's and roll's are the yaw's x the block's +0x13F / +0x140 percent (40 and 13
on SCUS-97502; +0x13D / +0x13E, 73 and 13, for anything else). The converter takes the yaw's and
pitch's x 10 for a bike too (0x309C3C; 6,000 and 4,000 when 0), the ballast's pitch term aside.

The roll's inertia and levers (0x309D54): for a bike the spec's byte +0x26 x 10 (2,000 when 0;
Gran Turismo 4's x 100), plus with ballast the bike's mass x h^2 + the ballast's kg x (b - h)^2 (b
the ballast's height +0x09 x 0.01, h its share b x kg / the total); the levers P + 0x130 / + 0x134
the half tracks P + 0x28 / + 0x2C over it, and on wheel layout kind 1 both 0.5 over it.

## The rider's steering

Phase 5 for a bike (0x2EB7D8 -> 0x2EAFE8 -> 0x2EB130) takes the place of Gran Turismo 4's
two-wheeler lean (`lean_steer`, 0x620730 on) and has its shape: a steering rate (the car record's
+0x4A0, Gran Turismo 4's +0x480) driven by torques, integrated into the command (+0x488) inside
bounds (+0x4B8 / +0x4BC, Gran Turismo 4's +0x498 / +0x49C). The values are the settings block's
(0x5832A8), made into words at a race's start by 0x2FF088:

| Block | Word | Scale | SCUS-97502 | Use |
| --- | --- | --- | --- | --- |
| +0x00 (s16) | 0x5831E8 | 0.001 | 0.04 | the weight's torque |
| +0x02 (s16) | 0x5831EC | 0.001 | 0.05 | the front tire's slip-angle force's torque |
| +0x04 (s16) | 0x58332C | 0.001 | 0.04 | the same where P + 0x252 is 7 |
| +0x06 (s16) | 0x5831F0 | 0.001 | 0.15 | the front wheel's gyroscope |
| +0x08 (s16) | 0x5831F4 | 0.1 | 20 | P + 0x1140 (below) |
| +0x0A (s16) | 0x5831F8 | 0.1 | 2.5 | P + 0x1144 (below) |
| +0x0C (s8) | 0x5831FC | 1e-6 per degree | 0 | the rate's damping by the front tire's peak force |
| +0x0D | 0x58335C | degrees | 3 | the lean under which the rider's lean slews |
| +0x0E | 0x583200 | degrees | 7 | the command's band around its aim |
| +0x0F (s8) | 0x583330 | 0.001 | 0.095 | the longitudinal force's torque |
| +0x31 | 0x583358 | 100 / x | 3.33 | the rider's lean's slew, per second |
| +0x5A | 0x583260 | set | 1 | the decay of this step's rate (else the last step's) |
| +0x68 / +0x69 | 0x583280 / 0x583284 | 0.1 | 10 / 10 | the spring to the aim, moving away / toward it |
| +0x6A / +0x6B | 0x583288 / 0x58328C | 0.1 | 0 / 0 | the rate's damping, away / toward |
| +0x6C | 0x583294 | degrees, 40 pi where 0 | 40 pi | the rate's limit |
| +0x6D | 0x583298 | degrees | 0 | the stick in the aim |
| +0x6E | 0x583290 | 0.1 | 2 | the rate's decay, per second |
| +0x6F | 0x583317 | byte | 0 | the spring only while the front tire has no load |
| +0x70 / +0x71 | 0x5833B8 / 0x5833BC | 0.1 | 10 / 10 | the spring for a computer's bike (F +0x486 1 or 2, or +0x487 set) |
| +0x7F | 0x583327 | byte | 1 | the converter's P + 0x1140 / + 0x1144 by the spec |

The converter (0x309830, P + 0x30 = 1): with +0x7F set, m = the spec's +0x20 (s16, 150 where 0) /
100, P + 0x1140 = m x 9.8 x 0x5831F4 and P + 0x1144 = m / 0x5831F8; with it clear 9.8 x 0x5831F4 and
1 / 0x5831F8; for any other layout both 0.

0x2EAFE8, the rider's lean (+0x6A4, read by 0x2FDF60): with the record's +0x69D bit 0 clear, the lean
moves to the stick (+-1, the pad's +0x04 / 4096) at 0x583358 per second while the roll less the
ground's is within 0x58335C, else takes it at once. Bit 0 set, a foot on the
ground, runs 0x2EA3D8 instead, Gran Turismo 4's pad steering follower (its row 0, no slip term), toward
the stick x the lock P + 0x58: the lean is 0, the rate F +0x4A0 the follower's F +0x4A4, and 0x2EB130 is
not run.

0x2EB130, with s = -the stick, c the head's cosine (P + 0x104C), k = cos (the roll less the
ground's), cs / sn the command's cosine and sine (0x4A6328), the front wheel W (car + 0x164):

- T = -(P + 0x1140 x 0x5831E8) x sin (the roll) x cs x c
- T -= W +0x68 (the slip-angle force) x 0x5831EC x k x cs x c
- T -= (the longitudinal force sum F + 0x584, within +-W +0x4C the peak force) x sn x 0x583330 x c
- T += -0x5831FC x (the rate x c) x W +0x4C x k x c, then T x= P + 0x1144
- With +0x69D bit 2 clear: the aim = -0x583298 x (s - the speed x the yaw rate / 9.8) + W +0x30 (the
  slip direction, brought within +-90 degrees; 0 under 10 km/h, scaled by (v - 10 km/h) x 0.36 under
  20 km/h) / the steer factor (0x2FEB48), within +-(the lock P + 0x58 - 0x583200). With the error the
  aim less the command and the rate on the same side "toward": T += the error x the spring (unless
  +0x6F is set and W +0x48 the load is not 0), T -= the rate x the damping.
- T -= (W +0x20 the rim speed / P + 0x2D0 the front radius) x cs x c x the roll rate (F + 0x5A4) x
  0x5831F0 x P + 0x1144.
- The rate += T x dt within +-0x583294, then less (the rate, this step's or the last's) x 0x583290 x
  dt; where that turns its sign the step's move is cut to the crossing and the rate set to 0.
- The bounds are the aim -+ 0x583200; the command += the rate x dt, held at a bound with the rate 0.

Bit 2 set leaves the aim 0 and the bounds the lock, and adds no spring. Its writers (0x2EB7xx,
0x2EC3xx) are not followed: GT4R takes it as clear.

## The rider's balance

A bike's roll does not come from the axles' body forces. The attitude step (0x3137C0), for a bike
with +0x69D bit 5 clear, only works out the wheels' torque on the roll into +0x6BC; the next step
(0x2F8158) starts with the rider's balance 0x2FDF60, which steps the roll. With t the roll less the
ground's, and for each wheel w on axle a (the wheel record is 0xF4 bytes, Gran Turismo 4's
fields to +0xD4 at the same offsets):

- h = (the tire's radius P + 0x2D0 - the suspension block's +0x0C, P + 0x320 + 0x74 a) + W +0x94
  (the travel) - half the width (P + 0x2E0); the arm = -(h cos t + half the width)
- +0x6BC = the sum of W +0x48 (the load) x h x sin t, of 0x583234 x the arm x (the roll rate, for
  the front wheel less P + 0x1050 x the steering rate) x W +0x4C, and of W +0xD4 (the force across
  the car) x the arm; plus 0x58324C x the front wheel's spin (W +0x20 / its radius x cos (its
  steer)) x the steering rate, plus 0x583250 / 0x583254 x the front and rear spins x the yaw rate x
  cos (the roll).

0x2FDF60 (with +0x69D bit 2 clear):

- The aim: -atan2 (the rider's lean x P + 0x1138 (the tangent of the most the bike leans), 1), the lean scaled by v x 0.36 under 10
  km/h; within +-0x583384 (a computer's 0x583388) of level, less the ground's roll.
- With the computer's values for a computer's bike: cancel = +0x6BC / 0x583230, push = (the aim - t)
  x the spring (F +0x6C0; a computer's 0x58337C), damping = the roll rate x F +0x6C4 (0x583380) / 2
  pi.
- A slide (not with a foot down): under 10 km/h with t past 30 degrees (the player), or the body's slip angle atan2 (the
  sideways speed, the speed) past 0x583240 (0x58338C): cancel x= 0x583244 (0x583390), push x=
  0x583248 (0x583394), no damping. (+0x6B8 set takes 0x583398 .. 0x5833A0, the same values.)
- u = cancel - push + damping within +-1; the rider's torque = -u x 0x583230 (x 0.8 with car +
  0x7A1 bit 1, and +0x648 mixes in 0x5833A4 / 0x5833A8 and the lean x 0.2).
- The rider's body +0x678 (its rate +0x67C, 0x2FDE48) follows 0x583204 x the lean + (1 - 0x583204)
  x u: a spring 0x583208, damping 0x58320C, more damping 0x583218 while it comes back toward the
  middle and t is within 0x583214, its rate within +-0x583210, stopped at its aim. (0x2FDD60 moves
  that aim by 0x583348 in some race states, car +0x32 3 or 4 above 0x58334C over car +0x3C: not
  followed.)
- The roll rate += (P + 0x130 + P + 0x134, the roll levers) x (+0x6BC + the rider's torque) x dt
  within +-4 pi; the roll += the rate x dt within +-60 degrees for a bike (45 otherwise), the rate 0
  there, unless the word 0x582D1C is set (0x3136C8).

| Block | Word | Scale | SCUS-97502 | Use |
| --- | --- | --- | --- | --- |
| +0x30 | 0x583230 | 9.8 | 1225 | the rider's most torque |
| +0x3D (s8) | 0x583234 | 0.0191 | 0 | the roll rate x the peak force |
| +0x43 .. +0x45 (s8) | 0x58324C .. 0x583254 | 0.1 | 2, 2, 2 | the spins' terms |
| +0x46 / +0x47 | 0x583384 / 0x583388 | degrees | 60 / 60 | the aim's limit |
| +0x3A / +0x3B / +0x3C | 0x583240 / 44 / 48 | degrees, 0.01, 0.01 | 23, 0, 0.3 | the slide |
| +0x4F / +0x50 / +0x51 | 0x58338C / 90 / 94 | degrees, 0.01, 0.01 | 45, 0, 0.3 | a computer's slide |
| +0x33 / +0x37 | 0x58337C / 0x583380 | 0.01 / (pi / 4), 0.01 | 1.146 / 1.7 | a computer's spring and damping |
| +0x34, +0x32, +0x35 | 0x583360 .. 0x583368 | 0.01 / (pi / 4) | 0.866, 0.993, 1.337 | the player's spring table |
| +0x3E, +0x36, +0x3F | 0x583370 .. 0x583378 | 0.01 | 1.8, 1.9, 2.0 | the player's damping table |
| +0x17 | 0x583204 | 0.01 | 0.7 | the lean in the body's aim |
| +0x12 / +0x13 / +0x15 | 0x583208 / 0C / 10 | 0.5, 0.1, 1 | 30, 5, 50 | the body's follower |
| +0x1A / +0x1B | 0x583214 / 0x583218 | degrees, 1 | 40, 10 | its return damping |

The player's F +0x6C0 / +0x6C4 are set once (0x30B0F0) by blending neighboring rows of the two
tables by a measure of the bike and rider's shape (over 0.635 the first row; 0.585 .. 0.635 and
0.555 .. 0.585 blends). GT4R takes the middle rows (0.993, 1.9); the measure
follows the rider's posture, and the original's FTR ran at 0.9908 / 1.8981 upright.

GT4R steps the roll in the attitude step itself, with that step's +0x6BC, where the program waits for
the next step's start; the rider's states are taken as clear.

## The wheels on the ground

Each wheel's place along its travel at its ground (0x312420, Gran Turismo 4's 0x36A080, run by the
terrain step 0x312918): the hub's height over its ground less a tire's round crown. For a wheel of
camber kind 2, half its tire's width (P + 0x2E0, Gran Turismo 4's + 0x2D4) stands at the ground's up z
and the rest of the radius goes by cos (the roll); the radius along the body's up axis comes back:
h = hub - (ground + bump + w / 2 x up_ground.z + (r - w / 2) x cos (roll) - r x up.z), then as Gran
Turismo 4's, x up_ground.z / (the wheel's normal . up) - r + the axle's offset - the rest drop. A
leaning bike's wheel so meets the road (w / 2) x (1 - cos (lean)) lower than a flat tire would. (A
wheel of the car whose record's byte +0x7A1 has bit 5 set stands at 3 m.)

The wheel's travel (0x312010, Gran Turismo 4's 0x369DE8) adds the wheel's own weight, 9.8 x the
body's up z, to its acceleration; where the step leaves it off the ground it is taken again on the
mean of that and the acceleration at the place reached (the spring there and the damper at the
speed it had). Off the ground its speed becomes the old one + that acceleration + the step's length
❓ (as the program adds them), held to [-1, 1]. The settings' +0x5F (0x583270, 0 on SCUS-97502)
would divide the spring and damper by cos (the lean).

## The tires' camber force

The slip-angle forces' routine (0x2F6EF0, Gran Turismo 4's 0x352408) has its own camber force for
a wheel of camber kind 2 (both of a bike's). The lean e is the roll less the ground's, plus the
wheel's camber on side 1; a front wheel (fore-aft byte above 0) on the middle line takes away the
steering command x the steering camber P + 0x1050 x cos (the lean). Then:

- u = e x (1 / +0x20) x -180 / pi, held to [-1, 1]: whole at +0x20 degrees (40 on SCUS-97502);
- x +0x21 x 0.01 (0.6), x the share at the rim's speed (0x2FEFB8): 0 up to +0x22 km/h (10), 1
  from +0x23 (60), straight between;
- where the hub's sideways speed (wheel +0x2C) x u is above 0, x its factor there (0x2FF020): 1 up
  to +0x26 km/h (25), 1 - (100 - +0x28) x 0.01 (0.3) from +0x27 (30); between, 1 less (v - the
  first) x (that less 1) / (the band), which rises above 1 ❓; on the slip-angle force too where +0x29
  is set (1);
- x the low-speed fade where the tire is not of the direct kind; with tire byte +0x1DA 1 the
  slip-angle force and then the camber force are each held within the friction circle (+0x64 set:
  their sum), and the camber force x the peak force is the wheel's.

## The bikes' sounds

The program names a bike's banks with the format strings `%s/engine/%05d` and `%s/%s/%05d`
(the variant normal0 .. normal3 or turbo0 .. turbo3), the root `motosound` (the strings sit
beside `carsound`). The number is the ENGINE row's u16 at +0x18, as on Gran Turismo 4: 1205 for
the Honda FTR (`motosound/engine/01205`), 804 for the Yamaha TW225. The disc has 102 engine
banks and 80 to 93 in each variant folder. The race's other sound files (gt4race.ins,
gt4count.ins, roadnoiz.es, sdvol.dat, the shutter banks) are in `sound_tt/sound/`, where the
effect index is `se.inf`. GT4R serves a `sound/...` name from those folders when the disc has no
`sound/` of its own (`disc_sound_path`, sound_library.h).

The race's mix reads the program's own tables. The views' gains (0x584BD8, read by 0x3A0B48 into
floats x 0.01) are Gran Turismo 4's five rows of 24 words with columns 17 to 21 filled for sounds of
its own (view 0: 900, 1100, 250, 600, 130), so only the last two columns hold 100; the first 17 are
Gran Turismo 4's (the engine 6.5, the exhaust 7.0 from the rider's own view). The block of numbers
(0x584ED0, after the same twelve curve records; 0x2F3D30 makes it into floats) is 0x40 bytes: the
whine p[0..4] as Gran Turismo 4's, two bytes 0, the road's roar p[8..0xF], two records of 0x10 for
the wind and the rider's rush (+0x10, +0x20: drag 70 and 120, then Gran Turismo 4's wind bytes, a
byte of its own (80, 40) ❓, and the rush's six), the levels p[0x30..0x33] (10, 10, 20, 25) and the
contacts p[0x3A], p[0x3C], p[0x3D]: the same values as Gran Turismo 4's. Without the gains every
channel stood at 1.0, a sixth of the engine's and exhaust's own.

## The pitch and the tires' braking grip

The attitude step (0x3137C0) takes the pitch's terms from the tires' forces through 0x313440 (Gran
Turismo 4's 0x36AF30); for a bike (wheel layout kind 1) that routine passes over a wheel with no load,
and for each other wheel, with f = cos (its steer) x its driving and braking forces (W +0x70, +0x74)
x its tire's radius r over its axle's distance L (P + 0x10 / + 0x14):

- the pitch moment gains f x r x the pitch lever (Gran Turismo 4's: the force x r x the lever);
- d = f x r / L leaves the lift with the opposite sign to Gran Turismo 4's (a wheel ahead of the
  center of gravity -d, one behind +d) and is moved onto that wheel's load (W +0x48, none below 0)
  the same way: braking loads the front tire, driving the rear.

The pitch's step then, for a bike with F +0x69D bit 2 clear: with d the pitch less the ground's
(F +0x588 - F +0x594), where d x the pitch rate is below 0 (on its way back) and the bike is on one
wheel (d above 0 with the front's load 0 and the rear's above 0, or d below 0 with the front's above 0
and the rear's 0), the torque less the rate x 0x583354 (the settings block's +0x7D x 0.1: 5.0). The
rate is held within pi for wheel layout kind 1 (pi / 2 for any other), the pitch within pi / 4 unless
the word 0x582D1C is set.

The tire curves' routine (0x2F6070, Gran Turismo 4's 0x351850) for a bike with +0x69D bit 2 clear
multiplies each wheel's curve C (W +0x54, the longitudinal force's share) by cos (the roll less the
ground's) by the mode 0x5833B0 (the settings block's +0x2B, the player's) or 0x5833B4 (+0x2C, a
computer's: F +0x486 1 or 2, or +0x487 set): 0 not at all, 2 always, any other where the slip ratio
(W +0x38) is below 0. Both are 1 on SCUS-97502: a leaning bike brakes with cos (the lean) of its
grip. With F +0x6B8 set the rear's curve D is cut further by F +0x6C9 / +0x6CA and 0x5833D4 /
0x5833E0: a rider's state GT4R takes as clear.

The suspension step (0x312C40) gives a bike's wheels no steering camber (Gran Turismo 4's
0x36A758 gives a two-wheeler's the command x P + 0x1004 x cos (the lean)). Its scaling of the
longitudinal force's load shift by 0x583334 / 0x583338 depends on car + 0x7A1 bits 3 and 4, also
taken as clear.

0x2F6A50 (Gran Turismo 4's 0x351FA8) takes, for a bike in gear 0 (F +0x540, Gran Turismo 4's
+0x520), P + 0x48 (the mass) x 2.45 x the throttle (F +0x4B4) off the force along the body: the rider
walking the bike back. The brakes and clutch (0x2F59C0) are Gran Turismo 4's 0x3511A0 with the fields
moved.

0x2F7870, after the forces across the body and the yaw, is Gran Turismo 4's standstill hold (0x352C90)
and then, for a two-wheeler with bit 2 clear and not in the air, the rider's foot, F +0x69D bit 0:

- It goes down with the speed under 1 km/h (and over -5 km/h) and the sideways speed within 2 km/h.
- It comes up over 2 km/h forward.
- While it is down the balance 0x2FDF60 aims at 0 (upright) and skips the slide, which a bike standing
  still would otherwise count as (atan2 of the sideways speed over none), so its spring and damping hold
  the bike up; the steering is the follower's (above).

## Walking back

A bike has no engine in reverse. The reverse button puts gear 0 in at a stop, and the rider, his foot down,
pushes the bike back: F +0x584 takes away weight x 0.25 g x the throttle (0x2F6AFC). For a two-wheeler in gear
0 the speed cap is 4 km/h whatever the race's own caps are (0x2EF72C), held by 0x2EEFB8's other formula: the
throttle that meets the resistances (F +0x5D8 over the push at full throttle) less the speed past the cap +
0.5 km/h per 10 km/h. ✔ Held from a stop on the game itself: 0.95 m/s after 1.5 s, 1.24 m/s after 5 s.

## The exhaust

A bike has no afterfire. The flame object's strength (0x3A0580, Gran Turismo 4's 0x3F33A8) is 0 for
a bike; for anything else it is P + 0x1128 while car + 0x6E0 is 1, as Gran Turismo 4's. P + 0x1128
is set by 0x3A03D8 (Gran Turismo 4's 0x3F3278, its table at 0x584BB0, the same bytes as Gran Turismo
4's 0x622320) and for a bike then 1.0 (the spec's +0x120 at 0 or below) or 0.5, but nothing reads it
for one there. The bike's own exhaust effect (0x2FE5A0, drawn by 0x3CB5E0) is the throttle pedal
(F +0x4A8, 0 in gear 0), at least 0.2 x (2 idle - rpm) / idle under twice the idle, times the rpm
(F +0x51A) over the rev limit (the engine block's +0xCC / +0xCE), within [0, 1], x P + 0x1128.

## Plan

Run the bikes on Gran Turismo 4's own two-wheeler (the car rules with layout 1), then change each
routine where Tourist Trophy's differs, from the most alike up. `sim/bike/` stays the bikes' motion
until that runs.
