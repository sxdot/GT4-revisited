# Tourist Trophy's bikes in a race

Tourist Trophy's bikes are rows of the same spec database as Gran Turismo 4's cars
(`specdb/TT_*`, converted by `src/gt4r/formats/db/specdb_tourist_trophy.cpp`). A bike's spec has
no track: +0x1C and +0x1E (the front and rear track, mm) are 0 on every bike. The session
(`src/gt4r/sim/session.cpp`) uses that to tell a bike from a car.

## What runs now

A bike's motion comes from `src/gt4r/sim/bike/`, a stand-in model written from physics, not from
the game's program. It replaces the car rules' steering, slip, aids and dynamics phases and the
chassis phase's suspension and attitude. The other phases are the car rules' (the driver's input,
the collisions, the ground under the wheels, the laps).

| Part | Now | The game's own |
| --- | --- | --- |
| Engine torque | the spec's full-throttle curve, by the throttle | to find |
| Gearbox | automatic by the up-shift rpm, the driver's shifts taken | to find |
| Drive and brakes | the rear tire's grip capped at 1.1 g x 60 % of the weight; brakes 1 g | to find |
| Drag, rolling | the spec's drag coefficient (0.25 N/(m/s)^2 when 0), 1.5 % of the weight | to find |
| Turning | the steering angle by the wheelbase, held under 1.1 g sideways | to find |
| Lean | follows the turn's balance angle, at most 55 degrees | to find |
| Height, pitch | the road under the center and under both wheels | to find |
| Wheelies, stoppies, falls | none | to find |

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

## Where to look in the program

`CORE.TT` (SCUS-97502 v1.00) keeps Gran Turismo 4's race classes: `DynamicsConductor`,
`RigidBody::Update` (0x2DE668) and `RigidBodyManager::Update` (0x2E0B98), the names carried over
from shared functions. About three quarters of the program's code has no close Gran Turismo 4
counterpart; the bike's dynamics are among those functions and are not named yet. Found routines
are written up here as facts (their inputs, outputs and constants), and the stand-in's parts are
replaced one at a time.
