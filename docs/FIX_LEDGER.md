# Tourist Trophy fix ledger and backport review

First pass, 2026-12-23. Start with **G01 and G02**. Both have evidence from
retail US GT4 and Online, and both discrepancies are still visible in the
GT4R source reviewed here. The next 13 entries have Online evidence. One more audio caller
needs a trace. The inventory contains **82 entries** including these
16 GT4R review items and 66 other TT corrections.
No GT3R change is established by this review.

This ledger counts distinct corrected behaviors in Tourist Trophy R-Spec, including
compatibility gaps in code it inherited. A row covers one regression target,
even when it affected hundreds of bikes, frames or test cases. Related fixes
that share a cause stay together. This is a conservative inventory from
implementation reports, the current source and the linked comparisons.
Some corrections were made during initial development. These are not all
defects in released builds. New features, test harness repairs, emulator
defects and behavior intentionally preserved from the original are excluded.

## Backport queue

The original review compared TT’s GT4R `498ed2f` and GT3R `1226b6a` against
GT4R `1fd47753` and GT3R `cff75cd5`. That GT4R version pinned
GT3R `818ebf75`. Paths in this queue are relative to GT4R's
`src/gt4r/`. The [build](../tools/Game.cmake) applies TT changes to staged
files. An overlay working in TT does not update a sibling checkout.
Review individual changes against the target revision. Applying entire
patches would also change game-specific behavior.

**Both** means the two GT4 executables support the change. **Online**
means check Online first and verify retail independently. A missing binding
establishes a runtime gap, but a shipped script must use it to demonstrate a
player-facing bug. These are source findings. No sibling game was run,
changed or certified in this review.

| ID | Scope | Discrepancy and target | Smallest useful check |
|---|---|---|---|
| G01 | Both | [Shuffle](specs/options.md#random-choices-and-playlist-order) uses 32,768 for the next seed. [TT adjustment](../tools/audio.patch). GT4R `audio/race_playlist.cpp:73` uses 65,536. Online `314270`, retail `437F58`. | Start with one saved seed. Compare the next seed and **second** playlist, including disabled rows. Preserve host-library behavior. |
| G02 | Both | [Tunnel detection](specs/presentation.md#course-sound-and-tunnels) starts at the eye. GT4R `audio/race_sound.cpp:471` calls `under`, which adds 5 m in `sim/ground.h:48`. Online `2781F4`, retail `398E14`. | Compare listener flags at Seattle stacked roads. TT found eight changed samples. Change this caller only, leaving vehicle placement alone. |
| G03 | Online | [Array size assignment](../tools/menu.patch) must resize storage. `script/vm.cpp:445` returns a detached variable. Online `4DEC78`. TT counted unowned paint colors as owned. | Write size through an alias, check nil fill, shrink and re-read through the original. Verify a GT4 caller before making a prize claim. |
| G04 | Online | [Options traversal](specs/menu-runtime.md) needs `next_widget` and `prev_widget`. `menu/widgets.cpp` exposes only the short names and window variants. Online `3CAB70/3CAC10`. | Traverse a face between two windows in both directions. Check nil at each end. |
| G05 | Online | [SelectBox dimensions](specs/menu-runtime.md) were missing from `menu/widget_classes.cpp`. Online `443A90…443C20`. | Mutate `unit_width` and `unit_height`, then relayout without changing selection. |
| G06 | Online | [Cursor target](specs/menu-runtime.md) was conflated with focus. `menu/runtime.cpp` lacks `target_widget`. Online `3A6770`. | Aim at a child logo while keeping input on its parent. Clear aim and change focus. |
| G07 | Online | [Moving list](specs/menu-runtime.md) lost its destination after resizing. Check `resetGeometry` in `menu/actors.cpp`. Online `42A8E8`. | Resize during a move, then check the next position and endpoint. |
| G08 | Online | [Rotation](specs/menu-runtime.md) in `menu/actors.cpp:180` uses a single angle. TT needed timed X/Y/Z keys and child transforms. Online `4362A8/436D70/437A40`. | Reverse a keyed award flip halfway through. Check child scale and unchanged layout bounds. |
| G09 | Online | [License path](specs/menu-runtime.md) requires a packed point import via `mpnt`. Check `menu/faces_graph.cpp` and widget bindings. Online `3C4D68/4064D0`. | Load two graph layers, then load a lesson with no alternate line. Check absent data stays absent. |
| G10 | Online | [Number editing](../tools/menu.patch) lacked the native active state and `onModeToggled` in `menu/widget_classes.cpp`. Online `40DD00`. | Enter edit, increment, wrap, cancel and confirm. Leave game-specific tens and focus changes in scripts. |
| G11 | Online | [Speed string](specs/options.md#units) in `menu/game_natives.cpp:1812` rounds to an integer. Online `175850` formats tenths and a unit. | Check metric and imperial graph labels separately from the whole-number callback. |
| G12 | Online | [Page help](specs/presentation.md#page-help) in `menu/faces_tooltip.h:24` assumes 80 px/s. Online `3C16F8/3C1860/3C18C8` uses font advance and language. | Test a short and long prompt at two scales, including pause. Avoid hardcoding TT's measured rate. |
| G13 | Online | [Mono output](specs/presentation.md#speaker-routing) must reach effects and streamed voices. `audio/stream_voices.cpp:100` derives mono from source channels. Check `SoundDriver::set_mono` callers too. Online `2E21D0`. | With a stereo source, switch output while playing. Compare both channels for effects and streams independently. |
| G14 | Online | [Dive camera draws](../tools/course.patch) use the program generator. `race/dive_camera.cpp:58` uses a generic linear generator. [Director comparison](specs/presentation.md#dive-replay). | Hold seed and camera choice constant. Compare draws before shot selection and after a blocked shot. Keep GT4's car cameras. |
| G15 | Online | [Group names](specs/presentation.md#music-requests) 27 and 28 are absent in `formats/sound/sound_index.cpp` and the header caps the table at 27. Online `1E9890`. | Verify `challenge_win` and `license_quick` round trips on Online. Check actual requests before enabling either in retail. |
| G16 | Trace | [Tunnel loops](specs/presentation.md#note-allocation-and-mixed-output) lost phase at zero gain. GT4R `audio/race_sound.cpp:178` stops quiet notes. Online shares the sender, but its caller must be checked. | Trace silent sends before tunnel entry on Trial Mountain. Compare the first audible sample and voice allocation. Preserve real stops and pause. |

### What to check in GT3R

- **G01 already has the expected multiplier.** GT3R `src/race/race_playlist.cpp:88`
  uses 32,768. This clears that specific discrepancy only.
- G03–G12 concern GT4R's Adhoc and menu implementations. No matching
  GT3R binding was identified. G02 and G13–G16 concern GT4R audio, camera and format code.
  Sharing a renderer or audio mixer does not establish the same caller bug.
- Two reusable checks are worth keeping. For a multi-stream movie, inspect
  private stream IDs before changing GT3R `src/formats/pss.cpp` or
  `src/video/movie.cpp`. TT's [track selection](specs/options.md#movie-sound)
  preserves the default ADS reader. For sparks, compare GT3's own color keys
  and boundaries in `src/race/sparks.cpp` before considering the
  [TT interpolation](../tools/sparks.patch). TT's colors belong to TT.
- [Arithmetic diagnostics](specs/floats.md) isolated emulator-specific
  square-root and division behavior. Do not change the shared GT3R float
  implementation to imitate that emulator build.

## TT corrections

Each group links to the implementation evidence or regression suite. The
last column is the case to preserve. **T** means recorded in TT with no
backport recommendation yet. This includes game-specific rules and cases
where the older games need independent evidence. The G rows above are
counted once and are omitted below.

### Bike, grid and race control

See [setup](specs/setup.md), [independent sessions](specs/standalone.md),
[controls](specs/controls.md), [drivers](specs/drivers.md),
[recovery](specs/recovery.md) and [ride tests](../tests/test_ride.cpp).

| ID | Correction | Regression case |
|---|---|---|
| T01 | Corrected the two steering parameter offsets exposed by the gain sweep. | Compare all 4,096 steering cases and sustained runs. |
| T02 | Removed an extra suspension update during placement. | Check axle attitudes before the first steering input. |
| T03 | Converted steering and roll presets in TT's original order instead of rounding constants. | Compare all four starting parameter records. |
| T04 | Replaced hand-entered fresh rider forms with menu presets. | Check all four initializers and preserve custom saves. |
| T05 | Restored class grip defaults after loading zero-valued event rows. | Initialize the conductor from scratch for automatic control. |
| T06 | Applied CPU axle percentages even at nominal 100%. | Compare full parameter blocks before launch. |
| T07 | Removed unsupported difficulty and guide multipliers. | Run School with event equipment and the actual judge. |
| T08 | Disabled car-style passing-line avoidance on motorcycles. | Check line selection through the 37 four-bike races. |
| T09 | Connected pace calculation to live order and TT event settings. | Vary the gap with Mild and Strong boost. |
| T10 | Restored the correct opponent speed conversion and nominal pace arithmetic. | Check the FTR opponent's first step. |
| T11 | Preserved round equipment during qualifying. | Compare tire state before the Classic round begins. |
| T12 | Skipped race pace adjustment in Practice. | Check the first qualifying tick and resulting grid. |
| T13 | Restored grid orientation and nose offset relative to the player. | Compare starting positions with and without handicap. |
| T14 | Removed the 12-tick startup shift delay for manual riders. | Swap manual and automatic between players. |
| T15 | Replaced the split-screen rolling start with TT's standing countdown. | Compare launch state and both displays. |
| T16 | Passed the configured lap count into Battle instead of falling back to one. | Start a seven-lap Battle and replay it. |
| T17 | Restored whole-metre marker conversion before the approach offset. | Check Junior 1 handover and timing line. |
| T18 | Corrected road height at the Mid-Field start that placed the bike underground. | Reach Expert 5 handover and save a medal. |
| T19 | Replaced full bike reset on timed return with TT placement. | Compare surviving state through a fall and remount. |
| T20 | Wrapped the pit line for recovery while preserving the short steering segment. | Compare returns near the pit-line seam. |
| T21 | Suppressed the pit indicator in training and licenses without losing wheel counts. | Check the flag and judge inputs after recovery. |
| T22 | Restored the wall part identifier in the contact record. | Distinguish a wall hit from a vehicle hit. |
| T23 | Retained the driver's state when switching to finish control. | Check CPU lap completion and best-lap fields. |

### Timing, judging and career

See [race timing](specs/timing.md), [judging](specs/standalone.md#judging-and-handover),
[awards and storage](specs/awards.md), [career checks](../tests/test_career.py)
and [desktop checks](../tests/test_game.py).

| ID | Correction | Regression case |
|---|---|---|
| T24 | Separated elapsed race time from physics ticks and the control-release callback. | Exclude 155 rolling ticks from the first lap at Tsukuba. |
| T25 | Restored countdown decrement before physics. | Check the first controlled step and both Battle finish times. |
| T26 | Used distinct off-course grace periods for School and Challenge. | Check 30 and 60 consecutive ticks and strict judgment. |
| T27 | Extended the post-contact opponent fall window from half a second to five seconds. | Compare a delayed fall inside and outside that window. |
| T28 | Restored the cone contact decision used by the N-1 judge. | Compare the first contact and the final verdict. |
| T29 | Keep riders still racing ahead of disqualified riders on equal lap counts. | Compare Challenge standings immediately after disqualification. |
| T30 | Separated championship result ties from race-number award ties. | Tie on points, then win the series with a poor last round. |
| T31 | Restored the number offer and preserved the old number when declined. | Accept 15 to 3, decline on a second run and check the win survives. |
| T32 | Distinguished garage ownership by model and paint. | Award another Forza and keep the starter's setup. |
| T33 | Restricted license ranking writes to medal finishes. | Compare a failure, medal and slower retry. |
| T34 | Recorded successful Challenges as mission wins. | Save, restart and check the result and pending prize. |
| T35 | Persisted Bike Setup before returning to the garage. | Leave setup and reload immediately. |
| T36 | Preserved visit records and mileage across interrupted save paths. | Retry Free Run, School and Photo Ride without double counting. |
| T37 | Read the championship resume flag as one byte. | Clear the flag with nonzero adjacent bytes and re-import. |
| T38 | Moved bike icons with rider names and points when rankings change. | Check the standings after a position swap. |

### Menus, recordings and presentation

See [menu behavior](specs/menu-runtime.md), [menu overlay](../tools/menu.patch),
[replay format and playback](specs/recording.md), [editor](SAVE_EDITOR.md),
[rendering and sound](specs/presentation.md), [rider](specs/rider.md)
and [session checks](../tests/test_session.py).

| ID | Correction | Regression case |
|---|---|---|
| T39 | Used TT's four classes of ten lessons instead of the GT4 license layout. | Navigate every class through S-10. |
| T40 | Restored Triangle and Square to the title script. | Start the idle sequence without exiting to the launcher. |
| T41 | Delivered Confirm to a TT page with no focused widget. | Skip the opening with Cross, then let idle playback restart. |
| T42 | Looked up popup artwork through the underlying open pages. | Check the Autumn Ring Mini map and logo. |
| T43 | Preserved the scripted help panel after removing the second tooltip. | Switch from FTR selection to paint and back to another bike. |
| T44 | Bound Best Shot callbacks before the page reads its photo count. | Return from development and check existing icons. |
| T45 | Corrected Practice weight lookup and unset record display. | Show 174 kg and no time for a fresh Forza session. |
| T46 | Restored the Challenge reveal fade for the bike and shadow. | Check the 120-frame transition. |
| T47 | Released the opening camera after launch. | Check N-1 replay thumbnails show different moments. |
| T48 | Restored short replay handling at the final encoded run. | Accept the 509 previously rejected recordings while rejecting ambiguous payloads. |
| T49 | Kept School preview playback from writing judged results. | Check the rider before and after previews. |
| T50 | Preserved the passenger pose during J-5 playback. | Inspect both riders during the demonstration. |
| T51 | Prevented non-live replay from writing best laps. | Play the 7,062-frame title race and compare the saved record. |
| T52 | Restored Free Run ghost initialization at the timing line. | Check the first ghost step after loading a saved lap. |
| T53 | Used the elapsed race clock for replay eligibility. | Check School and Challenge at exactly two seconds and one step later. |
| T54 | Separated the rider's upper-body roll from weight shift. | Compare joint targets while banked. |
| T55 | Replaced fixed boot placement with per-foot road and peg targets. | Compare the two TMAX riders at rest and rolling backward. |
| T56 | Restored pelvis stepping and backward gaze. | Compare the rider looking downhill in reverse. |
| T57 | Corrected shift animation direction and the brake condition. | Compare all four riders through gear changes. |
| T58 | Matched bike wheel geometry to the rim and specified tire radius. | Compare all 528 racing and showroom wheel sets. |
| T59 | Replaced stationary artwork at speed with per-view wheel selection. | Check followed bike, rivals and split views at each cutoff. |
| T60 | Applied course-specific light strengths. | Compare Route 5 brake glow under matching braking input. |
| T61 | Attached fork-mounted lamps to steering rather than the frame. | Turn the bars on all 23 affected headlights. |
| T62 | Drove wrong-way and handover warnings from simulation state. | Compare paused, rolling and resumed warnings. |
| T63 | Kept the split message visible during a penalty. | Trigger overlapping messages and check both lines. |
| T64 | Used the rider's brake commands for the HUD. | Compare both brake bars on the Route 5 approach. |
| T65 | Selected the fitted exhaust's sound bank instead of the stock bank. | Change the exhaust in the garage and inspect the request. |
| T66 | Restored separate spark visibility for Battle and replay. | Suppress sparks during Battle while retaining smoke and replay effects. |

## Maintaining this record

Append a stable ID, the observed failure, the smallest reproducer and a
link to the relevant comparison or test. Update the same row when the fix
is refined. Record an upstream revision and its passing test before marking
a backport complete. If a target's original code differs, record that
difference and close the candidate for that target. Never infer a retail
change from an Online address alone.
