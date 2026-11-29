# Ambience (unofficial port)

An unofficial preservation port of Magnus Jonsson's Ambience reverb (Smartelectronix, 2003), which was released only
as a 32-bit Windows VST2 plugin. This port exists to keep it usable, as a JSFX, VST3 and CLAP.

It is not affiliated with or endorsed by Magnus Jonsson or Smartelectronix. All credit for the original design and
sound is theirs. The original plugin and its source code are not included.

## Building

```
cmake -S . -B build/linux
cmake --build build/linux -j
```

Plugins are written to `build/linux/bin`. On Linux the build also copies the VST3 to `~/.vst3`, the CLAP to
`~/.clap` and the JSFX to `../DSP-Ports-JSFX/Plugin Ports` if that folder exists (set `AMB_JSFX_DIR` to change it, or
`-DAMB_INSTALL_LOCAL=OFF` to copy nothing). `build/linux/render` renders audio through the same core from the command
line.

## Downloads

The releases page has a zip of the VST3 and CLAP for each of Linux, Windows and macOS, and the JSFX as a separate
`Ambience.jsfx` file. The macOS build is ad-hoc signed and not notarised.

## JSFX

`jsfx/Ambience.jsfx` is generated. Edit the files in `jsfx/src`, then run `python3 tools/make_jsfx.py`.

## Presets

The 89 factory programs are those of the original plugin, listed under their authors' names. `data/programs.tsv`
holds their values; `python3 tools/make_bank.py` writes the C++ bank (see the script for its arguments).

## Licence

The port's code is licensed under the GNU General Public License, version 3 or later (`LICENSE`). That licence covers
this project's own work only. It grants no rights in the original Ambience plugin, its name or its factory presets.
Third-party components: `THIRD_PARTY_NOTICES.md`.
