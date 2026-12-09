# TT-Revisited

Tourist Trophy running on [GT4 Revisited](https://github.com/matt-pulsipher/GT4-revisited)'s engine, which is
itself built on [GT3 Revisited](https://github.com/matt-pulsipher/GT3-revisited)'s. Tourist Trophy shares its
codebase with Gran Turismo 4: the same volume format, the same program container and nearly all the same file
formats. So this fork adds Tourist Trophy as one more kind of disc next to Gran Turismo 4 and Prologue. It
contains no game code, data or assets: everything is read at runtime from your own disc image.

**Status: early. The disc and its files read; nothing plays yet.** The app recognizes the disc, decrypts its
program and reads every file in its volume. The courses, bikes, wheels, tires, riders, menus' pictures and sounds
open in the asset browser and in `gt4tool`. What comes next is below, under [Roadmap](#roadmap).

Everything GT4 Revisited does with a Gran Turismo 4 or Prologue disc still works here the same way
([docs/PLAYING.md](docs/PLAYING.md)).

## Disc

Tourist Trophy `SCUS-97502` v1.00 (NTSC-U/C). It is the only release checked so far, and the app shows it as a
verified release. Other releases may read but are not recognized by name yet.

| | Tourist Trophy | Gran Turismo 4 |
|---|---|---|
| Program | `CORE.TT`, encrypted, then GT4's container | `CORE.GT4` |
| Volume | `TT.VOL` (one layer, 7,088 files) | `GT4.VOL` + `GT4L1.VOL` |
| Database | `specdb/TT_US2630/`: GT4's tables plus rider tables | `specdb/GT4_US2560/` |

The key for `CORE.TT` is found in the disc's own boot program each time the disc is opened; none is stored here.
[docs/FORMATS.md](docs/FORMATS.md) "Tourist Trophy" has the layout.

## What works

- **The disc**: recognized, verified, its program decrypted and unpacked (`gt4tool info`).
- **Files**: every file of `TT.VOL` lists and reads (`gt4tool ls`, `survey`, `extract`).
- **Models**: all 5,136 model sets decode with their textures. That covers the 42 course layouts and 132 bikes,
  plus wheels, tires, rider helmets and suits, menu models and race models (`gt4tool model-survey`).
- **Courses**: all 42 roads read, with checkpoints, start grids, pits and walls (`gt4tool runway-survey crs/`).
- **Bike database**: the 132 bikes with their names, paints and specs. Each bike's chassis row is read in GT4's
  layout, so a bike's wheelbase and tires come out as a car's do.
- **Showroom bikes**: Developer tools → Cars lists all 132 bikes by name and draws each one from
  `car/menu/<bike>`: the body with one wheel and tire on each axle, on the middle line. The wheels are not in their
  final places yet: they sit too high and too far back under the front fairing, because where the bike's own data
  puts its axles has not been read. Five bikes (the Suzuka 8 Hours team bikes) have no wheelbase in their rows and
  draw without wheels.

## Roadmap

| Step | What | State |
|---|---|---|
| 1 | The disc: recognized, program decrypted, files and models read | done |
| 2 | Course and bike viewer: courses, bikes with their two wheels, the rider as rigid parts | in progress |
| 3 | A bike on the rails: a bike driven around a course on a fixed line with the race view, camera and engine sound | |
| 4 | Menus: the menu scripts' newer version, Tourist Trophy's own menu classes, the race display | |
| 5 | The rider: bones, skinning and the riding posture | |
| 6 | Bike physics: lean, countersteer, two contact patches, wheelies and stoppies, crashes, the rider's weight | |
| 7 | Computer riders, race rules, Tourist Trophy mode, licenses, replays, saves | |

Steps 1 to 3 reuse the engine almost as it is. Step 6 is new code with no counterpart in the car simulation,
and it is what decides whether it rides like the original.

## Building

```bash
git clone --recurse-submodules <this repository>
```
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo
```
```bash
cmake --build build -j4
```

Needs CMake 3.21+, a C++20 compiler and SDL 3.4+ (found on the system, else built from source). The shared
engine is the `engine/gt3r` submodule; run `git submodule update --init` if it is empty. On Linux the image
`tools/linux/Dockerfile` builds has every dependency (it runs under Docker or Podman). Other platforms:
[docs/BUILDING.md](docs/BUILDING.md).

There are no release packages for TT-Revisited: build it from source.

## Running

```bash
build/gt4r "/path/to/Tourist Trophy.iso"
```

Without a path the app asks for the image (or drop it on the window); it remembers the last one. With a Tourist
Trophy disc open, **Developer tools** has the bikes and courses in the 3D viewer, and the asset browser opens any
file of the disc:

```bash
build/gt4r "/path/to/Tourist Trophy.iso" --browse car/menu
```

`gt4tool` reads the disc from the command line:

```bash
build/gt4tool info "/path/to/Tourist Trophy.iso"
```

Tests: `build/gt4r_tests` runs without a disc. Set `GT4R_TT_DISC` to the Tourist Trophy image to also run the
tests that read it, and `GT4R_DISC` to Gran Turismo 4 or Prologue images (separated by `;`) for theirs. A name
after the program runs only the tests whose names contain it:

```bash
GT4R_TT_DISC="/path/to/Tourist Trophy.iso" build/gt4r_tests tourist_trophy
```

## Documents

- [docs/FORMATS.md](docs/FORMATS.md): the disc's layout and file formats, Tourist Trophy's included
- [docs/formats/database.md](docs/formats/database.md): the car and bike database
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how this sits on the shared engine
- [docs/BUILDING.md](docs/BUILDING.md): building on each platform
- [docs/REVERSE_ENGINEERING.md](docs/REVERSE_ENGINEERING.md): ground rules and workflow
- [docs/PLAYING.md](docs/PLAYING.md): playing Gran Turismo 4 and Prologue on this engine

## License

The code is released under the [MIT License](LICENSE), as GT4 Revisited's is. The engine and the third-party
components it includes keep their own licenses: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).
