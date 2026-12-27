# Testing Tourist Trophy R-Spec

Run the commands below from the project root in a macOS or Linux shell.
Install the [build dependencies](BUILDING.md) and Python 3 first. The examples
use a single-configuration build with executables in `build/`.

| What you want to check | What you need |
| --- | --- |
| [Synthetic tests and invalid inputs](#tests-without-a-disc) | The test tools. No disc or display required. |
| [First launch, riding and career](#desktop-smoke-tests) | A US 1.00 ISO and a display. |
| [Regional menus and saves](#disc-and-regional-tests) | A European or Japanese ISO. UI tests need a display. |
| [Multiplayer](ONLINE.md#testing) | A local ISO. The native test runs on loopback. UI tests start separate game processes. |
| [Original program comparisons](#optional-research-inputs) | The specific disc, captures or recordings named in each test. |

## Desktop smoke tests

Replace the path with your own US disc image. This is the shortest build for
the ten desktop checks. They use temporary profiles and generate riding inputs
locally. Keep the display available until the suite exits.

```sh
./tools/configure.sh
cmake --build build --target ttr tt_ride_test -j 8
export TTR_DISC="/path/to/Tourist Trophy (US 1.00).iso"
TTR_GAME_UI=1 python3 tests/test_game.py smoke -v
```

The suite covers first launch, touch controls, settings, a duel, split screen,
saves, the editor, a license replay, a challenge and a championship.
For manual checks, see the [release checklist](GAME.md#release-checks).

## Build the test tools

Run this once before the suites below. It builds the native test drivers,
disc survey and comparison tools. Reduce the number after `-j` on a smaller machine.

```sh
./tools/configure.sh
cmake --build build --target ttsurvey ttunpack ttfit ttphysics ttsetup ttdiff tttrace ttground ttsession ttfallcheck ttfloat \
  tt_rig_test tt_physics_test tt_ride_test tt_recovery_test tt_menu_test tt_tour_test tt_audio_test tt_movie_test tt_device_test tt_online_test \
  tt_fall_test tt_rider_joints_test tt_rider_contacts_test tt_rider_constraints_test tt_rider_launch_test tt_rider_writeback_test \
  tt_rider_walls_test tt_rider_velocity_test tt_rider_clip_test tt_rider_grips_test tt_rider_shift_test tt_rider_stride_test \
  tt_rider_feet_test tt_rider_lean_test tt_rider_gaze_test tt_rider_knee_test tt_rider_gesture_test tt_rider_opening_test \
  tt_rider_clearance_test -j 7
```

## Tests without a disc

Use a clean environment so previously exported disc paths and UI settings
cannot enable optional tests. Skips are expected. Check the summary for
failures and errors.

```sh
env -i HOME="$HOME" PATH="$PATH" python3 -B -m unittest discover -s tests -v
```

The release workflow has a separate offline suite that requires Python 3.11
or later. It runs without a native build.

```sh
python3 -B tools/release/test_tag_release.py
```

## Disc and regional tests

Set only the paths for discs you have. Leave the others unset. A variable
set to a nonexistent path can turn a skip into a failure.

```sh
export TTR_DISC="/path/to/Tourist Trophy (US 1.00).iso"
export TTR_DISC_EU="/path/to/Tourist Trophy (Europe 1.00).iso"
export TTR_DISC_JP="/path/to/Tourist Trophy (Japan 1.02).iso"
```

Run individual checks for the disc catalog, unpacker, rider fit, bike physics,
setup and career progression. The career suite also checks the game menus,
movies, device input and audio.

```sh
python3 tests/test_survey.py -v
python3 tests/test_unpack.py -v
python3 tests/test_fit.py -v
python3 tests/test_physics.py -v
python3 tests/test_setup.py -v
python3 tests/test_career.py -v
```

For European or Japanese UI checks, set at least one of `TTR_DISC_EU` and
`TTR_DISC_JP`. To check switching between releases, set multiple disc paths.
The last command runs all enabled desktop gameplay tests.

```sh
cmake --build build --target ttr -j 8
TTR_GAME_UI=1 python3 tests/test_game.py RegionalGameTest -v
TTR_GAME_UI=1 python3 tests/test_game.py -v
```

## Optional research inputs

The [research guide](RESEARCH.md) separates measurements from the disc
from comparisons with recorded game state. Keep your own captures outside
the checkout. No original game files or emulator states are supplied.

| Variable | Input |
| --- | --- |
| `TTR_REFERENCE` | [GT4 Online Public Test ISO](RESEARCH.md#run-the-survey) for comparison with TT. |
| `TTR_RUNS` | [Fuji video clips](REFERENCE.md). The video tests use FFmpeg and ffprobe. |
| `TTR_STATES` | [Fuji snapshots](specs/physics.md#observations) for individual race steps. |
| `TTR_LAPS`, `TTR_LIVE` | [Lap recordings and in-game snapshots](RESEARCH.md#check-the-moving-rider) for continuous comparisons. |

Set `TTR_DISC` to the US ISO for disc-based comparisons. Unset unavailable
inputs. Archived fixtures compressed with Zstandard require a Python
`zipfile` implementation with Zstandard support.

```sh
python3 tests/test_ground.py -v
python3 tests/test_diff.py -v
python3 tests/test_trace.py -v
python3 tests/test_session.py -v
python3 tests/test_ride_trace.py -v
python3 tests/test_race_compare.py -v
```

When reporting a result, include the revisions from `build/ttr --version`,
the disc region and version, the exact test name, and which inputs were
available. Leave disc files, memory images and original program code out
of the report.
