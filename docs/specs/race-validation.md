# Continuous race checks

The current tools compare raw EE RAM and CSV fixtures offline using
the standard PS2 arithmetic. The original PCSX2 measurements below
document a retired comparison mode.

**All 1,215,200 values in the original four-bike recording matched
when the interpreter used the emulator rounding model.** This included
the start and end of a complete timed lap for each of three computer
riders. The standard PS2 model produced differences of +1, +1 and −5
steps on those laps. A third check substituted native
vehicle phases under the standard model and found zero differing bytes
in the conductor after any of the 9,800 steps.

The original tests used the [US TT program](../ENGINE_CHANGES.md#programs-and-method),
GT4R `498ed2f`, GT3R `1226b6a` and PCSX2 2.8.2. See [the scheduler](physics.md#2-race-step)
for register and record notation. All outputs, including the uncompressed
EE memory, are private files outside the repository.

[Independent race sessions](standalone.md) go further. They build a
fresh native race from the disc, run the original separately and compare
the two after every tick through a two-lap player finish. Use that test
when changing setup, contact, ordering, recovery or judging.

## What each comparison tests

| Invocation of [tttrace](../../tools/trace.cpp) | What advances the run | What is compared |
|---|---|---|
| `--csv` | Original `2F2140(C,0)` per step with hardware timer `504A80` returning zero and the rider VU rotation programs enabled | Native predictions made at a phase boundary versus original outputs. Includes complete passes, the combined steering-to-force check, rider targets and solved transforms. |
| `--paired` | Two separate 32 MiB machines initialized once. The second substitutes [native vehicle code](../../tools/tt_motion.cpp) at actual dispatch sites | All `241D0` bytes from `C` through its mode table pointer and the shared random seed at `773E60` after **every** step. No refresh from the first machine. Exits on the first differing step and reports addresses and words. |
| [race_compare.py](../../tools/race_compare.py) | Saved CSV observations and a continuous `--csv` run from the same start | Compares actual samples at the same step and slot, with no time shifts or interpolation. |

The substitutions cover ordinary preparation including wear factors,
torque, draft, peaks and drift (`2FB528`), gauges, automatic tuck and pad
response (`2EA2D8/2EB678/2EC048`), steering, slip, assists, forces, late
body update and tire wear (`2EFBD0/2F5F98/2EF510/2F8158/2E5B50/2F7C20`).
Also replaced are [history, heat, hit reset, service and wheel
vibration](physics.md#brakes-and-previous-frame), the ordinary
recovery countdown and speed-dependent parts. [Traffic and
collisions](opponents.md) include draft, body exchange, secondary 3D
response, penalties and sound levels. [Computer control](drivers.md)
replaces the driving decision, held launch, suggested gear and actual
bike commands. The second copy writes its own
pace bytes, pad, camera state and random seed. Relocation on countdown
one still uses the original program. Holds
that can trigger tire changes at `3017E0` retain original preparation
and are counted separately. The paired comparison includes the complete
bike, parameters, driver, contact, status and riding records inside the
conductor. It does not compare scratch registers, separate renderer buffers
or every object pointed to by the conductor.

The two machines also compare [race timing](timing.md). The second uses
native calculations for the clocks, gaps, order, pace, ordinary station
changes and split tables. The scheduler, driver setup, planar collision
manager, wheel ground search, gate callbacks and rider update still come from the
supplied program. Running one test with a common program on both sides
cannot validate those shared routines independently. The `--csv` rider
test compares the independent solver with the original separately.

## Reproducing the four-bike run

The original US run used the default game fixes and 1× output.

1. Use the four-bike Tsukuba fixture.
   Choose Arcade → checkered flag → Tsukuba Circuit → Suzuki GSX-R 400
   RacingModified '84, first paint, equipment 1, Automatic, Racing Medium,
   Neutral form. The pre-race screen identifies Single Race and two laps.
   Check the actual grid. Grid order differs from slot order.
2. At Start, the setup had `C=01997110` and table `5C92A0`
   (`DynamicsConductorSinglePlayer`), with four slots. All four bikes
   started rolling at 70 km/h. Initial stations were about 2055.07,
   150, 80 and 10 m in slot order. Source 2 drove all four. Slot 0
   changed to source 0, driver kind 0 after the start. The others
   retained source 2. Do not supply any driving input. The bike in
   slot 0 will coast off the track, exercising barrier response.
3. The fixture starts at the START overlay with 0:00.483 on the
   display and 62 mph in third gear. `C+23960` was 1550 and
   `C+23964` was 9300. In the previous frame they were 1500 and 9250.
   The displayed clock lags the simulation at this point.
4. Set `START_RAM` to the 32 MiB raw image and `PRIVATE` to the
   directory holding the reference CSV. Keep the original data intact.

```sh
build/tttrace --csv "$START_RAM" 9800 > "$PRIVATE/sim.csv"
build/tttrace --paired "$START_RAM" 9800
python3 tools/race_compare.py "$PRIVATE/laps1.csv" "$PRIVATE/sim.csv"
```

The optional [regression](../../tests/test_race_compare.py) uses
`TTR_LAPS` pointing to the directory containing this `ts1.ram` and
`laps1.csv`. Its exact counter checks belong to that particular start.
Use the comparison script for a new grid, a different start or another
course. For Fuji, `TTR_STATES` uses the [six starting states](physics.md#native-phase-comparisons).


## Clock and observations

`DynamicsConductorSinglePlayer::vf15` at `2E95A0` uses the common
`2FBCD8`. After the start gate, `2FBDD0` adds 50 to `C+23964` per
nominal 60 Hz step. `C+23960` follows unless `C+20A2B` inhibits it.
Both saturate at `405F7DFD`. Divide by 3000 for seconds. Each read
batch brackets all slots with `23964` and rejects a change during the
read. Among repeated complete records at one clock, the sampler keeps
the most frequent and reports its frequency alongside total reads.
This reduces torn frames. It cannot guarantee an atomic snapshot.

All 9,800 step numbers were present for every bike. Step 6,303 had only
one read. No crossing was adjacent to it. A crossing here means adjacent
samples where signed `F+4CC` increases by exactly one. Clock steps start
at 1 after resuming. The second crossing completed the two-lap event for
that rider and changed its kind from 0 to 5. The display still showed
lap 1/2 for the stopped player. The finish of the leaders alone did not
end the player's race.

| Slot and machine | Grid | PCSX2 crossings | Simulated crossings | PCSX2 full lap | Simulated full lap |
|---|---:|---|---|---:|---:|
| 0 Suzuki GSX-R 400 RM '84, `ttsu0020` | 4 | none | none | — | — |
| 1 Yamaha FZR400 RM '86, `ttya0030` | 1 | 4,142 and 8,672 | 4,142 and 8,673 | 75.500 s | 75.517 s |
| 2 Honda VFR400R RM '89, `ttho0035` | 2 | 4,287 and 8,805 | 4,287 and 8,806 | 75.300 s | 75.317 s |
| 3 Kawasaki GPZ400R RM '85, `ttka0017` | 3 | 4,369 and 8,858 | 4,368 and 8,852 | 74.817 s | 74.733 s |

The following errors cover the **entire** 163.33 s interval, including
the finish and deceleration. Position is `hypot(Δx,Δz)`. The 95th
percentile uses nearest rank. Gear counts are mismatched sample pairs.
Matching the time at a line can conceal changes elsewhere in a corner.

| Slot | Median position | 95th percentile | Largest position | Step of maximum | 95th speed error | 95th roll error | Gear count |
|---|---:|---:|---:|---:|---:|---:|---:|
| 0 | 0.00075 m | 0.0118 m | 0.0146 m | 9,757 | 0.00164 m/s | 0.00051 rad | 0 |
| 1 | 0.130 m | 0.586 m | 0.874 m | 7,909 | 0.163 m/s | 0.00913 rad | 26 |
| 2 | 0.129 m | 0.455 m | 0.866 m | 6,921 | 0.128 m/s | 0.01310 rad | 26 |
| 3 | 0.629 m | 3.661 m | 4.351 m | 8,861 | 0.379 m/s | 0.04667 rad | 96 |

Each CPU rider had a maximum absolute throttle and brake difference
of 1 at some point. The same branch can engage on different steps.
Inspect work at the first difference, including the [short-step
arithmetic checks](physics.md#independent-equation-checks), before using
a later peak to change tire or driver tuning. These data quantify the
effect of running the standard arithmetic against this emulator.
The rounding control below removes all observed field differences on
this start.

## Independent native substitutions

- Six 600-step Fuji runs passed all 3,600 conductor comparisons, covering
  532,512,000 bytes cumulatively, including transitions through five falls.
- At Tsukuba all 9,800 conductor comparisons passed, 1,449,616,000 bytes
  cumulatively. The second machine used 39,200 native calls apiece for
  preparation, steering, slip, assists, force, late update and wear, and
  9,800 each for pad response, gauge inputs and automatic tuck. There
  were 39,200 hull calls, 7,752 penalty callbacks and 46,952 impact
  levels. The driver planned 39,200 times, applied 29,400 commands and
  gave 9,800 gear suggestions. The timing replacement handled 39,182
  ordinary station updates. The original dispatcher handled 18 marker
  events with native split updates. Clock, gap, rank and group pace
  each ran natively 9,800 times. The EE instruction count dropped
  from 5,576,794,844 to 3,054,886,127. This counts work outside the replacements. Native
  execution time is excluded.
- The 61 active phase comparisons covered 87,605,856 values with zero
  mismatches. Separately, [2,775,276 collision fields](opponents.md#reproducing-the-contact-tests) matched. They include 1,703 non-fallen contact biases, 1,772
  preparations with draft, 429 lift and 430 landing transitions and
  64 upshifts and 69 downshifts. Counts include nested checks. A contact
  bias is a per-step condition, so it cannot count distinct impacts.
- [Driver checks](drivers.md) matched a further 25,048,800 words. They
  cover 6,705 braking-distance calculations, 224 line cursor changes,
  206 arc speed adjustments and 3,069 post-finish decisions. No rider
  entered the following-speed branch here. Directed encounters exercise it.
- Every bike alternated 4,900 seated solves and 4,900 reduced updates.
  All 1,097,600 seated target words and 2,744,000 seated transform
  words matched. A further 2,744,000 reduced-update transform words
  matched [pose transport](rider.md#carrying-the-previous-pose).
  The previous neck dot product used the factors in
  reverse order. `3DCE7C` multiplies the normalized aim by the neck
  direction. Preserving this order removed the rare head discrepancies
  in both 5,200-step starts and the longer test.

## Arithmetic control

The native solver and the instruction tests use the same
[PS2 floats](../../engine/gt3r/src/base/ee_float.h).
The historical control changed arithmetic inside the research interpreter
for a comparison with PCSX2 2.8.2. It kept the same program image,
initial data, constants, instruction decoders and clock substitution.
It had no per-bike coefficients, thresholds based on elapsed time or
access to the measured output.

| Operation | Model that matched the emulator recordings |
|---|---|
| COP1 add/subtract | Retain EE alignment before addition, including the guard bit and the large exponent gap cutoff. |
| COP1 multiply | Round a full product toward zero. For multiply-add/subtract round the product before adding with the EE adder. |
| COP1 divide, square root | Round to nearest, ties to even. |
| COP1 reciprocal square root | Round the root toward zero first, then round the division toward zero. Do not use the standalone square-root rule. |
| VU0 add/subtract and multiply | Use the full operands, truncate after each operation, keep the multiply and add separate. The control retains the harness's vector division and square-root family. |

This is an empirical model of the tested finite operands. It does not
claim agreement on CPU flags, all VU operations, all PCSX2 builds or a
physical console. The emulation profile recorded scalar and vector round
modes 3 and scalar division mode 0.

The first check reproduced all 3,342 live [setup words](setup.md#checks-against-the-game)
from three bikes. The second reproduced the 34 fields across 15 Fuji
steps, both reloading per step and continuously. Switching the products
and division but using the **same chopped rule for both roots** left
five wrong fields out of 510. Rounding the standalone root to nearest
removed those five. This is why reducing the stiffness, changing grip or
nudging a steering limit in response to a position error would be a poor
first intervention.

At Tsukuba the third check gave **0 mismatches** for 31 logged fields ×
4 bikes × 9,800 steps. The crossings were exactly the PCSX2 columns in
the table. The player coasted without further inputs. A separate
[recovery run](fall.md#paused-emulator-check) tests moving inputs after
a reset. The comparison script restores binary32 from the printed
decimal samples and counts differing bit patterns per field, including
signed zero. It reports missing observations rather than treating gaps
as matching samples.

### A driven finish at Tsukuba

The original paused finish check compared two observations of a
Tsukuba run. The input recorder advanced from sample
186 to 12,101. Independently, the simulation clock advances from 9,300
to 605,050 in units of 50. Both give **11,915** steps. Give the
interpreter the 11,915 new frames, including 1,529 changes. Starting
the [standalone session](standalone.md#repeatable-checks) at the grid
instead requires the preceding 186 frames as well.

At the last step the historical rounding control agreed with the paused state on all 31 bike
and 14 race fields per slot and the player's four input words, 184 values.
The test compares a **single endpoint**. The live log missed 206 steps
in its first 11,914 intervals. Its last poll already shows the player
across the line while its simulation clock still reads 605,000.
The comparison used the full paused record at its own clock, with no
shift applied to live samples.

| Slot | Crossing steps in the rounding control | Finish | Best lap | Place |
|---|---|---|---|---|
| 0, player | 5,945 and 11,915 | 3:19.088 | 1:39.498 | 4 |
| 1 | 4,097 and 8,631 | 2:24.352 | 1:08.799 | 1 |
| 2 | 4,243 and 8,763 | 2:26.561 | 1:11.219 | 2 |
| 3 | 4,324 and 8,817 | 2:27.451 | 1:12.573 | 3 |

The same original scheduler and controls with the normal PS2 arithmetic
first differ in player lateral speed (0.006383215 versus 0.006389847 m/s),
front and rear loads and rear camber force on step 1. The first horizontal
position difference is 7.63 µm on step 105. Separation first exceeds 1 mm
on step 1,317 and 1 m on step 2,119. Replaying a fixed sequence of turns
after that divergence leaves the player off the intended line. With that
same arithmetic, the original and the native phase substitutions agree on
1,762,466,800 conductor bytes over the full run. The PCSX2 control changes
arithmetic only in the research interpreter. Leave the game coefficients
and the R-Spec solver unchanged.

**Boundaries.** These 31 values are a subset of the race state. For
example, `2FFB48` is equivalent to the Online `21D2E8` wheel flap
filter in [rules_wear.cpp](../../engine/gt4r/src/gt4r/sim/rules_wear.cpp).
It derives a random target with `4B2B08` using both the shared generator
and hardware timer `504A80`. The harness returns zero for the timer.
Private one-step comparisons of the player record found 46 different
words out of 66,480 even under the emulator control. They included the
wheel flap and rate `W+C0/C4`. Do not extend the recorded-field result
to a claim about all bytes, all random streams, or a complete native lap.

