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

## Where to look in the program

`CORE.TT` (SCUS-97502 v1.00) keeps Gran Turismo 4's race classes: `DynamicsConductor`,
`RigidBody::Update` (0x2DE668) and `RigidBodyManager::Update` (0x2E0B98), the names carried over
from shared functions. About three quarters of the program's code has no close Gran Turismo 4
counterpart; the bike's dynamics are among those functions and are not named yet. Found routines
are written up here as facts (their inputs, outputs and constants), and the stand-in's parts are
replaced one at a time.
