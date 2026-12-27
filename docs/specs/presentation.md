# Tourist Trophy camera, vibration and sound

Use the US 1.00 [addresses and records](physics.md#3-live-records).
The [native predictions](../../src/tt/bike_cues.cpp) run on the
complete bike state. They cover the numeric producers in the race
step. A cue is an input to another system. For instance, reaching
maximum vibration does not measure what a physical controller produces.

## Update order

The late pass `2E5B50` corrects suspension and attitude first, including
a possible second bump test. Then it runs the rows below in order.
A display that reads all of its inputs from the final pose will lag
some of the effects by one step.

| US routine | Input at this point | Output |
|---|---|---|
| `315548` | Current load and damper, tire forces, hit and fall state | Pad block |
| `30F2C0` | Earlier slip, current rim speed and load, slip history | Tire cues, dust, dirt |
| `2F4808` | Throttle load, clutch, torque and friction | Engine cues |
| `30E9D8` | `30E928` mode | Conditional reset |
| `2E7068` | Yaw, pitch and velocity before pose wrapping | Camera lag |
| `2E79D8..2E51D0` | Corrected frame, wheel speeds and previous pose | [Derived speeds and placement](physics.md#ground-frame-and-speed) |
| `30EBB8` | Wheel and road samples, emission, body velocity | Conditional course effect calls |
| `2EC880` | Layout | Skips the car pitch sway for a bike |
| `2ECA48` | Blended roll and fall flag | Camera roll |

### Output gating

Evaluate `30E928` in this order. Use a signed halfword at `F+69E`.
For modes below 3 clear `F+524` and the three bytes at `F+620`,
and clear tire intensity and smoke with pitch reset to one. A negative
timer also guards the tire reset itself. Calculating dirt and emission
history precedes the reset.

| First true condition | Mode |
|---|---:|
| Negative timer | 3 |
| `F[461] == 0` | 4 |
| `G = *B` has both `u32(G+E0) == 0` and `u32(*(G+84)+F1D4) == 0` | 1 |
| `F[4DC]` or `C[20A2D]` or source 2 or driver kind 1, 6, 8 | 0 |
| Otherwise | 2 |

The six sustained Free Run tests alternated modes 4 and 0 between
the two slots. Edited tests also cover 2 and 3. The mode 1 test
depends on the stage object and is separate from the slot settings.

## Steering, suspension and wheels

Online Beta already contains the motorcycle joint solver. TT changes the
inputs that reach it. A comparison limited to the final solver would miss
the front wheel's steering source and the suspension motion ratio.

| Operation | Online | TT | Effect |
|---|---|---|---|
| Wheel slots | `28B508`, `28B5D8` | `37B760`, `37B830` | Same mapping through the model's parameter provider. TT slots 0 and 2 correspond to physical wheels 0 and 1. |
| Steering | `2057F0` | `2E6418` | On a bike use the bars at `F+680` with history `F+8FC`. Online interpolates the individual wheel's steering. |
| Hub height and station | `205E08`, `205E80` | `2E6A90`, `2E6B38` | TT applies a motion ratio around the reference height and takes longitudinal distance from the bike's two axle positions. |
| Joint limits | `2F1AB0`, `2F1BD0` | `41B428`, `41B548` | Shared fork and swingarm solver. |
| Drawing | `2F3AC0` | `41D438` | The dispatch table moved. Callbacks 20, 21 and 22 attach the bars, slider and arm. Callbacks 48 and 49 spin the wheels. |
| Stand and showroom | `17D5C0`, `2FC598`, `2FCB50` | `179300`, `424A38`, `424FF0` | Both use stand contacts and the uncompressed model geometry. |

[The joint calculation](../../src/tt/bike_joints.cpp) samples body,
wheel rotation, steering and compression with the same fraction. The
previous state has weight `offset + F[470]`. For wheel `i` take
`A = P + 314 + 74*i`, with offsets in hex. The hub height is

```text
pivot = A[58]
height = ((A[0C] - shock - P[54]) - pivot) * A[54] + pivot
```

`41A808` derives the rake from both steering endpoints and the resting
angle from the rear axle. `41B548` transforms the front hub back into
the turned fork's frame. Limit the slide to `[-D[28], -D[24]]` and
the arm angle relative to rest to `[D[40], D[44]]`. The rear wheel
moves along the arm by its undeformed length. Both wheel turns subtract
the parent's resting angle. The [renderer](../../src/game/visual.cpp)
uses these frames for the body parts, wheels, lamps, gauges and shadows.

For a [parked bike](../../src/tt/motorcycle.cpp), two distinct stand
points form a triangle with the front contact. Coincident points select
the rear contact as the third vertex. Unless bit 0 of the rig flags
suppresses the turn, a side stand selects one steering stop. `4248E8`
uses the loaded radius and half the section. `424A38` recomputes the
normal three times as the two contacts move.

[`--boundary bike-joints`](../../tools/tt_joint_checks.cpp) runs the
original parameter providers, VU rotations and model callbacks for
132 stock bikes, seven steering and compression inputs and four sample
times. It also checks the stand and nested joints of every open and
menu model. All **469,656** compared words matched across **3,696**
moving poses and **264** parked poses. The reference uses a captured
race object with each stock setup and rig substituted. It stops before
graphics submission. The next comparison covers the mesh rewrite and
wheel scale independently.

### Tire and rim geometry

Online and TT share a two-stage loader. The bike rig has a triplet
for each axle starting at `48 + 0C*i`. Its floats are rim radius `r`,
outer radius `R` and half section `w` in metres. Both axles are centered.
TT uses callback indices **0 and 2** for the front and rear.

| Online → TT | Work |
|---|---|
| `2F5540 → 41E1E8` | Replace the incoming car dimensions with the rig values. Compute sidewall `h = R − r`. |
| `2F5B48 → 425588` | Iterate every position in every tire shape before selecting detail. Take min and max squared distance from the axle, then their square roots `lo` and `hi`. Also keep maximum absolute X, `half`. |
| `2F5CB8 → 4256F8` | Reshape tire positions in rim units. The rim geometry stays unchanged. |
| `2F6DA0 → 4204E0` | Update both model boxes and their enclosing spheres from the rewritten vertices. |
| `2F3AC0 → 41D438` | Cases 48 and 49 compose the hub and spin. At `41D728..41D794` use `r` for all three axes of **both** meshes. |

[The loader](../../src/tt/bike_wheel.cpp) uses the shared MDLS and
VIF readers. Each of the 4,865 position packets in the US tire sets
is V3-32 at address zero. For a vertex `(x,y,z)` use the following
operation order with EE rounding.

```text
inverse = 1 / (R - h)
base    = R * inverse - h * inverse
slope   = (h * inverse) / (hi - lo)
d       = sqrt(y*y + z*z)
k       = ((d - lo) * slope + base) / d
vertex  = (x * ((w * inverse) / half), y * k, z * k)
```

The [renderer](../../src/tt/motorcycle.cpp) bakes the common scale into
positions. It keeps the original normals. Fitting a whole wheel to the
selected tire mesh's width and radius also stretches the spokes and
brake hardware. On the GSX-R 400 RM the correct front scale is 0.2032
on each axis. The previous estimate gave 0.1301 across and 0.2248
radially. These are display values. Tire loads, forces and contact
radii in the simulation use their own data.

`--boundary bike-wheels` supplies both axles of every racing and menu
model to the original loader and its draw callback. The test restores
the pointer offsets after relocation. All 16,270,560 bytes of 528
sets agree, including 283,588 rewritten positions and the model
bounds. All 1,584 scale arguments agree.

### Wheels in motion

`2D39C8` (Online `1ED3B8`) selects the wheel effect per view at
`2D4670..2D4750`. The regular single picture enables it, the Battle
half at `2D2ECC` disables it. With the effect enabled the target gets
mode 16, other entrants get 1. A full-screen Battle replay uses the
single-picture path. Each wheel has its own angular rate.

- `37B930` (Online `28B6D8`) calls `2E6518` twice, with offsets 0 and
  1 and the same `F+470` clock. Subtract the second angle from the
  first. Multiply by `Env0+EA0`, then `42652EE0` for degrees.
- In mode 16, `41C1C8` (Online `2F2850`) measures the hub displacement
  `d` in projected coordinates since its previous draw. Multiply the
  rate by `exp(−20d)`. `4A5EE8` uses the later EE exponential with the
  folded constants.
- `41CFB0` (Online `2F3638`) chooses the second tread list when the
  absolute rate exceeds `409FFFFF`. `419E88` (Online `2F4DA8`) converts
  to radians and negates a negative result. Mode 1 chooses the next
  face set above `3DB2B8C1`. The TT version also reports a missing
  face set. In mode 0 the incoming rate is zero.
- `419BD0` (Online `2F4AF0`) produces a turning face from the ordinary
  picture. Each pass combines a base image with one turned by half,
  a quarter, an eighth or a sixteenth of the angle. GT3R already
  supports the resulting 16 samples and the 64-texel mip limit.
  [BikeVisual](../../src/game/visual.cpp) applies that shader just to
  the face draws that switch pictures in the wheel program. Six
  racing wheels have no separate face at the nearest level.

The [wheel tests](../../tools/tt_joint_checks.cpp) check the unchanged
primitive counts for both pictures at each detail level, spanning 692
tread and 349 face selections. `--boundary wheel-turn` matches 1,344
angular rates on 42 courses, 1,680 effect choices and 3,360 sample
angles. It supplies projected hub coordinates and stops before GS
drawing. It does not compare final pixel blending or the host projection.
Use `TTR_TRACE_WHEELS=1` to see rates in radians and texture choices
on the desktop every 30 pictures.

## Camera motion

Use `V = C+20900+30*slot`, with `slot=u8(F+460)`. `V[0,4,8]` are
heading, rate and acceleration, `V[C,10]` pitch and rate. Keep
`+14/18` for pitch sway, `+1C/20/24` for hit response and `+28/2C`
for roll rate and roll. The [Online view calculation](../../engine/gt4r/src/gt4r/sim/rules_feel.cpp)
is a direct control for heading and pitch. Set `online_test=true`
and supply the **second** pair of gains. `2FED98` selects by layout.
It does not take the slot index as the table row.

Use `h` with bits `3C888888`, approximately 1/60, for these followers.
`diff(a,b)` wraps `a−b` about ±π. Apply the same wrap when advancing
an angle. Each follower updates rate before position.

1. Read `584999`. Mode 2 sets `F+618` to zero and keeps `V[0,4,8]`.
   Otherwise target body yaw `F+590`. Only in mode 1 with horizontal
   speed at least 5 km/h substitute `atan2(−F[564],F[568])`.
2. Let `d=diff(target,V[0])` and `k=2+(d*V[4]<0)`. Set `V[8]` to
   `d*float(767188+4*k)−V[4]*float(767198+4*k)`. Integrate at `h`.
   Write `diff(F[590],V[0])` to `F+618` even when following velocity.
   Fuji used mode 0 with gains 120 and 15 in both directions.
3. Pitch runs in all three modes. Map absolute pitch to
   `p=min(1,abs(F[588])*floatBits(3FF47648))`. Above .8 use
   `.96−(1−p)²`. Restore the original sign and multiply by π/6.
   Acceleration is `20*diff(target,V[C])−10*V[10]`. Advance and
   write `diff(F[588],V[C])` to `F+61C`.
4. After spin and pose history, take `t=F[470]` and
   `roll=F[828]*t+F[58C]*(1−t)`. If `582E25` is zero, write zero
   rate and that roll. Otherwise multiply roll by `582E58` except
   during a fall (`F[69D]&4`), then compute
   `a=(roll−V[2C])*float(582E50)−V[28]*float(582E54)`. Advance
   `V[28]` by `a*h`, then `V[2C]` by `V[28]*h`. Fuji used .6, 140,
   12 respectively. The target is absolute body roll. Subtracting
   road bank here changes cornering on a cambered surface.

### From the simulation to the eye

[Camera placement](../../src/tt/bike_view.cpp) consumes the interpolated
bike, follower, camera filter record and 32-byte mounts from the bike's
CAR4 info. Keep matrix operations in game order. Negating a world-space
point after a rounded rotation can give a different translation.

| Mount | US routine | Distinguishing behavior |
|---|---|---|
| 1 | `324230` | Chase. Subtract the yaw and pitch lags, find the eye with the mount offset, then lift it clear of the road. |
| 0, 25 | `323C70` | Both use anchor 0, head motion, look angle and follower roll. Only 25 adds the `−15° * Q[194]` steering rotation at `324034`. |
| 6 | `3245B8` | Helmet. Use the angular attenuation curve, lateral shift and tuck response. |
| 2–5, 7 | `3245B8` | Fixed anchors with their own rotations and zoom. |
| 20 | `324B18` | Fixed pitch and offset in the bike's heading frame. |

TT `323068` and Online `23EAC8` advance the same filters before placement.
The constructor at `31AC18` starts with `12345678` hex. A race replaces it.
`33AF88` calls `339DB8`, which gets one draw from the same timed source
as [the menu](options.md#random-choices-and-playlist-order) at `4B2AC8`.
Use the sum of the stepped global state and the counter modulo 2³².
`31A940` writes the seed to manager `+4`. `31B360` draws once if the
course has REP4 markers. `31B858` consumes one draw
before updating the screens in order. Each screen keeps its own steering,
tuck, wobble, shake and impact history. Each uses the difference between
the subject's two positions (`F+7F0` and `F+80C`), multiplied by 60.
Velocity at the center of mass is a different input.

The road views use the slip samples from all four wheel records. An
impact latch at follower `+24` can consume draws even at zero magnitude.
`323980` clears the look angle when rear view changes. Right takes
priority over left. The helmet advances tuck at `32E780` once on its
update. [Live views](../../src/game/race.cpp) advance in simulation
time. Drawing the scene and mixing its sound can read a view twice.
[Playback](../../src/game/playback.cpp) saves the filters and the shared
seed in its seek cache. A Dive cut to a bike reuses the state at the
start of that tick to replace the provisional choice of bike and mount.

[Camera comparisons](../../tools/tt_camera_checks.cpp) with
`ttsession --boundary camera-motion` use active views from Tsukuba
(`ts1`) and two-player Laguna Seca (`split9`).

* The original manager `31B7F0` and the native update agreed on every
  draw state and 8,280 and 16,560 filter words over 180 updates each.
  This uses the captured bikes, cycles mounts and varies rider tuck.
* Each capture also runs 960 controlled updates through `323068` over
  16 mount intervals with side and rear looks, slip, movement and
  impacts. All 44,160 filter words and 11,520 matrix components agreed
  bit for bit per capture. An earlier placement-only check covered 100
  combinations of captured pose, mount and look direction.

The [desktop replay test](../../tests/test_game.py) rewinds a two-rider
Battle from tick 1,806 and compares the resumed single-view camera seed,
subject, mount, steering, wobble and tuck to the first pass. A separate
split test changes the first rider's mount while keeping the second in
chase. [Free look](input.md#r-spec-controls) overlays GT4R's host
stick response on the three original views with an idle stick by default.

The same 540 screen updates check mount selection, rear view, the lens,
zoom, near plane and the vertical scale from the projection matrix.
`322D80` applies the extra scale for a flagged lens. The near plane uses
the result of that scale. The disc-free test isolates the two front
anchors, look angle and the spring limits.

### Countdown and camera handoff

[Race initialization and the director](../../tools/tt_director_checks.cpp)
use the original race, followed bike, course and camera objects in a
private capture. The host supplies the hardware counter, pad and remaining
hold time. `33EEC0` calls the shared race initializer first. The second
view uses the same seed. The manager draws **once per tick during the
opening**. Advancing hidden mounts here changes later vibration and cuts.

* `33B0F0` updates before attaching the live pad. Even a rolling live
  start takes a course shot on tick zero. With a hold, the first update
  selects the replay introduction. Live switches to its own path on the
  following update. The host presents the live clip during the initial
  fade.
* `326690` starts with the hold length minus 60 for live, plus 60 for
  replay. `326978` decrements before choosing the clip and presents the
  sample at −1. With a 600-tick hold the first riding view is tick 541.
  Normal replay shows the first course shot at tick 661. The
  [opening](../../src/game/opening.cpp) keeps its original anchor through
  a rewind to the first second after release.
* `31DC88` updates zoom only on director ticks. `32E780` uses the helmet
  spring with a target of 20 while Triangle is held. Multiply its
  position by 3 after dividing by 20, add 1 and clamp to [1, 4].
  Zoom changes both the motorcycle framing and the target offset.

`ttsession --boundary camera-start` runs four single-screen cases at
Tsukuba (live and replay, each with zero or 600 opening camera ticks) and a
600-tick Battle at Laguna Seca. The seed, draw stream, dispatch and
clip numbers agree across 2,405 manager ticks, including 2,284 opening
samples across screens, 660 riding samples and 182 course shots.
The latter also check pitch, yaw, lens, focus, zoom position and rate.
This checks the choice and timing of the introduction. Interpolation of
its motion curves, exposure, dissolves and final pixels remain separate
questions.

### Course cameras and falls

| Operation | Online | TT | TT behavior |
|---|---|---|---|
| Live selection | `239378` | `31D918` | Read the subject through `3A8A98` and `2FE598`. Online `21CFA8` returns zero. TT follows a fallen bike from a course camera while signed `F+69E` is positive. |
| Aim at the subject | `2B9C90` | `3A79A8` | Raise the target 0.4 m and bias the pitch by 0.1 of the vertical half field, scaled by the cosine of pitch. Online uses 0.3 for the bias. |
| CameraDesigner | `240E08` | `3253B8` | The focus variation threshold drops from 16% to 7%. Keep the draw. The final focus at `325A78` uses nearest depth and a lens limit. |

[CourseCamera](../../src/tt/course_camera.cpp) uses the interpolated
station (`3A7168`), crossings and the REP4 records. Add the practice
crossing where `3A2240` does. `37C438` counts variants using the script
length. `34AFB0` offsets station using the runway length. At Laguna Seca
the two are 3,767.390869 and 3,767.390381 m. `3A8C68` wraps the station.
Keep the outgoing shot for its clamped last frame, then select a record
on the next update (`325B68`, `37C560` and `31F8B0`).

`32E388` advances pan and tilt. `479D60` uses the camera angle calculation
in VU0. For focus, `3A86D0` and `41A2B8` transform the model's contact
points through the interpolated bike and the final view. Use the greater
of nearest depth plus 0.7 m and `317710`'s lens-dependent minimum. The
extra focus draw still affects subsequent motion even when the final
depth comes from model geometry.

A fall suspends that screen's mount. A held look button or an attempted
view change during a fall cannot select a new mount. On the first
nonpositive tick the old mount returns with fresh filters, even if the
crash bit is still set. Negative time covers the grace period.

`ttsession --boundary fall-camera` stages movement, crossings, button
changes and deliberately independent crash flags for 1,024 updates each
on `ts1`, `split9` and `fall1`. The original `31B7F0` and native manager
agreed on 2,961 shots, 258 cuts, 24 remounts and the shared random state.
Both screens followed a fall together for 492 ticks. All 59,220 compared
eye, aim, lens, focus and view matrix words matched. The test also checks
the near plane, zoom, vertical projection, record choice and remounted
filters. The [desktop test](../../tests/test_game.py) reaches three
72-tick falls in play with the other rider still in chase. This leaves
other courses, automatic subject switches and pixel comparisons open.

### Listener and moving sources

TT `36AE20` and Online `27E420` place the listener at the camera.
`321B08` (Online `23D568`) copies the current eye at camera `+10` to
`+7C` before the next placement. Interpolating at 0 and 1 now gives
this step and the preceding one. Activation and a change in look
direction can invalidate that pair through `+16B`. At a cut, `36B000`
suppresses Doppler for **all** sources. Zeroing just the listener
velocity would still shift the pitch of a moving bike.

The [game](../../src/game/race.cpp) supplies the same view to drawing
and the [mixer](../../src/tt/race_audio.cpp). Each split view keeps its
own history. GT4R also rejects camera jumps over 10 m as a host guard.
For each bike, `2E5E40/EA0/ED0` interpolate the body anchor `F+7F0`
toward `F+80C` at `F+470` and again at `F+470 + 1`. Multiply the
difference by 60. The centre of mass and the speedometer cannot
substitute for those two samples. The engine rpm is unsigned `F+51A`.

`324C80` (Online `2406D0`) selects mode 2 for mounts 1 and 20, mode 0
for 0 and 25. For the others `324F10` copies bit 1 of the mount flags
to `+298`. Modes 0 and 1 share gain rows 0 and 1 for the target and
other bikes. Mode 2 uses rows 2 and 3. Other modes share row 4.
Replay AutoFix returns 2. Round, Heli and scripted points return 3.

### Dive replay

`31D228` case 8 starts a shot immediately. TT `31F150` and `31F610`
follow Online `23ABB0` and `23B070` for selection and advance.
[Playback](../../src/game/playback.cpp) reuses GT4R's DiveDirector,
with the [TT weights and 33 colour settings](../../src/tt/replay_camera.cpp).
A rejected automatic placement or missing point must allow a new
draw. `31ED20`, `3AAB10`, `3AB948` and `3ABC78` correspond to Online
`23A780`, `2BCDF8`, `2BDC30` and `2BDF60`. Use the actual subject's
bounds, mounts and race station. Read timing track 0 of the selected
song's `.adm`. Without markers the default cut interval is eight
seconds. Cross can request the next shot immediately.

For a roadside shot the original reads the driving line. TT `32B590`
and Online `247088` ask for the station at offsets zero and one. The
[body and station sampler](../../src/tt/bike_sample.h) includes the
fraction at `F+470`. Multiply the station difference by
`duration × (0.5 + 0.35 × draw)` and then by 60. Add that distance to
the current station. `2F0858` (Online `20EF50`) resolves line 6 and
samples the predicted station and one metre earlier. The tangent points
back toward the rider. If either lookup fails, discard this placement.
The line supplies height until the subsequent lateral and ground tests.

[The scene test](../../tools/standalone.cpp) runs the original code up
to `32B784` with controlled random input. In the Tsukuba, Battle and
FTR Challenge fixtures all 1,728 point pairs and 10,368 body samples
agreed, including fractional offsets and positions near the lap boundary.
These checks stop before the lateral shift, visibility and ground tests.

The host seeds a private random stream to keep camera draws from
altering the ride during resimulation. Shot selection, marker timing
and a theater visit are covered by [audio](../../tests/test_audio.cpp)
and [game](../../tests/test_game.py) tests. Exact original random
state, final camera clearance, colour and trail rendering remain
separate comparisons.

## Vibration

`2F8688` returns `C+208A0+10*slot`. Clear **both** bytes 0 and 1
for source 1 or 2, nonzero driver kind, or positive recovery timer.
Otherwise preserve byte 0 and calculate byte 1. Compared with GT4
Online `2311A8`, the bike path includes an unloaded front in the
force calculation, normalizes by bike parameters, and doubles the
gain on hit amplitude. Use `W` for the front here.

```text
cap = floatBits(3EAA7EF9)
drive = min(cap, abs(W[70]*(W[38]² + .1)) * floatBits(3A2A7EF9))
brake = min(cap, (W[74] / (P[1088]*5))²)
hit = F[62C]*16 + .25 if F[62C] > .01 else 0
damp = sum(min(1, Wi[A0] / (P[108C+4*i]*5))) for loaded wheels with positive damper
loose = min(.25, abs((W[48]/floatBits(4537BFFF)) * (F[55C]/64)))
        on surfaces 1, 10, 11 or 21, otherwise 0
if F[4DC]: damp = loose = 0
byte1 = min(127, trunc(256 * max(drive+brake, damp+loose, hit)))
```

## Engine and tire signals

### Startup

`30EEE0` starts with settings at `584CF0`. `3A5D78` normalizes curve
counts and threshold order. `2F3D30` writes **46** floats beginning
at `7672C8`. Retail GT4's builder writes 32. Use the TT
[converter](../../src/tt/bike_cues.cpp) and pass the resulting table
to the mixer. Keep the two 13-float rows at `+00` and `+34` distinct.
Their inputs start at source `+1F0` and `+200`. The four engine gains
are at `+9C..A8` from source `+210..213` divided by 100, 100, 100 and
10. Fuji gains were .1, .1, .2 and 2.5.

The three tire tables start at `7673F8`, `767608` and `767818`.
Each contains four `84`-byte sets of X/Y values and descriptors.
The slide builder is shared with [GT4 effects](../../engine/gt4r/src/gt4r/sim/rules_effects.cpp)
if the five loose-ground bytes are moved from TT `+214` to GT4
`+200`. They become scale, low speed, pitch there, high speed and
pitch there at `767A28`. Speeds use units of 10 km/h, other values
tenths. Reproducing a saved race requires its already converted
curves. Regenerating with the host EE model can introduce last-bit
differences relative to PCSX2.

### Live outputs

- `2F4808` follows the Online `212CD8` rules. Set
  `s=F[50C]/(F[50C]+F[508])`, `d=min(1,F[510])−s`. For `F+620` use
  `abs(d)+s`, halved unless the clutch is locked. For `F+621` use
  `.4+.6*(1−(1−max(0,d)/(1−s))^16)`, squaring four times. For
  each multiply by 127 and the corresponding gain, truncate, cap
  at 127 and average with the old level using the shared `mean_level`.
  Apply gain 3 to the spool byte `622`, gain 4 to `524`. This explains
  why a throttle transition changes timbre even at similar rpm.
- Online `27E420` / TT `36AE20` consumes the result. TT `36B4A8–36B4F8`
  scales the spool by 1/128 and the **unsigned halfword at `518`** by
  1/6144. `36B7C0` reads the valve level. The nonzero boost path
  `2F93B0–2F93CC` selects the pitch from the two lag values. Stock
  bikes take the zero-spool branch. The [mixer regression](../../tests/test_audio.cpp)
  supplies separate nonzero pitch, rpm, spool and valve values before
  running the real banks to keep a silent channel from masking a bad mapping.
- `30F2C0` refreshes `W+B3` to six while loaded, counts it down in
  air and resets `B4/B8/BC` to 0/1/0 on expiry. For a live contact,
  choose the source rows from surface `89`. Types 2–5, 13 and 14
  take row 1. Types 6 and 20–22 take row 2. Others use row 0,
  with 12 switching to row 1 for smoke. For each output combine the
  response to absolute slip angle or lateral hub speed with the
  response to signed ratio or longitudinal slide as `sqrt(b²+a²)`.
  Respect the row's speed ramp (`W+40`), base and gain.
- `B4` is sliding intensity and feeds tire life. `B8` is pitch,
  multiplied by .75 for the rear on a transition from its initial
  intensity base. On surfaces 1, 10, 11, 21 replace this pair by the
  load and absolute rim speed functions in `slide_effects`. `BC` is
  emission, cut on surface 8 and capped at one. Nonzero type emissions
  accumulate dirt (`F+600`), four times faster for course type 0
  or FF at `C+20A25`. Accumulate `.0005*sum*dt` only when `F+608`
  is clear and cap at .8.

### Reproduction

Use the [native phase tests](physics.md#native-phase-comparisons).
The sweep compares 543 initializations, one baseline and one edit
at each of the 542 source positions. This includes reserved bytes.
All 447 words per case (46 sound and 401 slide, including counts and
relocated pointers) matched the interpreted initializer. The 4,096
separate cue cases vary all 24 surface IDs, the three heading modes,
pause/slot gates, airborne counters and fall smoothing. The late-pass
checks also compare the entire state plus camera and pad. They do not
listen to an SPU mix, compare rendered pixels or exercise a real motor.

### The motorcycle mix

[The TT adapter](../../src/tt/race_audio.cpp) supplies GT4R's
[shared mixer](../../tools/audio.patch) with the following inputs.

- `3A0B48` converts integer hundredths with an EE multiply. The view
  rows still mean onboard target, onboard other, chase target, chase
  other and external. `3A0AE8` remaps columns 0, 1, 7, 8, 9 to 17,
  18, 19, 20, 21 for motorcycles. In surround, `36B3D4` raises the
  onboard other-bike level by 1.3 before the placement clamp.
- `347128` starts the fade at 0 and the gear at 1. `36B344` advances
  the fade to 20 in unit steps, resets to 7 on an upshift and treats
  zero as first gear. On `F+69E == 1` reset to −1 and first gear
  before incrementing. Both engine and exhaust get the fade times
  `3D4CCCCC`. Play `shift_change` only on a gear change in row 0, at
  .75 in surround and 1 otherwise.
- `2FED98` selects the second wind block. `2F4178` and `2F42F8` read
  `P+10B0`, speed `F+55C` and the filtered wake `F+5C0`. Convert
  the interpolated wind pitch to an unsigned halfword before playback.
  Bit 1 of `F+69D` quarters the helmet rush **before** the 2.8 cap.
- `2F4AB0` keeps the strongest hit at `F+624/628`. A wall hit uses
  impulse / 7,500, another bike uses twice the strength, and a counted
  pylon uses the absolute strength / 50 with a .2 minimum. Discard
  other levels below .2 and cap at 1. `2F4CC0` consumes the pylon on
  an active player's read. Other hits last until `2F4A90`. Pass this
  level directly to the mixer for its .6 clash multiplier. A second
  computation from the raw collision using the car scale lost hits.
- `306DB8..307128` read levels in wheel order. Only slots 0 and 1
  have tire data. `2E6690` calls `2E6568` with the position mapping
  0, 0, 1, 1. Consequently both audible signals use the front anchor.
  Squeal uses `on_skill_motorcycle`, effect 34. Road rumble follows
  the six-step contact countdown, wheel width and rim speed.
- `36B188..36B1A8` takes the length of the body displacement. For a
  live source moving at least 1 cm per step, `36B608` reads the previous
  model contacts in group order 2, 1, 3. Multiply each depth by 150
  and clamp to 1.5. The first two levels drive `clash11` and `clash10`
  with easing and a quarter of the Doppler pitch. If `F+69E` is
  nonzero, sum all three for `clash3`. Subtract `3727C5AC` (about
  0.00001) before the latch at `347EA0`. A negative value rearms it
  and a positive value consumes it even below the 0.001 playback
  threshold. This works for opponents, too. In the one-shot queue the
  collision precedes the shift.

[The isolated comparison](../../tools/tt_mix_checks.cpp) with
`--boundary race-sound` calls `36AE20` up to `3476D8`. It checks the
120 gain words and 384 single-player plus 192 split-screen packets.
It varies camera mode, output, surface, load, wheel location, tuck,
fall, shifts and impacts. The two fixtures include 165 active hits,
33 consumed pylons and 84 gear changes. Fields, positions and wind
pitch match exactly. The mixer matched 27,072 continuous sends and 189
one-shot requests. The largest level difference was 0.00000273 against
a tolerance of `1e−5 × max(1, |level|)`. The contact gate ran 576 times,
with 288 calls to read the model.
The [offline test](../../tests/test_audio.cpp) also plays both banks
for every bike, measures both channels and tests effect triggers.
These checks stop short of sample-for-sample output parity.

### Scrapes and sparks

The relevant code in Online already accepts tagged points on a car.
The principal TT changes are the model data and the initial values
for each particle. A comparison of only the emission function misses
the difference.

| Step | Online Beta | TT |
|---|---|---|
| Race display update, slot 75 | `1E8B80` | `2CF1D0` |
| Send this entry's sounds | `27E420` | `36AE20` |
| Read accumulated depth | `1BE898` | `345318` |
| Update model contacts, slot 42 | `1BE510` | `344F90` |
| Set particle parameters | `287878` → `663278` | `376FE8` → `5845D0` |
| Emit a burst | `1DEB78` | `393350` |

1. `2CF2BC` sends sound **before** `2CF2E8` measures new depths.
   The model at entry `+4840` holds three sums at `+3568..3570`.
   A hidden model, no points or a drawing mode below 2 leaves them
   alone. A failed ground query or excluded material clears them.
2. [The contact pass](../../src/tt/bike_sparks.cpp) reads a count and
   an absolute file offset at CAR4 info `+30/+34`. Each record has
   three local coordinates and a signed tag. Transform it by the
   sampled body pose. Cast from one metre above the body anchor.
   The jump table at `5F3E30` accepts raw materials 0, 1, 7 and 9–12.
   Against that triangle plane, add positive vertical penetration to
   the sum for tags 1–3, including at low speed.
3. A tag below 3 can also emit above 100 km/h. Use the bike support
   plane from `3446D8` for the outgoing particle, 5 cm above that
   plane. Using the mesh plane a second time changes the position
   and bounce on a slope. TT limits each burst to 2–10 particles
   (Online 5–20), halves the size range to roughly 5–10 mm and cuts
   the life range from about 0.6–2 s to 0.06–0.2 s. The kick timing,
   probability, strength and [color ramp](../../tools/sparks.patch)
   change too.
4. [The race and replay adapter](../../src/game/race_effects.cpp)
   uses one GT3R simulation per field. The single-view pass calls
   `3936E0` at `2D1E6C`. In two-player Battle, `33F5A8` calls slot
   113, `2D2AA0`. That pass omits the spark and leaf draw but runs
   the smoke pass in both views. A full-screen replay uses the
   single-view path. Keyframes save both pools, the random state
   and both generations of contacts. Camera history restarts after a
   seek or an empty frame. The running game uses its own random stream.

`ttsession --boundary sparks` compared 41 model points on six bikes
over 480 updates in the single and split fixtures. All 151 bursts
requesting 1,384 particles matched, including their positions and
velocities. There were 34 low-speed penetrations. The color check
matched 4,097 packed values. Starting the two pools with the same
random state and free list matched all 2,621 live updates and the
expiry of 380 particles. This checks the generator under controlled
inputs. It does not establish continuous alignment with the original
game's global random stream.

[The desktop test](../../tests/test_game.py) rides a TZR250SPR at
Laguna Seca in split screen, shows the recording in one view, then
rewinds through replay frame 1,200. That keyframe contains six live
sparks. The first 1,206 riding steps and 260 steps from the restored
keyframe had identical pool and contact fingerprints to the live
race. Both halves drew smoke. Only the full-screen replay drew sparks.
This checks rewind and rendering dispatch. Image parity is still to
measure.

### Wheel smoke, dust and leaves

The [wheel effects](../../src/tt/bike_particles.cpp) come from the same
late body pass that updates the motorcycle. Its two requests use the
new hub offsets, resolved surface index, shade, ground height, normal
and plane, yaw plus steering, `W+BC` smoke, `W+38` slip, `W+28` hub
speed and `W+20` rim speed. The plane is raised 5 cm. The velocity
passed separately for leaves is `F[564], F[56C], −F[568]`.

| Stage | Online Beta | TT |
|---|---|---|
| Iterate the configured wheels, form each request | `22ADB0 → 22AC68` | `30EBB8 → 30EA70` |
| Reset the smoke free list and seed | `1FB520` | `2E1428` |
| Allocate and fill a puff, find the weakest | `1FC6C0 → 1FB5A8` | `2E14B0 → 2E1948` |
| Choose whether and how to throw a leaf | `1DE830` | `393008` |
| Construct a leaf shape and advance a leaf | `2A2C58`, `2A3070` | `3CD5D8`, `3CD9F0` |
| Advance all puffs, then the shared spark and leaf list | `1FB608`, `1DEE50` | `2E19A8`, `393628` |
| Single picture and Battle half | `1EB0F8`, `1EC450` | `2D1748`, `2D2AA0` |

The surface selects one of six classes in Env0 `+4D0` by the table at
`5F2C48`. There are 256 linked slots. If all are live, overwrite the
first minimum of strength times weight in list order, keeping the link.
Each accepted request draws six random values. Start with `3DCCCCCC`.
Rounding the initial value to host `0.1f` changes which puff gets
replaced. The shape byte stores a variant, axle parity and two bits of
the pool index. The rotation uses the class spin and the table at
`5F2CC8` divided by **max(size, 1)**. Growth and decay multipliers
are already quantized to 1/128 and 1/256. Retire on nonpositive
strength or when the cloud goes below the recorded plane.

For two views, `2D3010` writes the reciprocal of Env0 `+38` to the
smoke manager's color multiplier. It affects the stored RGB. The
[adapter](../../tools/tyre_smoke.patch) supplies the calculated puffs
to GT3R's existing soft-edged renderer with the course textures,
blend mode and fog. The rewind check compares motion independently
of these view-dependent colors.

After the smoke request, `30EB84` tests road flag `20` even when a
cloud was not emitted. Of the 42 US course files, only Autumn Ring
Mini (`tt_mini`) has this flag. Use the difference between rim and
hub speeds, including its sign. A throw slower than 2 m/s after
random scaling consumes the first draw but allocates nothing.
[GT3R's leaf motion](../../engine/gt3r/src/sim/exact/leaves.cpp)
with its later-release constants matches the TT routines.

[Controlled comparisons](../../tools/tt_particle_checks.cpp) use the
session tests with a single-player and a split-screen fixture.

- `--boundary wheel-effects` matched 1,280 requests, 640 calls on the
  leaf branch and 105,556 live puff checks. Each fixture emitted 602
  puffs, overwrote 160 and retired 442. It checks both list heads,
  every link, all 16 words per active puff and the random register.
  The leaf allocator is isolated for this test.
- `--boundary leaves` uses the 373 flagged triangle centroids and
  staged wheel speeds. All eight shapes, 302 emissions, 6,482 states
  and 302 expirations matched. The comparison runs TT's original
  shape initializer in the same arithmetic as its step. Reusing the
  already initialized emulator table gave one-unit differences in
  some low bits of diagonal length and damping, which later changed
  the spin. The expiry counts still agreed in that run.

These are request, simulation and draw-dispatch checks. They do not
compare the framebuffer or assume that unrelated scene effects consume
the random stream identically throughout a race.

### Race effects volume

TT `33AC6C` starts a three-second fade for recorded modes 2 and 3.
The initial interval is 0.3 seconds for live events and mode 4 previews.
`2CE814` advances the timer once before the first update. `33C20C`
then checks camera zero's **style** every replay or preview update.
`31C798` (Online `2381F8`) tests for Dive, independently of the selected
camera or whether a trackside shot is available. `346D88` retargets the
fade from its current value over one second, toward 0.45 for Dive and
1 otherwise. Repeating that calculation each step gives a gradual
approach. The narration override never starts in TT. `42B9C8` always
returns false to both Free Run callers.

`346E68` (Online `272C10`) selects the race or replay effects switch
and volume, multiplies the raw volume by 1/128 and applies the fade.
`346C70` (Online `272A18`) applies that same fade **again** and then
the SDVL race level. The [mixer](../../tools/audio.patch) therefore
approaches 20.25% of ordinary effects gain during Dive, with the music
on its own controls. Changing to an onboard camera does not restore
full effects volume until the replay style changes.

`ttsession --boundary race-level` compares the actual mixer with both
routines using [two race snapshots](../../tests/test_session.py).
Each runs 18,060 bit-exact checks across five modes, three outputs,
the independent effects switches, pause, style changes and finish
fades. The test supplies the style at the camera manager. The
[controller comparison](recording.md#preview-controls) separately
checks how the pad selects that style.

### Course sound and tunnels

TT `34E970` (Online `277F50`) orders the field, including the active
ghost, then calls `41F768 → 41F598 → 41F0E0` for each listener.
`41F700 → 41EF60` resolves crowd and cheer gates by casting from
the marker's own height. Starting high above the road, as in the
bike placement query, gives different gates at old Fuji. Each
listener advances the gain. Split screen combines the louder
channel into both ears, fixes pitch at 1 and targets reverb 0.125.
`34EC14` casts from the eye. The point five metres higher is computed
and left unused in TT, Online (`2781F4`) and US retail (`398E14`).
The raised origin changed eight Seattle samples in the shared port.

| Road bits | Held sounds | Reverb target for one player |
| --- | --- | --- |
| `00` | Neither pair | 0.125 |
| `08` | Tunnel 1 | 0.5 |
| `10` | Tunnel 2 | 0.25 |
| `18` | Neither pair | 0.25 |

Tunnel 2 is silent even while active. `34F000` and `34F020` cross
the sends into two instruments hard-panned the opposite way.
Following `42DDB8` through note allocation to `4C8428` gives voice
levels `7617/0` and `0/7617` for the first pair, then `0/0` twice
for the second. Reverb still changes. The crossed routing and pan
are also present in Online and US retail. The [offline check](../../tests/test_audio.cpp)
plays each second-pair instrument directly to distinguish this
behavior from a missing sample.

[`--boundary ambience`](../../tools/tt_course_audio.cpp) loads all
36 nonempty course sound lists (181 emitters, 167 working gate pairs,
546 points). The original and native mixers agree on 2,844 updates,
756 with two listeners, including 2,652 ground queries and 948 supplied
road flags for transitions. The largest absolute send difference was
`5.37e-7` or less. This comparison supplies the cameras and sets the
master to one. It checks the reverb command, skips speaker output and
also compares 8,193 signed sustained-note inputs. The EE conversion
at full gain yields 16,382.

### Note allocation and mixed output

The wheel selector is shared with Online. TT `307150` (Online
`223B00`) reads the material set and flags at `RNW4+94/+98`. All
15 jump destinations at `5F3100` match Online's `6EF480` relative
to the start of each function. `33ACFC → 307260 → 347298` (Online
`223C10 → 273040`) expands the mask for use at `347D28`. The
[game](../../src/game/race.cpp) passes [this selection](../../src/tt/race_audio.cpp)
to the [shared mixer](../../tools/audio.patch). `--boundary ambience`
checks the 36 course headers and each of the 24 surface bits with
and without the wet flag, 84 selections in total.

For a Tsukuba field of four, `347128` sets up two turbine sends,
five body sends and four groups of wheel sends per entry. That
course enables four sounds per group. `3476D8` calls `42DDB8` for
all 23, including silent ones. `34E970` sends ten more for the
course. A loop that keeps its voice continues through zero gain.
Starting the tunnel loops only on entry changed the first sample
from −603 to 0 and the sound in all 180 remaining updates.

| Job | Online | TT | What it does |
| --- | --- | --- | --- |
| Send | `2E22F0` | `42DDB8` | Reuse the note only while its serial matches. Write both gains, priority, pitch, pan and dry flag. |
| Assign a note | `534448` | `4C4FE8` | First free record among 48, else the first lowest priority strictly below the request. |
| Advance notes | `5342F0 → 533C78` | `4C4E90 → 4C4818` | Visit records in order. Update an existing voice or try to acquire one. Return a one-shot's record after the attempt. A blank program can own a record and stay silent. |
| Assign a voice | `536FC0` | `4C7B10` | Take a free voice or the lowest priority at or below the request. Prefer the oldest on a tie, then the last in scan order. Two of 48 hardware channels are reserved for streams. |
| Issue hardware changes | `5378D8 → 537FC0` | `4C8428 → 4C8B10` | Apply volume, pitch, wet routing, start and release bits in two groups of 24. |

[Isolated comparisons](../../tools/tt_sound_output.cpp) in
[the session tests](../../tests/test_session.py) separate these steps.

- `sound-pool` uses 102 actual senders from four bikes and the course
  with deliberately competing levels. It matches 16,320 record checks
  and 3,789 voice assignments, including 2,105 without a voice. Both
  sides start with the fresh driver free list and hold the hardware
  busy to test priority and age independently of sample duration.
- `sound-output` exercises all 55 sustained programs in `se.inf` in
  mono and stereo. In each mode 33 sound and 22 have no tone. There
  were 726 register packets and 3,168,000 matching signed channel
  samples, including pitch, gain, pan and release changes.
- `sound-scene` uses Trial Mountain, both tunnel types, a second
  listener for 60 updates, nine sustained voices and 30 updates of
  decay. All 336,000 channel samples matched. Music and motorcycle
  sounds are isolated from this test.

For the PCM checks both paths use the disc ADPCM and the **same**
GT3R SPU2 model. The reference supplies the original driver's last
register writes. This tests the port's commands and timing under
those inputs. Console audio output and a whole race with streaming
music, engines, effects and input from the player remain separate
questions.

### Speaker routing

The output selector is shared with Online. The two consumers are easy
to miss when looking only at race attenuation. TT `42BD98` (Online
`2E02D0`) accepts 0, 1 and 2. TT `42DC98` (Online `2E21D0`) then
calls both of these paths.

- `4C72B8 / 536718` gives the driver the full mode. On change, occupied
  voice slots need a new volume packet. In Mono the driver uses the
  mean of the two absolute levels. Averaging signed surround gains
  directly would cancel some sounds.
- `4B5D28 / 511CE0` sends PBGM command 9 with a flag equal to
  `mode == 0`. Gain uses command 4 (`4B5D80 / 511D38`). On TT's IOP,
  `AA9A8` dispatches them. `AA634` sets the mono flag and `AA5AC`
  updates the gain. Both reach `A592C` via `A7278`. Each stereo voice
  normally writes its own speaker. With mono enabled each writes
  its own quantized 14-bit volume shifted right once to both speakers.
  A full-scale voice therefore writes 8,191 twice. Pro Logic II keeps
  the music voices separate. The disc's three SDVL rows are identical.

The [stream comparison](../../tools/tt_stream_checks.cpp) takes the
separate EE and IOP images of a playing US race with no fade. It runs
the original settings, RPC dispatch and volume callbacks, with locks,
work scheduling, transfer and hardware writes intercepted. It checks
invalid modes and all 32,769 nonnegative gain requests for each
supported mode. All 393,228 register values matched. The [effects
test](../../tools/tt_sound_output.cpp) enters the mode setter too.

The [combined mixer test](../../tests/test_audio.cpp) renders a bike
and a disc song separately and together. With the dry mixer at unity
it checks 1,075,200 channel samples over all three output modes,
opposite race and replay switches, live changes, pause and mute.
Mute advances through silence. Pause holds the position, including
when output changes while held. This tests the native paths together.
It does not compare the resulting waveform to an original console,
or cover the host's own song decoder or physical surround speakers.

### Music requests

TT `2CFEE0` and Online `1E9890` use group number plus 10 for a
stream request. The common [sound index](../../tools/sound_index.patch)
needs two additional names from `585DA0`, `challenge_win` (27) and
`license_quick` (28). Both programs have these groups. The TT change
restores them to the shared reader.

| Entry | Start | While riding | Finish |
|---|---|---|---|
| Single, Duel, Battle, individual event | `start` | Playlist | `goal` |
| Time Trial, Free Run | `timeattack_start` | Playlist | `timeattack_goal` |
| Practice, qualifying | `etc_start` | Playlist | `etc_goal` |
| Series | `champ_start` | Playlist | `champ_goal` |
| Final round | `last_start` | Playlist | `last_goal` |
| License | `license_start` | Stopped | Grade cue or `license_failed` |
| Challenge | `start` | Stopped live, playlist in replay | Verdict below |

`375CB8` plays a start cue for types 1 and 2. Rolling starts go
directly to the riding request. `349A70` compares round to count.
The port recovers the final event from the recorded series so a
replay does not depend on the current save. License `370EE0` and
Challenge `348B30` convert a live playlist request to a stop.
`380538` and `380780` select the live License award or failure,
whereas `3723E0` (Online `284AD8`) requests group 10 on a replay
finish. A misleading name matters here. In the US `ads.inf`, group
10 (`license_gold`) resolves to `tt_lose.ads`. Group 11 (`license_goal`)
plays `tt_gold.ads` when the rider earns gold live. A saved N-1 played
through Theater confirms the separate paths at the same finish tick.

`353B70 → 3555B0` (Online `1C4538 → 1C5F78`) delivers message 5 only
once for the display's selected rider. The [Challenge conductor](timing.md#license-and-challenge-results)
also sends 5 after a failed test. `38CA20` (Online `29FF20`) reads
`M+88` live. A win plays `challenge_win`, −1 plays `license_failed`
(`tt_retire.ads`), and 0 or −2 requests group 10. A Challenge replay
uses `goal`. License failures post 10 and the live board selects
the cue. In replay the school display receives no 5 on failure.

The US `init_raceplaylist` enables entries 6–12 and 14–20 of 21.
GT4R's host list, folder, song history, pause controls and next-race
preference now feed the TT ride. `3FE9C8` advances the game list
before `2CFE40` applies the live or replay switch. Muting sets volume
to zero while playback continues. Pausing holds the voices. `SDVL`
column 0 times the applicable raw option / 128 controls racing music.
Cues use column 4. The US disc supplies .38 and .52 respectively.

`--boundary race-music` compares a captured playlist to a fresh
script-created list resumed at the same index. It checks the stream
path and gain at the request and the next volume calculation across
three outputs, two playback modes, four switch combinations and six
Challenge outcomes. The two fixtures match on 600 requests including
72 playlist selections, 36 muted selections, 288 Challenge results
and 120 school grade and replay cues.
The stream device, audio poll and prize animation are outside this
comparison. [Desktop coverage](../../tests/test_game.py) separately
checks skipping, previous song, reopening and the saved mute setting.

## Visible menus and race display

### Reusing the GT4R interface

The [native project screen](../../src/game/project.cpp) supplies GT4R's
Adhoc runtime, page and glyph renderer, cursor, pointer, movie faces,
slides and history effects with the player's own TT volume. Boot sets
product `SCUS-97502`, region `us`, language `US`. Map `projects/` to
`projects-tt/`, use `config-tt`, `font/TTsystem.fnt` and
`font/TTmenu.fnt`. Movie faces use the `mpeg/tt` root. Keep the
logical page at 640 × 480 and centre it independently of the host's
aspect ratio. The common page offset is −2 at this scale. Text and
animation come from project data even when the native app owns the
3D view under the page.

- [Title](../../src/game/title.cpp) runs the disc's boot checks,
  rider creation and arcade project. The background loop is
  `start_game.pss` until the [ending](awards.md#the-world-championship-ending)
  unlocks `start_game2.pss`. Cross and Circle reach the current item, Triangle
  and Square are Cancel. Select at the top level returns to the launcher.
  The ending uses the same disc movie project as the opening.
- [Project transitions](../../src/game/route.cpp) keep the same game
  state and VM for a race request, the quick project's commands, the
  ride and its result. A course prepared for a scenic view is retained
  for Start. A return to the parent after `COMMAND_EXIT` may load a
  project. Resume and Retry keep the current course.
- The original title's idle and Cancel paths use `10A1B8`, `3FAB68`
  and `3FAC98`, analogous to `10BE20` in GT4. The TT US configuration
  initializes a list of 15 runs, duration 150 and three attempts.
  [GT4R's demonstration dispatcher](../../engine/gt4r/src/gt4r/menu/game_demo.cpp)
  runs `setNextDemo` and the movie interval. In the reference run the
  counter advanced through indices 0 and 1 to `demo_movie` with argument
  `opening`. `MovieRoot` picks the US or wide US movie and requests
  two fields per frame. `1E9008` dispatches Activate to a page without
  a focused child, which matters when skipping the movie. Start and
  Cross both return to the title. [Title selection and camera](recording.md#title-selection-and-camera)
  describe the 15 replay slots, native replacements, camera override and
  automatic rider changes. Each requested slot can play an
  [installed demonstration](recording.md#original-demonstrations).

### Page help

Each page has one help panel that follows focus. Loading or attaching a
ToolTip face writes it to the page at `+110`. Removing **any** such face
writes zero there, even when a second face owns the slot. The setter leaves
the displayed text alone. Focus changes update only the attached, unlocked
face. See TT `1FA210/1FA1A8/1FA1E0 → 1E9718` and `1E95D0`, and Online
`3C1560/3C1598 → 3AEF50` and `3AEE08`. TT's `resetToolTipAction`
(`1F9670 → 1FA340`) also restarts the scroll on a repeated string.
The menu overlays keep a weak link on the page and a reset counter on the
face so the drawer can distinguish a restart from an ordinary frame.

TT Mode enters the shared Common panel and attaches `Common::ToolTip::tip`.
Challenge then removes `ToolTip2::tip`. This disconnects Common from focus
while leaving `set_car_info` in charge of its contents. The menu test opens
Honda, checks that the FTR's 18 HP and 119 kg survive the move to paint,
backs out and selects the 164 kg bike. Rider form editing exercises the
separate scroll reset through `set_alternate_tooltip`.

TT `1FA340 / 1FA4A8 / 1FA510` and Online `3C16F8 / 3C1860 / 3C18C8`
choose the speed from the language and the scaled wide advance of the
active font (`45F008`). A line up to 95% of the face width centers. A
longer one starts 5% in and waits long enough to read 40% of the face.
Action 1 then scrolls the whole line out. Action 2 holds the last screen
before dropping it. Action 0 has a slower rise. At `1FAA78`, L3 pauses
a settled line, including both position filters. The desktop uses the
US rate at 60 Hz with the menu pad. The [scroll code](../../src/tt/page_help.h)
also handles the slower update branch and alternate language rates.

The first Arcade prompt is a useful boundary case. TT `461130 / 461440`
add one unit to a wide character followed by a nonzero code below
`0x300`. The square before the Latin text gets that space. The final
Latin glyph uses its ink width before scaling (`4619D0`). At 1.15 scale
this gives 608.348816 pixels on a 640-pixel face, just over 608. The
scroll advances 172.5 pixels per second. The shared GT4R implementation
had used 80 and omitted that space. These are differences in the port,
not evidence of a new TT menu design.

`ttsession … 0 --boundary page-help` on the Tsukuba start state binds
the resident font, page text, dimensions and virtual pads. It calls the
original renderer for the widths of seven Arcade prompts and eight
short examples. All 15 widths and 10,340 steps across 16 combinations
of action, language, timing, line length and L3 matched, including both
target and displayed positions. The desktop test follows the first
line through its blank interval and return before racing.

### Loading

`103E10 → 102588` selects one of the two logo regions in
`advertise/ttloading.img`. The two US regions have the same visible
art. A black page places the image at x=232..408 and y=160..248 in the
640 × 448 picture. The game draws the activity indicator at (320,341)
before converting vertical coordinates to the logical page. The
[host implementation](../../src/game/loading.h) draws two nine-dot
trails at radius 18.5 using the visible geometry. `1047A0` advances one
position every three ticks. The dot texture in the program is separate
from the volume's logo. Its shading and starting phase remain approximate.

A normal transition fades to black over a second, brings the picture up
over the next second, holds for at least half a second and fades out in
a quarter second. The native game uses [GT4R's timing](../../engine/gt4r/src/gt4r/app/loading_timing.h).
A script requesting `MSystem::SetLoadingMode("capture")` already made
a page, such as the event's course name, license class, test name or
helmet and suit. Keep its last drawn frame before unload. Add the
spinner after 0.2 seconds, hold until at least 1.2 seconds and fade
that picture over the quick project. The logo and captured heading
are different loading paths. In Settings, **Loading pages → Quick**
selects the short transitions.

### Split Battle

[The screen](../../src/game/race.cpp) uses the GT4R two-view geometry
and one shared 60 Hz [session](timing.md#two-player-options). Each half
has its own rider, machine, view, environment and camera history. The
countdown in `Race+B4/B8` is (2,10), giving 599 held steps, release on tick
600 and two opening camera tracks. `326690` and `326978` mirror selected clips
for the odd slot. On Laguna Seca a fade from black reached 33, 165
and 248 in the brightest eight-bit channel on steps 4, 12 and 21.
The native screen applies a single 15-step ramp after two dark steps.

Online's split draw `1B7508` maps to TT `33F5A8`. Stacked views are
640 × 224 each. The vertical lens factor is 1.2. The setup at
`41A170` uses the half-height coefficient 0.6 before any shot-specific
zoom. Side-by-side uses two 320 × 448 views. Do not scale a finished
single-player HUD into either rectangle. [The TT layout](../../src/game/tt_hud.inc)
places a simple meter relative to (600,480), anchor 13 for the lower
half with a 240-unit translation for the upper half. In the side layout
use (400,480) and anchor 6. `356EFC..35712C` supplies the placements
and `38F508` shifts anchored edges by 96 units on a wide screen.
The two players share one course and ranking, with independent inputs.

The [live result page](timing.md#battle-finishes-and-the-live-result)
overlays the two views. The US Battle pause object at scene `+3330C`
has flags 1, 0, 0 at `+28/+2C/+30`, consumed at `377B3C`, `377BEC`
and `377B94`. It offers Continue, Retry and Exit. Exiting a run with
recorded steps plays it back. `replay_2p_split` selects the two
views or a single director. [The application test](../../tests/test_game.py)
checks both settings, then returns from replay to a new live grid.

### Race display timing

The renderer uses [GT4R's HUD](../../engine/gt4r/src/gt4r/app/race_hud.cpp)
with TT's disc strings. [RacePanels](../../src/tt/race_timing.cpp)
keeps the countdown and opacity for each rider in the simulation so a
seek can resume a fade. Normal keeps the place and time panels on.
Simple (`160398`, bit `400h` in the display flags) uses these calls.

| TT / Online | Trigger | Hold before the final fade |
|---|---|---|
| `356608 / 1C7280` | START | 8 seconds for place and times |
| `355DC0 / 1C6788` | Lap | 8 seconds for times, 2.85 for place and the lap message |
| `355F78 / 1C6948` | Sector | 2.85 seconds for place and the sector message |
| `356368 / 1C6E88` and `356188 / 1C6B58` | [Race gap](timing.md#checkpoint-messages) | A second line, 25 units lower, with its own 2.85 second hold |

`3560C0` arms the timers at display `+1490` and `+1570` and `356058`
arms `+137C`. The message queue at `+177C` converts a three-second
request to the shorter hold in `35A188`. `35EAA0 / 1CF5F0` and
`35E938 / 1CF488` use a `3E199999` fade and a `3C888888` tick. A
hidden panel gains opacity on the first update. Crossing zero affects
the next update. A later call extends the hold from its current
opacity. GT4R's elapsed-step helper starts one tick later.

`354548` adds one to the section number. `355F78` uses the localized
`WordOfSectionTime` and the elapsed lap clock. `355DC0` shows just the
time in Normal. Simple and the two Battle layouts include
`WordOfLapTime` and the lap number, adding the denominator when known.
Ordinary License and Challenge lap callbacks return immediately.

`352C10 / 1C35D8` samples the steering angle (`F+47C`) and input
source (`F+485`) through `353980 → 2E5CA0`. A nonzero angle sets a
latch which survives recentering. `3573E0 / 1C8058` accepts sources
0 and 3, outside layouts 8 and 9. The [meter state](../../src/tt/bike_meter.h)
and [HUD adapter](../../src/game/race_ui.cpp) follow that path before
the meter gate. A saved option can enable the wheel even though the
US [Race page](options.md#race-display) skips the selector.

`ttsession --boundary race-panels` invokes 42 original callbacks
with Normal and Simple in three layouts. It checks 34 format requests
and 40,140 opacity samples, including a second call while fading.
Text rendering and glyph lookup are outside that test. The
`arcade-options` boundary checks 420 steering cases. The desktop duel
checks the actual messages and gaps under Simple. Physical steering
wheels and per-pixel parity are unverified.

### Handover and wrong-way warnings

The [lower line](../../src/tt/race_timing.cpp) at display `+224C`
is independent of the lap notice. Online `1C2FC8` and TT `3526A8`
prioritize a penalty. `3067F0` returns zero if the rider has finished,
otherwise `ceil(unsigned(F+62A) / 60)`. The alternative is a message
from `F+616`. Online's dispatch (`1C3108`) has 20 entries. TT
(`3527E8`) has 18. For a motorcycle, code 5 asks for throttle and
6 asks the player to get ready to ride. [The conductor](timing.md)
writes the code even when an existing penalty wins the display.
Code 2 selects `GT4_meter_texture_wrongway`. The same sign is used for
3, 4, 14 and 15. In a cone test `3727F0` suppresses 2 and 3. The port
does not generate the retained pit messages. `300798` returns at
`2F0A90` if `C+20A28` is clear, as in all 155 sampled race states.

`3530A8` suppresses new requests during the last 60 ticks of the
Arcade clock (strictly below 60). `359DE0 / 1CA6B8` still advances the
line. A driver cue holds for 0.04 s, a penalty or sign for 0.2 s.
The tick that takes the hold below zero still draws the message.
`35E7B0 / 1CF300` advances a separate oscillator. The sign repeats
five cycles of 0.2 s at a duty of 0.3, rising in 0.05 s and falling
in 0.1 s. A new request preserves phase. A text message after the sign
retains those rates. `359E20` draws at `1 − (1 − display × hold × blink)²`.
The [entry](../../src/tt/race_session.h) owns this state so pause,
replay seeks and changes in the rendering rate preserve its timing.

`ttsession --boundary race-status` compares 10,440 steps through the
original status and timer calls. The texture lookup uses a stand-in
handle. The localized strings, counter, color, oscillator and hold
are checked. The Laguna Seca Arcade checks also compare the lower line
for 2,267 steps to clock exit and 902 steps through a penalty. That
penalty limits the bike for 600 ticks and displays for 611. A desktop
test changes throttle during the rolling start, and another checks the
Time Trial prompt while it lingers after the driver warning clears.

### Challenge board

The pursuit display has two writers. They share a single board on the
right and run in a fixed order. Addresses below give TT first and
GT4 Online second.

* `38C840 / 29FD40` initializes the seconds latch to −1. The rider
  line shows up to seven bytes of the profile name or `Guest`.
  `38CFB8 / 2A04B8` writes the lap and position. Online inserts two
  localized labels. US TT uses `L%cP%d` or just `  L%c`. The lap digit
  is `laps − max(1, crossings) + 1`. Position comes from the new sort.
* A player split calls `38CEE0 / 2A03E0` and `38D040 / 2A0558`.
  Round the absolute gap **up** to whole seconds. A positive time
  difference prints a minus sign, a negative one prints a plus.
  At 100 seconds show `--`. A gap holds for five seconds and can
  replace a card only at zero opacity. A later split can still sound.
* `3A5A78 / 2B7C80` returns −1 if the rider has no lead time.
  Otherwise it subtracts `floor(lead_ticks / 60)` from the limit.
  `38CD20 / 2A0220` compares this with the seconds latch each step.
  On change, `38D1F8 / 2A0710` replaces the card for three seconds.
  The digits turn green for 03 through 00. Losing the lead starts
  fading immediately. `365DE0 / 1D6B18` uses `35E938` with a quarter
  second fade. A new hold preserves the existing opacity.

`348510 → 42E888` selects bank effects through the table at `585F68`.
Only the split (`3D`, `chime2`) requires the time bit `0x10` in the
display mask selected by `351BF8`. Gaining the lead plays `reach`
(`3F`), then `count2_d` (`3E`), `count2_s1` (`28`) at 3 through 1,
and `count2_s2` (`29`) at 0. Dropping the lead plays `chime3` (`2A`).
[Timing](../../src/tt/race_timing.cpp) keeps the two events separate.
[Playback](../../src/game/race.cpp) applies the current display choice
and suppresses sound during seeks.

`38DC30 / 1D6B38` uses `signboard_base` at (600,44), anchor 13,
120 × 139 scaled to 120 × 133. The [HUD](../../src/game/tt_hud.inc)
stretches `signboard_card` under the name and each nonblank character.
The fonts are `hn_20R` face 1 at 120% and `FC_48` face 1 at 54% and
72%. [Paired checks](standalone.md#pursuit-display-checks) cover the
state, timing and sound requests. Exact rasterization remains unverified.

### Visible instruments and racing numbers

The [race HUD](../../src/game/race_ui.cpp) uses the display's damped
speed and tachometer samples at `F+5E0` and `F+650`. `3154F0` uses
`P+10C0` in hundreds of RPM for the red line and `P+10C1` in thousands
for the dial. The GT4R movie player runs TT's `menu/common/pause.strb`
with TT's Retry, confirmation and screen controls. Display layout,
stepless transmission, air resistance, posture and tire states are
separate from the needles actually attached to a motorcycle.

The [GT4R picture cache](../../tools/app.patch) keys on name and
texture index. Of the US HUD images only `tt_meter_mask` has two
layers. TT `3647FC` and `364844` pass indices zero and one to `364918`,
matching Online `1D5534`, `1D557C` and `1D5650`. Layer zero contains
the lit marks. Layer one contains the red strip, down to the soft edges
and the gap to the tick marks. The [renderer](../../src/game/tt_hud.inc)
uses both from the disc. Looking up only the name lost the second
layer, which a solid arc at radii 43–48 reproduced incorrectly.

Both round faces use ceilings of 12,000, 16,000 and 20,000 RPM
(`5F5B08` and `5F7FE0`). `364570` adds 180 degrees before quantizing
the moving edge in 4.5 degree steps and adds half a step. The red strip
uses the unquantized fraction of the dial. `364E68` instead uses
240 degrees times that fraction minus 60. The two-player and cockpit
bar computes its scale by multiplying the redline by `3FAAAAAA`.
Use the [two separate divisions](../../src/tt/bike_meter.h) at
`36558C` and `3655A0`, then interpolate between 25 and 169 on
the 176-pixel bar. The last bright strip starts only above redline.

`ttsession DISC ts1.bin 0 --boundary instruments` runs the
[three original controllers](../../tools/tt_meter_checks.cpp) on
132 stock bikes, with the GS clamp words from the US image pack.
The two scales used by those bikes yield 16,474 samples, 49,422
rotations and 36,507 spans, including both sides of each tick.
All agree with the port. This isolates the drawing calls with the
incoming `f26` at `3647A4` set to zero. Other caller values, the
final rasterizer and the instrument faces on the model are separate
checks.

For the front and rear masks, `3534EC → 2E68A8` first requires zero at
`F+461` and a control mode of 0 or 1 at `F+486`. Online `205C20` also
accepts 4. Only then does `35351C` ask `30FEB8` whether either wear
curve is enabled. The disabled color is `40000000`. On a bike,
`3536F0` passes indices 0, 0, 1, 1 to `2E5D80`. The signed bytes at
`F+111` and `F+205` select [GT4R's tire colors](../../engine/gt4r/src/gt4r/race/race_display.cpp).
TT `30F970` and Online `22BB68` have the same branches for cold,
normal and worn tires. `3642C0` packs each result with alpha 128.
The Arcade [comparison](../../tools/standalone.cpp) checks both
wheels at every signed byte and all nine option pairs. The
[Battle check](timing.md#tread-consumption-and-display) also covers the
entry and control flags. In a recorded Laguna Seca duel, selecting the
CPU bike disables both masks and returning to the rider restores them.
The two brake bars and air symbol remain visible when wear is off. The
G-meter switch reaches slot 26 in `355370`, but all three TT
motorcycle panels bind it to `35C638`, which returns immediately.

[Meter inputs](../../src/tt/bike_meter.h) are sampled before rendering.
`35334C` and `2FE3F8` put the throttle and two brake commands at
meter +`24/28/2C`. Read `F+4A8` only in gear, `F+4AC` for front,
and `2E9F78` for rear. In linked mode a positive `F+6AC` overrides the
main command. In independent mode zero at `F+6AC` releases the rear.
`F+C4` and `F+1B8` are the downstream pressures. In a Route 5 stop
the original displayed two full bars while the pressures were only
0.1804 and 0.2266. The air symbol takes `−F[5C4]/(P[10B4]*1111.1107)`.

`439488` converts m/s to km/h, then optionally multiplies by the game's
miles factor (binary32 `3F1F136A`). `363BA8` truncates after conversion.
Use the integer metre accumulator at `F+5F4` for the odometer. `2E4630`
divides by 100 or 160 and `3533E8` divides by ten and caps the display
at 999999. GT4R's `odometer_figure` does both operations.

`352360` schedules countdown numerals when the ticks remaining equal
`60*n+1`. `35A188` deducts the 0.15 s fade from the lifetime **before**
starting `35E938`. Show the first 39 ticks fully and fade for nine.
For START use 51 + 9. Count from the rolling handover or the first
standing step. With 138 ticks to go both split panels showed 5/9 for
the 3. The twin START panels showed 2/3 on standing step 55. In Route 5
Free Run, START reached 2/3 on step 234, 54 ticks after handover.

[Motorcycle::instruments](../../src/tt/motorcycle.cpp) runs the body
model's MDLS setup, tick and draw scripts. Host table `600188`
exposes the integer RPM and metres per second via `41D258` and
`41D268`. The current script reads the previous sample. Latch after
drawing and prime it on spawn, seek or reset. Apply the register's
turn about its own pivot in the proper parent frame. The US checks
found 197 moving gauges on 127 bikes, including 61 on the steering
assembly. The Forza test checks the two needle angles numerically.

`41E698` and `41DC30` select a `decken/` texture by the three-byte
tag at CAR4 info + `64`. Negative means factory, zero blank, 1–99
replace the digits within the family, and 101–104 select award
textures `w01` through `w04`. Bind the external texture at MDLS
slot 1. `41AA38 → 466CA0` uses the signed palette selector at +`67`
after paint selection. Keep the replacement local to that set.
The garage value comes from `12FAE0 → 132230 → 406900`. Store it by
entry in the replay, independently of the starting order. Split seats
receive 1 and 2 (`10A668` and `10A67C`). `3704E8 → 3CB420` draws
unused numbers from 5 through 99 for the randomized opponent grid.

### Scenery and lamps

[TrackView](../../src/game/track_view.cpp) uses GT4R course lists,
GT3R's scenery crossfade, billboard palettes, sky disc, sun glare,
lamp records and visibility tests. Split views have independent histories.
The two Route 5 layouts use `BLBd` roadside sprites. GT4 US `397CE0`
and TT `34DB48` pass the same reflection coefficients, `Env0[34]` and
`Env0[34]*Env0[30]`, to the material passes. Retain the constant rows.

The lamp list builder changes from GT4 US `3911D0` to TT `345FC8`.
The subsequent setup `390588` and drawing `390920` match GT4's `3B8530`
and `3B88C8` with call and address relocation. TT passes course-specific
gain fields `Env0+1794/1798/179C` for head, brake and tail lists. On
Route 5 they are 1, 0.6 and 0.6 to five decimal places. Scale only the
directional glow. The tail list asks for the halo alone. The renderer
continues to gate night glows by the course flag. The brake switch at
`2E5D50` tests whether either requested command is positive.

The lens on the bike also changes in daylight. Body callback 0 selects
the normal lens or the brake lens. Draw one branch at a time, with the
chassis detail level. Some bikes have only a brake branch. GT4R's
`DrawItem::lamp` carries the brake ramp for materials with a lamp
emission flag. Other models supply the brightness in the texture itself.

The 132 open bikes have 114 head, 92 tail and 85 brake lamp records
on 81 bikes. [Lamp mounts](../../src/tt/bike_lamps.h) read `+6C` in
each 112-byte record. 23 headlights on 22 bikes use the first joint
at CarModel +`1A0` through `41B7D8`. Apply the fork's rake as well as
its steering rotation. All tail and brake records use the body frame.
Visibility is approximated with GT3R's ray tests against the course
and bike chassis. The original uses screen occlusion tests.

### Bike detail

[The model reader](../../src/tt/bike_detail.cpp) follows each MDLS
`07` switch inside the chassis, fork, shock and wheel lists. Keep the
tire separate from its rim. Different branches of the same spinning
wheel can choose different levels on a single tick.

| Operation | TT | Online Beta |
|---|---|---|
| Entrant limit and forced level | `2D39C8` at `2D4220..2D42AC` | `1ED3B8` |
| Model setters | `344598`, `344560` | `1BDB18`, `1BDAE0` |
| Set forced level and limit | `41A170`, `41A100` | `2F9210`, `2F91A0` |
| Project the branch size | `420B38` at `4211B8..421244` | `2F73F8` |
| Select a branch | `41D898` | `2F3F20` |

The normal limit is `Env0+54`. Halve it for the followed machine.
The original projection uses the vertical scale for 448 lines even if
the host renders a larger picture. The split lens scales that by 0.6.
At the sampled angle the two factors were 721.2088 and 432.7253.
The selector compares `scale × size / max(depth, 0.0001)` with the
limit. Greater takes branch zero. Greater than 0.33 times the limit
takes one. Otherwise take two. A nonnegative override replaces the
comparison. Clamp the result to the last available branch.

[The original-code check](../../tools/tt_joint_checks.cpp) covers 336
requests on 42 courses and 13,104 branch decisions. Loading the 132
bikes found 1,058 switches and built 373 model levels. The host groups
rigid switches on the same part. On six bikes with two such switches
it draws the nearer choice if the two thresholds straddle the camera.
Rider detail remains at its nearest level. The launcher can also apply
GT4R's triangle budget in live single-screen races. Full detail and
stills take level zero. An ordinary mirror requests level two.

### Replay optics

| Operation | TT | Online Beta |
|---|---|---|
| Allocate and initialize | `2CE608 → 464008` | `1E7FB8 → 591EA0` |
| Defaults, then course override | `464488`, `34E208 → 464548` | `592320`, `29E6F8 → 5923E0` |
| Fill a field | `4640E0` | `591F78` |
| Advance at 60 Hz | `2CEE58 → 4645D8` | `1E8808 → 592470` |
| Apply view gates | `2D2000` | `1EB9B0` |

`2CE738..2CE770` seeds the lens field with `7F7F7F7F`. The course
override uses `Env0+B0..C8`. Each particle uses five draws, for position
and two horizontal velocities. The vertical velocity is constant.
`2D22A0` requires environment flag `20` and camera flag `2000` for haze.
`2D24A4` requires a nonzero play mode at scene `+D8C`, environment
flag `40` and a false result from slot 24 for the vignette. Its colors
and radii come from `Env0+950..974`. `2D0A64` clamps focus to
`Env0+938`. The split drawing path bypasses these full-frame passes.

[RaceEffects](../../src/game/race_effects.cpp) advances GT4R's shared
field once per simulation tick, including ticks with an ineligible
camera. A replay checkpoint keeps the field and its memory cost.
Projection uses a temporary copy so that seeking does not retain the
previous camera's screen coordinates. The [boundary check](../../tools/tt_camera_checks.cpp)
fills each of 42 course fields even where the effect is disabled. It
matches 806,400 position and velocity words across eight samples and
1,344 combinations of camera, mode, split and option flags. Of the
42 courses, 32 enable haze and all enable the vignette. This checks
inputs and switches. Pixel blending is a separate renderer check.

The [launcher effects](options.md#display-and-replay-effects) are host
extensions. [TrackView](../../src/game/track_view.cpp) attaches optional
lights to the chassis and steering joints. It omits GT4's fallback
pair of headlamps on a bike with zero or one. On Route 5 a four-bike
run with Full lighting and Standard ray tracing submitted 12 to 14
lights as the camera moved. Original lighting stays in place while
optional GPU pipelines compile.

For volumetric spray each axle contributes one centered emitter.
`W+20` and `W+28` give slip speed by subtraction, `W+34` the slip angle
and `P[324+74×i] − W[94]` the compression. Each wheel uses its own
contact, direction, surface and light. The native smoke pool advances
even when a spray jet replaces a puff. A Laguna Seca comparison in
[the desktop tests](../../tests/test_game.py) matched all 957 ticks of
the particle and contact trace with either selection. The additional
GPU wake starts afresh on seek. The TT smoke, leaves and sparks are
restored from the checkpoint.

### Checking rendered output

[The native game tests](../../tests/test_game.py) drive the ordinary
pad and renderer on a temporary profile. They check movie selection
and skip, loading mode, detail in the logo and spinner regions, both
halves of both split layouts, and the resulting record and files.
These checks catch empty views and broken navigation. They are not
pixel comparisons. For visual comparison, use the same disc revision,
aspect, course, bike, rider, paint and elapsed tick, normalize the
448-line picture to a 480-line page and compare the image layers
separately. A moving video, animated cursor or rotating model requires
matching the frame as well as the selected item.

In the US title capture the background matched start_game.pss frame
538. On that frame the rendered lettering uses the TT assets. Resampling
the desktop picture to 640 × 480 gave a mean absolute channel error of
3.77/255 in the selection region (201,313)–(435,406), and 6.68/255 on the
small logo (226,95)–(411,181). The closest vertical offset for the labels
was a quarter pixel. Before the first Arcade prompt moved, the difference
in (5,437)–(634,472) was 1.76/255, down from 15.58 with the centered
prompt. These are comparisons of individual rendered regions. Video
decoding, filtering, interlacing and page timing still affect the result.
