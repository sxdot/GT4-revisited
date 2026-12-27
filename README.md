<img src="packaging/icon.png" align="right" width="96" alt="">

# Tourist Trophy R-Spec

[**Downloads**](https://github.com/sxdot/GT4-revisited/releases) ·
[Supported discs](#discs) · [Player guide](docs/GAME.md) · [Online battle](docs/ONLINE.md) · [R-Spec Menu](docs/RSPEC_MENU.md) ·
[How it works](#how-it-works) · [Build from source](#building) · [Discord](https://discord.gg/FAaYMn8AFM)

Tourist Trophy R-Spec is an open-source, native reimplementation of *Tourist Trophy*.
Pick a bike for a quick race, work through License School or race online with up to five other riders.

**You'll need an ISO or CHD of your own [supported disc](#discs).** Tourist Trophy R-Spec reads the bikes,
circuits, menus, movies and sound directly from your image. No disc assets are included.
You don't need an emulator or a PS2 BIOS.

## Getting started

1. [Choose a package for your device](https://github.com/sxdot/GT4-revisited/releases)
   and open **Tourist Trophy R-Spec**.
2. Select your ISO or CHD. Extract the disc image first if it's in a ZIP. Create a rider
   and set your height. The European disc also asks you to choose a language.
3. For a first lap, press **Select** or tap **R-Spec Menu** on the title screen, then choose
   **Quick race**. Pick a bike and circuit, set your laps and opponents, and choose **Ride**.
   For a career, go to **Tourist Trophy Mode → License School → Novice**.

**Have a PS2 save?** Open the matching disc release and choose **Riders → Import rider or PS2 card**.
TT creates a new rider and leaves your original card image untouched.
The [save editor](docs/SAVE_EDITOR.md#edit-a-ps2-memory-card) can also export an edited copy.

<details>
<summary>Which package do I need?</summary>

Check the [release page](https://github.com/sxdot/GT4-revisited/releases) for available files.
The Mac package may arrive separately.

| Platform | Package | First launch |
| --- | --- | --- |
| Windows x64 | `tt-rspec-windows-x64.zip` | Extract and run `ttr.exe`. |
| macOS 12+ on Apple Silicon | `tt-rspec-macos-arm64.zip` | Extract and open `Tourist Trophy R-Spec.app`. The app is ad hoc signed and has no notarization. |
| Linux x86-64 | `tt-rspec-linux-x86_64.AppImage` or `tt-rspec-linux-x86_64.tar.gz` | Make the AppImage executable or extract the archive and run `bin/ttr`. |
| Android phone or tablet | `tt-rspec-android.apk` | Open the APK on your device to install it. |
| Meta Quest | `tt-rspec-quest.apk` | Sideload the headset build in developer mode. |
| Windows PC VR | `tt-rspec-windows-x64-vr.zip` | Start your OpenXR runtime and run `ttr.exe`. |
| Linux ARM64 with OpenXR | `tt-rspec-linux-arm64-vr.AppImage` or `tt-rspec-linux-arm64-vr.tar.gz` | Make the AppImage executable or extract the archive and run `bin/ttr`. |
| iPhone and iPad | [Build with Xcode](docs/BUILDING.md#ios) | Sign the app with your Apple development team on a Mac. |

</details>

## What R-Spec adds

- **[Bike database](docs/GAME.md#r-spec-menu)** — Browse by maker, inspect a bike, choose a paint
  finish and take that combination straight into a race.
- **[Controls](docs/GAME.md#controls)** — Choose a riding mode and set up steering, braking,
  rider weight shifts and camera views.
- **[Online battle](docs/ONLINE.md)** — Race with two to six riders over LAN, by direct address
  or with a session code. Add CPU riders, tune bikes and [download a mod course](docs/ONLINE.md#racing-on-a-mod-course)
  from the host. [Discord invitations](docs/ONLINE.md#discord-rich-presence) are optional.
- **[Saves](docs/GAME.md#progress-and-recordings)** — Keep multiple riders, edit a practice copy or
  [suspend an offline race](docs/GAME.md#suspending-a-race) and resume it later.
- **[Replays](docs/GAME.md#native-replays-and-ghosts)** — Watch a ride in Replay Theater, race a ghost,
  record video or [compare frame times](docs/GAME.md#replay-benchmarks) on the same lap.

[First-release notes](RELEASE.md) · [Graphics benchmark](docs/GAME.md#performance-benchmark)

## Discs

| Release | Disc ID | Video | Menu languages | Bikes | Challenges | Series |
| --- | --- | --- | --- | ---: | ---: | ---: |
| US 1.00 | `SCUS-97502` | NTSC | English | 132 | 92 | 23 |
| Europe 1.00 | `SCES-53372` | PAL | English, French, German, Spanish, Italian | 135 | 93 | 23 |
| Japan 1.02 | `SCPS-15105` | NTSC | Japanese | 125 | 86 | 22 |

All three releases have 40 License School tests. The counts above follow the playable menus.

**Online riders need the same build and disc release.** European players can choose different
languages. Public 0.1.0 uses protocol 8. If you have an earlier 0.1.0 playtest, update before joining.

## How it works

Tourist Trophy R-Spec is built on two shared C++ engines: [the GT4 engine](https://github.com/matt-pulsipher/GT4-revisited)
and [the GT3 engine](https://github.com/matt-pulsipher/GT3-revisited). It uses the shared road and
rendering systems alongside TT's own [motorcycle physics](docs/specs/physics.md), rider movement
and race rules. The simulation advances 60 times a second on all three disc releases.

We compare individual calculations against the original program and check complete rides
against recordings. The [research guide](docs/RESEARCH.md) explains how to reproduce the
measurements and [what the tests establish](docs/GAME.md#what-the-checks-establish).

## Building

Use a Git clone or the `tt-rspec-source.tar.gz` release asset, which includes both engines.
You'll need Git, CMake 3.21+ and a C++20 compiler. On macOS or Linux, run these commands
from the project root. The setup script initializes the pinned engines in a clone.

```sh
./tools/configure.sh
cmake --build build --target ttr -j 8
build/ttr
```

[Platform build instructions](docs/BUILDING.md) · [Android and Quest](android/README.md) ·
[Running tests](docs/TESTING.md)

## Contributing

[Report a bug](https://github.com/sxdot/GT4-revisited/issues) with your build version,
device, disc ID and steps to reproduce it. For riding differences, include the bike, circuit
and event. You can find the build revisions with `ttr --version`.

Keep original game code, disc images, extracted assets, memory dumps and save files out of
issues and pull requests.

## License

[MIT License](LICENSE) · [GT4 third-party notices](https://github.com/matt-pulsipher/GT4-revisited/blob/master/THIRD-PARTY-NOTICES.md) ·
[GT3 third-party notices](https://github.com/matt-pulsipher/GT3-revisited/blob/master/THIRD-PARTY-NOTICES.md)
