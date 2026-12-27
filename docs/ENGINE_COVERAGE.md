# What changed from GT4 Online and where Tourist Trophy R-Spec stands

**Use GT4 Online Public Test US (SCUS-97436) as the implementation baseline
for Tourist Trophy US (SCUS-97502).** The port runs locally from
[US, European and Japanese discs](FORMATS.md#supported-releases) without
a BIOS or emulator. The program comparisons below refer to US 1.00.
The strongest evidence covers
vehicle setup, the individual simulation passes, the road query, steering,
computer riding and the seated rider. The greatest risk is how the game
connects those pieces. A complete native game loop can still pass the
wrong settings to a correctly reproduced calculation.

[Program map](specs/program-map.md) accounts for both entire recovered
programs and gives the five local indexes. [Playing and checking the game](GAME.md)
covers the executable. The earlier [comparison](ENGINE_CHANGES.md) includes
historical reference columns. Consult Retail only when investigating the
origin of a specific bug. Original Online services, transport, network
race modes and their UI are outside TT development. Leave the project's
own online modes separate.

## How to read the evidence

1. **Compared** means a matching pair, direct code reading or a mapped
   data contract. 27,044 pairs plus 239 independent script-role candidates
   make it possible to look up most TT functions. A matched name does not
   certify behavior.
2. **Native** means code runs in the standalone build. The implementation
   column names the handoff between host and TT. Original routines that
   run only in a research test are not dependencies of the game.
3. **Verified** applies to a specific test, dataset and boundary. A full
   race with native substitutions still shares parts of the original
   scheduler and callbacks. A native replay agreeing with itself establishes
   reproducibility. A menu path finishing establishes reachability. These
   checks answer different questions.

### Standalone race coverage

[Two independent sessions](specs/standalone.md) now run from the
starting grid through a two-lap four-bike Tsukuba finish. All 48,076
slot states agreed on the fields checked. The native side builds its
own parameters, runs its own collision queries, dispatches the judge
and clocks and chooses pace. Other tests check returns after a fall,
Free Run, Practice, Battle, four N-1 grades, a disqualification and
the FTR opponent finishing first. The [TMAX win](specs/recording.md#tmax-rm-at-tsukuba)
covers contact and the 600-tick lead timer from launch through an
87,943 ms finish, save and reload. Keep these separate from the 11,915-step substitution run
and from checks of the rendered game.

[Event equipment](specs/setup.md#event-equipment) covers all 340
entrant specifications. [Event Preview](specs/standalone.md#event-preview)
runs three complete four-rider races through their exit timers,
checking 219,056 rider states. [Timed qualifying](specs/standalone.md#championship-qualifying)
matches 42,676 bike states, the four best times and the new grid.
The [desktop TMAX test](specs/awards.md#championship-starting-order)
checks the changed menu and physical order after a second untimed run.
These cases use the Tsukuba scene
with the event, field and machines selected before launch.

[Grand Valley East](specs/standalone.md#starting-from-the-garage)
uses a loaded Street Machine Cup quick menu. Both conductors run from
Start through three laps and the desktop results interval. They agree
on the fields checked in 41,038 rider states and 307,785 object
states, the 329,888 ms race time and the 9,281 m trip. The desktop
test enters from the garage, checks all 20,518 pad samples, views
the replay and checks the recorded result, day and mileage.

[All 55 US recordings](specs/recording.md#original-demonstrations)
were checked two ways. The original race instructions and the
native simulation agree through every packet, including all 40 lessons
with scoring enabled. A historical [external PCSX2 control](specs/floats.md#checking-a-running-race)
also matched all 17,478,832 sampled input and bike words over 256,574
ticks in 15 title rides and 40 School backgrounds. It changes how a
private guest copy reaches scalar square root. It is a diagnostic for
a difference in that build, with no claim of console equivalence.

### Why a port can pass a full trace and still differ

Online `215FA8` and TT `2F8110` are the same 68-byte routine. Single Player
and Free Run call it through virtual slot 27. It fills **only zero** entries
in four signed grip percentages with 20. All 380 TT `RACE` rows have zero
at `53–56` in the disc table. The differential harness supplied the already
initialized state. The native race initially skipped this call, so the
automatic rider and rolling player got a factor of 1 instead of 1.2.
The fix supplies the class value to the existing force pass and tests the
first live step. Adjusting tire curves would also have changed the player
after handover. See [the rule](../src/tt/race_session.cpp) and
[the native regression](../tests/test_ride.cpp).

## Non-vehicle changes and implementation

| System | Difference or shared behavior to preserve | Native implementation and evidence | Remaining verification |
|---|---|---|---|
| Boot, content, language | TT mounts `TT.VOL`, uses `projects-tt`, `config-tt`, its own text and `TT_US2630`. `RACE` grows to 154 bytes. | [Disc](../src/game/disc.cpp), [assets](../src/tt/assets.h), [formats](FORMATS.md). 7,088 archive paths and 55 tables indexed. | Unused and malformed legacy assets. File counts alone do not prove consumers. |
| Runtime and script interface | TT retains 1,837 named registration keys from Online. `MComponent` loses two primary slots. `MQuickWork` retains 52 keys but 37 need pairing by role. | GT4R Adhoc VM, [menu changes](../tools/menu.patch), [native objects](../src/tt/menu_api.cpp). 111 v5/v7 scripts and 21 main entries parse. [Bindings](specs/program-map.md#script-callbacks-supply-an-independent-check) and [live tests](specs/menu-runtime.md). Menu and desktop tests fail on unresolved calls. 9,000 rotation ticks and 15,120 license map updates match. | Unvisited branches, delayed callbacks and behavior inside registered methods. The initial parser survey ran without TT's bindings. |
| Title, loading, transitions and host UX | The disc controls page layout, text, project flow and animation. Host controls and saved-game tools are shared with GT4R and GT3R. | [Project](../src/game/project.cpp), [title](../src/game/title.cpp), [routes](../src/game/route.cpp), [app overlay](../tools/app.patch). [Scripted game tests](../tests/test_game.py) cover title, movie, loading and race routes. | [Page help](specs/presentation.md#page-help) matches 15 text widths and 10,340 animation steps. [Matched frames](specs/presentation.md#checking-rendered-output) cover regions of Title and Arcade. Check other menus at equal animation times and verify focus through each transition. |
| Profile, calendar and saved games | Calendar type goes from 2,922 entries to one. `StatusTT` and `UserProfileTT` replace the GT4 types. TT has four-entry rider and posture sets. `MMemoryCardFile` has 40 keys, 19 changed and ten unresolved by the base matcher. | [Card bridge](../src/tt/card.cpp), [storage](../src/tt/saves.cpp), [save editor](SAVE_EDITOR.md), [progress tests](../tests/test_tour.cpp). [New rider, switching and manual save](GAME.md#starting-a-session), import, damaged slots and [378 calendar days](specs/awards.md#save-requests). [Visit days and profile distance](specs/awards.md#calendar-and-mileage). [TT removes the post-race condition copy](specs/awards.md#distance-and-condition). | [Suspended championships](specs/awards.md#suspended-championships) retain the field, paint and points. [US, European and Japanese card imports and exports](specs/awards.md#ps2-memory-card-files) keep every stored bike's three setups and write a new image. |
| Garage, equipment and numbers | Online already exposes `MRider` and `MRidingForm`. TT alters callbacks and adds gear tables. `MCarGarage` has 154 keys, including different date, history and weight targets. | [Garage API](../src/tt/menu_api.cpp), [studio](../src/game/studio.cpp), [model stage](../src/game/bike_stage.cpp). Gear, paint, posture, tuning and separate ownership per paint are connected. [Dates, places, ranks and power](specs/awards.md#ride-history-and-garage-order), [12 sort columns and 251 paint keys](specs/awards.md#garage-columns) and [all 132 descriptions](specs/awards.md#bike-details) have separate checks. [Award tests](specs/awards.md#verification) cover repeats and the number offer. | [Riding Form](specs/rider-editor.md) matches 3,168 solves and the desktop test keeps edits through Practice and replay. [Free Race](specs/setup.md#free-race-and-garage-sheets) checks 396 sheet choices, 251 paints and the two-bike replay. [Combined settings](specs/setup.md#gearbox-editor-and-chart) match 396 sheet transfers, 5,676 gear points and 14,574 engine points. [Supersport 600](specs/awards.md#tuned-supersport-600-race) matches five laps, nine remounts and 92,560 states on an edited Set B. Check more combinations with contact. |
| License School and Challenge | License record template changes from 5×16 to 4×10. The Challenge class exists in Online. TT changes 12 judge and seven result method positions. Clock callbacks are shared with License, pace dispatch differs. | [Judging](specs/standalone.md#judging-and-handover), [career](../src/game/career.cpp), [dispatch](specs/timing.md#mode-dispatch). All 40 generated guides pass. [All 40 original rides](specs/recording.md#license-school-times) score gold through the live judge and leave results unset behind Quick. N-1 grades and FTR wins by leading or crossing the line agree with the original judge. [Four runs after the verdict](specs/standalone.md#after-the-verdict) and [28 movie and cue cases](specs/timing.md#license-and-challenge-results) check the handover, recording hold, camera and test exit. [Pursuit board](specs/standalone.md#pursuit-display-checks) checks cover split and lead changes on both rides. A fresh desktop rider wins the FTR and recovers the pending award across restarts. | [Signals](specs/standalone.md#grand-valley-signal-tests) cover start, Retry, judge, model queries and playback. [All 92 starts and a staged three-bike pursuit](specs/standalone.md#three-rider-challenges) cover handover, rival contact and grading. Check more continuous rides. [Original demonstrations](specs/recording.md#original-demonstrations) take precedence over generated guides. |
| Series and rewards | Entry restrictions, fixed and selectable grids, awards and ending are driven by TT events and scripts. | [Event book](../src/tt/events.cpp), [award rules](specs/awards.md), [result screens](../src/game/results.cpp). Original menu scripts processed 224 supplied results and delivered 194 prizes. A CPU ride through qualifying and all 15 laps of `tt_2sto` resolves a 16-point tie and claims the series prizes across reloads. The application also drives nine TMAX laps with two relaunches and checks every points row, paint and opponent number. | [Entry rules](specs/awards.md#race-entry-rules) agree with TT's script on 12,144 bike/event pairs. [Grid and points](specs/awards.md#championship-starting-order) match on 1,217 and 3,888 cases. A [three-lap scored event](specs/awards.md#distance-and-condition) agrees on 58,828 bike states, the finish and both distances. [World Championship delivery](specs/awards.md#the-world-championship-ending) survives interruption at the bike and number prompts and during playback after supplied wins. Check additional grids, ties and interruptions with driven results. The full catalog count uses supplied results. |
| Race control and timing | `RaceBase` slot 75 has a strict match but calls a changed conductor. TT shortens the lap callback, retains fractional gate times and a separate order for pace. | [Field selection](specs/standalone.md#choosing-the-starting-field) matched 5,608 entries, including the final random word of each grid. [Session](../src/tt/race_session.cpp), [clocks](../src/tt/race_timing.cpp), [checkpoint messages](specs/timing.md#checkpoint-messages), [checks](specs/timing.md#checks). The [independent scheduler](specs/standalone.md) checks initialization, rolling handover, gates, order, pace and a full player finish. [Live results](specs/timing.md#live-single-player-and-championship-results) track post-finish control, the other riders and the replay cutoff. | Check alternate end conditions, tuned entries and rare mode overrides. |
| Arcade, Free Run and local split | Two-player classes survive. Six-player network classes leave the build. Split has its own start handicap, boost and wear. Practice uses a separate initializer. | [Single and Duel rules](specs/timing.md#arcade-single-and-1-on-1), [two-player rules](specs/timing.md#two-player-options), [race](../src/game/race.cpp). The desktop tests cover [Quick Tune and per-player tires](specs/setup.md#arcade-setup-and-quick-tune), the [Arcade time limit and transfer to computer control](specs/timing.md#arcade-time-limit) and a driven Duel through replay. Two-player grid, held starts, replay, both layouts and [shared course rankings](specs/awards.md#time-trial-and-free-run) tested. | [Staggered, stopped and same-step finishes](specs/timing.md#battle-finishes-and-the-live-result) checked. Both replay layouts and retry pass. [Mixed riding modes and handicaps](specs/timing.md#battle-start-controls) and [manual rolling starts](specs/controls.md#shift-delay-at-the-start) checked. Verify physical controllers and mix. |
| Input and options | Axis halves have separate pressure curves. One byte holds four bike actions. 43 of 151 `MOption` keys have changed bodies and three network options disappear. | [Pad](specs/input.md), [assist logic](specs/controls.md), [host integration](../src/game/race.cpp). [Race display timing](specs/presentation.md#race-display-timing) covers the steering latch and Simple panel fades. Both ports use TT's Normal, Professional and Semi-Pro settings, active steering and strict judgment. The [GT4R settings routes](specs/options.md), reload, vibration flags and host-only assignments have [menu](../tests/test_menu.cpp) and [desktop](../tests/test_game.py) coverage. The [wheel and port checks](specs/input.md#wheel-inputs-and-steering-settings) include 52,224 wheel inputs, both steering presets in Battle, 32,768 output packets and [virtual devices](../tests/test_device.cpp) through reconnect and swap. | [Units](specs/options.md#units) match on 6,501 cases and [movie sound](specs/options.md#movie-sound) on 32 requests. [License controls](specs/options.md#license-school-controls) agree on 2,592 entries and [Retry](specs/options.md#applying-changes-on-retry) on 288 paths. Check physical motors, triggers, wheel hardware and surround output. |
| Recording, theater, ghosts and demos | Same predictor and command mask as Online. TT uses revised controls, riders and race state. A closing sample matters. | [Recording](specs/recording.md), [ride log](../src/tt/ride_log.cpp), [playback](../src/game/playback.cpp), [ghost](../src/game/ghost.cpp). Native round trips and seeking exercise six starting scenarios. [Ghost promotion and ordering](specs/recording.md#free-run-and-time-trial-ghosts) agree through 42,000 ticks, including a fractional advance and its two wheel draws. [Dive](specs/presentation.md#dive-replay) uses the shared director and TT tables. [Playlists](specs/recording.md#replay-theater-and-playlists) cover natural completion, quit, unavailable files and title playback. | [Ghost visibility](specs/recording.md#visibility-and-coverage) matches 20,122 draw decisions. Check the final sample pattern and seated rider placement. [Title selection](specs/recording.md#title-selection-and-camera) matches 576 choices and 896 camera checks. [All 15 title slots](specs/recording.md#original-demonstrations) replay from captured controls and race setup. [Replay Theater](specs/recording.md#personal-arcade-replays) can play native recordings of Arcade races, [TT Mode rounds](specs/recording.md#personal-race-events-replays), [timed sessions and 2P Battle](specs/recording.md#more-personal-recording-types), [Challenge rides](specs/recording.md#personal-challenge-replays) and [School runs](specs/recording.md#personal-school-replays). The historical [external control](specs/floats.md#checking-a-running-race) covered all 55 original rides, a saved four-bike race, a Challenge win and a scored championship round. Hardware behavior and direct import of PS2 replay files remain open. |
| Sound and music | TT selects `motosound` and `sound_tt` banks. `36AE20` reads pitch separately from engine rpm. Shared music registration includes two different `play` targets. | [Installed banks](specs/setup.md#garage-parts-and-exhaust) matched on 522 paths. [View and impact inputs](specs/presentation.md#the-motorcycle-mix) matched on 576 packets, 27,072 continuous sends and 189 one-shot requests. [Music](specs/presentation.md#music-requests) matched on 600 requests, including mute, school and Challenge. [Effects levels](specs/presentation.md#race-effects-volume) matched 36,120 times. [Course sound](specs/presentation.md#course-sound-and-tunnels) covers 36 courses, split mixes, tunnel voices and reverb commands. The [offline test](../tests/test_audio.cpp) plays all 132 bikes. [Driver comparisons](specs/presentation.md#note-allocation-and-mixed-output) cover 84 tire selections, 16,320 note and 3,789 voice checks, and 3,504,000 channel samples through a common SPU2 model. [Speaker routing](specs/presentation.md#speaker-routing) matched 393,228 IOP register values. The dry engine and song mix passed 1,075,200 sample checks with independent race and replay settings. | [Menu draws and shuffle](specs/options.md#random-choices-and-playlist-order) match on 2,048 draws and 240 playlist builds. Compare a full race including asynchronous streaming, effects and reverb against a recording. |
| Motorcycle model | Online contains the fork, arm and showroom solvers. TT changes the wheel inputs, including front steering and the shock motion ratio. | [Joint inputs and model callbacks](specs/presentation.md#steering-suspension-and-wheels) feed the game, garage and riding-form editor. | All 469,656 checked words match over 3,696 moving and 264 parked poses. [Bike detail](specs/presentation.md#bike-detail) matches 13,104 branch choices. [Tire and rim geometry](specs/presentation.md#tire-and-rim-geometry) agrees on 528 wheel sets. [Wheels in motion](specs/presentation.md#wheels-in-motion) agree on 1,680 effect choices. Check projected motion, grouped switches on six bikes and shading. |
| Model contacts and particles | Online's emission code is shared. TT changes size, count, lifetime, kick and color. Sound reads the previous contacts. | [Scrapes and sparks](specs/presentation.md#scrapes-and-sparks) match on 480 contact updates, 151 bursts, 2,621 particle updates and 4,097 colors. [Wheel effects](specs/presentation.md#wheel-smoke-dust-and-leaves) matched 1,280 requests, 105,556 puff checks and 6,482 leaf states. Battle skips sparks but shows smoke in both views. Full-screen replay and rewind match the live simulation. | [Optional spray](specs/presentation.md#replay-optics) preserved the particle trace for 957 ticks. Check camera projection, continuous random draws and final blending.  |
| Race UI, views, photo and movies | Online already has TT instrument types and cameras. TT uses different inputs, view selection, assets and page scripts. | [Presentation](specs/presentation.md), [HUD](../src/game/race_ui.cpp), [photo](../src/game/photo.cpp). Meter values, lamps, playback camera, [Photo Ride](specs/recording.md#photo-ride) start and replay, Best Shot and theater routes have tests. | [On-board views](specs/presentation.md#from-the-simulation-to-the-eye) matched 24,840 manager filter values across single and split views, with a separate 960-step placement check per capture. [Race starts](specs/presentation.md#countdown-and-camera-handoff) match 2,405 manager ticks. [Course cameras](specs/presentation.md#course-cameras-and-falls) match 2,961 shots through 24 remounts. [Handover, penalty and direction warnings](specs/presentation.md#handover-and-wrong-way-warnings) match staged callbacks and two Arcade runs. [Instrument controllers](specs/presentation.md#visible-instruments-and-racing-numbers) agree on 16,474 RPM samples. [Replay optics](specs/presentation.md#replay-optics) match 806,400 haze words and 1,344 option cases. Check other messages, view transitions, exposure, screen geometry and timing. |
| Platform and peripherals | Online-only classes include EyeToy hardware, GT Shirt hardware, LAN, network files and voice libraries. Several generic bindings survive without their PS2 backends. | Existing R-Spec host adapters supply local input, storage, audio and graphics. [Class and binding changes](specs/program-map.md). | Retained declarations need a reachable TT caller to justify a feature. Exclude original network services. |

## Motion and contact

| System | Code and native evidence | Boundary still to check |
|---|---|---|
| Bike assembly and powertrain | [Setup](specs/setup.md) matches all 132 stock machines, 9,865 one-setting changes, 1,980 Arcade tire selections and 528 mixed tunes. TT adds 80 chassis bytes, wheel and suspension data, scooter ratios and bike-specific gearing. | [Owned condition](specs/awards.md#distance-and-condition) checked across 396 sheets and three loaded event grids. [An edited CBR600RR RM](specs/awards.md#tuned-supersport-600-race) agrees through the finish. Check other entrant modifiers. |
| Control, tires, body and suspension | [Physics](specs/physics.md), [step](../src/tt/bike_step.cpp) and [race comparison](specs/race-validation.md) cover the native phases and an 11,915-step substitution run. | [Standalone field](specs/standalone.md) agrees on tested grids. Extend to more course, tune, wear and approach combinations. |
| Road, collision and recovery | [Road lookup](ENGINE_CHANGES.md#a-native-gt4-component-checked-against-tt) agreed on 727,549 samples over 42 courses. [Collision checks](specs/opponents.md) include independent planar predictions, response, penalties and hull feedback. | [7,909 relocation checks](specs/recovery.md) and complete returns pass. A [four-bike impact](specs/opponents.md#four-bike-contact-and-recovery) agrees through three falls and returns. [Course objects](specs/standalone.md#course-objects) matched 942 placements across all courses and 275 signed reports in staged impacts. Check live overtakes and simultaneous contacts in races. |
| Computer riders and traffic | [Driver preparation and requests](specs/drivers.md) and [traffic](specs/opponents.md#traffic-and-draft) cover line geometry, decision math, [initial speed control](specs/controls.md#indicators-caps-and-order), draft and commands. | [The TT callers](specs/standalone.md) determine pace, profile and line changes. Check more varied grids. Keep recorded and generated guides separate. |
| Seated and detached rider | [Height, placement, 20 bones and 1,200 steps per slot](specs/rider.md#continuous-riding) on four bikes. [Fuji](specs/fall.md#continuous-native-fall) checks 36 riding, 72 detached and 192 further riding ticks in both detail modes. [Riding Form](specs/physics.md#a-controlled-turn) covers 17,703 gain pairs, six controlled runs and 12,101 steps including seven recoveries with the [Dirt foot and heel branches](specs/rider-knee.md#dirt-leg-movement). Replay, ghost and film share the rider. | The [session comparison](specs/standalone.md) also checks all 20 joints with independent motorcycle state. A [staged wall hit](specs/rider-clearance.md) checks style 1 through recovery. Check different fall combinations, unusual gestures and rendered output. |

## Working order

Trace the original caller into the native setup, follow the consumers
through the first divergent step, then check the result with a fixed
regression. Reuse existing reference recordings before acquiring a new
one. Give race state, contact, judging, rewards, load/resume, controls
and playback priority over visual polish. Keep demonstrated behavior,
test substitutes and remaining hypotheses identifiable in each spec.
