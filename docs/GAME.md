# Playing Tourist Trophy R-Spec

The native target is `ttr`. Use the [build instructions](BUILDING.md) with a
local US 1.00, Europe 1.00 or Japan 1.02 image. The executable reads the disc in place. It doesn't need
a PS2 BIOS, an emulator, a save state or an extracted game directory.

## Starting a session

Choose your ISO or CHD in the launcher, or pass its quoted path to `build/ttr`. The disc determines
which menu scripts, motorcycle catalog, prizes, films and sound banks load.
Europe prompts for a language on a normal boot. The selected language is
saved for subsequent visits, including direct starts with `--screen title`.
For a fresh European profile, set `TTR_LANGUAGE` to `GB`, `FR`, `DE`, `ES`
or `IT` to choose the initial language. British English is the default.
The disc menus and names use the selected language. R-Spec's own controls
and editor labels remain in English. PAL films play at 25 frames per second.
The native race simulation uses 60 steps per second across releases.

Start normally to create a rider or resume the current one. Type a name on
your keyboard or select letters on screen. Backspace erases a letter and
Enter opens the name confirmation. TT capitalizes the first letter and
accepts up to ten letters. Confirm your height to save the rider. The
game handles memory card prompts automatically. The boot project supplies
the starter bike, gear, riding forms and initial unlocks.
The [starter and paint](specs/options.md#random-choices-and-playlist-order)
are drawn at startup. You may start with a Honda Forza Z, Honda FTR,
Suzuki Skywave Type S or SS, Yamaha Grand Majesty or Yamaha TW225E.
Choose **Home → Bike Details** to read the [description](specs/awards.md#bike-details)
and use Up and Down to scroll. Start or Cross skips the startup notices.
On the title menu, select Arcade Mode for a one-off ride. For a short test of
progression, select Tourist Trophy Mode, go to License School, choose the
Novice license and start the first test. Finish, return to the map, quit and
reopen the game. Check the medal and the best time in the same test.

For another rider, open **Riders → New rider** in the launcher.
TT's keyboard and height selector open before a new file is created.
Triangle erases a letter. Select on this keyboard returns to the list
without changing the current rider. Open a saved rider and choose
**Load rider** to continue. Import makes a separate local copy. It
keeps your current rider selected if you already have one. Replays
and photos are managed separately from rider files.

Use **Riders → [rider] → Edit** or **Save editor** to change a
native rider. To ride S-10 on a practice copy, choose **Career → Save as
a new rider**, then **Licenses → Open all tests**. Press Start to save and
load the new rider from **Riders**. The [Save editor guide](SAVE_EDITOR.md)
covers ceremony choices, automatic backups and restoring another slot.

| Argument | Where it starts |
| --- | --- |
| `--screen game` | Power on, rider setup or resume, then the opening movie |
| `--screen title` | The disc's title menu, skipping the startup and name entry |
| `--screen career` | TT World with the current rider, or the title if none is loaded |
| `--screen race` | Direct start with the launcher's last bike, paint and course. Defaults to Tsukuba. |
| `--screen quickrace` | Quick race with selectable bike, course, transmission, laps and opponents |
| `--screen online` | [Online battle](ONLINE.md) with session codes, LAN discovery and direct connections |
| `--host`, `--join CODE` | Create or join an online lobby using the configured relay. With the relay set to None, `--host` starts a LAN lobby. |
| `--screen eventcreator` | Custom race with start type and contact penalty choices |
| `--screen theater` | Replay Theater |
| `--screen hub` | R-Spec launcher |
| `--screen database` | Bike database |
| `--screen controls`, `settings`, `saves` or `saveeditor` | The corresponding launcher page |

Press Select or tap **R-Spec Menu** on the title to open the launcher.
[Online battle](ONLINE.md) follows **Quick race**.
Triangle or Square starts the
title's demonstration sequence when the idle timer is enabled. Cross
or Start skips the opening. The default loading pages use TT's artwork
and the disc project's own event text. Choose **Settings → Display →
Loading pages → Quick** for short transitions.

### R-Spec menu

**Play** returns to the game. The disc selector sits in the header. Move
up from the first row to reach it with a controller. Tap or click a row to
open it. Drag a list or scroll the wheel over it to see more choices. A tap
stops a moving list. The header's **Back** button, Triangle and right-click
return to the previous page.

In **Bike database**, search by maker or model, or choose **Index** to
scan two columns of bikes. The spec sheet shows power and torque in your
chosen units when the bike has published figures. On short displays, scroll
down for the engine curve. With a controller, press Right to scroll the
sheet with Up and Down, then Left to return to the list.

Use **Finish** (Select) on bikes with multiple paints. **Inspect** (Cross)
opens the model viewer. **Quick race** (Start) carries the bike and paint
into setup. **Ride** stays available while you scroll through the grid and
race rules.

**Bike** opens **Makers** with the current bike and paint above the
grid. Open the highlighted maker or choose another. **All makers** and
**Find** work across brands. Up and Down browse bikes, Left and Right
change paint, and Start lists the finishes. For one bike with several
finishes, the list shows paints immediately. Cross or **Use bike**
confirms both choices and returns to setup. Triangle goes back to
Makers. Triangle there cancels without changing the bike.

In ride setup, select **Course** to browse layouts. Left and Right on the
setup row still cycle courses. In the list, Up and Down preview a layout.
L2 or F opens **Find**. Accepting the search narrows the list. Cross or
**Use course** applies the highlighted layout and returns to setup.
Triangle or **Back** keeps the original choice. On touch, drag to scroll
and tap a row to see the disc's course picture, map and distance.

The R-Spec pages use the available landscape area. The in-game menus use
TT's projects. Their 640 × 480 page fits within the host window. The dark
margins on a wide display are outside that page.

For a bug report, open **Settings → Disc & saves → About** or run
`build/ttr --version`. Both show the TT, GT4 and GT3 revisions compiled
into the game. TT can use a newer GT3 revision than the one recorded by GT4.

### Controls

In [Online battle](ONLINE.md), Start opens the local pause window while the
race continues. Press Select there for the camera, gearbox and retirement
controls. Leaving as host brings everyone back to the lobby.

Use the D-pad, Cross to confirm and Triangle to go back. Follow the button
legend on each page. Some screens, including fitting, assign Square to cancel.

Open **Controls** in the launcher or **Options → Settings** in TT and
confirm **Controller Settings**. Both open the same editor. Each player
has two choices that work together.

- **Race controls** assigns physical inputs. Modern is the default.
  Classic uses TT's original assignments. Editing a race binding makes
  a Custom layout. Button swaps and stick reversals from a PS2 save
  don't apply a second time.
- **Riding mode** determines how TT uses those inputs. In Normal, the
  main brake operates both wheels and the rider can tuck automatically.
  Semi-Pro keeps combined braking and makes tuck manual. In Professional
  the main brake operates the front wheel alone. Use the rear brake and
  tuck separately.

**Steer (an axis)**, **Steer left** and **Steer right** all control the
same steering input. Hold **Left/Right** or **A/D** to lean into a turn.
The bike takes time to bank, so a brief tap can move the rider with
little change in direction. Moving the rider forward or back shifts
weight independently. License School disables weight shifts and automatic
tuck. Strict Judgment also disables weight shifts.

| Keyboard defaults | Modern | Classic |
| --- | --- | --- |
| Steer | Left / Right or A / D | Left / Right or A / D |
| Throttle | Up or W | W |
| Main brake | Down or S | S |
| Rear brake | Space | C |
| Tuck | F | Z |
| Shift weight forward / back | V / B | Up / Down |

| Controller defaults | Modern | Classic |
| --- | --- | --- |
| Steer | Left stick or D-pad left/right | Left stick or D-pad left/right |
| Shift weight | Left stick up/down | Left stick or D-pad up/down |
| Throttle | R2 | Cross or right stick up |
| Main brake | L2 | Square or right stick down |
| Rear brake | Circle | R2 |
| Tuck | R1 | L2 |
| Shift down / up with manual transmission | Square / Cross | L1 / R1 |
| Look back | R3 | Circle |
| Walk the bike backward (hold at a stop) | L1 | Triangle |
| Change view | Triangle or Select | Select |
| Toggle the loaded ghost | D-pad up | R3 |
| Pause or resume | Start | Start |

In Normal, automatic tuck can engage above 50 km/h at full throttle
with little cornering load. Classic reads Cross and W as digital presses,
which don't trigger automatic tuck. Push the right stick fully up for
analog throttle or hold L2 or Z to tuck.

In Classic, Left and Right on the D-pad or arrow keys take priority
over Up and Down. To shift weight while turning, steer with the stick
or A/D.

Change **Move forward** and **Move back** separately in Controls. Modern's
right stick looks around in chase, helmet and road views. D-pad Down
toggles the riding line. To configure player two, use
**Settings → Controls → Player 2** in the launcher.

In **Settings** and the **Save editor**, Tab and Shift-Tab cycle through sections.
Escape closes an open dialog or detail page first. From a row, Escape moves to the
section list. Use Up and Down to browse, Return or Right to reopen the section,
or Escape again to go back. Reopening the same section keeps your place.

On desktop, **Mouse steering** maps horizontal position in the window
to lean. The center is straight ahead. Choose **Steer** or also use the
left button for throttle and the right button for brake. Adjust the
lock-to-lock width for sensitivity. Pausing releases the cursor.

**Rumble strength** adjusts each player's motors independently. The
**Triggers** controls adjust brake resistance and throttle feedback
on supported controllers. **Rumble** is independent of the button layout. Classic uses TT's motor
levels. Automatic and Modern add the shared R-Spec tire and impact
effects. Off also disables trigger effects for that player. For a wheel,
set rotation, Force feedback and Centering spring in Controls. TT saves
the original car steering options, but its bikes use the lean controls.

In an offline race, pause and press **Select** to open the shared controls. New
button bindings and vibration settings take effect on Resume. Your
current attempt keeps its riding mode. **Retry** in License School or
Challenge uses the new riding mode. In 2P Battle, start a new Battle
to apply it. [Retry behavior](specs/options.md#applying-changes-on-retry)
also covers the transition from replay.

**Options → Screen** opens the shared Display Settings. Picture Quality
stays in TT's menu. See [the settings map](specs/options.md).

In the launcher's camera settings, **Views** cycles through Chase, Helmet and Road.
Choose **All** to add Far, Close, Fork and Tail. Enabled cameras from
the editor appear after either set. Both players keep their own view.
Turn off **Camera shake** to steady the picture. **Bike detail in races** controls
the race models. Lighting, spray, depth of field and the other
[display choices](specs/options.md#display-and-replay-effects) use the
same settings as GT4R.

Use **Riding Options** to pick tires before entering Arcade. On the grid,
**Quick Tune-up** changes the player's power, weight, gearing, tires,
transmission and riding form. Fixed gearboxes disable the speed slider.
Street bikes use a single tire choice. Racing bikes can mix front and
rear compounds. [These settings](specs/setup.md#arcade-setup-and-quick-tune)
travel with a saved ride or ghost and leave garage sheets alone.

For Single Race and 1-on-1, set laps, penalties and tire wear in
**Options → Arcade**. Set the Arcade time limit there as well. It also
applies to Time Trial. For unrestricted practice, leave it off.
**Strict Judgment can give a ten-second penalty even with penalties
set to None.** This follows [TT's contact and course rules](specs/timing.md#arcade-single-and-1-on-1).
After the finish, the [live results](specs/timing.md#live-single-player-and-championship-results)
keep updating as opponents cross the line.

In a pursuit, the [board](specs/presentation.md#challenge-board) shows
laps left and your position. `L3P2 −3` means three laps left, second
place and up to three seconds behind. After you take the lead, the
lower line counts down the time you need to hold it. You can still
win if your position changes on the very last tick.

In License School and Challenge the [test result](specs/timing.md#license-and-challenge-results)
opens over a live course. Use the movie's Retry or Exit choice.
If you lose a pursuit at the line, the camera circles the bike
without opening that movie. Press confirm, cancel or Start to return,
or wait about 20 seconds. Replays can include up to eight seconds
beyond judgment. Your time and ghost finish at the scored step.

For a two-player battle, select the two bikes in Arcade Mode. The
disc's Options control the lap count, handicap, boost and tire wear.
A positive handicap puts player two farther behind the line. Choose
stacked or side-by-side views in the host display settings. See the
[split-screen presentation](specs/presentation.md#split-battle) and
[race rules](specs/timing.md#two-player-options). The results page opens
after either player finishes. The other player can keep riding. Exit
plays the recording. Start opens the pause menu in a two-player replay,
where Retry returns to the live starting grid.

In TT Mode, [Preview](specs/standalone.md#event-preview) runs a live
race with computer riders. Cross switches between trackside and
onboard views, Up and Down change riders and Square switches to or
from Dive. Select pauses. Select, Triangle or Square resumes. Press
Start while the race is moving to return to the course page. Preview
doesn't add mileage, points or a race result to the rider file.

In TT Mode, choose **Photo Mode → Photo Ride** and a course. Ride
until you want to take a picture. Pause, choose **Exit** and confirm
to watch the ride automatically. Select opens the viewfinder and
returns to replay. **Best Shot** on the course page offers the
[course's marked shots](specs/recording.md#photo-ride) from the same ride.

In a replay, Start leaves playback. Use Select for playback controls, or for
the viewfinder in the photo paths. Set **Replay pause** to **Pause and seek**
to use Select for playback controls in all three paths. R3 opens the
viewfinder in either setting. The paused replay
can seek by time and single frames. A best lap and a full race have different
save actions. Square cycles the replay style. In [Dive](specs/presentation.md#dive-replay),
Cross requests another shot. In a normal course shot, hold Triangle to
zoom in on the rider. In a live race the [course camera](specs/presentation.md#course-cameras-and-falls)
takes over while your rider is down. Your previous view returns when
you remount. Both halves of a split race switch independently.

**Automatic Ghost** in Race Options promotes a faster valid lap. You can
also use **Load Ghost** on the course page with Automatic Ghost off.
Choose a recording that matches the bike, event and circuit. R3 hides
or shows the rider. [Lap timing and playback](specs/recording.md#free-run-and-time-trial-ghosts)
continue either way. See
[the replay implementation](../src/game/playback.cpp) and the [TT input
format](specs/input.md) for the mapping and sampling rules.

In the replay viewfinder, save a picture to **USB** to export an ordinary
JPEG to `photos/img0001.jpg` and subsequent names under the data directory.
USB quality and card quality are independent. **Photo Lab** can develop
saved film, add the resulting photo to a slideshow and play that list
after a restart. See [photos and slideshows](specs/options.md#photos-and-slideshows).

On hard surfaces, a bike can scrape even when it is moving too slowly
to throw sparks. [Contact sound and sparks](specs/presentation.md#scrapes-and-sparks)
follow each bike through a replay, including when you rewind. Both
split-screen views show smoke. To see sparks in Battle, use a full-screen
replay.

### Opening soundtrack

The Sound page's Dolby Digital option selects the opening films'
[5.1 track](specs/options.md#movie-sound) on builds with an AC-3 decoder.
The ending and installations without a decoder use the stereo mix.
The host audio device determines how many speakers you hear.

### Race music

Use the launcher's **Settings → Audio** to choose game tracks, songs
from your music folder or a mix. The default race playlists have 14 enabled
tracks in the US, 19 in Europe and 7 in Japan. With the song caption enabled,
use L1 and R1 on pause for the
previous and next songs. The launcher also supports mapping those
actions. Race and replay music switches are independent. A live License
or Challenge stops the racing playlist even with music on. The disc's
[shuffle order](specs/options.md#random-choices-and-playlist-order)
depends on the seed left by the preceding shuffle.

Previews use the replay volume settings. In Dive, [race effects fade
down](specs/presentation.md#race-effects-volume) to about a fifth of
their usual volume. Square changes the style and restores the normal
level when you leave Dive.

Tire sounds follow each course's surface list. The
[race mixer](specs/presentation.md#note-allocation-and-mixed-output)
keeps silent loops advancing while they have a voice, including
tunnel sounds heard by different players in split-screen.

### Progress and recordings

`TTR_DATA_DIR` overrides the host's TT data directory. For a test session,
run the following from the repository root.

```sh
export TTR_DATA_DIR="$(mktemp -d)"
build/ttr "$TTR_DISC"
```

Use the same directory to check a restart or switch between releases.
Host settings in `config.ini` are shared. Under the save directory, each
disc has its own riders, replays, game options and virtual memory card.

| Disc | Rider folder | Replay folder | Game options and `memorycard` folder |
| --- | --- | --- | --- |
| US | `tt/riders` | `replays` | Save directory |
| Europe | `tt/SCES-53372/riders` | `tt/SCES-53372/replays` | `tt/SCES-53372` |
| Japan | `tt/SCPS-15105/riders` | `tt/SCPS-15105/replays` | `tt/SCPS-15105` |

The game options file is `gt4r-options.txt`. Prize IDs, available bikes and
lesson IDs differ. Open a rider or replay with the release that created it.
Older files with no region field belong to the US release.

`.ttr` holds the local rider's garage, settings
and results. It keeps the [garage position, date and ride history](specs/awards.md#ride-history-and-garage-order)
for each paint. [Arcade unlocks and prize counts](specs/awards.md#arcade-availability)
are saved separately. Older files recover the selected bike, but cannot recover
past dates, ride order or the exact count of prizes that never entered the garage. `.ttrp` is the R-Spec replay container with a TT setup, recorded
inputs and an optional best-lap window. Use separate directories for different
builds while the formats evolve. The [save editor](SAVE_EDITOR.md#edit-a-ps2-memory-card)
opens the active release's PS2 save and writes edits to a new image under
`exports`. One card can hold US, European and Japanese saves together.
The card includes all three setups for each stored motorcycle.
Native replays stay in the release's replay folder.

In **Replay Theater**, select a replay and use **Add to playlist**.
Choose **Playlist** and Play to cycle through the saved rides. Start
leaves playback. At the title screen, an idle demonstration can play your
list. Press Start to return to the title. The [title camera](specs/recording.md#title-selection-and-camera)
starts in Plain or Dive independently of Replay Theater preferences.
The game looks for a local copy of each original demonstration in turn.
Missing slots can bring up the opening movie sooner. [Playlist behavior](specs/recording.md#replay-theater-and-playlists)
includes missing files and the difference between a single replay and a list.

With **Auto Save** off, your results and calendar changes stay in
memory until you save. In TT Mode, open **Home → Save** and confirm
before closing the game or switching riders. The [settings map](specs/options.md) describes
which changes the host saves separately.

If a menu save fails, free disk space or restore write access, then
choose **Retry save**. **Keep in memory** continues with your progress
for this session. It leaves Auto Save as configured. Use **Home → Save**
before quitting or switching riders if the game hasn't saved again.

In Time Trial or Free Run, complete a valid lap and return to the quick
menu. The session best lasts for this visit. Open **Ranking** to see the
[motorcycle, date and time](specs/awards.md#time-trial-and-free-run)
for each of the ten fastest entries on that course. Select a row to
remove it and confirm the prompt. Loading another rider switches tables.
Leaving Free Run advances the [calendar](specs/awards.md#calendar-and-mileage)
once. In Challenge the prize bike advances it on delivery. If you quit at
the ceremony, load the same rider to pick up the pending reward.

For a [suspended championship](SAVE_EDITOR.md#resume-a-championship),
open the PS2 save with the matching disc and check the next round and
standings in **Career → Current series**. Save a native rider, load it
and continue from **TT Mode → Race Events**.

### Suspending a race

In a solo offline Single Race or Duel, press **Start** after the race
starts, then **Select → Suspend and exit**. Confirm the save. This also
works in Quick race and regular races from the event creator. It leaves
the race unfinished and gives no result or reward. Each release has one
slot, and the game asks before replacing it.

Choose **Resume race** in the R-Spec menu with the same disc release
and gameplay mods. The game uses the saved grid, rules and inputs to
rebuild the race, checks the riders and clock, then pauses at the saved
moment. Press **Start** to ride. Restoring longer races can take time.
Triangle cancels the load and keeps the save.

The slot is `race.ttrs` next to the release's `riders` folder. Finishing,
restarting or exiting the resumed race clears its slot. Closing the app
or a failed load keeps it. TT Mode championships use their own progress
system. Timed runs, lessons, challenges, replays, photos, split-screen
and online races do not use this slot.

### Native replays and ghosts

Use **Replay** on the results page to watch the last ride. When the
game offers **Save Replay** or **Save Ghost**, choose a name and
confirm the save. Watch a saved ride in **Replay Theater → Replay**.
To race a ghost, select the matching event, course and motorcycle, then
choose **Load Ghost** or **Load Best Run Replay** where available.
A full recording and a best lap can share a folder.

To move an existing native recording between installations, copy its
`.ttrp` file into the [matching replay folder](#progress-and-recordings)
while the game is closed. Use a different name if a file already exists.
PS2 card copies preserve existing replay files on the image. The save
editor only transfers the rider and garage into R-Spec.

The launcher's `--record video.mp4` option captures the screen with
FFmpeg. Add `--record-frames 300` to stop after 300 frames. Video files
play in a video player. Replay Theater uses the recorded controls and
bike setup in `.ttrp` files.

### Performance benchmark

Open **Settings → Display → Performance benchmark** with a disc loaded.
The game starts a separate copy at your window size and measures four
bikes at Tsukuba. Wait for the results to appear back in Settings.

- **Measure current settings** tests your selected graphics options and
  resolution. It stores the timings in `device_test_current.ini`.
- **Recommend settings** tries quality levels for a 60 fps target. It
  saves the result in `device_test.ini` for **Automatic** options on this
  device. Manual choices stay in place until you select **Apply benchmark
  settings** or change them yourself.

The two results are independent. Compare frame times and the reported
3D resolution together, especially when dynamic resolution is enabled.

### Replay benchmarks

Use a native `.ttrp` from the same disc release. For example, save a
License School run and pass its file to the desktop game.

```sh
build/ttr "$TTR_DISC" --benchmark "/path/to/ride.ttrp" \
  --benchmark-out result.json --benchmark-warmup 120 --benchmark-music off
```

TT runs the recorded inputs once to establish a reference, then restores
the start and renders one simulation tick per frame. It checks the final
bike and rider states, race clock and timing against that reference. This
checks repeatability on this build. It cannot certify a match to the
original console. Loading, the start hold and warm-up frames are excluded
from the measured frame times.

Check `valid` before comparing reports. A bad recording, an incomplete
playback or too few frames produces a failed run. The JSON includes the
TT and engine revisions, rendering settings, active mods, frame times
and replay check. The benchmark blocks input and settings writes. It
runs without a window by default. Use `--visible` to watch it or
`--benchmark-timeout 180` to set a time limit in seconds.

### Original demonstrations

The title and License School can play compatible local `.ttrp` files.
Use a `demonstrations` directory under the application data folder for
the US release, or beside the release's `replays` directory for Europe
and Japan. Keep a separate copy of the original recording.

| Slot | Filename |
| --- | --- |
| Title | `Rdemo000.ttrp` through `Rdemo014.ttrp` |
| School | The lesson ID followed by `.ttrp`, such as `uslt10001.ttrp`, `uklt10001.ttrp` or `jplt10001.ttrp` for N-1 |

Leave the title idle to see the attract rides. In School the recording
loops behind the Quick menu. Choose **Demonstration** to restart it
full-screen. Choose **Start** for a scored attempt with your own settings.
Neither preview changes the rider's results.

If a School recording is missing or incompatible, **Demonstration**
uses a generated guide. A missing title ride advances to the next
selection. Demonstrations stay separate from personal saves, best
laps and playlists.

## How TT differs from GT4R

| Area | Reused from R-Spec | TT behavior and source |
| --- | --- | --- |
| UI | App stack, controller and pointer handling, Adhoc VM, layout, glyph and page renderer | [Project screen](../src/game/project.cpp) opens `projects-tt`, `config-tt`, TT text, fonts, GPBs and media. [Menu overlay](../tools/menu.patch) adds TT's named actors, list and widget behavior and native interfaces. |
| Boot and menus | Movie playback, scripted projects and shared transitions | [Title](../src/game/title.cpp) plays each disc's notices and boot flow. [Route](../src/game/route.cpp) connects project requests and the race screen. |
| Garage and gear | Model decoding, scene renderer, motion channels and skinning | [Bike stage](../src/game/bike_stage.cpp) uses TT camera and light motions. [Studio](../src/game/studio.cpp) reads the model groups requested by the closet, world map, [Riding Form](specs/rider-editor.md) and award scripts. The editor uses the model viewer’s own lean and two-pass rider fit. |
| Race | Runway, course scenery, camera paths, input devices, audio and HUD primitives | [Native race](../src/game/race.cpp) advances a two-contact motorcycle simulation at 60 steps per second. [Physics](specs/physics.md) documents the controller, engine, suspension and integration. |
| Lighting | GT4R reflection rows and GT3R lamp glows, visibility and billboards | [Course view](../src/game/track_view.cpp) reads the course's light strengths and follows [lamp mounts](../src/tt/bike_lamps.h) on the fork. |
| Career | Scripted quick pages and garage objects | [Career](../src/game/career.cpp), [events](../src/tt/events.cpp), [progress](../src/tt/progress.cpp) and [card](../src/tt/card.cpp) handle TT's events, records, gear and rewards. |
| Playback | Replay container, camera scripts, scrubber and photo controls | [Ride log](../src/tt/ride_log.cpp) stores the grid and controls. [Ghost](../src/game/ghost.cpp) runs an isolated race. [Photo](../src/game/photo.cpp) samples exposures from native playback. |

[Game.cmake](../tools/Game.cmake) uses the shared landscape menus and course picker directly.
It applies the [app overlay](../tools/app.patch) and menu changes to copies in the build directory.
The [online UI overlay](../tools/online_ui.patch) adapts the lobby labels and keeps rider names
from overlapping during races. [Bike database](../src/game/bike_database.cpp) and
[ride setup](../src/game/setup.cpp) supply TT's data and actions. Both engine
checkouts stay pinned. Never distribute local assets, emulator memory,
recordings of the original program or extracted menu projects with a build.

## Release checks

For the US smoke tests, follow [Testing](TESTING.md#desktop-smoke-tests).
For Europe or Japan, configure the project and set `TTR_DISC_EU` or `TTR_DISC_JP` to the ISO path.

```sh
cmake --build build --target ttr tt_menu_test tt_ride_test -j 8
TTR_GAME_UI=1 python3 tests/test_game.py RegionalGameTest -v
```

These tests check the five languages and three extra bikes in Europe.
On both releases they play N-1 through to a saved replay, restore a backup
in the editor and verify that the ending remains unlocked after restarting.
With multiple images set, they switch discs in one temporary profile and verify that the
previous rider, game options and replay stay intact. Include the US image
with `TTR_DISC` to check the original save paths as well.

Set `TTR_GAME_SCHOOL=1` alongside `TTR_GAME_UI=1` to drive all 40 lessons
through the menus, including each class's certificates and prizes. Run
`RegionalGameTest.test_school_career` for Europe and Japan or
`GameTest.test_school_career` for the US. These longer tests use
`tt_ride_test` to generate controller inputs for each disc.

Run the [ten desktop tests](../tests/test_game.py) from the repository
root with `TTR_DISC` set to the US 1.00 disc image. They run the game
and its renderer with scripted input. Each test uses a temporary data
folder. No emulator, personal rider or captured recording is required.

```sh
cmake --build build --target ttr tt_ride_test -j 8
TTR_GAME_UI=1 python3 tests/test_game.py smoke -v
```

| Player flow | What must work |
| --- | --- |
| First launch | Start without a screen override, name a rider, quit and return to TT World with that same save. |
| Controls | Start a ride from the touch launcher. Route controller settings to R-Spec and keep the two riders' settings separate. |
| Arcade | Finish a duel, see the result and watch the replay. Start 2P Battle and check both views. |
| Saves | Decline and accept a manual save. Edit a rider, recover the original from backup and start S-10 on the edited slot. |
| License School | Earn N-1 gold, save the ride, reopen it in Theater and retry with the ghost. |
| Challenge | Restart before accepting the prize. Check the awarded bike in the garage after another restart. |
| Championship | Resume a series, recover from a blocked save without advancing twice and return to the event page after the final round. |

After changing an engine pin, check a fresh build and an incremental
build. Both should use the same shared menus and launch with the
revisions reported by `ttr --version`.

Investigate a failure that blocks a ride, changes an outcome, breaks
controls or risks a save before release. Use the failing test name,
build and first visible symptom to reproduce it. The [engineering
map](ENGINE_COVERAGE.md) keeps the outstanding reference comparisons
separate. Real controller feel and sustained performance still need a
hands-on check on the target machine.

## What the checks establish

- [Independent race sessions](specs/standalone.md) compare the complete
  native scheduler with TT, including a four-bike finish, returns to
  the road, License grades, course objects and Challenge judging.
  [Award tests](specs/awards.md) exercise the handoff to the disc menus.
- The [race comparison](specs/race-validation.md) uses continuous original
  execution and paired substitutions. It measures the listed state and phases.
  A match there does not establish end-to-end native game parity.
- The setup suite checks stock and individual changes against a loaded reference
  when `TTR_STATES` is present. The native ride suite can exercise every bike,
  all circuits, all 40 license tests on each disc and replay determinism.
  [The disc integration suite](../tests/test_career.py) also drives
  qualifying and three rounds of a championship with a CPU rider,
  reloads the rider file and verifies the prizes. The [application
  test](../tests/test_game.py) wins the FTR Challenge and restarts
  before and after accepting the bike. [All 92 Challenge starts](specs/standalone.md#three-rider-challenges)
  cover the handover to the player, including both rivals in 16 events.
  For input diagnosis, set
  `TTR_TRACE_INPUT=1` to log [pad samples](specs/input.md#host-steering).
  School plays an installed recording or generates a local practice ride. Both Grand Valley signal courses exercise
  all 40 left/right patterns, with a rider and a full countdown.
  [Grand Valley signs](specs/standalone.md#grand-valley-signal-tests)
  light on the circuit. Retry draws again, and playback follows the
  recorded pattern. The local guides use a fixed practice sequence.
- [Entry selection](specs/rider.md#selecting-the-rider-and-fitting-the-body)
  checks the script's outfit, bike assignments, height and skin dimensions.
  [Continuous pose checks](specs/rider.md#continuous-riding) cover a moving
  Challenge start, a four-bike race and a split-screen countdown. The
  [Fuji comparison](specs/fall.md#continuous-native-fall) continues through
  a fall and rejoining with both contact settings. The native Tsukuba check
  stages a fall on grids of one and four bikes, restores a mid-slide checkpoint
  and compares every joint through rejoining. Films preserve solved poses.
- The native UI has been exercised through boot, rider creation, title, opening movie, Arcade,
  TT World, Garage, gear fitting, riding form, License School, an N-1 finish,
  returning to the next test, saved best lap, ghost loading, Replay Theater,
  photo capture, film development, three rounds of championship retirement
  and both two-player layouts. The [Street Machine Cup test](specs/standalone.md#starting-from-the-garage)
  rides three laps from a garage entry at Grand Valley East, views the
  recording and checks the saved best lap, mileage, place and date.
  The optional [scored championship](specs/awards.md#verification)
  test drives nine laps with two restarts. With `TTR_DISC` set, run
  `TTR_GAME_UI=1 TTR_GAME_SERIES=1 python3 tests/test_game.py GameTest.test_scored_championship`.
  Check each changed screen with the same
  disc, selection, tuning, elapsed animation time and controller state.
- Exact visual and behavioral parity is still under test. Especially check
  projection, shadows, glyph spacing, transitions, riding poses, instruments,
  post-race choices, multi-round events, rare awards and save/resume paths.
  Showing the disc's project alone cannot establish that every action works.

For a reproducible picture without touching a personal rider, use the GT4R
scripted input path. Each named button is a tap. `waitN` holds the current
state for N frames. `shot:name` writes an intermediate PNG beside the output.

```sh
TTR_DATA_DIR="$(mktemp -d)" build/ttr "$TTR_DISC" --screen title \
  --fast --keys 'wait65,shot:top,cross,wait60,cross,wait90' \
  --shot-frame 244 --shot "$TMPDIR/tt-course.png"
```

The game log records RAM and GPU memory at startup, when a ride starts loading,
after the load frame and every 15 seconds. It also takes a reading if the
graphics device is lost. GPU memory can overlap RAM on unified memory systems.

Frames that take over 250 ms before presentation automatically log the time spent
before input, handling input, updating, changing screens and layout, and rendering.
During a ride the warning also shows simulation steps, controller feedback, sound,
scene setup and drawing across both views. Sound can be part of a step. ISO or CHD
reads are counted within the phases on the game thread only. Presentation delays
have a separate warning.

Set `TTR_TRACE_METERS=1` to log each visible rider's instrument frame,
camera, countdown, handover timer, track station, speed, RPM, inputs and
odometer. Compare the frame logged before each shot. The script's wait
also covers page transitions and the return to the race. The [presentation
spec](specs/presentation.md) lists the display fields and reference checks.

See [engine changes](ENGINE_CHANGES.md) for the code comparisons and [the
verification guide](REVERSE_ENGINEERING.md) for reference handling.
