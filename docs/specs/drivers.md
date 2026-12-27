# Computer riders and driving lines

**A motorcycle steers by asking for a bank.** TT takes the yaw rate
needed to reach a point on the line, compares it with the bike's actual
yaw rate, asks the handlebar controller for steering and adjusts corner
speed using the same ratio. A player has a planning record too. Running
its planning phase supplies the target and suggested gear without
overwriting the player's throttle and brake.

The [native implementation](../../src/tt/bike_driver.cpp) uses
[the GT4 engine's course queries](../../engine/gt4r/src/gt4r/sim/ai/course_lines.cpp)
in Online mode. The [car driver](../../engine/gt4r/src/gt4r/sim/ai/drivers.cpp)
and [car specification](../../engine/gt4r/docs/specs/ai.md) supply
the baseline. Use [TT's pair pass](opponents.md#traffic-and-draft) at
the end of the preceding step. [Race timing](timing.md) supplies each
time scale and the end-of-run driver. Use the [control dispatch](controls.md)
and [schedule](physics.md#2-race-step) around this calculation.

## Which code to share

| Function | GT4 US | Online US | TT US | Porting rule |
|---|---|---|---|---|
| Prepare lines | `46A510` | `2DD460` | `436EB0` | Use the Online 2 m lift. Drop unordered passing and variant lines. See the byte at +13 below. |
| Find a place | `46B480` | `2DE718` | `438148` | Include the Online road-distance correction. |
| Advance on the line | No paired routine | `2DE920` | `438350` | Actual stretch lengths, with the same correction first. |
| Driver tuning | `468EE8` | `2DBE38` | `435728` | Additional motorcycle gains at +164 through +178. |
| Per-bike setup | `466C20` | `2D9A90` | `4332C0` | Additional corner scale. Read the set by class. |
| Race percentages | `467148` | `2DA020` | `433898` | Skip the car's per-grid adjustments on layout 1. |
| Arc speed | `4674F0` | `2DA3D0` | `433C70` | Use the larger axle factor twice. Cap the corner multiplier. |
| Braking | `463EA8` | `2D6BA0` | `430080` | No additional axle grip multiplication after camber. |
| Aim | `464868` | `2D7560` | `430A60` | Even a zero look can retry. |
| Decision | `465078` | `2D7E78` | `4313B8` | See the bank loop and corner speed correction below. |
| Late traffic | `469AE8` | `2DCA38` | `436470` | Early return for layout 1. |
| Start throttle | `463CD8` | `2D69D0` | `42FEB0` | Same 436 bytes as Online. |
| Apply outputs | `464F38` | `2D7D38` | `4311F8` | Tuck bit and rear brake clear. |
| Suggested gear | `469E58` | `2DCDA8` | `4367F8` | Same logic as Online, check the actual gearbox in `3146C8`. |
| Stop | `464C80` | `2D79D0` | `430EB8` | Called **before** the normal throttle choice for kind 6. |
| Hold speed | `3F76E8` | `20D888` | `2EEFB8` | Mass-based reverse term on a bike. |

## Data contract

All numbers in addresses and offsets are hexadecimal. Use [US
records](physics.md#3-live-records), `H=B+14` for the driver, `F=B+104`
for the state and `P=ptr(B+10)`. `H+E4/E8/EC` point to `C/B/K`.
`K=C+218AC` refers to the line manager. `D=ptr(C+240FC+4i)` points
at `C+23BBC+E0h·i`, where `i=F+460`. `T=5863A8` is shared initialized
tuning. Use the [setup](setup.md) first. Distances are metres, speeds
m/s, angle radians and dt is `F[468]`. Decimal constants below are
readable approximations. Use the raw fields and [EE constants](../../src/tt/bike_driver.cpp)
for exact repeats.

| H offset | Type | Role |
|---|---|---|
| `14` | float | Optional throttle filter rate |
| `18` | s16 | Cooldown for following |
| `1A…1F` | bytes | Start flag, recovery state, line, next cursor, current mode, next kind |
| `20/21/22` | byte, byte, u16 | In pit portion, previous line, arc ticks |
| `24/28/2C` | floats | Current and next speeds, previous line's weight |
| `30/34/38` | floats | Steering, throttle and brake decisions |
| `3C/3E/3F` | u16, bytes | Shift lock, reverse request, start throttle rising |
| `40/41/42/43` | bytes | Gear cue (FF none), brake cue, positive straight adjustment, approach status |
| `44/48/51/52/53` | float, bytes | Contact, eight zone cells, rider followed (FF none), runout count, threat |
| `54/58/5C/60/64` | floats | Side offset, gaps left/right/front, closing speed |
| `68/6A/6B` | u16, bytes | Spread draw state, chain count, recovery inhibit |
| `6F/70/74` | byte, floats | Source 1 shift factor and brake/corner factors |
| `B8/BC/C0` | floats | Corner, braking and alongside multipliers |

## Course preparation

Read `crs/<course>.ad` with [AiData](../../engine/gt4r/src/gt4r/formats/course/ai_line.cpp).
The table has 32 relative offsets. Slot 1 contains ADLN. Slots 2…5
supply four sets. The 42 TT files all use floating 40h-byte points
and contain all 168 sets. The display best-line meshes are unrelated.

1. `436EB0(K,ADLN)` calls `437BF8` once, relocates the directory at
   ADLN+18, removes zero-count entries, negates x and y and adds π
   to heading. The race's course object `ptr(K)` must also point at
   ADLN at +A4. `4368C0` checks the magic there to choose point size.
   `ptr(ptr(K)+4)+DC` holds the relocated RNW4 pointer.
2. `K+4/+8` are count and table address. Each nonzero address holds a
   word count followed at +40 by the points. Prepare in order
   `6,0,1,2,5,3,4,7` (table `586588`). The simulation's position
   `x,y,h` corresponds to `x,h,−y` in course coordinates.
3. Start each line at height 1,000. At later points cast from the last
   query height plus 1 plus 0.1 times the horizontal step, with a second
   try 100 m higher. `34B3E0` adds another 2 m for the road query.
   Use the truncated result plus two, or the previous height plus
   three on failure. For stop-line interior points snap to the closest
   pit stop within 5 m and use its heading. Map the point to a station
   through the RNW4 gates. For line 4 add a lap from the first station
   below half a lap onward.
4. Except on line 5, cast at the point, ±0.5 m along its heading and
   ±0.5 m across. Form pitch along and bank across from height
   differences with `atan2`. One missing hit in a pair halves the base
   and uses the centre. Missing both in either pair leaves the default
   fields. `2E90E0` converts wet surfaces. `34B378` writes zero at
   +32, material at +31 and flags at +33 on a hit. `436AE0` returns
   the zero byte and pit flag separately. `43728C` copies the **zero**
   to point +13. The GT4 engine's `LinePoint::pit` can be true in 354
   places. Keep it separate when serializing TT points.
5. A straight uses chord length. An arc uses absolute signed radius
   times the absolute unwrapped heading change in its turn direction.
   Store rise and `atan2(rise,length)`. A drop over one degree since
   the previous pitch marks a crest. Wrap the last stretch. Drop lines
   1, 2 and 7 if any station does not increase, starting from zero.
   Four whole lines, 122 points, are dropped across this disc.
6. `4389E0` resolves the first available line in the following rows
   (six signed bytes per row at `5865A0`, −1 terminates). Requests
   outside 0…7 try row 6. Rows 0 and 5 fail, rows 1 and 2 try the
   requested side, then 6, then the other side. Rows 3 and 4 only try
   themselves. Row 6 tries 6,1,2. Row 7 tries 7,6. Handle failure
   before starting a decision.

| Point offset | Field |
|---|---|
| `00/01/02` | Kind (0 straight, 1 positive radius, 2 negative), signed brake percent, signed speed adjustment in km/h |
| `04/08/0C` | x, y, road height |
| `10/12/13` | Segment halfword, surface, reserved zero |
| `14/18/1C/20/24` | Station, signed radius, slope, bank, heading |
| `28/2C/30/34` | Crest byte, length, rise, pitch |

For a station, wrap once then search outward from the cursor. Across
the finish join the last point to the first with lap length added.
Interpolate a straight linearly. On an arc form its centre at
`(x−cos(heading)·r,y−sin(heading)·r)` and turn between endpoint angles.
`438020` maps that result back to course distance. Wrap the station
error within half a lap and add it divided by the station interval to
the fraction, clamped to [0,1]. Do this **once**. For distance along
the line, spend that distance on the remaining fraction and successive
stretch lengths before the final interpolation. Line 4 uses `438650`,
straight interpolation within an open station range and no correction.
On a miss retain the previous output point.

### First targets and tire condition

Read the calls around the planner as well as the planner. TT `309B3C`
sets `P+1138` to one. The first pair of speed targets is computed at
`30B0F0 → 42FBB8 → 434290` before `2F1EC4 → 2FEBE8` measures the
clearance. [Machine::plan](../../src/tt/bike_session.cpp) uses one at
that first call. Later targets use the measured field. At a rolling
pursuit start `2E9418` selects kind 2 for a negative distance. `30BE84`
sets `F+487` after the targets, including a CPU rider. `2E95B8` clears
it at the line.

For a wear-enabled event, `30A368 → 30FE98` initializes both tires
unless `P+32` is 4. Copy the first event wear scalar into `W+AC`
(including the sign of zero), and one minus the second into `W+50`.
A negative first scalar also sets `W+B1` to `C1`. The driver at
`433DF8 → 30FEB8` uses `W+50` when wear is active and bit `10` of
`F+4D1` is clear. Propagate the flag on a change of line as well as the
first plan. The order matters even for a one-bit change in a target.
Compare [the independent starts](standalone.md#event-preview) before
changing a grip coefficient.

## Profile construction and planning

At `30B6D8` bind D, initialize T through `435D48` and `435728` from
`586528` and the bike controls at `5832A8`. `435D70` returns directly.
The populated spread switches T+A and T+B are both zero in the
Tsukuba snapshot. `433230` selects `ptr(ptr(C+20A20)+A8+4·class)`,
falling back to class 0 outside 0…3. The class is `P+31`, zero for
all 132 stock conversions. Without the set use `586350` for course
types 2 and 3, `586310` otherwise. A race can still change the pace.

TT `2F2BBC` asks the active controller for a pace mode through slot 41.
Single Player (Online `208918`, TT `2E9548`) reads `C+23902`. Free
Practice (Online `229000`, TT `30CE98`) returns `FF`, outside the modes
0 to 4. Even when [qualifying](standalone.md#championship-qualifying)
retains a championship row with mode 3, skip this pace adjustment.
Applying mode 3 changes the first rival's `F+464` on the first tick.

The [profile builder](../../src/tt/bike_driver.cpp) takes set bytes
`U` plus the existing E0h bytes of D. Preserve unwritten gaps.
`pct(n)` multiplies an integer converted to float by `3C23D70A`.
`km(n)` multiplies by `3E8E38E3`. These operations have different
rounding from explicit division by 100 and 3.6.

| D offset | Computation for a bike |
|---|---|
| `00 / 04 / 08` | `pct(U[0])·T[F4]`, `pct(U[1])·pct(byte(5832F2))`, `km(U[2]−100)` |
| `0C / 10 / 14` | `pct(5·U[3])`, `pct(U[4])`, `pct(U[5])` |
| `18 / 1C / 20` | `1/km(2·U[6])`, `U[7]`, `U[8]` |
| `24…57` | [Assist block](controls.md). Scalars at 24/28/2C use percent bytes 9/A/14. At 34/38/3C use 15/16/17. Expand the low then high nibble of 13 into four single-byte enables at 30 and 40. At 54…57 reduce pairs of enables by OR, requiring the associated first or third scalar to be nonzero. At 44/48/4C use D and B times 0.1 and percent C. At 50 use percent 18, default one for 0 or 100. |
| `58…68` | Front weight `pct(U[E])`, bonus `km(U[F])`, slew `10·U[10]` degrees/s, pit speed `km(U[12] or 80)`, bonus ticks `10·U[11]` as integer |
| `6C / 70 / 74` | Throttle one, `(P[10B8]+P[10BC])/P[1088]`, zero unless moving part 7 then `P[10D0]·0.8/P[1088]` |
| `78 / 7C / 80` | If bytes 1C and 1D both nonzero set the flag, angle in degrees from 1C, speed `km(U[1D])` times the class byte at `586548` divided by 100 (0 or 100 means one). Otherwise zero all three. |
| `A8…B0` | Three grip factors. Use bytes 20…22 divided by 100 only when U+1B is 32 decimal and each byte is neither zero nor 100. Default one. |
| `B4…BC / C0 / C1` | Lookahead metres from 27…29, substituting `6,15,40` per zero byte. Copy 1E and 2A for the distance and speed switches. |

Initialize H[B8/BC/C0] to one. For source 2 `433898` uses
`E=C+238E0` and adds the class to each index. `E+C` from 1 through
99 sets the throttle percent. Zero and values ≥100 mean full.
`E+10` and `E+14` scale H[BC] and H[B8] respectively, with zero or
100 leaving them unchanged. The car's extra grid-dependent arithmetic
is bypassed. `433B58` supplies D[70/74].

**Initialization.** `42FBB8` starts the 16-bit draw state with the
one-based index for source 2 and 1 otherwise. Advance it once. Clear
recovery, put top speed `P[101C]` in both speed fields, resolve the
requested line, reset both line numbers, offset and blend. Clear pit,
ticks, start throttle direction, runout, cooldown, chain and start
flag. Clear the proximity cells through `435D88` and use FF for no
follow and no gear suggestion. `42FE00` resolves a line change.
A gradual change retains the old line with weight one, or `1−weight`
on a return to the line just left. Immediate selection resets both
line numbers, offset and blend. Replan via `434290`.

**Cursor.** Find the first station strictly greater than `F[4C4]`,
or use the point count N. Take the preceding point modulo N, skipping
one more backwards if its speed adjustment is −128. Set next kind
and speed from this point, then shift once. During racing `430080`
clears status, skips line 4, and advances **at most one** point.

1. At cursor 0 past half a lap, move to N and shift. Otherwise if
   the cursor is below N and the point has been reached, increment
   and shift. At N in the first half wrap to 0 without a shift.
   Otherwise decrement and shift if behind the preceding point.
2. Each shift `4341A8` advances `seed=((seed·41C64E6Dh+3039h) >> 16)
   & 7FFFh` using the low 32 bits. Copy next kind and speed to
   current. For the new target map N to zero and skip a −128 point
   once forward. Use its kind and either top speed or arc speed.
3. Optional spread for sources 1/2, kind zero, uses this draw divided
   by 32,768 between table limits evaluated at the current factor.
   For corners add the interpolated value from T[AC/B8] when T+A
   is set. For braking use T[DC/E8] and T+B. Preserve the draw across
   lookups. See `variation` in the implementation.

## Selecting speeds

Use the [tire rows](physics.md#7-forces-and-drivetrain) for the
**target point's surface**, not the road currently under the bike.
For wheel j select `r=P.byte(FDC+24·j+surface)`, `L=P+454+1ECh·r`.
The row coefficient is `L[8+4·surface]`, peak `L[0]`. The grip
correction is one for the normal player, otherwise D[A8+4·frontRow].

**Arc speed (`433C70`).** Start with front weight w=D[58]. If
`P+1096` or `F+5DE` is set move w halfway to 0.5. For each wheel
multiply its share (w or 1−w) by row coefficient, peak, grip
correction and **max(P[1014],P[1018])** in that order. During wear
(`C+6C` or `6D`) outside the pit lane (`F+4D1 & 10h` clear)
multiply each result by that wheel's `W[50]`. Sum, then multiply by
0.9 for `F+5DE`. Multiply by absolute radius. For positive radius and
negative bank divide by `1+sin(bank)`. For negative radius and positive
bank divide by `1−sin(bank)`. Call the result A.

Set e to D[74] except at a crest where it is zero. Start with q=1+e
and repeat three times in EE arithmetic.

```text
speed = sqrt(A·q)
q = ((D[70]·speed)·speed + 1) + e
```

Cap the corner multiplier (one for source 0, otherwise H[B8]) at
`sqrt(P[1138])`, apply spread, multiply by D[4], then by H[74] for
source 1 kind zero. The alongside cut cannot see occupied car zones
on the standard TT pair path. On the first front row multiply by the
curve T[158] at P[45C]. Multiply this scale by speed, add D[8] plus
the point's signed km/h adjustment (−128 means zero here), cap at
top speed and otherwise floor at 20 km/h.

**Braking (`430080`).** Modes 3/4 keep status 2. Otherwise test
only when the next kind is nonzero and v=F[55C] exceeds u=H[28].
Start with D[0] times the brake multiplier (player one, others H[BC]
including applicable spread). Source 1 kind zero also multiplies by
H[70]. Call this factor k.

1. Front coefficient times grip correction, times front row load
   curve at L+1AC evaluated at `(P[1088]·0.5)/P[2E0]`, times
   L[16C], times P[1038]. Outside the pit lane multiply by front
   W[50]. This is μ.
2. For each speed use `load(v)=((D[70]·v)·v+1)+e`. Then
   `a=((μ·9.8)·(load(v)+load(u)))·0.5` and
   `c=max(P[1068],1/(a+a))·(1−sin(slope))`.
   Distance `Lbr=((v+u)·(v−u))·c`. For a normal player add v.
   Multiply by `max(0.1,1+pct(point.brake_adjust))`. Divide by k
   only if k>1.
3. For sources 1/2 in a race with other riders add H+6A metres. At
   zero cooldown with positive contact add 10 and another 8 if a
   rider being followed also has positive contact.
4. Measure straight-line horizontal distance to the point, subtract
   Lbr. At or below zero enter mode 3 from straight or 4 from an arc
   and set status 2. Otherwise define soft as `Lbr·(1/k−1)` for k<1,
   zero elsewhere. Below soft+25 m set status 1. Below positive soft
   multiply throttle by margin/soft.
5. Outside line 3, when D[6C]<1 and the denominator is nonzero,
   multiply the throttle scale by
   `(D[6C]·F[508]+F[50C])/(F[508]+F[50C])`.

## Aim and bank

At `431190` load H[30] from F[488], clear H[34/38], shift lock,
reverse and straight adjustment. Decay blend by dt to zero for
T+4=0. Restore old throttle for a CPU in the start hold F+4DC.
A fallen rider (`F+69D & 4`) returns now. Kind 7 stops, described
below. Plan the speed, then aim.

- Use F[0/4] as origin. When `583278` is on subtract `P[3C]`
  times the bike's up vector F[24/28/2C] first.
- Kind 3 looks 5 m ahead. Kind 4 with H+20 set uses 5 m below
  30 km/h and **40 m** above it. Recovery states 1 and 2 look
  10 and 40 m respectively. Otherwise divide speed by the square
  root of the current front surface coefficient. Use the three-point
  look curve at 0, 100 and 200 km/h regardless of D+C1. Clamp below
  zero, linearly extrapolate above 200. The interpolation multiplier
  is `3D1374BD`.
- In that ordinary branch add a starting extension. For H+1A zero
  start with 200 m for 5,000 ms, otherwise 40 m for 2,000 ms.
  Use `left=duration−floor(C[23964]/3)+1000·s16(C+23940+2i)`.
  Add `(float(left)·extension)/duration` when positive. Add H+52
  times `3EAAAAAA` metres. These clocks use race time, not dt.
- `430A60` asks for the point at station+look (or walks look metres
  along the line if D+C0=1 outside the stop line). Subtract the
  origin. If horizontal distance is below 5 m retry with one more
  metre, at most ten samples including the first. For a blend query
  the old line with the resulting look. In distance mode T+4=1
  decrease its weight by `T[74]·dt/gap` to zero. Clear it if the
  separation is less than that step. Mix by `new+(old−new)·weight`.
- For T+5 nonzero outside recovery solve the side offset. Mask 1
  repeats the aim at zero requested look, including retries and
  blending. Project onto `(cos(heading),sin(heading))`. Multiply
  by T[7C] on lines 3/4, T[78] otherwise, then **add to** the initial
  +0. Mask 2 outside line 4 adds left and subtracts right deficits
  below 2 m. The ordinary TT gaps stay 1,000. The mask 4 soft-edge
  term is zero because both wheel side tags are 2.
- With T+8, limit this signed offset using absolute F[5AC]. Up to
  T[88] the cap is T[84], from T[8C] it is zero and between them
  it is `(hi−abs)/(hi−lo)`. Slew H[54] at T[80]·dt. Keep the
  rounded step on a tie, including the sign of zero. Apply this
  offset along F[18/1C]. Save the absolute aim in F[638/63C].
  A normal player, a player on hold F+4DA, or a held CPU returns
  before steering.

Let (x,y) be the resulting vector to the goal. Compute signed error
`wrap(atan2(−x,y)−heading)` using the [GT4 angle routines](../../engine/gt4r/src/gt4r/sim/ai/ee_math.cpp).
Choose direction and update recovery as below. At more than 2 km/h
absolute speed with forward drive, use this motorcycle calculation
except for the extreme recovery turn.

```text
speed = sqrt(F[564]² + F[568]²)
a = heading if speed < 5 km/h else atan2(−F[564], F[568])
side = cos(a)·x − (−sin(a))·y
rd = ((speed·−2)·side)/(x²+y²)
if v < 0 then rd = −rd
rd = rd·T[174]
if both wheel loads are zero then rd = 0
stick = ((−v·rd)·0x3DD0FAC7)·T[178]
ratio = 0
if F[59C]·rd > 0
    ratio = min(2, F[59C]/rd)
    if abs(F[59C]) >= abs(rd)
        stick *= T[168]
    else if ratio > T[164]
        stick *= T[168] + ((1−T[168])·(1−ratio))/(1−T[164])
F[6A4] = clamp(−stick, −1, 1)
```

Call [handlebar](physics.md#handlebar-dynamics) with the **unclamped**
stick and damping bypassed (`2EB130(B,1)`), and take F[488] for the
steering target. The stored bank request has a separate clamp. With
T[164/168/174/178] at 0.6, 0.65, 1 and 0.9, equal requested and
measured yaw rates cut the raw request by 35 percent. The ratio also
feeds the speed target.

### Direction changes and stopping

The 60° forward tolerance drops to 10° while backing and interpolates
to 60° at −30 km/h. With state 1 select reverse. Otherwise an error
inside tolerance or state 2 selects forward above −2 km/h (also brake
lightly for negative speed with clutch zero), brake only below it.
Outside tolerance brake above 2 km/h and back up otherwise.

Decrement H+6B if nonzero. Otherwise update state using the old
direction decision. Front/rear contacts are words +438 and +43C from
`C+218DC+4F4h·i`. A change starts 180 inhibited steps.

| Current | Transition |
|---|---|
| 0 | Error at least 60° → 2. Else front hit below 1 km/h absolute → 1. Else rear hit with error above 45° → 2. |
| 1 | Within tolerance → 0 above 3 km/h, otherwise 2. Otherwise rear hit → 2. |
| 2 | Error below 40° above 30 km/h → 0. Otherwise a front hit → 1 if line heading differs by over 60°, absolute speed is below 1 km/h or goal error exceeds 60°. |

Category P+32=4 redirects state 1 to 2. For the line heading compare
positions in 0.5 m increments, at most ten, stopping at a horizontal
chord of at least 0.2 m. In recovery under forward drive above 80°
error, steer by the signed peak slip plus front slip direction limited
to ±45°. For other moving directions use error times `3FBFFFFE`
inside ±20°, saturate at ±30° beyond and invert moving backwards.
At rest use zero. Clamp target to ±P[58]. Slew at D[60]·dt for T+2
below 2 or active recovery.

Kind 6 calls `430EB8` with this target and kind 7 with zero. Reset
outputs, slew and park as kind 8 when linear and angular speed norms
both fall below `3D8E38E3` and `3D56774E` respectively. Otherwise
kind 7 brakes at 0.5. Kind 6 with no count brakes at 0.8. With a
remaining count hold v−1 km/h, below 30 ticks multiply throttle by
`count/30` and brake by 0.8 times its complement, then decrement.
Use the raw reciprocal in the implementation.

## Throttle, braking and handoff

A reverse decision requests reverse and full throttle. Brake-only
uses zero throttle. Both reset arc ticks. Forward starts by applying
0.09 brake if requested, clearing the pit marker, and selecting
current/next goals and mode.

- On 4 use 25 km/h for both and mode 3, with pit set. On 3, use the
  stop line's second and third points through just before the third
  from last, adding a lap below half-distance. Limit each speed to
  D[64]+2 km/h there. When the current goal reaches the cap select
  mode 1 and set pit.
- On ordinary lines follow H+51 when not FF and cooldown below 120.
  Subtract 5 km/h from that rider's speed for status zero or ≥6,
  20 km/h for 1…2 and 10 then 5 for 3…5. Floor at 30 km/h and take
  the lesser of this and the next goal. Select local mode 4. TT
  retains this path despite the early exit from `436470`. A lead
  change can still occur through relative speed, different lines,
  contact or a rider going off course.
- `430968` uses `dv=clamp(v−(goal−2 km/h),±10 km/h)`, throttle
  `clamp(0.75+gain·dv,0,1)`. Add 20 km/h to the braking threshold
  unless H+1E is 3/4 or kind is 2…4. At zero throttle over the
  threshold set brake one. A fractional throttle sets 12 shift-lock
  ticks. The original H+1E and the local mode may differ.

| Condition in priority order | Speed command | Gain | Arc ticks |
|---|---|---|---|
| Recovery 2 | 50 km/h, or current goal on lines 3/4 | −0.5 | Clear |
| Mode 0 | Full throttle. Record a positive straight adjustment in H+42. | — | Clear |
| 3 | Next goal | −2 | Clear |
| 4 | Next goal | −1 | Increment |
| 1/2 | Adjusted current goal | −0.5 | Increment |

For 1/2 outside the pit flag add D[5C] after the bonus tick threshold.
With D+78 also add `D[80]·(D[7C]−abs(error))/D[7C]` inside the
angle threshold. Independent of the tick test add
`T[16C]+ratio·T[170]`. The captured values are −10 and +10 km/h,
so the yaw correction ranges from −10 to +10 km/h. With no approach
status divide absolute F[580] by the mean peak of the **current** two
tire rows. Above 0.9 set status 5. Above 0.5 set 4 in mode 1 and 3 in
mode 2. Cap ticks at 6,000. Multiply throttle by the scale computed
during braking. With `583977` enabled and positive F[490] in second
gear or above, multiply by `max(0,1−D[10]·F[490])` and add
`D[14]·F[490]` to brake up to one.

**Runout.** Kind 5 caps throttle at `hold_speed`. Use `C+23923`
for source 2 and `23922` otherwise. Valid limits are 1…80 km/h,
default 80. With positive H+52 and no valid limit use v−1 km/h
and fade by remaining count / 30 below 30 ticks. Decrement a positive
count. `2EEFB8` adds 0.5 km/h to target and compares against −v
in gear zero, v otherwise. If F[508]+F[50C] is nonpositive return
one. Otherwise subtract the speed error in 5 km/h units from
`(F[5D8]+F[50C]·gearRatio)/((F[508]+F[50C])·gearRatio)`.
In reverse use `F[5D8]/(−P[48]·2.45)` and error units of 10 km/h.
Clamp to [0,1]. For kind 6, resetting the decision reloads **the
just-written** F[488] before slewing to the stopping target.

**Start and clutch.** `3A0600` clears F[4B0], reverse and shift
requests and sets F+485 to 2 for frame byte 1 equal to 2, else 1.
F+4DC runs a held decision first. For ordinary and scooter gearboxes
during that hold call `42FEB0` with `s32(ptr(C)+BC)+s32(C+20A4C+4i)`
via `2F0508`. Zero clutch request F[534], brake and steering.
Before the last 13 counts maintain H+3F hysteresis between 3/4 and
15/16 of the unsigned shift RPM P+26E. Increase throttle by
`dt·(5−rank·0.2)` or decrease by `dt·(10−rank·0.4)`. At counts
below 13 use `0.625−rank·0.002−2·((rpm−shiftRPM)/P.u16[20C])`.
Rank is the signed F+4CF. Clamp either result to [0,1].

For F+4DA hold or parked kind 8 use `431078` to reset and slew toward
zero with neutral pedals. In normal racing, when F+542 is zero set
F[534] if RPM is over 3/4 shift RPM. Otherwise set it unless RPM is
below P.u16[20E]. Run the decision. Scooter kind 7 at P+252 uses
`306C50`, setting F[534] also when F+542 is zero. Copy steering
to F[690]. Use `3A0600`'s separate car-type 3/4 branches only for
those gearbox codes.

**Output copy.** `4311F8` uses the target throttle directly except
in arc modes 1/2, where the step limit is dt. With T+0 set instead
integrate H[14] by `(T[24]·(target−old)−T[44]·rate)·dt` and advance
old throttle by the new rate times dt. Hitting an outer bound resets
rate. Store F[4A8/4B4]. Set F+69D mask 2 only at full throttle from
50 km/h. Copy H[30] to F[488] and H[38] to F[4AC] and both W[64].
Clear rear F[6AC]. Copy reverse to F+482, write low byte of nonzero
shift lock to F+546. `2EC108` additionally sets F[4B0] for kind 8.

**Gear cue.** `4367F8` starts with FF,0. Use H[28] as target, the
lesser of H[24/28] in mode 4. Below target keep the empty cue.
Otherwise flag braking only in modes 3/4. Negative target gives
gear zero. Transmission types 1/3/7 give first. Otherwise from gear
one up to just before top test the first threshold greater than
the target. Use `(shiftRPM−margin)·0x3DD6774E/P[2A8+4·gear]`,
margin 2,000 RPM in first and 500 elsewhere. Source 1 kind zero
uses `(shiftRPM·H.byte[6F]) >> 7`. Fall back to top. The
[powertrain](physics.md#7-forces-and-drivetrain) chooses the actual gear.

## Verification

Run with a private loaded US program or a 32 MiB EE capture as described
in [the race procedure](race-validation.md). The opt-in tests are
[test_ground.py](../../tests/test_ground.py), [test_trace.py](../../tests/test_trace.py)
and [test_race_compare.py](../../tests/test_race_compare.py).

```sh
build/ttground "$TTR_DISC" "$RIGHT0" --lines
build/tttrace --drivers "$RIGHT0"
build/tttrace --drivers "$SCOOT0"
build/tttrace --drivers "$TS1"
build/tttrace --csv "$TS1" 9800 > "$PRIVATE/driver.csv"
build/tttrace --paired "$TS1" 9800
```

1. [Course test](../../tools/ground.cpp). Run `436EB0` from disc ADLN
   and RNW4. Compare eight line counts per course and 17 fields per
   retained point, 137,985 checks. Query the midpoint of each outgoing
   interval (8,058 hits, two misses), then 28 m along the line from
   each non-stop midpoint (7,644 hits). All agreed. `--lines` also
   builds 20 profiles per class per course including real sets,
   fallback and varied bytes. 3,360 cases × 59 words = 198,240 matches.
2. [Controlled decisions](../../tools/tt_driver.cpp). Per fixture
   4,096 starting conditions × four stages (decision, cue, launch,
   application) × 639 words = 10,469,376 matches. The full H and F
   are compared on return each time. The stages are tested in a
   fixed sequence for coverage, including combinations a race need
   never request. Fuji right and scooter: 373 follow limits, 933
   reverse requests each. Tsukuba: 377 follow limits and 949 reverse
   requests. Each had 630 pit-line inputs and 504 kind 6/7 inputs.
   The sweep also varies steering feedback away from its live zero.
3. The 9,800-step Tsukuba run made 39,200 decisions including
   9,800 player planning calls, 29,400 active bank calculations,
   6,705 braking distance checks, 224 cursor shifts, 206 speed
   calculations in arcs and 3,069 calls with kind 5. All 25,048,800
   decision words and another 25,048,800 words for application and gear
   cues matched. There were no following cases here. The six 600-step
   Fuji fixtures add 3,600 decisions, 7,200 gear cues and 3,600 pedal
   copies including fallen riders. The second FreeRun bike is a ghost.
4. `--paired` substitutes these four routines without refreshing state
   between steps. The test harness imports already prepared line points
   once to preserve PCSX2 rounding at the initial boundary. Course
   preparation is tested separately from disc. These comparisons do
   not substitute the entire race conductor, scripts or a B-spec
   career. See [the independent checks](race-validation.md#independent-native-substitutions).

