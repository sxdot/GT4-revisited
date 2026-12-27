# Research and implementation

Run commands from the TT project root in a macOS or Linux shell. Start with
[the build guide](BUILDING.md) and [the research workflow](REVERSE_ENGINEERING.md).
The game runs without the research tools. For regression tests and fixture
requirements, see [Testing](TESTING.md).

## Implementation map

**Start with [the Online-to-TT implementation map](ENGINE_COVERAGE.md).**
It links the original changes to the standalone code, checks and remaining
gaps in each subsystem. The [program map](specs/program-map.md)
covers both programs, including unpaired functions and script callbacks.

See [the vehicle physics specification](specs/physics.md) for the TT
race step, the motorcycle controller and the original instruction checks. GT4 Online Public
Test is the closer program reference. The GT4 engine's native road query agreed with
TT across 42 courses. Steering, lean, contact, camber and recovery require TT rules.

- [Independent race sessions, License and Challenge judgment](specs/standalone.md)
- [Result writers, awards, championships and garage](specs/awards.md)
- [Continuous four-bike race and full-lap validation](specs/race-validation.md)
- [Race clocks, scoring, places and pace](specs/timing.md)
- [Computer riders and driving lines](specs/drivers.md)
- [Traffic, slipstream, impacts and penalties](specs/opponents.md)
- [Detached rider physics and frame-by-frame recovery](specs/fall.md)
- [Controller sampling and bindings](specs/input.md)
- [Input recording, replay and race clocks](specs/recording.md)
- [Views, controller feedback and sound](specs/presentation.md)
- [Controller frames, rear braking, traction and driving assists](specs/controls.md)
- [From stock parts to race parameters, including the settings sweep](specs/setup.md)
- [Engine changes and historical reference measurements](ENGINE_CHANGES.md)
- [Port assessment](PORT_ASSESSMENT.md)
- [Disc and format evidence](FORMATS.md)
- [Stock bike catalog, static estimates and race corrections](PHYSICS.md)
- [Fuji road tests, steering and coast-down](REFERENCE.md)
- [Dynamic riding posture, controls and 20-bone solver](specs/rider.md)
- [Falling, joint limits, ground contacts and get-up animation](specs/fall.md#continuous-native-fall)
- [Rider fit, skin weights and wheel placement](RIDER_FIT.md)
- [First milestones and acceptance checks](ROADMAP.md)
- [Research workflow](REVERSE_ENGINEERING.md)

## Run the survey

Use a local ISO of any supported release. A second disc is optional. The tool
reads files in memory, writes counts to stdout and sends diagnostics to stderr. It never
modifies either image. No game data is included.

For the survey alone, build `ttsurvey`. For the other tools below, use
[the full test build](TESTING.md#build-the-test-tools). Replace the sample path
with the path to your image. Use US 1.00 for the US-specific comparisons.

```sh
./tools/configure.sh
cmake --build build --target ttsurvey -j 8
export TTR_DISC="/path/to/Tourist Trophy (US 1.00).iso"
build/ttsurvey "$TTR_DISC"
```

An optional comparison uses your own GT4 Online Public Test image.

```sh
export TTR_REFERENCE="/path/to/GT4 Online Public Test (US 1.00).iso"
build/ttsurvey "$TTR_DISC" "$TTR_REFERENCE"
```

A successful exit means the survey finished. Expected diagnostics on this revision include
missing shared menu components, script errors, a truncated `SettingPopup.gpb`, and a missing
body in the first `car/lod` file. See [the measured results](FORMATS.md) before
interpreting a count as working gameplay.

## Additional tools

Build the [remaining tools](TESTING.md#build-the-test-tools) before continuing.
Disc-only checks need an image you supply. Sections that compare recordings or
program state also require your own local captures. File names in examples
identify test inputs and are outside the repository.

## Unpack TT.VOL

`ttunpack` inspects or unpacks `TT.VOL` from a Tourist Trophy ISO image or a standalone
`TT.VOL` file. Keep unpacked assets outside this repository.

```sh
build/ttunpack --info "$TTR_DISC"
build/ttunpack --list "$TTR_DISC" --filter specdb/
work=$(mktemp -d)
build/ttunpack "$TTR_DISC" "$work/tt-unpacked"
build/ttunpack "$TTR_DISC" "$work/tt-bikes" --filter car/open/ --glob '*ttap*'
```

Use `-j <N>` to control worker threads, `--skip-existing` to resume an extraction,
`--keep-timestamps` to restore archive modification times, or `--dry-run` to validate
without writing files.

## Check bike and rider fit

Run the whole catalog or specify one bike model.

```sh
build/ttfit "$TTR_DISC"
build/ttfit "$TTR_DISC" ttap0001
```

The tool checks the bike geometry against the database, poses all complete race rider
presets (18 in the US and Europe, 17 in Japan) and checks skin weights at three detail
levels. It only reads the disc identity and TT.VOL.
See [the measurements](RIDER_FIT.md) for the static pose assumptions
and the limits of the contact checks.

## Check motorcycle physics

```sh
build/ttphysics "$TTR_DISC"
build/ttphysics "$TTR_DISC" ttap0002
build/ttphysics "$TTR_DISC" ttho0012
```

The catalog run compares GT4's stock setup with TT's parts and reads the suspension
controls from the settings script. A model code adds individual geometry, lean clearance
and fixed-gear speed and thrust estimates. The Aprilia and Honda make a useful pair for
[testing rolling radius](PHYSICS.md#the-first-road-test). The probe uses TT.VOL
and makes no calls into the game's simulation.

The [Fuji recordings](REFERENCE.md) give us a first comparison with the game.
Use Python 3, FFmpeg and ffprobe to read speed, gear and tachometer ticks from a private
640×480 gameplay clip. Set `TTR_RUNS` to the external recording directory for the video tests.

## Build and verify race parameters

[Native setup](specs/setup.md) covers the full bike list on each disc.
For stock and single-bike checks, run the following commands with your disc.

```sh
build/ttsetup "$TTR_DISC"
build/ttsetup "$TTR_DISC" --model ttap0003
```

For the comparison and rebuild, set `BEFORE_RAM` to a 32 MiB raw EE memory
image from a US 1.00 Free Run trial.

```sh
build/ttsetup "$TTR_DISC" --compare "$BEFORE_RAM" --sweep
build/ttsetup --rebuild "$BEFORE_RAM"
```

The sweep compares the native equipment, specification and parameters with
TT's setup code. The rebuild measures differences between TT's interpreted
player setup and the parameters in that image.

## Compare the programs and road queries

The US 1.00 disc supplies everything needed for road queries. The
[road tests](../tests/test_ground.py) extract the program into a temporary
directory automatically. To run the comparisons by hand, use a fresh directory
outside the checkout.

```sh
TT_IMAGE="$(mktemp -d)/tt.img"
build/ttunpack --program "$TTR_DISC" "$TT_IMAGE"
build/ttground "$TTR_DISC" "$TT_IMAGE"
build/ttground "$TTR_DISC" "$TT_IMAGE" --triangles
build/ttground "$TTR_DISC" "$TT_IMAGE" --lines
build/ttground "$TTR_DISC" "$TT_IMAGE" --objects
```

`ttground` runs TT's original road routines and compares the answers with native
the GT4 engine on TT's own courses. The extended road run adds every triangle
centroid. Use `--lines` for ADLN preparation, line queries and four speed
profiles on each of the 42 courses. The separate `--recovery` check needs a
32 MiB raw EE RAM image from a running race.

For [static program matching](ENGINE_CHANGES.md#reproduce-the-comparison),
supply a GT4 Online Public Test US 1.00 program image as well. The comparator
accepts flat programs and full 32 MiB EE memory files.

```sh
python3 -I tools/compare_programs.py beta "$GT4_ONLINE_IMAGE" "$TT_IMAGE"
```

## Replay an original race step

Set `BEFORE_RAM`, `NEXT_RAM`, `SECOND_RAM` and `THIRD_RAM` in order.
Use [consecutive 32 MiB RAM images](specs/physics.md#9-checking-the-original-step)
from the same US Free Run trial with controls held steady. Supply each
uncompressed file as a separate argument. Keep the inputs outside this checkout.

```sh
build/ttdiff "$BEFORE_RAM" "$NEXT_RAM"
build/ttdiff --series "$BEFORE_RAM" "$NEXT_RAM" "$SECOND_RAM" "$THIRD_RAM"
```

The first command compares one interpreted step with the next capture. The second
continues from the computed state. Both substitute the hardware clock and one
auxiliary model update. Each comparison reports 34 player fields. Read the errors
in the output even if the command succeeds. Add `--profile` to record execution
counts for the [comparison of routines reached at Fuji](ENGINE_CHANGES.md#what-ran-at-fuji).

## Check the moving rider

The [riding specification](specs/rider.md) gives the motion filters,
record layout and solver differences. The first command compares both
riders with the next RAM image. The second repeats the original step
with external inputs held and compares native targets and bones at each solve.

```sh
build/ttdiff --rider "$BEFORE_RAM" "$NEXT_RAM"
build/tttrace "$BEFORE_RAM" 600
build/tttrace --sweep "$BEFORE_RAM"
build/tttrace --contacts "$BEFORE_RAM"
build/tttrace --drivers "$BEFORE_RAM"
build/tttrace --timing "$BEFORE_RAM"
build/tttrace --paired "$BEFORE_RAM" 600
```

The [phase checks](specs/physics.md#native-phase-comparisons) compare
steering, balance, slip, braking and forces with original TT instructions.
The sweep varies control settings and tire inputs in a disposable copy.
Use `--contacts` to exercise paired impacts, retained contacts and race
penalties on a two-bike or four-bike snapshot. Use `--drivers` to vary the
computer rider's speed, station, surface, commands and nearby traffic.
Use `--timing` for clocks, finish decisions, splits, ranks and pace.
Use `--paired` to compare the native and interpreted sessions step by step.
The optional [race comparisons](specs/race-validation.md) use
`TTR_LAPS/ts1.ram` and `laps1.csv` for the four-bike regression.
Include `timed2.pad` for the controlled turn. For the [Fuji recovery
check](specs/fall.md#continuous-native-fall), provide
`TTR_STATES/fall1.ram` and `TTR_LAPS/fsteps145.csv`.
The standalone recovery and mid-fall rewind test needs only the game disc.
[Continuous riding](specs/rider.md#continuous-riding) also checks body
dimensions and placement with `TTR_LIVE/charef7.ram`, the split-screen
countdown with `TTR_LIVE/count1.ram` and alternating rider updates on all
four slots in `TTR_LAPS/ts1.ram`.
