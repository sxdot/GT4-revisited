# Tourist Trophy R-Spec for Android

Use JDK 17, the Android 35 SDK and build tools, NDK 27.0.12077973 and CMake
3.22.1 or newer. Set ANDROID_HOME to your SDK. From the repository root,
initialize both engines with `git submodule update --init --depth 1` if
you cloned with Git. The source archive already includes them.

## Phone or tablet

```sh
cd android
./fetch-sdl.sh
./gradlew -Pabis=arm64-v8a :app:assembleDebug
adb install -r app/build/outputs/apk/debug/app-debug.apk
```

Choose your ISO or CHD from the system picker. The playtest uses
`org.ttrspec.ttr.playtest` with its own saves and settings. A debug
build can be updated in place only with the same signing key.

### Frame rate

Under **Settings → Display**, the 90 and 120 fps targets appear on displays
with matching modes at the current resolution. **Unlimited** asks Android
for the fastest mode. **Automatic** thermal control limits rendering to
that refresh rate and can reduce high targets to 60 fps as the phone warms
up. The 30 and 60 fps targets stay fixed. For uncapped rendering choose
**Unlimited**, **Thermal control → Off** and **VSync → Lowest input delay**.

## Meta Quest

Use the headset build on Quest. It includes the OpenXR loader and a separate
version of SDL. From the repository root, run

```sh
cd android
./fetch-sdl.sh --xr
./gradlew -Pquest :app:assembleDebug
adb install -r app/build-quest/outputs/apk/debug/app-quest-debug.apk
```

Both playtests use the same ID. Select the intended device with `adb -s`
if more than one is connected. Menus use a virtual screen. Try a solo ride
with stereo enabled to check eye alignment, rider height and the horizon.

## Release builds

Use `:app:assembleRelease` in place of `:app:assembleDebug`. The release
ID is `org.ttrspec.ttr`. Set TTR_KEYSTORE to an absolute path outside
the checkout and TTR_KEYSTORE_PASSWORD to its password. TTR_KEY_ALIAS
defaults to `ttr` and TTR_KEY_PASSWORD defaults to the keystore password.
Without the keystore, the release APK is unsigned.
