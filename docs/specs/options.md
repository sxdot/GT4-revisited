# Settings in Tourist Trophy R-Spec

**Edit controller bindings and screen geometry in the shared launcher.**
The US disc remains in charge of the riding, race, picture, audio, album
and unit menus. This follows the [Online Beta integration](../../engine/gt4r/src/gt4r/app/screen_menu_viewer.cpp)
with TT's own pages and motorcycle controls. Addresses below refer to the
US TT program unless marked Online.

## Menu routes

[ProjectScreen](../../src/game/project.cpp) uses the [GT4R Options
tiles](../../tools/Game.cmake) with TT's images and strings. The top
grid has eleven destinations. It omits both peripheral-specific buttons.
The nine ordinary destinations run the TT project and its Apply and
Cancel handlers. The other two open a confirmation.

| TT destination | Confirm | Cancel |
|---|---|---|
| Settings | GT4R Controller Settings, player one | Stay in TT Options |
| Screen | GT4R Display Settings | Stay in TT Options |

The same policy applies when a script tries to reach the old tables
directly. Controller opens at vibration. Steering selects the steering
section. Key configuration selects the requested player. The hidden
tables cannot receive binding edits. The launcher also exposes individual
devices, keyboard and player two. Turning from Display to Controls
with R1 twice passes the same live options to both player editors.
This matters when the disc Options project saves on return. A second
reader of the host file could otherwise have its changes overwritten by
the still-open project. The pause menu shares its options in the same way.

The [storage labels](../../tools/menu.patch) apply GT4R's wording to
`TTOptionProject::ReplayRoot`, `TTOptionProject::AlbumRoot` and
`MemoryCardTT`. The replay and album pages say “Save slot” and use the
same help text as Online. The album also uses “Saved images” for saved
image quality. The shared photo studio already has the same page names.
The slot selector is retained by the project. GT4R's [photo library](../../engine/gt4r/src/gt4r/menu/game_photos.cpp)
uses a common host directory for both positions. Switching that selector
does not switch the rider profile.

TT's `wide_mode` stays zero because the
host already lays out the viewport. Picture correction stays available.

[The controls adapter](../../src/game/ride_controls.cpp) keeps the original
port's vibration preference. Keyboard, pad and wheel assignments have one
owner. An old saved button swap or stick reversal cannot apply a second
time. Classic starts with [TT's own defaults](input.md#r-spec-controls).
Normal, Semi-Pro and Professional select automatic tuck and separate
brakes per player. `30B66C` tests the professional value 1, `30B7C8` tests
any nonzero level. Semi-Pro has value 2 even though it appears in the middle.

The [race sequence](../../src/game/route.cpp) keeps
`MGame.isDuringQuickMenu()` true during a visit, including Options, the
setup sheet and ghost loading. TT `107640` sets and clears the word
at status `+28BC` around the race. The getter is `14A3A0` (Online
`14BAF0`). Replay Theater (`load_replay`), Photo Lab and the title
run outside that interval. The US Options script only consults the
flag before changing languages and hides that tile on a single-language
disc. The desktop regression starts with the Arcade preview already
loaded, switches to Semi-Pro, disables vibration and checks the resulting
ride and the return to Arcade.

### Launcher races

[Quick race and Event Creator](../../src/game/setup.cpp) show the current
riding mode on the Controls row. It opens the same editor as TT Options.
They use [the same settings reader](../../src/game/ride_controls.cpp)
as the disc routes before creating the field. This includes [steering
presets, active steering](input.md#wheel-inputs-and-steering-settings)
and strict judgment. A direct race and the camera editor
load the saved settings in the absence of a parent project.
Recordings keep their original control mode and both steering presets.
The [motor switches](input.md#motor-and-wheel-output) follow the live
player settings. The TT motorcycle path bypasses the old car steering
assist and steering-force routines. The editor distinguishes the saved
options from the host wheel effects.

The launcher starts with the Arcade lap preference. Its editable lap
count and transmission belong to that event. The Event Creator also
selects its own contact penalty. These choices do not change disc
Options. Starting a launcher event remembers the bike model, paint
index and circuit in `config.ini` under `[ride]`. Each subsequent
launcher start checks the model and circuit independently against the
loaded catalog and restricts paint to the selected model. These values
do not select a different motorcycle in a rider's garage.

### Startup and controller defaults

TT's startup script calls `setGameZoneDefault` (`163768 → 3FC378`),
which writes just the US zone to `Option+1234`. The full `setDefault`
(`164A68 → 3FC9F0`, Online handler `161B60`) also resets the two
assignment tables. TT's Options scripts leave this native method
unused. The device pages have their own Default buttons. Their edits
would take effect on OK. The [direct entry guard](../../src/game/option_pages.h)
only sends Cancel to the hidden dialog and keeps its pad neutral.
[The settings test](../../tests/test_menu.cpp) saves two different
bindings, vibration flags and riding modes, boots the US project,
opens each device page directly and checks both serialized bindings
after returning. The desktop test covers the folded Settings and Screen
tiles, editor changes, restart and the live input samples.

## Settings used by the game

| Page | Where the selection takes effect |
|---|---|
| Race | [Ride setup](../../src/game/replays.cpp), [instruments](../../src/game/race_ui.cpp) and [judging](../../src/tt/race_judge.cpp). TT's `automatic_gear` supplies career transmission, including License and Challenge. The license line only appears on courses with a best-line asset. Strict judgment reaches `F+6B9`. |
| Replay | [Playback](../../src/game/playback.cpp) reads the display flag and [Dive](presentation.md#dive-replay). Split playback can use both halves or a single view. |
| Picture Quality | [Camera and picture preferences](../../src/tt/ride_options.h) keep race and replay adjustments separate. Live pause edits only brightness and contrast. Demo uses the replay profile. |
| Sound | [Menu](../../src/game/project.cpp) and [race audio](../../src/game/race.cpp) use the shared volume readers. Menu, race and replay music and effects have separate controls. [GT4R song controls and playlist position](presentation.md#music-requests) apply to races. The game and replay switches change the stream level while its clock continues. [Output type](presentation.md#speaker-routing) affects both the sound driver and music voices. [Effects](presentation.md#race-effects-volume) use replay settings for previews and recorded rides. Dive reduces their level. |
| Arcade | [Ride plan](../../src/tt/ride_log.cpp), [rules](../../src/tt/race_session.cpp) and [clock](../../src/tt/race_timing.cpp). Single and 1-on-1 read laps, penalty and tire damage. Time Trial also uses the time limit. |
| 2P Battle | The [grid](../../src/game/route.cpp) uses the split options for laps, signed handicap, boost and tire damage. Each player's transmission comes from the setup popup. |
| Album | [Photo Lab](#photos-and-slideshows) uses the saved list, durations, movement switch, shutter sound, slide volume and separate JPEG qualities. |
| Miscellaneous | The disc scripts choose opening movie, idle timeout and movie interval. [Rider storage](../../src/tt/card.cpp) keeps progress in memory with Auto Save off. [Home → Save](awards.md#save-requests) still writes the current rider after confirmation. |
| Units | Speed and power are independent. The [meter](../../src/game/race_ui.cpp) and replay information use the corresponding GT4R unit readers. The bike selection and settings pages use the disc's unit labels. |

[Arcade Quick Tune](setup.md#arcade-setup-and-quick-tune) reads the
level, gear range, tire choices and riding preset of the current run.
The racing front and rear can differ. Battle reads each player's own
tire and transmission from Riding Options. Changing a run does not
replace a garage setup.

### Output type

The TT `SoundRoot` script reads all seven raw volume fields with integer
division by eight. OK writes the seven slider positions multiplied by
eight, even when only the output type changed. Opening Sound and saving
a new profile turns 115 into 112, as on the disc. Changing the output
type leaves the playlist and its current position alone. The desktop
test selects Monophonic, confirms the save, restarts and checks both
the Quick Menu and the race song at Laguna Seca. Each stream voice
sends 2,723 to each speaker at that setting.

### Movie sound

The boot and demonstration scripts set `audio_track` to 2 for Pro Logic II
and 1 otherwise. They set `AC3` independently from `enableAC3`. The setter
(Online `376E90`, TT `1D0C50`) stores the track number, but the movie start
(`356110` / `1B2D98`) passes zero in the fifth argument. At `1B2F1C` TT
explicitly clears that register. The worker copies the request at `4BC7A0`
and constructs the flags at `4BC160`. The low nibble is zero, `0x10`
requests repeat, `0x40` enables sound and `0x20` additionally enables AC-3.
With sound off the AC-3 bit has no effect. The [request check](../../tools/tt_unit_checks.cpp)
executes this path for 32 combinations through the call to `4BD120`.
The track field is therefore preserved for the scripts while ordinary
playback uses the first ADS track. Race output mode is a separate control.

On the US disc, of 43 PSS files, only the two openings and the ending have sound.
Their `FF A1` streams have distinct track IDs. Both openings also carry
`FF 90 00 00`, a DAPX header and 5,215 bursts. [Playback](../../src/tt/movie.cpp)
filters at the PES boundary, decodes the 48 kHz Dolby Digital frames
and submits six channels to GT3R's SDL player. The host device handles
the final speaker layout. Without the decoder or the extra stream
the player uses ordinary stereo.

[Movie tests](../../tests/test_movie.cpp) read all three films on each release
to EOF with unaligned requests. On the US disc the two 5.1 streams each return 8,010,240
frames starting at PTS 4,485. Every standard stereo sample agrees with
the Online reader, including all 16,877,056 frames of the ending.
The desktop test loads the saved switch and watches the title script
select the opening. Physical surround routing remains unverified.

European films use `mpeg/tt_pal` at 25 frames per second. Both European
openings start their 5.1 audio at PTS 5,593. Japan uses `mpeg/tt` and
starts at 4,459 for `opening.pss` and 4,485 for `openingW.pss`. Both
Japanese openings carry ADS and DAPX on track zero. The test separates
the two by stream type before comparing the stereo samples.

### Units

The gear graph calls `MUnit.GetVelocityString` (Online `175850`, TT `188E60`).
A speed in km/h becomes a label with tenths and the selected unit. The
separate numeric callback (`175A88` / `189098`) rounds to a whole number.
The menu also converts course length and height independently. US speed
selection affects these distances even when the power setting stays in PS.

Quick setup uses the menu's whole-unit rounding for power and torque
(`175C60` / `189270` and `175E18` / `189428`). The replay panel (`351850`)
converts PS with the same multiplier and drops the fraction. The
[unit comparison](../../tools/tt_unit_checks.cpp) exercises the script
bindings against TT's own formatters, intercepting the result just before
the script value is allocated. Its 6,501 checks cover both distance systems,
seven power units, three torque units and the separate replay rating.

### Race display

The US `option/option` Race page exposes Normal and Simple. Its apply
script (instructions 10272–10468) writes `race_display_config` and
the individual switches. Both presets keep time, position and the
meter. Simple clears lap, suggested gear, motorcycle name and G meter.
The map has its own selector. The [session](../../src/tt/race_timing.cpp)
also runs TT's [panel timers](presentation.md#race-display-timing).
Switching just the four visibility flags would leave the place and time
readouts on screen between checkpoints.

`160598` reads mask 4 for the steering display. `160C98` reads mask
`200h` for the G meter. The US page loads and saves steering but skips
that widget when moving between rows. Keep the saved value and the
original focus route. The steering overlay is independent of the meter
switch. TT's motorcycle meter slot 26 does nothing with the G-meter
bit. Neither flag remaps a device. All bindings go through the
[launcher](#menu-routes).

### Picture selection

`2D2450` chooses user `+180C` for live riding and `+181C` for every
other mode, including the License demonstration (mode 4) with no
replay file. [Instruments](../../src/game/race_ui.cpp) follows that
choice on every restart. A demonstration cannot save a picture change.
In a live pause `3777C8` edits brightness and contrast directly. The
normal Picture Quality page edits saturation and balance as well. Split
Battle clears the pause movie's screen settings flag at `33EA8C`.

The [draw path](../../src/game/race.cpp) has the same priority as
Online. `2D2418` checks Env0 bit 7 at `+10`. When set, use `+980..994`
and the limit 235 in place of the user's correction. No US TT course
sets this bit in the 42 files checked. The replay director can override
that result. Photo exposures have a separate correction.

[The desktop tests](../../tests/test_game.py) adjust brightness by +1 and
contrast by −1 in the Laguna Seca pause movie. After relaunch the N-1
demonstration reads the unchanged replay record. Another run leaves
Battle through pause, resumes split replay and checks both profiles.

### Transmission and camera

`10B040`, `10B070` and `10B0C8` invert `automatic_gear` at user `+1748`
and call `3768B0` to set entry `+1170`. Using GT4R's separate license
option here would lose TT's manual setting. Arcade Single and Time Trial
initialize `QuickTuneTransmission` from the player's selection, then
`10D398` and `10E1D0` transfer it to that same byte. The garage's
`isAutomaticOnly` tests gearbox byte `+23` for 1, 3, 4 or 7 in both
TT `40D280` and Online `3050B0`. The last value includes TT scooters.

`33B1A0`, `33B260`, `33F070` and `33F128` load and store the live
players' views. The option numbers 0, 1 and 2 are road, helmet and
chase, corresponding to camera IDs 0, 6 and 1. Replays leave them
alone. The host's extra views have no matching disc value.

### Extra views and playback controls

[Ride controls](../../src/game/race.cpp) use the launcher's `[cameras]`
settings. With `race_views = original` the sequence is Chase, Helmet,
Road. `all` adds Far, Close, Fork and Tail (20, 7, 14, 18). Both lists
append enabled cameras in editor order, as in GT4R. Each player's
`last_view` and `last_view_base` keep an extra camera tied to the
disc choice it replaced. Player two uses the `_2p` suffix. Changing
the disc choice, removing the camera or switching back to the three
standard views invalidates an unavailable choice. Replay cameras do
not write either player's preference.

`in_car_shake = off` removes the six shake channels at projection.
[The filters](../../src/tt/bike_view.cpp) still advance steering,
tuck, contact response and their random state. In `[replays]`,
`gt4_photo_pause = off` makes Select pause and seek even in Replay
Theater and Photo Ride. R3 still reaches the viewfinder.

### Display and replay effects

| Launcher setting | TT consumer |
|---|---|
| Bike detail (`car_detail`) | [Three-level model selection](presentation.md#bike-detail). Original follows the course limit. High uses GT4R's live triangle budget. Full requests the nearest level. |
| Menu models and reflections | The garage, studio and bike stage use GT4R's menu model size. The menu and race models use the same choice of per-pixel reflection strength. |
| Heat haze and vignette | [The course and camera flags](presentation.md#replay-optics) must allow each pass. Haze defaults off. Vignette defaults on for playback. |
| Depth of field | Off, Standard and High use the shared focus and aperture path. A still exposure uses its own lens. |
| Replay trail | Off, the original Dive trail or the shutter blur with Full lighting. The startup fallback uses the original trail. |
| Lighting and shading | Original, HDR and Full. Ray tracing requires Full. The GPU builds optional passes in the background. The original shadows and lights remain until the replacement is ready. |
| Tire spray and dust | The optional renderer uses two contact points per machine. Normal smoke, leaves and sparks keep advancing in both modes. |

The two halves of a split picture skip the full-frame passes.
GT4R's smaller smoke buffer needs a course with a smoke division above
one. All 42 TT courses use one. The weather mod, generated car model
levels and showroom wheel replacement have no TT counterpart and
are omitted. These choices are separate from TT's Picture Quality
controls.

### License School controls

The same quick page can run a guide and then a scored attempt. The
command table at TT `5DF590` chooses who supplies the controls.

| Command | Online | TT | Source |
|---|---|---|---|
| Start, 1 | `1159D8` | `1141E8` | `10AF68` reads steering, active steering, control mode and strict judgment. `10B070` reads the transmission. |
| Demonstration, 4 | `115BC8` | `1143D8` | `10B6D0 → 376878` copies 16 bytes from the recording at `+B14` to entry `+1170`. The form at `+B44` goes to `+11D0`. |

`SetupRidersForLicense` calls `SetDefaultRidingFormToAll` after the
closet selection. On Start, `114214 → 382A88` copies the first
rider's form and `114220 → 3826E0` applies preset 1 (WITH) while
retaining the height at `+20`. Free Run and Challenge have different
callers. The saved riding profile remains editable.

The [generated guide](../../src/game/route.cpp) uses its own ride plan.
Its [controls](../../src/tt/ride_options.h) are Normal, automatic, with
the standard steering profile and strict judgment off. Those are the
settings for the locally generated pad input. When a [recorded demonstration](recording.md#original-demonstrations)
is available, use its control configuration, rider, pattern and riding
form on a separate ride. Start returns to the current rider. Sharing live preferences here
caused N-1 to drive straight through the stop area on Professional,
which sends independent front and rear brake inputs.

[`license-controls`](../../tools/standalone.cpp) dispatches Start,
Demonstration and Start again. It supplies a selected outfit and a
test recording at the copy boundary. Four source presets, three heights,
three control modes, three steering profiles and eight combinations of
automatic, active steering and strict judgment give 2,592 entries.
The controls, form and height matched all 1,728 live and 864 guide
entries. The [desktop test](../../tests/test_game.py) sets Professional
and manual, watches a passing N-1 guide (28,616 ms, no result saved),
then starts on that same course with both player settings restored.

### Applying changes on Retry

TT's pause command 5 (`33DAF0 → 33DB58 → 33C5A8`) writes result 4
to scene `+DA4`. This result belongs to the caller of the race. It has
a different meaning from command 4 on the License quick page.

| Caller | Online | TT | Result 4 |
|---|---|---|---|
| License | `115994` | `1141A4` | Dispatch Start directly. The delay slot supplies command 1. |
| Challenge | `116310` | `114B30` | Dispatch Start the same way. `114B70` calls the same two settings readers as License. |
| Battle live or replay | `1078D8`, `107908` | `10A6B0`, `10A6E0` | Return to the live call at `10A69C` with both existing entries. |

[Resume](../../src/game/race.cpp) updates host assignments and feedback
for each device. The [attempt](../../src/tt/ride_options.h) retains the
same riding mode, transmission, steering and judgment until the next
Start. License and Challenge then read those settings from the current
profile. A Battle Retry keeps the old selections even after returning
from playback. A new Battle reads the two profiles and the transmissions
chosen in Riding Options. Saved replays keep their recorded settings.

The `license-controls` check runs the two command dispatchers with a
stale quick command and all 72 control combinations each. It also runs
both returns from Battle with different entries for the two players.
All 288 paths matched, including the live mode argument on both returns.
The [desktop tests](../../tests/test_game.py) change Normal to Professional
in pause, resume, then Retry. N-1 switches to separate brakes and manual
tuck. In Battle, only a new grid picks up the change to Player 2.

### Automatic Ghost

[GT4R's settings reader](../../engine/gt4r/src/gt4r/menu/game_settings.cpp)
reads `automatic_ghost` for TT. A new profile enables it. `376390`
consults `MOption+174C` when installing a faster lap automatically.
The disc commands in `10D5B0`, `10FF90` and `113FA8` pass zero for
that argument on a manual load. A rider can disable replacement, load
one saved reference and keep riding against it. Best-lap recording and
saving remain available in either case.

The [desktop test](../../tests/test_game.py) rides Laguna Seca on the
TZ125, saves a 2′04.817 lap from the quick page and relaunches with the
option off. It checks the loaded and empty slots separately. See
[the two crossing rules](recording.md#free-run-and-time-trial-ghosts).

### Photos and slideshows

The two quality settings have distinct native consumers. TT `184210`
reads `+1794` for a card photo and `183A10` reads `+1804` for a USB
export. Online uses the same branches in `18CF98` and `18C740`.
TT `180320` and Online `189168` map Standard, Fine and Super Fine
to 50, 80 and 95. The [menu overlay](../../tools/menu.patch) passes
[the preview's RGB pixels](../../src/tt/photo_output.h) to GT4R's
encoder for USB output. It retains the focus box and the original
card JPEG. The live viewfinder has the disc's destination picker.
Developing an existing film uses GT4R's direct card save.

The live [project](../../src/game/project.cpp) supplies the same saved
list and image callbacks to `MenuSlides` as Online Beta. A demo face or
an empty list uses TT's disc photographs. In `SlideRoot`, `music_init`
sets the volume to `1.3 × slide_bgm_volume_raw / 128`. The player sends
that as the fifth argument of `startStreamEx`. Applying the option
again in the mixer would double the attenuation.

### Random choices and playlist order

TT's `MRandom::GetValue` (`26E0A0`, Online `435720`) has two paths.
A third argument supplies a private seed. Both programs subtract the
converted bounds, multiply by one draw and add the lower bound before
truncating. The two-argument version and the instance method `getValue`
(`26E240`, Online `4358C0`) use shared state. They subtract the integer
bounds before conversion. `4B2B08` adds a clock sample to the next
generator word before it becomes a float. Only the generator word
advances the shared state. The [menu adapter](../../src/tt/menu_draw.h)
uses GT4R's monotonic microsecond clock. It reproduces a draw with the
same input state and counter. Independent visits can pick different
riders, outfits and music.

A new US rider gets a random starter. The title first draws a
playlist seed. In `boot`, `initGarage` then indexes the six-entry
`InitData::garage_carlist`, constructs that model, asks for its
paint count and draws again. It assigns the resulting model and
paint through `garage.addNewCar`. The [desktop test](../../tests/test_game.py)
can supply a constant counter in `TTR_MENU_COUNTER` (unsigned
decimal) for repeatable input scripts. This replaces the clock
sample alone. The generator, list indexes, paints and normal dialog
flow still come from the program and scripts. Leave it unset for play.

`MPlayList.initShuffle` (`168498 → 3FE7B0`, Online `3140D8`) makes a
fresh generator from the list's saved seed. `3FE948` and Online `314270`
scale its final draw by **32,768** for the next seed. Using 65,536
can leave the first order correct and change the next one. The same
scale is visible at `437F58` in the US retail program. The
[playlist adapter](../../tools/audio.patch) uses the TT path for
both disc lists and race playback. The host's own music library
keeps its existing order rules.

`ttsession --boundary menu-draws` compares 1,024 private draws and
1,024 shared draws with the original arithmetic, supplying a controlled
counter to both. It follows the VM's two lists through 240 builds and
12,600 row checks. Each case rebuilds twice, switches to straight
playback and shuffles twice more. Cases include empty selections, a
single enabled track, partially enabled lists and the 128-row limit.
The comparison checks order, played flags, position, the empty flag
and the next seed.

### What the tests cover

[Menu tests](../../tests/test_menu.cpp) move focus with ordinary menu
keys, apply changes on all nine disc pages and reload them in a fresh
runtime. [Desktop tests](../../tests/test_game.py) enter both host
editors, check a legacy mapping, change riding mode, switch cameras and
exercise picture correction, transmission, best line and clock expiry.
The nested test changes Player 1 to Professional and Player 2 to
Semi-Pro through the Display tabs. It reopens Controls through TT,
returns to the title, restarts and checks the brake, tuck and vibration
settings supplied to the two bikes at Laguna Seca.
The course-record test compares in-memory and saved results with automatic
saving off, after a manual save and after enabling it again.

The menu test exports the same preview at all three qualities and
compares the files byte for byte with the shared encoder. The desktop
test checks the quantization table of a Super Fine export with card
quality set to Standard. It saves a slide list, relaunches, loads the
photo in the slideshow and checks the player's volume at 64/128.
The final speaker mix, physical controllers, force feedback, motors
and AC-3 output need separate verification. Host directories stand
in for removable media.
