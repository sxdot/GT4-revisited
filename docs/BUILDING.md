# Building Tourist Trophy R-Spec

Use a Git clone or the `tt-rspec-source.tar.gz` asset from [Releases](https://github.com/sxdot/GT4-revisited/releases).
The release asset includes both engine trees. In a clone, the setup script
initializes `engine/gt4r` and `engine/gt3r` at the recorded revisions. Run it again
after pulling an update. The first build downloads third-party dependencies.

Install Git, CMake 3.21 or newer and a C++20 compiler. Use the TT project root
for all commands. TT stages its engine changes in `build/tt-ui` and leaves
the tracked engine files alone.

## macOS

On Apple Silicon, install the [GT4R build dependencies](https://github.com/matt-pulsipher/GT4-revisited/blob/master/docs/BUILDING.md).
From the TT project root, run

```sh
./tools/configure.sh
cmake --build build --target ttr -j 8
build/ttr "/path/to/Tourist Trophy.iso"
```

For a local macOS app that can open invitations, run
`cmake --build build --target ttr_app -j 8`. Launch `build/Tourist Trophy R-Spec.app`
once from Finder. It uses the same libraries as the command-line build.

Run `build/ttr` to choose an ISO or CHD, or pass its path on the command line.
Run `build/ttr --version` to see the TT, GT4 and GT3 revisions used by the build.
See [starting a session](GAME.md#starting-a-session) for shortcuts.

The opening films can play in 5.1. Configure with `pkg-config` and
FFmpeg's `libavcodec` and `libavutil` development libraries installed,
then enable Dolby Digital in the game's sound options. Without these
libraries the [movie player](specs/options.md#movie-sound) uses the
disc's stereo soundtrack. Pass `-DTT_MOVIE_AC3=OFF` to `configure.sh` to
build explicitly for stereo movies.

## Linux

Install the [Linux dependencies](https://github.com/matt-pulsipher/GT4-revisited/blob/master/docs/BUILDING.md#linux)
for the shared engine. Use the TT setup script to configure the game.

```sh
./tools/configure.sh -DGT3R_FETCH_SDL=ON -DTT_MOVIE_AC3=OFF
cmake --build build --target ttr -j 8
build/ttr --version
```

## Windows

For a Windows build check, use a short checkout or source directory and
run `./tools/build-windows.ps1` in PowerShell with Visual Studio 2022,
Desktop development with C++, CMake and Git installed. Add `-VR` for OpenXR.
The desktop workflow also packages ANGLE for PCs without Vulkan.

## Android and Quest

See the [Android build guide](../android/README.md) for the SDK versions, playtest APKs
and headset build. The Quest build includes the OpenXR loader and uses a separate SDL checkout.

## iOS

The mobile workflow compiles an unsigned app. For an iPhone or iPad build,
use Xcode on a Mac. Start with a separate checkout if you already use `build/`
for a desktop build. Set the development team and unique bundle ID to your own values.

```sh
./tools/configure.sh -G Xcode -DCMAKE_SYSTEM_NAME=iOS -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=16.0 -DGT3R_FETCH_SDL=ON -DTT_MOVIE_AC3=OFF \
  -DTTR_IOS_TEAM="YOUR_TEAM_ID" -DTTR_IOS_BUNDLE_ID="com.example.ttr"
```

Open the generated Xcode project under `build/`, select the `ttr` scheme and your device,
then build and run.

## Desktop packages

The packager needs a clean Git checkout with both submodules at their pinned revisions.
On Apple Silicon with Python 3 installed, run

```sh
./tools/configure.sh -DGT3R_FETCH_SDL=ON -DGT3R_SDL_SHARED=OFF -DTT_MOVIE_AC3=OFF \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=12.0 -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build --config Release --target ttr_app --parallel 4
python3 tools/package.py --source
```

The packager compares the running program's three revisions to the checkout
and verifies the app signature and linked libraries. It writes the app ZIP,
source archive and SHA-256 files to `dist/`. The source archive includes
both engine trees. A first build still downloads third-party dependencies.
The manual desktop workflow also builds Windows x64 and Linux x86-64,
and OpenXR variants for Windows x64 and Linux ARM64.
It uploads artifacts for review and leaves publishing to the maintainer.

[Run the tests](TESTING.md) · [Prepare a tagged release](RELEASING.md)
