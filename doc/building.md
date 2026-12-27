# Building QNEmu

## Requirements

- A C++20 compiler (GCC >= 9, Clang >= 12, or MSVC 2019+)
- CMake >= 3.16 (>= 3.20 for the bundled presets)
- Qt >= 6.3 with Core, Gui, Multimedia, Sensors, Concurrent, Qml, Quick,
  QuickControls2 and QuickDialogs2
- libarchive >= 3.x (ROM archive support)
- Qt Sensors (system accelerometer input for MBC7)
- Google Test >= 1.10 (only when building the tests)

## Quick start

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
ctest --test-dir build --output-on-failure
```

The executable is written to `build/qnemu/qnemu`.

## Presets

CMake presets are recommended:

```bash
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
```

| Preset     | Description                                   |
| ---------- | --------------------------------------------- |
| `debug`    | Debug build in `build/`                       |
| `release`  | Release build in `build-release/`             |
| `coverage` | Debug build with coverage instrumentation     |
| `analyze`  | Debug build with clang-tidy and cppcheck      |

## Options

| Option                     | Default | Description                                        |
| -------------------------- | ------- | -------------------------------------------------- |
| `BUILD_TESTING`            | `ON`    | Build unit tests (requires Google Test)            |
| `QNEMU_WARNINGS_AS_ERRORS` | `ON`    | Treat compiler warnings as errors                  |
| `QNEMU_ENABLE_CLANG_TIDY`  | `OFF`   | Run clang-tidy while compiling                     |
| `QNEMU_ENABLE_CPPCHECK`    | `OFF`   | Run cppcheck while compiling                       |
| `QNEMU_ENABLE_COVERAGE`    | `OFF`   | Instrument the build and add a `coverage` target   |

## Coverage

```bash
cmake -S . -B build -DQNEMU_ENABLE_COVERAGE=ON
cmake --build build --target coverage
```

This requires `gcovr` for GCC/Clang builds, or OpenCppCoverage for MSVC.

## Installing dependencies

macOS with Homebrew:

```bash
brew install cmake ninja qt googletest libarchive
```

Debian/Ubuntu:

```bash
sudo apt install cmake ninja-build qt6-base-dev qt6-multimedia-dev \
    qt6-declarative-dev qt6-sensors-dev libarchive-dev libgtest-dev libgmock-dev
```

Homebrew's libarchive is keg-only; CMake finds it automatically when `brew` is
available. If you use a different prefix, pass
`-DCMAKE_PREFIX_PATH="$(brew --prefix libarchive)"`.

The Qt Quick runtime QML modules (`QtQuick`, `QtQuick.Controls`,
`QtQuick.Dialogs`) are needed to run the GUI; on distros that split them out,
install the `qml6-module-qtquick*` packages for your Qt version.

Qt Sensors is a required build dependency. System accelerometer availability
still depends on the host having a motion sensor; without one, the setting is
locked off and MBC7 games use the keyboard tilt bindings instead.

Qt Multimedia supplies audio output and system camera input for Game Boy
Camera. Camera availability depends on the host having a camera; otherwise the
emulator falls back to the configurable virtual image (or built-in test card).

## Android (experimental)

QNEmu can be cross-compiled for Android (arm64-v8a). The Android build runs
full-screen with an on-screen gamepad (D-pad, A/B, Select/Start) and keeps its
library, saves and screenshots in app-private storage.

Requirements:

- Qt 6.12.1 for Android (arm64-v8a) with Qt Multimedia and Qt Sensors, plus the
  matching Qt 6.12.1 desktop host tools (`QT_HOST_PATH`)
- Android SDK, NDK r30 and JDK 17
- libarchive built as a static arm64-v8a library with zlib support, e.g.:

```bash
cmake -S libarchive-3.8.9 -B libarchive-build -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$ANDROID_NDK_ROOT/build/cmake/android.toolchain.cmake \
  -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=$PWD/libarchive-prefix \
  -DBUILD_SHARED_LIBS=OFF -DENABLE_TEST=OFF -DENABLE_OPENSSL=OFF \
  -DENABLE_BZip2=OFF -DENABLE_LZMA=OFF -DENABLE_LZ4=OFF -DENABLE_ZSTD=OFF
cmake --build libarchive-build --target install
```

Configure and build the `qnemu` APK:

```bash
cmake -S . -B build-android -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$QT_ANDROID/lib/cmake/Qt6/qt.toolchain.cmake \
  -DQT_HOST_PATH=$QT_HOST \
  -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT -DANDROID_NDK_ROOT=$ANDROID_NDK_ROOT \
  -DCMAKE_BUILD_TYPE=Release -DQT_ANDROID_BUILD_ALL_ABIS=OFF \
  -DBUILD_TESTING=OFF \
  -DLibArchive_INCLUDE_DIR=$PWD/libarchive-prefix/include \
  -DLibArchive_LIBRARY=$PWD/libarchive-prefix/lib/libarchive.a
cmake --build build-android
```

The release APK is written under
`build-android/qnemu/android-build/build/outputs/apk/release/` and is unsigned;
sign it with `apksigner` before installing, or pass
`-DQT_ANDROID_DEPLOYMENT_TYPE=debug` when configuring to get a debug-signed,
debuggable APK for `adb install -r`.

On Android the default library folders live in the app's external files
directory, `/sdcard/Android/data/cc.qshen.qnemu/files/QNEmu/Library/{GB,GBC,FC}`.
Copy ROMs or archives there (for example with `adb push`) and refresh the
library.

## Packaging notes

When packaging a macOS `.app` or a Windows build, bundle libarchive (or link it
statically), since Homebrew/vcpkg library paths are machine-specific. libarchive
covers the common ZIP methods (store/deflate/bzip2/lzma/xz/zstd); Deflate64 and
some AES variants are not supported.

When Qt Sensors is linked, also deploy the Sensors library and sensor plugins;
Qt Multimedia needs its audio and camera backend plugins deployed as well.
macOS/iOS app bundles need a motion-usage description
(`NSMotionUsageDescription`) for system accelerometer access and a camera-usage
description (`NSCameraUsageDescription`) for Game Boy Camera system-camera
access.
