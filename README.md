# Ambience (unofficial port)

![The Ambience editor](docs/screenshot.png)

An unofficial preservation port of Ambience, the free reverb by Magnus Jonsson of Smartelectronix, as a JSFX, VST3
and CLAP. It was made to help keep Ambience usable. It is based on the behaviour of the 32-bit Windows VST2 version
(25 October 2003).

This project is not affiliated with or endorsed by Magnus Jonsson or Smartelectronix. All credit for the original
design and sound is theirs. The original plugin is not included.

**Magnus: if you would like this project changed or taken down, please open an issue and it will be done.**

## Downloads

Each release has:

| File | Contents |
|---|---|
| `Ambience-<version>-Linux.zip` | VST3 and CLAP, x86_64 |
| `Ambience-<version>-Windows.zip` | VST3 and CLAP, x64 |
| `Ambience-<version>-macOS.zip` | VST3 and CLAP, universal (Apple Silicon and Intel), macOS 11 or later |
| `Ambience.jsfx` | The JSFX, for REAPER |

Copy the plugins to your usual VST3 or CLAP folder:

| System | VST3 | CLAP |
|---|---|---|
| Linux | `~/.vst3` | `~/.clap` |
| Windows | `C:\Program Files\Common Files\VST3` | `C:\Program Files\Common Files\CLAP` |
| macOS | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/CLAP` |

For the JSFX, use *Options > Show REAPER resource path* in REAPER and put `Ambience.jsfx` in the `Effects` folder.

The macOS build is ad-hoc signed and not notarised, so macOS may block it after download. If it does, remove the
quarantine flag from each plugin you installed:

```
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/ambience.vst3
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/CLAP/ambience.clap
```

## Building

Everything needed is in this repository. You need CMake 3.16 or later and a C++17 compiler. Plugins are written to
`bin` inside the build folder.

On Windows, CMake uses two Khronos OpenGL headers, which are included in `thirdparty/DPF/khronos`.

### Linux

On Debian or Ubuntu:

```
sudo apt-get install build-essential cmake pkg-config libgl1-mesa-dev libx11-dev libxext-dev libxrandr-dev libxcursor-dev
cmake -S . -B build/linux
cmake --build build/linux -j
```

A Linux build also copies the VST3 to `~/.vst3`, the CLAP to `~/.clap` and the JSFX to
`../DSP-Ports-JSFX/Plugin Ports` if that folder exists. Set `-DAMB_JSFX_DIR=<folder>` to send the JSFX elsewhere, or
`-DAMB_INSTALL_LOCAL=OFF` to copy nothing. The copying runs on a full build, or with `--target install-local`.

### Windows, with Visual Studio

```
cmake -S . -B build/windows -A x64 -DCMAKE_POLICY_DEFAULT_CMP0091=NEW -DCMAKE_MSVC_RUNTIME_LIBRARY=MultiThreaded
cmake --build build/windows --config Release --target ambience-vst3 ambience-clap
```

### Windows, cross-compiled from Linux

With MinGW-w64 (POSIX threads, `g++-mingw-w64-x86-64-posix` on Debian):

```
cmake -S . -B build/win64 -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/mingw-w64.cmake
cmake --build build/win64 -j
```

### macOS

With the Xcode command line tools:

```
cmake -S . -B build/macos -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/macos -j --target ambience-vst3 ambience-clap
codesign --force --deep --sign - build/macos/bin/ambience.vst3
codesign --force --deep --sign - build/macos/bin/ambience.clap
```

### macOS, cross-compiled from Linux

With [osxcross](https://github.com/tpoechtrager/osxcross) on your `PATH`, build each architecture, then join them
with `lipo` and sign them with [rcodesign](https://github.com/indygreg/apple-platform-rs):

```
arm64-apple-darwin23.5-cmake -S . -B build/mac-arm64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/mac-arm64 -j
x86_64-apple-darwin23.5-cmake -S . -B build/mac-x86_64 -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build build/mac-x86_64 -j
mkdir -p build/mac-universal/bin
for p in ambience.vst3 ambience.clap; do
  cp -r build/mac-arm64/bin/$p build/mac-universal/bin/
  aarch64-apple-darwin23.5-lipo -create build/mac-arm64/bin/$p/Contents/MacOS/ambience \
    build/mac-x86_64/bin/$p/Contents/MacOS/ambience -output build/mac-universal/bin/$p/Contents/MacOS/ambience
  rcodesign sign build/mac-universal/bin/$p
done
```

The `darwin23.5` part of these names depends on the SDK your osxcross uses.

## JSFX

`jsfx/Ambience.jsfx` is generated and can be used as it is. To change it, edit the files in `jsfx/src` and run:

```
python3 tools/make_jsfx.py
```

## Presets

The 89 factory programs are those of the original plugin, listed under their authors' names. `data/programs.tsv`
holds their values. After changing it, regenerate the C++ bank and the JSFX:

```
python3 tools/make_bank.py
python3 tools/make_jsfx.py
```

## Command-line renderer

`render` runs audio through the same C++ core as the plugins:

```
cmake --build build/linux --target render
build/linux/render render --program 0 --impulse LR --seconds 4 --out impulse.wav
```

Run `build/linux/render` with no arguments to list its options.

## Packaging and releases

`tools/package.py` makes the release zip for one platform and copies the JSFX beside it in `dist`:

```
python3 tools/package.py Linux build/linux/bin --version 1.0
```

The platform can be `Linux`, `Windows` or `macOS`.

GitHub Actions (`.github/workflows/build.yml`) builds all three platforms. Running the workflow by hand keeps the
results as workflow artifacts. Pushing a tag such as `v1.0` also creates a release with the three zips and
`Ambience.jsfx`.

## Repository layout

| Folder | Contents |
|---|---|
| `core` | The reverb and the command-line renderer |
| `plugin`, `gui` | The VST3 and CLAP plugin and its editor |
| `jsfx` | The JSFX and its sources |
| `data` | Factory program values |
| `tools` | Generators and packaging |
| `thirdparty` | DPF and the fonts |

## Licence

The port's code is licensed under the GNU General Public License, version 3 or later (`LICENSE`). That licence covers
this project's own work only. It grants no rights in the original Ambience plugin, its name or its factory presets.
Third-party components: `THIRD_PARTY_NOTICES.md`.
