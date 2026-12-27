# Tourist Trophy and GT4 engine comparison

For current development see [the Online-to-TT coverage guide](ENGINE_COVERAGE.md)
and [the program map](specs/program-map.md). These use Online directly.
The additional columns here preserve earlier measurements for bug diagnosis.

**GT4 Online Public Test is the closer code reference.** In the TT
dynamics region, 528 of 843 recovered functions have a counterpart in
Online with identical instructions except, at most, the targets of
mapped direct jumps and calls. The corresponding retail GT4 count is
182. The largest practical differences are in building a bike from
parts and model data, translating rider input into roll and steering,
applying camber force and recovering from a fall.

A particularly useful dividing line is the road. The GT4 engine's native
road query reproduces TT's answers across all 42 courses. What TT does
**with** an answer includes its own two-wheel contact and load calculation.
This is where a shared road implementation meets a bike-specific simulation.
See [the physics specification](specs/physics.md) for fields, equations,
call order, measurements and outstanding tests.

## Programs and method

| Loaded US program | Reference name | End of text | End of flat input | Text CRC32 |
|---|---|---:|---:|---:|
| GT4 SCUS-97328 v1.01 | `us` | `617A14` | `6D5DFC` | `64E98704` |
| GT4 Online Public Test SCUS-97436 v1.00 | `beta` | `65FBBC` | `7341FC` | `2F0B145A` |
| TT SCUS-97502 v1.00 | `tt` | `57866C` | `61B5FC` | `ED1AF58F` |

All addresses are hexadecimal. Each input begins at `100000` and ends
are exclusive. TT's boot ELF CRC `FF9C0E93` identifies a different
range from its loaded text CRC. The EE startup at `100008` supplies
`gp=6235F0` and clears `61B600–7A69CC`. The initial analyzer heuristic
stopped too early in TT, at `3B0F80`. Following the remaining code,
the last return near `57865C` and the initialization data boundary
gives the text limit above. Use explicit endpoints for all three images.
The GT4 references are the owner's existing flat program images. TT
was read from the original program loaded by PCSX2. The comparison
uses the program instructions first. Live state and interpreted calls
then test the inferred behavior.

The original measurements used the GT4 engine `498ed2ff` and its the GT3
engine dependency `1226b6ae`. To see the current TT pins, run
`git submodule status engine/gt4r engine/gt3r`. “Online Test / Spec II” is the development branch
name in this project. The measured PS2 programs are listed above. A
separate Spec II mod was not measured. The evidence establishes code
similarity, leaving source history and the exact branch point open.

### What matches

[compare_programs.py](../tools/compare_programs.py) runs the pinned
[GT3 function matcher](../engine/gt3r/tools/re/build_map.py)
twice, each time directly from one GT4 program to TT. The matcher uses
instruction patterns, references, RTTI slots, calls, neighbors and
structural similarity. It can use its stronger masked-code matching
on Online against TT. Its compiler heuristic by itself does not identify
a compiler version. The counts below use the TT startup image.

| Measure | Retail → TT | Online → TT |
|---|---:|---:|
| Reference function starts | 27,795 | 32,491 |
| TT function starts | 27,956 | 27,956 |
| Candidate pairs | 19,972 | 27,044 |
| Reference function bytes covered by candidates | 67.9% | 81.6% |
| Byte-identical whole functions | 3,344 | 6,089 |
| Bytes in those identical functions | 189,244 | 318,712 |
| Identical or only relocated direct transfers | 8,361 | 17,467 |
| Bytes in that inclusive set | 827,592 | 2,176,396 |
| Reference RTTI names | 836 | 925 |
| Shared names out of 865 recovered in TT | 705 | 837 |
| Candidate pairs in TT dynamics region | 745 | 795 |
| Byte-identical in that region | 86 | 257 |
| Identical or only relocated direct transfers in that region | 182 | 528 |

- **Candidate** counts include substantial rewrites and possible false
  matches. The percentage weights each reference function by its recovered
  size. It says how much reference code has a proposed partner.
- **Byte-identical** requires matching entire raw ranges including
  instruction operands. This counts common library code and short stubs.
- **Identical or only relocated direct transfers** allows a changed
  word only when both are J or both JAL and the old target maps to
  that exact new target. Jump delay slots, immediates, data references,
  offsets and all other instructions must still agree. A matched callee
  can itself differ. A comparison at this level cannot prove equivalent
  results for a caller.
- **Dynamics region** means TT starts in `[2E4C20,3172B0)`, from slot
  clearing through the end of the wheel-speed routine. This reproducible
  843-start window includes helpers while omitting external dependencies
  such as AI, aero, collision and runway code. It is not the execution
  profile of one race or a measure of port completion.
- The analyzer reports 27,274 TT functions before RTTI resolution,
  then recovers 682 more starts, 865 class names and 917 virtual tables.
  Names include template specializations and compiler-generated names.

### What ran at Fuji

The [five three-step sequences](specs/physics.md#consecutive-steps-without-resetting)
cover two active slots per step and the called helpers. The interpreter
counted 2,074,030 instructions at 18,174 distinct addresses inside 359
recovered TT function ranges. The normal comparison reports were
identical with counting on and off. Here a range counts as active
if any instruction in it ran. The equality test still applies to its
**whole body**, including untaken branches.

| Active ranges or instruction executions | Retail → TT | Online → TT |
|---|---:|---:|
| Candidate ranges of 359 | 296 | 333 |
| Exact ranges of 359 | 46 | 100 |
| Exact or direct transfers only, of 359 | 87 | 216 |
| Instructions executed inside that set, of 2,074,030 | 923,482 | 1,158,235 |
| Active dynamics window candidates of 229 | 184 | 203 |
| Exact window ranges of 229 | 16 | 49 |
| Exact or direct transfers only, of 229 | 33 | 114 |
| Window instructions executed inside that set, of 540,946 | 72,317 | 204,789 |

The three busiest ranges, `3848F8`, `384518` and `384890` in the
road lookup, accounted for 902,051 instruction executions (43.5%).
This is why the isolated native road comparison below is especially
useful. Counts weight loops heavily. They do not measure elapsed time,
CPU cycles, native port performance or the number of rules reproduced.
The race harness's two substitutions also apply to this profile.

### Why the extra verification matters

The retail slot accessor `34C190` and TT `2F04D8` receive the matcher's
“same” label despite sizes of 32 and 20 bytes. More importantly, a
startup-data run proposed Online `21D640` for TT `2EAFE8`. The TT routine
processes a pad halfword and writes lean state. The proposed Online
routine starts from a floating argument. A second mapping using the
right-turn RAM with **identical TT text** dropped exactly that pair,
returning 27,043 Online candidates and 794 in the region. The raw
identical counts stayed 6,089 and 257. Mutable data can change string,
literal and address evidence. Exclude this pair when identifying bike
controls.

A stronger test is the actual motorcycle predicate. Online `205C60`
reaches `205E00`, an eight-byte constant-false return. TT `2E68E0`
reaches `2E6A80`, which checks whether the layout byte at `P+30` is 1.
The interpreter then reaches the TT roll controller once on each
observed player step. A shared class name could never establish that.

## Vehicle code

### Layout comparison

| Object | Retail GT4 | Online | TT |
|---|---:|---:|---:|
| First parameter block in conductor | `98` | `A8` | `A8` |
| Parameter stride | `1100` | `116C` | `1168` |
| First vehicle | `6698` | `6920` | `6920` |
| Vehicle stride | `10A0` | `4540` | `4540` |
| Wheel stride | `EC` | `F4` | `F4` |
| Axle suspension start / stride in parameters | `308 / 58` | `314 / 74` | `314 / 74` |
| Course pointer | `CBD8` | `20A20` | `20A20` |
| Collision manager | `DA6C` | `218D0` | `218D0` |
| Rule block | `F818` | `238E0` | `238E0` |
| Conductor vtable pointer | `10140` | `24204` | `241CC` |

The first slot alone hides the four-byte difference in parameter
stride. Read the pointer at vehicle `+10` and verify the second slot.
A hardcoded Online vtable offset misses TT by `38h` bytes.

### Cross-reference by job

Use these as entry points into the three programs. Roles come from
call order, operands and the [GT4 spec](../engine/gt4r/docs/specs/physics.md).
Some retail entries were placed from the phase sequence where direct
matching missed the routine. A dash marks a missing reliable equivalent.
“Calls” below means a strict match against Online with only the indicated
number of changed direct transfers. “Exact” means all bytes match Online.

| Job | Retail | Online | TT | Evidence or change in TT |
|---|---:|---:|---:|---|
| Race caller | `389B08` | `26CF58` | `33C1C8` | 11 calls |
| Conductor setup | `34D490` | `20FF40` | `2F1878` | Model geometry and clearance pass |
| Slot address | `34C190` | `20EBD0` | `2F04D8` | Exact |
| Vehicle initialization | `363B10` | `2274C0` | `30B0F0` | 3,748 bytes vs 3,132 Online |
| Spec preparation | `3F3B68` | `2B2BF8` | `3A0BF8` | Takes the bike rig |
| Main conversion | `361908` | `2252D8` | `3089F8` | 6,440 bytes vs 5,360 retail and 5,200 Online |
| Axle conversion | `360B60` | `224338` | `3079A0` | Front motion ratio adjusted for rake |
| Race step | `34DB30` | `2106E0` | `2F2140` | 3,808 bytes vs 3,640 retail and 3,664 Online |
| Preparation | `357700` | `21A2D8` | `2FB528` | Per-wheel slope term |
| Time and masses | `3658A0 / 354AC0` | `229D38 / 217660` | `30DBD0 / 2F86F0` | Both exact |
| Aero | `3F3090` | `2B22B8` | `3A0198` | Bike mode can multiply drag by 1.5 |
| Full torque / friction | `34E9A0 / 34EA08` | `211550 / 2115B8` | `2F3030 / 2F3098` | Related curve and condition path |
| Curve interpolation | `359568` | `21C5C8` | `2FD3D0` | Exact with both |
| Tire peak / drift | `357418 / 357690` | `219FE0 / 21A268` | `2FB178 / 2FB458` | Layout-specific angle and velocity inputs |
| Driver dispatch | `349FD0` | `20AE30` | `2EC158` | Retains a separate computer path |
| Pad and pressures | `349418 / 349F48` | `20A690 / 20ADA8` | `2EB7D8 / 2EC048` | Rear pressure selection |
| Bike input and bars | — | — | `2EAFE8 / 2EB130` | Request slew, steering feedback and gyro |
| Wheel steer | `3F7EA8` | `20E2F0` | `2EFBD0` | Front projection uses `2FEB48` |
| Slip ratios | `351778 / 3513F8` | `214410 / 214090` | `2F5F98 / 2F5C18` | Wrapper differs in 5 calls, check callee separately |
| Assists | `3F79A0` | `20DD30` | `2EF510` | Separate driver and speed-limit paths |
| Force phase | `3535B0` | `215FF0` | `2F8158` | Early roll and axes before brakes |
| Active roll / follower | — | — | `2FDF60 / 2FDE48` | See physics section 6 |
| Brake torque | `3511A0` | `213E38` | `2F59C0` | 4 calls, inputs differ |
| Longitudinal force | `3518E8` | `214580` | `2F62C0` | Uses modified curves from `2F6070` |
| Lateral force | `352408` | `215108` | `2F6EF0` | Separate camber thrust |
| Axle / rim speeds | `36D818 / 36E4B8` | `231AF0 / 232878` | `316058 / 316E18` | Scooter path reaches `306CC8` |
| Engine / ordinary gear | `3519B8 / 351DC8` | `2146C0 / 214AC8` | `2F6458 / 2F6860` | Ordinary gear differs in 5 calls |
| Yaw | `352848` | `2154C0` | `2F7428` | 17 calls, receives different side forces |
| Late wheel speed | `35D990` | `220620` | `3031D8` | Can replace front rim speed after the gyro calculation |
| Standstill | `352C90` | `215908` | `2F7870` | Low-speed direct steering state |
| Fall / reset | — | — | `2E57F0 / 2E5670` | Two thresholds, alternate point and timer |
| Road / contact | `344458 / 369888` | `204ED0 / 22DBF8` | `2E5A18 / 311A40` | Single-point branch and two hubs |
| Terrain / spring coordinates | `36A490 / 36A080` | `22E988 / 22E510` | `312918 / 312420` | Width term added to height |
| Wheel solve | `369DE8` | `22E158` | `312010` | 880 bytes vs 608 retail and 792 Online |
| Suspension / attitude | `36A758 / 36B0C8` | `22EC70 / 22F6C0` | `312C40 / 3137C0` | Load, contact state and next roll moment |
| Axes | `36C9F8` | `230CB8` | `315058` | 6 calls against either GT4 |
| Wear | `352EA0` | `215B18` | `2F7C20` | Includes camber in sliding measure |

### GT4 already had some two-wheel code

Retail GT4 supports a layout with two wheels in line. The pinned
[pad logic](../engine/gt4r/src/gt4r/sim/rules_input.cpp#L544) contains
a lean follower at retail `F+65C/660`. The
[attitude code](../engine/gt4r/src/gt4r/sim/rules_body.cpp#L505) uses
a lean term with spin and yaw. The
[steering path](../engine/gt4r/src/gt4r/sim/rules_steer.cpp#L239)
chooses a different wheel angle for kind 1. The retail US car roster
does not provide the TT motorcycle test case.

Online retains many bike-related classes yet its predicate is disabled,
its suspension drops particular retail in-line terms, and its lateral
routine omits camber thrust. See [GT4's Online findings](../engine/gt4r/docs/specs/physics.md#the-releases).
TT actively runs a different controller with a model-derived lean
target, stored moment and separate rider follower. The right reference
varies by subsystem. Retail can explain a design idea even when Online
is closer in memory layout.

## Roads, collisions and opponents

### A native GT4 component checked against TT

[ttground](../tools/ground.cpp) loads each of the TT disc's 42 runway
sections. TT `3841E0` relocates a copy in the R5900 interpreter.
For each point it compares TT `384380` against the GT4 engine's
[RoadGround::query](../engine/gt4r/src/gt4r/sim/ground.cpp#L183)
on the same data. There are no substituted TT calls in this test.
The wrapper and query addresses explain why this was a good first test.

| Function | Retail | Online | TT | Changed direct transfers vs Online, other words equal |
|---|---:|---:|---:|---:|
| Single road wrapper | `395760` | `277188` | `34B3E0` | 3 |
| Four-point wrapper | `3957F0` | `277218` | `34B470` | 3 |
| Runway query | `3E5A30` | `293F90` | `384380` | 1 |
| Body preparation | `3F4B20` | `2B3BF0` | `2E72F0` | 1 |
| Single-player collision | `45BB60` | `2E5238` | `425DE0` | 23 |
| Free Run collision | `45BF20` | `2E5618` | `4261C0` | 19 |

**Zero differences** on hit/miss or the 13 exposed hit fields across
727,549 queries on TT US with `--triangles`. These checks use bit
comparisons for floats. They cover position XYZ, material, flags, two
attributes, normal XYZ, plane, triangle and cluster. There were 715,489
hits spanning 11 materials.

| Query set | Queries | Hits |
|---|---:|---:|
| Grid at recorded height + 2 m | 228 | 222 |
| Grid at absolute height 1,000 m | 228 | 228 |
| Checkpoint middles + 2 m | 6,055 | 5,632 |
| Checkpoint left and right ends + 2 m | 12,110 | 628 |
| Below runway minimum | 42 | 0 |
| Default total | 18,663 | 6,710 |
| Added triangle centroids + 2 m | 708,886 | 708,779 |

**Extra word in the TT answer.** A separate temporary diagnostic
exposed the winning `best` value in
[RoadGround::test_cluster](../engine/gt4r/src/gt4r/sim/ground.cpp#L69)
before point clamping. It agreed bit for bit with TT `+2C` at all
715,489 hits (504,357 distinct values). This is the fraction along the
**current lookup-tree segment**. The tree splits the original cast into
shorter segments. The public `GroundHit` discards the fraction. Triangle
and cluster are halfwords at `+30/+32`. The diagnostic left the pin intact.

The reproducible test also checks this word. `ttground` observes TT
`3848F8`, recording the current segment endpoints from registers 6
and 7 and the cluster from register 8. It checks that cluster against
the native result and recomputes the fraction using the native triangle,
the TT segment and EE arithmetic. Both checks passed on every hit.
This uses TT's intermediate segment as an input, whereas the one-off
diagnostic obtained the winning fraction from GT4's own traversal.

**Why grid height matters.** The earlier [grid survey](FORMATS.md#roads-and-lines)
counted hits within one meter of the stored height. Of the 27 exceptions,
21 have valid but more distant hits and six miss (one Apricot, five New
York). On five entries both query heights hit different triangles (four
Assisi, one Oval), even with very similar heights. A high cast is useful
for diagnosing a bad grid height. For wheel contact use the game's local
query and preserve the selected triangle. The 38 TT/GT4 course filename
matches include zero identical runway sections and just one identical
driving-line file against either reference.

**Collision response.** Road lookup alone establishes selection and
interpolation. The [separate collision tests](specs/opponents.md)
compare the planar solver, 3D model sweep, contact holds, camera kick,
sound levels and penalties. In particular, TT imports three angular
rates and can lift a fallen bike back above its contact plane at
`2E7418` (800 bytes against Online `2B3D18` at 572 and retail
`3F4C18` at 552). For the rider's independent joint impulses and the
return to the saddle see [falls](specs/fall.md).

### Input and assistance

The [controller comparison](specs/controls.md#differences-from-gt4)
maps both GT4 versions to TT. The separate rear channel affects clutch
request, anti-lock feedback and both bank-dependent overrides. A port
can retain Online's handling indicators, compliance filters and
stability shares if it supplies TT's centerline-wheel tags, driver
record and display gates. See the [chained tests](specs/controls.md#verification)
for checks through the end of the force pass.

### Computer control

The [GT4 decision](../engine/gt4r/docs/specs/ai.md#5-the-decision-0x465078)
at `465078` is 6,828 bytes. Online `2D7E78` is 6,940 and TT `4313B8`
is 7,692. Around `4316B0` and `4316E8` TT tests bike layout, reads
vehicle speed and the front surface selector, calls `308058` and uses a
surface coefficient. TT therefore has an explicit bike branch inside
the decision. The suggested-gear routine `4367F8` is much closer to
Online `2DCDA8`, only two direct calls change in 176 bytes (retail
`469E58`). Do not infer identical braking points from the shared
suggestion logic.

The control path also distinguishes a computer driver in grip, steering
and roll. TT has ADLN lines on all 42 courses (8,219 points) plus 211
visual best-line files. The latter are display meshes. The
[driver specification](specs/drivers.md) traces ADLN preparation,
passing and speed planning, the motorcycle command path, and the exact
changes to Online's line handling. TT leaves the pit flag clear even
where the Online reader would set it. The [Tsukuba test](specs/race-validation.md)
replaces all 39,200 decisions, including the player's shadow plan,
and all 29,400 applied opponent commands across two laps.

[Timing and end control](specs/timing.md) retain Online's group pace
mode, which adjusts an entire field around one computer rider. Both
the ordinary and timed finish use the prior running order. TT's
lap callback is again 348 bytes after Online's extension to 476.

## Changes outside vehicle motion

### Rider, model and camera

- Shared RTTI with retail includes `pdiRiderman` bone classes. Online and
  TT both have `BikeGeometry` (vtables `6B8BA8` and `5CE0C0`),
  `DynamDoll::GroundDetector`, `DynamDoll::WallDetector`,
  `GranTurismo4::RiderProfile`, `GranTurismo4::RidingFormProfile`,
  `mRider` and `mRidingForm`. The TT-specific branch is clearer in
  which paths run and which assets are actually present.
- TT `36A428` references `rider/lod/%s`. Online `27DA28` has the
  same path among its strings. TT `379FA8` refers to `FTIRE` and
  `RTIRE`. Use `car/open` with its paint patch for the race body.
  `car/lod` lacks the body. TT uses two model wheel slots, has a
  `CAR4 info+60` rig and needs moving fork, swingarm, bar and rider
  bindings. [Rider-fit checks](RIDER_FIT.md) cover 132 bikes,
  18 complete presets and three detail levels. A fixed 45° forward
  pitch lets the original GT4 solver reach the limb targets. That
  pose is a static reach test.
- TT `3409A0` reads the rig's angular stops at `+2C/+30` and builds
  the steering transform around the rig pivot. It matches Online
  `26FC30` except for 19 direct transfers over 380 bytes. The late
  auxiliary updates `32F518/32EF68` correspond to Online
  `25D468/25CDC8`. TT passes an area starting at `B+A10` and uses
  a `1D80` stride in the update loop. `ttdiff --rider` executes both.
  The [riding specification](specs/rider.md) pairs the record and
  joint functions with Online and retail. TT changes the neutral arm
  axis, shank bias, head limits and the order of rotations. Its native
  seated solver matched all 20 bones over 6,850 Fuji solves. The
  [four-bike race](specs/race-validation.md) also exercised 19,600
  reduced updates that carried the previous pose into the new frame.
  Online already includes the [11-body detached rider](specs/fall.md#gt4-comparison).
  TT and Online share the segment, joint and impact calculations.
- The view follower `2E7068` is 596 bytes, as in Online `2063D8`,
  versus 340 in retail `345658`. RTTI includes `CameraSys::CameraFollow`,
  `CameraOnBoard` and `CameraRideOn`. Screen lean alone cannot isolate
  the camera transform from the bike's bank or rider head motion.

### Data, scripts and HUD

| Evidence | What to preserve or change |
|---|---|
| `100650` references `/tt.vol`. `108ED0` and `109A98` use `projects-tt` and `/projects-tt/GT4Application`. Online `1060F8/106CC0` use `projects`. | Preserve the paged volume reader. Supply the TT disc identity and mount paths. The survey indexes 7,088 paths. |
| `40B1F0` refers to `TT_US2630`. `40AF60` refers to `RIDER_EQUIPMENT`, `RIDER_SET` and `RIDER_SET_ASSIGN`. | Of 55 TT tables, 46 share a name and width with either GT4. Four are additions including two localized equipment tables. Five change width. See [SpecDB](FORMATS.md#specdb-specdbtt_us2630). |
| `CHASSIS` grows from 37 to 117 bytes. `GEAR` 45→49, `SUSPENSION` 111→115, `GENERIC_CAR` 24→27, `RACE` 151→154. | Skip the 80-byte geometry prefix only when reading the shared chassis tail. Preserve TT fields for setup. A shared width elsewhere does not prove identical values or units. |
| `139228` exposes `buildGearRatioData` and roller-weight methods. `14BD18` exposes riding forms. `16E168` and `1715A8` bind rider and riding form. `190718` includes `setupRider` and model steering. | Distinguish script bindings from the native routines implementing the simulation. Online also contains rider and model bindings. The [TT setup](specs/setup.md) reproduces all 55 computed gearboxes and eight scooter variators. |
| TT has 46 version 5 and 65 version 7 scripts, retail 488 and 0, Online 50 and 557. | GT4 Online's VM reads all 111 supported TT files and all 21 main entry points. Five legacy scripts are skipped. 109 isolated top levels finish, 51 of those with stand-ins. Dialog and world initialization still fail on some paths. |
| TT and Online both have `RaceTTCombinationMeter`, `RaceTTCenterMeter`, `RaceTTShiftPositionDisplay`, `RaceTTSimpleMeter` and `DynamicsConductorTTChallenge`. | Preserve TT display inputs and test shifts, speed and tachometer timing. Type names and 15 readable strobe movies alone cannot verify HUD behavior. |

### Sound, progress, replay and network

- TT `3473C8` references `motosound`. The Online counterpart `273170`
  contains motorcycle and car sound names. `42DC78` and `42E230`
  reference `sound_tt`. TT has 295 readable engine banks including
  road noise, 34 instrument banks and the same families of indexes and
  streams. The [local audio patch](../tools/audio.patch) adds the
  motorcycle gain columns, shift and fall fade, TT squeal, counted
  impacts and riding-state routing to the shared player. The
  [sound index patch](../tools/sound_index.patch) restores both groups
  missing from GT4R's reader and the separate cue volume column.
  TT and Online already agree on the 29 groups and on Challenge
  playback. The [music checks](specs/presentation.md#music-requests)
  compare actual selections and levels. See also
  [sound and recorded runs](FORMATS.md#sound-and-recorded-runs).
- TT has 28 recovered names absent from Online, including
  `GranTurismo4::StatusTT` (vtable `5D9010`), `UserProfileTT`
  (`5D92A0`) and four-entry profile sets for rider and riding form.
  The **individual** rider and riding-form types are shared. Several
  manager types appear under `GranTurismo4` here versus `PDIEXT`
  in Online, and compiler-local names also differ. Counting every
  new name as a new system would overstate the change.
- The 80 license recordings include 40 US clips. The 64-byte `Serialize`
  header has version 5 as in Online. There are 25 demo bundles. Compare
  the [controller and playback paths](specs/recording.md#original-demonstrations)
  for direct evidence from all 40 US lessons and 15 title rides.
  [PS2 card interchange](SAVE_EDITOR.md#edit-a-ps2-memory-card) covers
  the rider and garage. Replay Theater uses [native recordings](GAME.md#native-replays-and-ghosts).
- Among the 88 Online names absent in TT are `DynamicsConductorBattleMP`,
  `RaceBattleT<6>`, `RaceInputLan`, `RaceLanBattle`, `RaceNetBattle`,
  `RaceNetSinglePlayer` and `mNetFileManager`. TT retains
  `RaceBattleT<2>` and `DynamicsConductorBattle2P`, and has
  `mNetConfDummy` instead of Online's `mNetConfPS2`. This narrows
  the likely race-mode differences. It does not prove absence of every
  network routine. The six-slot allocation is not a player-count test.

## Reproduce the comparison

Use a local checkout with both dependencies initialized. Supply private
**flat loaded programs** starting at `100000`, ending as listed above,
or 32 MiB EE memory images with the program at that address. The
comparator checks the size and text CRC and reads only the needed
range. Use an image from early in program startup to minimize changes
to mutable data. The static comparison runs entirely offline.

```sh
python3 -I tools/compare_programs.py us "$GT4_US_IMAGE" "$TT_IMAGE"
python3 -I tools/compare_programs.py beta "$GT4_ONLINE_IMAGE" "$TT_IMAGE"
work=$(mktemp -d)
python3 -I tools/compare_programs.py beta "$GT4_ONLINE_IMAGE" "$TT_IMAGE" --pairs > "$work/pairs.txt"
```

`--pairs` adds the address table after the summary. `changed_jumps`
is zero for exact code, a positive count for relocated direct transfers
only, and a dash for other differences. The helper uses the pinned
mapper in memory. It writes no program files or listings.

To restrict the comparison to code that ran, add `--profile` to
`ttdiff`. Use one report per series, containing the usual results and
the appended `pc,hits` table. Given the four raw files for each named
series in `RAM_DIR`, run the following with a fresh output directory.

```sh
out=$(mktemp -d)
for n in right left coast hbrake scoot
do
    build/ttdiff --profile --series "$RAM_DIR/$n"[0-3].ram > "$out/$n.profile"
done
python3 -I tools/compare_programs.py us "$GT4_US_IMAGE" "$TT_IMAGE" --profile "$out"/*.profile
python3 -I tools/compare_programs.py beta "$GT4_ONLINE_IMAGE" "$TT_IMAGE" --profile "$out"/*.profile
```

For the underlying references and RTTI, extract the flat TT program
directly from the US disc. The pinned analyzer uses an optional
Rabbitizer installation for R5900 instruction display.

```sh
work=$(mktemp -d)
build/ttunpack --program "$TTR_DISC" "$work/tt.img"
python3 -I engine/gt3r/tools/re/analyze.py "$work/tt.img" "$work/tt" --text-end 0x57866c
```

Check `functions.tsv`, `callgraph.tsv`, `rtti_classes.tsv` and
`strings.tsv` together, then inspect the branches and data used by
each proposed pair. For run-time validation follow the
[Free Run procedure](specs/physics.md#9-checking-the-original-step)
and [road query commands](RESEARCH.md#compare-the-programs-and-road-queries).
Keep the inputs and output directory outside Git.
