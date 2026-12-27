# From the starting grid to the result

**TT can disagree with the port even when each vehicle equation passes.**
GT4 Online already has the class grip table, the Challenge timer and
the moving course objects. The TT callers choose which tables to fill,
which bikes to judge and which state to read. The strongest test starts
both games' race logic from the same choices and compares each step.

Here “both” means TT's US executable in a local instruction runner and
the native Tourist Trophy R-Spec session. GT4 Online is the baseline for reading
the code. The running reference is always TT. See the
[program map](program-map.md) for pairing limits.

## What changes from Online

Addresses are hexadecimal, with the Online address first. A shared
method can still have different callers, offsets or virtual targets.

| Online → TT | What to preserve |
|---|---|
| `20FF40 → 2F1878`, `2106E0 → 2F2140` | Rebuild the race, place the entries, then run the whole field. A reset must also rebind the bike collision points. |
| `215FA8 → 2F8110` | Identical. Replace zeros in the four automatic grip bytes with 20 for Single Player and Free Run. Apply only on the paths that actually call it. |
| `208988 → 2E95B8` | Release the rolling Single Player start. The waiting clock and the player's temporary driver are independent. |
| `2DB990 → 435280`, `2DCA38 → 436470` | Shared driver preparation, different traffic dispatch. TT's normal layout takes the early return. Keep the original line choice. |
| `229E88 → 30DD18`, `2B46A8 → 3A26F8` | Compare adjusted lap count, then finish state and station. Free Practice has its own stable fastest-lap sort. |
| `2B5A90 → 3A3B50`, `2B5DA0 → 3A3E50` | The lap handler runs before the judge. The judge reads the previous order before the next sort. |
| `2B7298 → 3A5358` | TT checks a motorcycle fall, holds the human fall counter and stops counting a continuous lead on a fall. |
| `2B7C80 → 3A5A78`, `2B6F88 → 3A5048` | The lead counter moves from `C+2414E` to `C+24116`. The result writer retains Online's control flow. |
| `1FAC90 → 2E0B98` | The course-object pass survives. Its inputs must be TT's committed positions and dimensions. It runs after the conductor. |

## Choosing the starting field

The player's chosen machine affects **which opponents appear**, their
colors and their race numbers. [Grid selection](../../src/tt/race_grid.cpp)
runs before the [Arcade](../../src/game/route.cpp) or
[career](../../src/game/career.cpp) preparation hands the field to
the simulation. Entry number stays attached to a rider when starting
or finishing order changes.

| TT | Online | What reaches the next call |
|---|---|---|
| `37A958`, `36E990`, `3493E8` | `28A708`, `282248`, `275190` | Arcade, GT mode and a fresh championship pass slot zero as the player's entry to virtual slot 16. |
| `370788 → 3704E8` | `283130 → 282E90` | Build the list of opponent slots. Mark rows matching the player's `GENERIC_CAR` used. Sample the entire pool, then scan forward and wrap for the first unused row. Once all are used, keep the sampled row. This also handles a one-make event. |
| `3CB2D0`, `3CAF78` | `2C8908`, `2C85B0` | Use GT4R's [color comparison and draw](../../engine/gt4r/src/gt4r/sim/ai/entrant.cpp). A fixed color, including the player's, affects every subsequent choice. `40D380 → 410930` reads bit one of `GENERIC_CAR+14`. Online `3051B0 → 3085F0` reads `+12`. Reading Online's byte on TT changes 86 of 132 candidate counts. See the [build overlay](../../tools/course.patch). |
| `3CB420` | `2C8A58` | Draw missing numbers for the opponents from 5 through 99. Keep drawing if the number is taken. The race word at `584580` starts at `12345678` (hex) and advances across all three draws, including rejected numbers. |
| `388088`, `388190` | `297C70`, `297D78` | Training uses the selected rider first, then the fixed rows in file order. Missing opponent paints become zero. TT `114AE8` assigns zero to the Challenge player. The 92 selectable Challenges have eight solo grids, 68 with one rival and 16 with two. No draw occurs here. |

`10CB30 → 10C100` can replace opponents with explicit menu choices
after a draw. `3493E8` saves opponent equipment for a series.
`3494A8` and `3495C8` copy it back, corresponding to Online `275250`
and `275370`. **Next Race** retains the live equipment and numbers.
**Resume** rebuilds the [saved field](awards.md#suspended-championships)
from bikes, paint and points. It copies the player's garage number
and leaves temporary rival numbers unassigned without another draw.
The native reader still validates the optional `plates` line from
older files. Only the garage number applies after loading.

`ttsession DISC ts1.bin 0 --boundary event-grid` uses four entry
allocations from the local capture. It gives TT the raw pool file,
player and initial random word. It checks all 132 paint counts,
1,696 draws (eight starts for 132 Arcade rows and 80 race rounds),
and 132 training events. The 5,608 entries agreed on bike, paint and
number. The final generator words agreed too. This isolates the draw.
It doesn't test how the menus choose the event or exercise every
original eligibility filter. The [disc-only test](../../tests/test_tour.cpp)
retains the Tsukuba, one-make and player-number collision cases.

## Event Preview

`race_view` is a live race. The TT Mode script saves the course page
and runs `SetupRidersForPreview`, assigning the enemy outfits from
slot zero. The dispatcher at `107A90` reaches `109F20 → 109DC0`
(Online `107148 → 106FE8`). It creates `RaceArcadeDemoInformation`
and `RaceArcadeDemo`. The following choices matter.

- `339990` (Online `26A718`) sees no player equipment at `+2D0`.
  `339A00` (Online `26A788`) calls slot 16 with the entire grid
  available and no excluded model. Paint and number assignment begin
  at zero, including the subject. `3760D8 → 376120` puts slot zero
  at the back. [Event equipment](setup.md#event-equipment) applies
  to every bike. The additional grid test covers all 92 race and
  championship rows at eight seeds, 736 draws and 2,752 bikes. Models,
  paints, plates, places and the final random state agreed.
- Each entry keeps the control defaults from `369180 → 369150`.
  `109DC0` skips the player preference copy at `10AF68` and the
  condition override at `10C4E8`. Mode 4 retains the initial condition
  from `3691F8 → 2E45F8`. All bikes use the computer driver.
- `2FBA68 → 2F03E8` arms `C+20A44` with 181 at the slot-zero finish.
  `2F2FC4 → 2F0428` counts the finish tick itself and posts event 1
  through `36C908` when the counter runs out. The other bikes continue
  for the intervening 180 steps. This path has no title demo timeout
  or recorded cursor. See [Preview controls](recording.md#preview-controls).
- The desktop returns to the saved page. It neither starts a scored
  round nor adds mileage. The [application test](../../tests/test_game.py)
  enters New York with manual shift, Pro, active steering and strict
  judgment enabled, checks the preview settings and compares the rider
  file across the visit. The diary advances on the menu route. Watching
  the whole race or exiting early left identical rider files.

Use `ttsession DISC ts1.bin 22000 --view-event EVENT`. The fixture keeps
Tsukuba's course, loaded scene storage and rider dimensions and forms.
It gives the original constructor fresh entry options, the selected
race row, pool and model data. The native side chooses its own grid and
equipment from the same seed. Both run to the original return signal.
The comparison includes initial placement and every intervening state.

| Event | Slot zero finish tick | Time in ms | Return tick | Bike states compared |
|---|---:|---:|---:|---:|
| `tt_classic_0302` | 13,489 | 222,116 | 13,669 | 54,680 |
| `tt_125_comp_0301` | 20,761 | 343,362 | 20,941 | 83,768 |
| `tt_ss_600_0501` | 19,971 | 330,295 | 20,151 | 80,608 |

All 219,056 compared states agreed. These are staged race comparisons.
The separate New York desktop run reached the course page after 23,991
steps. Its time is a native regression, independent of the Tsukuba
reference. The checks leave the original scene loader and the selection
of the outfits by the menu outside the step comparison.

## Starting from the garage

[The comparison harness](../../tools/standalone.cpp) recognizes
`RaceGTmode` (`5D2098`) separately from `RaceArcadeSingle` (`5CB218`)
even though both dispatch through the same conductor. The US
`eve4` capture is the loaded Street Machine Cup stage 1 quick menu at
Grand Valley East. The selected motorcycle is a Forza Z in color 4,
facing a TZR250SPR in color 0 with number 42. `eve5` has already
released the loaded course. Use the earlier state.

The event controller (Online `10F718`, TT `10E488`) follows its own
Start path at `10E698..10E710`. Keep the chosen field. Apply the
player's garage condition, controls and transmission. `434F20`
(Online `2DB630`) uses the course label and the output of `10C250`.
`10C2B8` (Online `10D600`) copies its 64 bytes to manager `+20`.
These bytes were zero on the Forza run. Apply the 48-byte riding form
through `10C8F8` and reinitialize the original conductor in mode zero.
The host constructs both motorcycles from their database rows and
the garage settings. It reads the same entrant choices, starting
places and form. It does not copy the original physics state.

The [session test](../../tests/test_session.py) exercises a fall and
remount over 6,000 steps. It then supplies [generated pad packets](../../tests/test_ride.cpp)
to a fresh start. The three laps end at tick 19,954 with the player
second in 329,888 ms and a 108,900 ms best lap. Both schedulers agree
on 39,910 rider states and 299,325 states of 15 objects through this
crossing. Neither machine collides. The [desktop route](../../tests/test_game.py)
checks every steering, accelerator, brake and flag sample through
dismissal of the results and takes the result back to the course page.

| Point on this input sequence | Tick | A-Spec metres |
|---|---:|---:|
| Finish, both riders classified | 19,954 | 8,991 |
| Last replay input | 20,433 | |
| End of live simulation for this results screen | 20,518 | 9,281 |

The test runs both conductors for the 564 further ticks observed in
the desktop menu, including the two Cross samples. All 41,038 rider
and 307,785 object states agree through this point. The original
[distance getter](awards.md#calendar-and-mileage) matches at both
ends of the interval. The test checks the simulation for the same
inputs and duration. It does not measure how long a player leaves
the original results page open.

## Championship qualifying

`tt_ride_test DISC classic_qualify qualifying.pad` generates controller
input for the Classic round at Tsukuba. Run `ttsession DISC ts1.bin 10668
--qualify-event tt_classic_0302 --inputs qualifying.pad`. As in the
[scored event](awards.md#distance-and-condition), reuse the loaded course
and four slots, draw the field and supply a fresh player motorcycle.
Stage the Practice class and conductor in the championship caller at
`111904`. The original executable and the port each construct their
own bikes and simulate the approach to the line and two laps on the clock.

The first mismatch was tire state at launch when the port discarded
the round settings. Keeping the whole round exposed a second issue at
tick 1. [Practice skips the race pace adjustment](drivers.md#profile-construction-and-planning).
After both changes, 42,676 bike states match. The first of seven contact
ticks is 3,092. The player records 80,294 ms and 4,652 A-Spec metres.
`305C78` and `348EB8` agree on the four best times and starting places
4, 3, 1, 2 in entry order. The round remains open. The test also checks
the 125 and 600 classes for 1,200 ticks each with no timed lap. The
[desktop check](../../tests/test_game.py) covers the menu return without
a lap. The timed comparison ends at the grid assignment.

Qualifying also samples the current riding form. Both the race
(Online `112EEC`, TT `1116C4`) and qualifying (Online `113150`,
TT `111928`) call `10DB88` / `10C8F8` before handing off to the
conductor. This copies 48 bytes from game state `+184` to the first
entry at `+11D0`. A selection made in the quick menu can therefore
replace what was loaded for the grid. [The desktop route](../../src/game/route.cpp)
refreshes that form before making the Practice copy. In the TMAX Cup
test, the player changes rear preload to 7 on Set B and selects Form B
in the quick menu. Qualifying, the returning grid and the race all use
preload 7, −2° roll and a seat shift of 0.008 m. The loaded grid had
preload 6, 9° roll and zero shift.

## Independent sessions

[ttsession](../../tools/standalone.cpp) reads the event, course, grid,
riding form, relevant options, initial random word and controller samples.
It reads the [specified equipment](setup.md#event-equipment) from the
disc, builds the road and driver data and
starts [Session](../../src/tt/race_session.cpp) through the same
[RidePlan](../../src/tt/ride_log.cpp) used in the game. The native side
receives no original bike, contact, rank or driver memory. The reference
starts from a private copy of a loaded scene. It runs `2F1878`,
rebinds the active seats and detail flags (`33AAAC → 36A428`), runs the
height and pose initializers (`3CC950` and `345630`), reattaches the
scene points through `3445D0` as in `33AB34–33ABB4` and
runs `2F2140` for each tick. It uses the existing rider rotation support
and returns zero for the hardware timer and single-thread ID. No native
motion phases replace reference calls.

* At initialization compare each 4,456-byte parameter block after
  pointer relocation and the collision point data. Count this initial
  state once per slot.
* Every step compare all 2,316 bike bytes at `B+104`, driver bytes
  `00–E3`, view, feedback bytes `0–3`, the written profile ranges and
  defined hull vectors. Omit allocator residue, unrelated pointers and
  padding. Compare both clocks, approach flag, slot order and shared
  random seed. License and Challenge add object count, lead counter,
  final result and recorded time.
* Compare the active pose buffer and every position and quaternion for
  20 joints per rider, including detached frames. Compare the seed,
  mode, fall style and reach fields, then the seated pose, road hint
  and velocity on riding ticks. A reset clears the reference seat count.
  Skipping the scene attachment silently bypasses `32EF68` on the
  original side. Check the seat count too. For [J-5](physics.md#the-second-fuji-slalom)
  this means comparing two complete poses for one bike, including both
  active buffers and the rear rider's independent seed.
* The native scheduler, controls, CPU, forces, wheel contact, collisions,
  reset, timing and judge all run here. Ordinary single-player comparisons end
  at the finish or the step budget. [Extended runs](#after-the-verdict)
  also check the motion behind the test result. Battle keeps
  stepping after both finish. The [Battle check](timing.md#battle-finishes-and-the-live-result)
  runs the original finish and row callbacks, with movie restart stubbed.
  It does
  not compare rendered pixels, the sound mix, every memory location,
  career storage or every detached body segment. The earlier
  [substitution test](race-validation.md) compares a larger memory
  block with more shared implementation.

### First divergences that mattered

1. `3058E8` copies six class tables. `2F8110` then supplies the defaults
   on the applicable modes. Supplying a preinitialized conductor in a
   unit test hid the missing call. All 380 US event rows have zeros in
   the grip column. The fix changes automatic control only.
2. `2E93E8` positions the grid relative to the player. `30B9CC` uses
   the original half-turn and nose offset. A small error in that offset
   changes the interpolated finish time. The rolling Tsukuba race drops
   the waiting flag at step 156. Free Run keeps counting time through
   its own 180-step handover.
3. `2F0B38 → 40FE90` reads the course experience flag. The driver also
   consumes a zero-entry fallback in the conversion to its profile.
   Free Run consumes two extra random draws for its ghost. Both affect
   later state even when the rider initially appears stationary.
4. `3A48C0 → 305BE8 → 30BEE0` uses integer km/h times EE word
   `3E8E38E3` for the opponent. Host division by 3.6 rounds differently.
   The nominal 100% pace path gives `3F7FFFFE` on the FTR opponent's
   first step. Skipping that path gives a different simulation.
5. The [recovery path](recovery.md) reproduces all 7,909 tested
   relocations. The race tests below also run the preceding fall,
   countdown, relocation and subsequent control without a state reload.

## Course objects

The disc supplies the GDGT kinds, hulls and models. The runway has
both a common list and optional exercise placements. TT binds the
list at `2CE674–2CE730`. After `2E0928` clears it, `34B7E0` loads
the common placements first, then the section at `course+B8`.
`2E09A8 → 2E0A88` inserts each at the head. Traverse in reverse
placement order even when several objects touch one rider.

[CourseObjects](../../src/tt/course_objects.cpp) shares GT4R's loader,
body records and renderer. Three details matter for the race result.

1. **Placement.** Online `1F8348` and TT `2DE250` sample the road
   from a metre above the placement. For a moving object TT aligns
   the matrix, extracts angles and recomputes the matrix before
   lowering the first hull vertex onto the plane. In the zero-axis
   branch of `2DDDA8` the write at `2DDEE8` puts a one in the X
   component of the third column as well as its Z component. With
   zero initial angles all twelve N-1 cones acquire a yaw of about
   −45°. The same write appears at Online `1F7FE0` and in a targeted
   Retail check at `3E23A8`. This behavior predates TT.
2. **Motion.** The race caller reaches `2CEE58 → 2E0B98` (Online
   `1FAC90`) after the conductor, with step word `3C888888`. Using
   ordinary host `1.f/60` rounds up one bit. `2DE668` integrates
   the three stages in order. `2DE210 → 2E0040 → 2E0260` checks
   walls belonging to the previous triangle before `2DE538` updates
   the road sample. `2DF288 / 2DF380` handle the hull against the
   road. Three settled vertices let the object sleep.
3. **Bike contact.** `2E0C60` constructs five planes from the
   committed rider's pose and dimensions. `2DF788` visits eligible
   bikes and hull vertices in order. The first enclosed point wins.
   `2DFA28 → 2DFF10` reverses the dot product operands for the
   depth calculation and keeps the earlier face on a tie. The
   rotational response uses 1.5 times the road moments. `2DF9AC`
   calls `2F4CF0` once with kind 2, part 9 and the **signed**
   impulse. Replacing those calls with the largest magnitude per bike
   loses their order and sign.

**One missed cast affects a moving object.** `384380` can fail without
writing its output plane. `2DE538` sets the triangle to `FFFFFFFF` and
still copies four stack words. `2DE250` tests the fixed flag and uses
those words for a moving object even on failure. The same unchecked
use follows Online `1F841C` and Retail `3E27E4`. At Deep Forest,
section 0, zero-based placement 16, those words are the preceding
plane's X normal and the first three sin/cos outputs left by
`2E0488 → 2DE030`. Both calls use the area at offsets −`54` through
−`48` from the caller's stack pointer. The native code keeps those
values explicitly during placement. It puts the cone at Y ≈ −1,166.81
metres, far below its file position of 36.177. A fallback to the
file height would put an extra obstacle on screen.

The [object checks](../../tools/tt_object_checks.cpp) compare the
active list, kind, pose, linear and angular velocities, road triangle,
valid plane, accumulated impulse, spent byte and hull contacts. The
report check compares the originating placement held in `s0`, rider,
part and raw impulse for each call. It runs in both isolated cases
and [full races](../../tools/standalone.cpp).

- `ttground DISC PROGRAM --objects` uses the loaded US program and
  [all 42 courses](../../tests/test_ground.py). There are 380 common
  and 562 section-specific placements. Of those 942, 341 are fixed
  and 601 can move. Fifty-seven initial casts miss, including the
  one moving cone above. All 77 nonempty layouts agreed at startup
  and for 60 steps without riders, or 80,825 states including
  common placements repeated in individual sections. For a failed
  cast the comparison checks the sentinel and actual resulting
  pose. It skips the unused raw plane.
- `ttsession DISC START 0 --boundary course-objects` stages four
  approaches at each of 18 Tsukuba and 34 Laguna Seca placements
  with two rider boxes. It then lets the objects move for 240 ticks
  per case. The [two starts](../../tests/test_session.py) give
  49,920 ticks, 1,426,177 active states including setup, 275 reports,
  42 cases where rider two struck the same object after rider one,
  297 wall responses and three removals. All matched. These tests
  control the bikes' poses and leave the object's response free.
- The N-1 overrun instead drives a complete license session. The
  [replay test](../../tests/test_ride.cpp) saves immediately after
  the impact, restores the verdict and motion through 61 more steps
  and resets to the unstruck gate.

## Judging and handover

`311D10` supplies a pit count at `F+649` and off-course count at
`F+648`. In `3064D8` a full pit excursion in License immediately sets
the same violation as ordinary course departure. A two-wheel departure
needs 30 ticks for a paved License test and 60 in Challenge. Strict
judgment makes the first qualifying tick sufficient. `3A5358` checks
the wrong-way counter (300), off-course bit, separate restricted-zone
bit, then contact or fall. An already finished rider retains the ruling.
See [race_judge.cpp](../../src/tt/race_judge.cpp).

For an exercise with a pylon target, `306A10` counts each
[object callback](#course-objects) up to the limit. With no target,
an immediate violation sets bit 0 of `F+4D3` instead. Both take effect
on the next judging pass. N-1 with full throttle gives **one** callback
at step 1,583, zero counted pylons and disqualification at 1,584
(26,383 ms). The [comparison](../../tests/test_session.py) follows
both runs up to those boundaries, including 19,020 object states
through the longer run. A second impact inferred from the earlier
port's hit counter was absent from TT.

In a pursuit `3A5358` counts completed ticks in first using `F+4CF`
before the sort. `3A5A78` returns −1 for no lead, otherwise the limit
minus the whole seconds held. On expiry `3A567C` supplies
`(race_clock+50)/3 − start_ms`. A lap finish takes a different path.
`3A3B50` calls `3A5048` with the interpolated time since the start,
then writes the absolute gate time at `F+630`. Intermediate laps keep
the start stamp. A CPU finisher changes driver and returns before
reporting a player result. It cannot disqualify the player by finishing.

At the last line the existing lead can be as short as one tick. A zero
counter gives a miss even if the incoming place is first. The judge runs
after the line handler and so cannot credit that tick retroactively.
`R+88` uses −2 pending, −1 disqualification, 0 miss, 1 for zero time
and 2/3/4 for gold/silver/bronze thresholds. `R+8C` is 359,999,999 on
disqualification or a failed pursuit. A timed target miss retains the
actual time. Keep the elapsed ride time separate from this record.
`114BB4` reads the positive result to grant a Challenge victory. Ranking
can still change after that decision. See [result writers](awards.md).

### Pursuit display checks

The judge reads the previous rank. The [board](presentation.md#challenge-board)
then reads the published rank and the judge's counter. An FTR pursuit
ends on step 6,368 with the 600th lead tick, a win at 105,166 ms and a
board reading `L1P2 00`. The second ride wins at the line in 149,132 ms
with 201 lead ticks. Neither the displayed position nor a rounded
on-screen gap is a substitute for the counter.

`ttsession --from-preview --boundary challenge-board` drives 11,975
frames through the original display calls, including 174 changes, 202
tones and all five display masks. The [driven comparisons](../../tests/test_session.py)
also take the split from the original time event at `3587E0`, call
`38CEE0`, `38CD20` and `365DE0` on the original state, and compare the
text, color flag, fade and sound IDs on every step. The two rides agree
for 6,368 and 9,006 steps with 17 and 12 tones. This isolates the board
from the rest of the display update, including the penalty panel.
The [audio test](../../tests/test_audio.cpp) checks both channels of
all six bank effects with music and motor sound silent.

### After the verdict

The live [test result](timing.md#license-and-challenge-results) now
runs alongside the simulation. `ttsession` can continue the two
schedulers past the decision. These cases check the player's 5 and
10 messages as well as the previously compared physics, rider,
judge, controls and clock fields. Recorded length excludes the
countdown. The recording and lap columns describe the native writer.
The board comparison separately checks TT's original hold count.

| Input and `--boundary` | Riding steps | Decision | Recorded | End of best lap |
|---|---:|---:|---:|---:|
| `ln1run3`, `test-n1` | 2,680 | 1,696 | 2,176 | 1,696 |
| `charef7`, `test-foul` | 925 | 420 | 900 | — |
| `charef7`, `test-lead-win` | 566 | 61 | 541 | 61 |
| `charef7`, `test-line-miss` | 595 | 61 | 595, still open | — |

All four agree through the last step. Only `test-n1` restores the
solo starting index initialized by `372DA4`. The captured index is
invalid. This is a staged N-1 start, with 479 held ticks, accelerator
through input 1,900 and brake thereafter. Its gold time of 28.266
differs from the 28.066 desktop ride. The three FTR checks use
`--from-preview`. Neutral input gives the 6.983 foul. The lead and
line cases stage the same nearby boundary on both sides.

Two additional callers matter after judgment.

* `3A0600` (Online `2B2628`) selects the stopped driver at `3A07C0`.
  With `F+487 = 8`, `430EB8 → 2E6F50` leads to `431078` instead of
  ordinary line following. Clear pedals, center steering and leave
  the AI station alone. The CVT still has its clutch path. Missing
  this branch produced throttle three steps after the staged N-1
  stop. See [the driver](../../src/tt/bike_driver.cpp).
* The disqualified FTR stays detached long enough to reach the
  [get-up hold](fall.md#end-of-recovery-motion). Previously that
  pose drifted starting at step 711.

### Three-rider Challenges

Of 92 selectable US Challenges, eight are solo, 68 have one rival and
16 have two. The last group is still a timed pursuit. `305B18` stores
`RACE[3E] − 1` into `C+23920`, the number of opponents. `3A5110`
switches to grading by place only at **three opponents**. Being ahead of
one of two rivals earns no lead time. On a win or miss, the handover
changes the drivers of both rivals.

A rival can also cost the player the test without touching the player.
The [bike hit callback](opponents.md#motorcycle-contact-in-three-dimensions) `2F4CF0` arms each
involved bike's `F+6A0` for 300 ticks. `2E57F0` sees a fall with that
timer still positive and the field signals bit 0 of the **player's**
`F+4D3`. The judge reports Contact. There is no check for the identity of
the other rider. The decrement precedes the fall check. Entering the tick
with two counts left is enough. With one left, the rival rejoins.

The [start sweep](../../tests/test_ride.cpp) builds each grid and fits
its bikes, then checks the start and control transfer for all 92 events.
`30BEE0` converts the requested rolling speed. `30AE6C` then caps the
result at the fitted bike's `P+101C`. This matters for the RG250 rival
at Suzuka West. In every three-bike start the first sample after
handover has `F+464=3F7FFFFE` on both rivals.

The [continuous comparison](../../tests/test_session.py) uses the TZ250
at Tsukuba, row 4415. The rivals start 140 and 50 metres ahead at
80 km/h. This is a **staged** start. [The probe](../../tools/standalone.cpp)
keeps the loaded course from a four-rider Single capture, installs the
three disc entries and models with TT's own loaders, then invokes both
initializers. The schedulers run independently with the same stick and
pressure samples. A two-lap ride takes 8,107 ticks and ends third at
2'13.256. All three finish. Both judges return 0 and store 359,999,999.
A second set of inputs passes both rivals and finishes in 2'01.689.
The player has led for 453 ticks, so the line decides the win. Both
judges return 2 and release both rivals. The 22,239 bike states match
without a collision or fall. The different lines and braking points
are choices made by a test rider on a copy. The race receives only
the pad inputs. These comparisons start from the staged grid and
exclude menu launch.

Nine separate boundary checks supply a prior place and lead count or
dispatch a pair of rival hits. They exercise the 600th tick, loss of the
lead, a one-tick lead at the line, two misses, contact alone and three
fall cases including the last two countdown values. The hit cases inject
the two reports directly and the fall cases set the initial roll. They
test the response to a collision, independent of the contact search.

### Grand Valley signal tests

The Online race start and course callbacks carry over. TT `33A424`
(Online `26AFA0` function) stores a fresh draw on **each** live start,
including Retry. `4B2AC8` adds the free-running timer to a program
draw from `773E60`. The desktop uses a separate Online-style generator
initialized by the `5357E8` seed and a host clock. Its inputs differ
from console wall time. A repeat is possible. Replays read the saved
byte, even when zero. A ghost must match the three or five visible bits.

License slot 28 calls `3A34D8` after menu race selection. For judge kind
9, `3A4BD8` copies the low byte of entry `+1178` to `C+20A36`.
`3A4C20` tests bit *i* (Online `2B6B18`, `2B6B60`). When both wheels
agree, zero accepts lane `40` and one accepts `80`. The judge uses the
preceding sector. Rejoin uses line 6 before a sign, then 2 or 1.

The display has a separate lifetime. `34A7D0` resets sixteen signed
bytes at course `+C0` to −1. TT `33D7A4` (Online `26E030` function)
reads the viewed station through `2E5E70`. `34B0D8 → 5557F8` counts
markers strictly behind it. Only the last passed sign lights on that
step. It stays lit when the bike reverses. `34BEC8` answers the
scenery script's integer query zero. The floating-point query with
the same ID belongs to spectators. The port calls the course models
for blank, left and right and saves their state across replay seeks.

`ttsession DISC ts1.bin 0 --boundary license-signs` stages both course
lists and checks the original input and display blocks. The 1,024
control combinations, 4,096 bit reads and 34,816 callback answers
agree. The [ride test](../../tests/test_ride.cpp) checks all 270 model
combinations, all 40 playable routes and rewind. The generated guide
uses the fixed practice pattern `0A`. TT reads the demonstration
pattern from record `+B1C`. [Recorded rides](recording.md#original-demonstrations)
carry the actual pattern the game has selected at entry `+1178`.

## Repeatable checks

Set `TTR_DISC` to the US disc. The other variables name private
directories of uncompressed 32 MiB EE RAM fixtures. Each fixture
provides a loaded scene. The reporter resets the simulation before use.
The sound stream test also uses `ts1.iop.ram` (2 MiB).

```sh
cmake --build build --target ttsession tttrace tt_ride_test -j 6
python3 tests/test_session.py -v
build/ttsession "$TTR_DISC" "$START_RAM" 1200
```

| Fixture and input | Native versus original outcome |
|---|---|
| `TTR_LAPS/ts1.ram`, `laps1.csv`, `--follow` | A test-only rider uses the second lap of CPU 1 as a route. Both sessions receive identical live pad bytes. Four finishers, two player laps, 197,700 ms, 12,018 ticks and 48,076 slot states agreed. |
| `TTR_LAPS/timed2.pad` with the same start or `TTR_LIVE/tsB.ram`, `--inputs` | 12,101 ticks and 48,408 slot states per start. One fall and one return for `ts1`. Ten falls and nine returns for `tsB`, including two rider strikes on walls that caused falls. Three finishers in each. Recorded controls run open loop. The player misses the finish under the default arithmetic. [The paused finish check](race-validation.md#a-driven-finish-at-tsukuba) isolates the rounding difference on the recorded start. |
| `ts1` with `--boundary` and `packed-grid`, `tight-grid`, `braking-grid` or `pileup` | [Four-bike collisions](opponents.md#four-bike-contact-and-recovery). Staged spacing or RACE positions, unmodified contact search. The last two runs involve all four bikes on the same tick. |
| `TTR_LIVE/count1.ram`, `--boundary battle-drive` | [Level 1 tire damage](timing.md#tread-consumption-and-display) in Battle. Independent inputs per port through 4,000 ticks, 8,002 slot states, one fall and recovery. |
| `TTR_LIVE/arcr8.ram`, `--from-preview` | FTR against TW at Laguna Seca. In a private copy `10AF68`, `10AFF0` and `10E1D0` load player and Quick settings, with tire wear 2 and speed penalties. A one-lap `tt_ride_test DISC duel` input file yields 134,675 ms and two finishers at tick 8,263. With `--boundary arcade-clock` the two-lap, 30-second [time limit](timing.md#arcade-time-limit) closes at 2,267. |
| `TTR_LIVE/frbegin3.ram` and `--follow` | [Free Run with a ghost](recording.md#free-run-and-time-trial-ghosts). Feed `tt_ride_test DISC battle --line` to `ttsession` as a route. Over 42,000 ticks the two independent conductors agree on all 30,861 active ghost samples, both promotions, elapsed times, place, three fractional advances and the program random state. The best lap is 156,998 ms. |
| `frbegin3` with `--boundary trial-line` | 2,048 reset cases through `30AA58` and `3A2B48`, including the 512 that reject the new lap. |
| `TTR_STATES/right0.ram` | Fuji Free Run, 1,200 steps including four returns. |
| `TTR_LIVE` captures `pref4`, `frbegin3`, `count1` | Two-slot Practice, solo Free Run and two-player Battle agree through 1,200 ticks each. Practice, Free Run, Fuji Time Trial and the two owned event starts also compare the class percentages, automatic grip, pace callback, wear curve and collision thresholds before the first tick. |
| `count1`, `--boundary split-stopped`, `split-lapped` or `split-close` | Three 1,250-tick runs. Drive through the start and stage the previous lap and station for a finish. One finish at tick 746 with the other player stopped. Two finishes at 836/860 with a one-lap gap, or both at 836 with a 3 ms gap. The last has [one stale result string](timing.md#battle-finishes-and-the-live-result). |
| `lstart` | A valid N-1 start, no countdown. Hold throttle 1,420 ticks, then brake. Delays 0, 40, 155 and 291 give 28,232, 28,899, 30,816 and 33,082 ms. The four grades, time words and runout drivers agree. The overrun checks the first hit and subsequent disqualification separately. |
| `charef7`, `--from-preview` | A loaded FTR Challenge. Live player setup runs in a disposable copy through `10AF68`, `10B070` and `10C8F8`. Neutral input disqualifies at tick 420. With the brake held the CPU finishes at 9,015 and the player is still live at 9,490. |
| Same, `--inputs` from `tt_ride_test DISC pursuit` | The 600th consecutive tick in front wins at 105,166 ms. The displayed order has already changed to second. 6,368 ticks and 12,738 slot states agree. |
| Same, `pursuit_line` | The player crosses first with 201 ticks in front, at 149,132 ms. 9,006 ticks and 18,014 slot states agree. |
| Same, `--boundary CASE` | Five synthetic states after handover put the same previous place, lead and, for line checks, lap and station on both sides. Check 599→600, loss of the lead, crossing with one tick held, first with zero ticks and second with zero ticks. These are boundary checks, separate from the uninterrupted rides. |

The [test rider](../../tests/test_ride.cpp) reads the opponent's second
lap to construct a line, then steers the player's motorcycle with normal
pad inputs. The original judge and native session each run from the
preview setup. Neither is given the desired rank, lead counter, or
result. The application test sends the first ride through the
[host controls](input.md#host-steering) and checks [prize recovery](awards.md#verification).

[The tests](../../tests/test_session.py) state the exact input sequences,
capture names and expectations. A 16-byte little-endian frame is the
driving half of [the pad packet](input.md). Keep captures, extracted
data and generated controls local. The optional `cln3` negative test
rejects a solo grid number outside the available places. `372D68`
initializes the entry to zero but later demonstration setup can overwrite
it. An invalid start cannot establish original behavior for a valid run.

For progression, continue at [awards](awards.md). Scripted awards use
supplied finishes. The [native school guides](../../tests/test_ride.cpp)
ride all 40 tests with generated inputs. Their times need only meet the
goals. Neither fixture reproduces the original demonstration recording.
