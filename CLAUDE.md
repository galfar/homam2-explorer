# HoMaM2 Explorer

Shows and exports the data of Heroes of Might and Magic II: units, spells, maps, sprites, sounds, videos. C++17, built on the
code of fheroes2. Two programs: `h2explorer` (Qt 6 Widgets) and `h2x` (command line).

- [README.md](README.md): building, using both programs, and the formats of the exports.
- [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md): how things work and why. Read the section about a part before changing it.
- [docs/RELEASING.md](docs/RELEASING.md): making a release.

## Layout

| Path | Contents | May use |
|---|---|---|
| `external/fheroes2` | Submodule, pinned to a release. **Never edit it** | |
| `src/core` (`h2core`) | The only code that includes headers of fheroes2 | fheroes2, SDL, standard C++ |
| `src/export` (`h2export`) | PNG, JSON, WAV, MIDI, AVI, Tiled | `h2core`, zlib, standard C++ |
| `src/cli` | `h2x` | `h2core`, `h2export` |
| `src/app` (`h2app`) | The GUI, a library so that tests can use it | The above, Qt, SDL, FluidSynth, SQLite through Qt |
| `tests` | One program for each `test_*.cpp`, with the macros of `check.h` | |

No Qt in `h2core` and `h2export`, and no headers of fheroes2 in the public headers of `h2core`.

## Build and test

Windows (on Linux and macOS, use the preset `unix`):

```
cmake --build --preset windows
ctest --preset windows -j 6
ctest --preset windows -R "^export$"
```

- First configure as described in the README. Qt is only found with `CMAKE_PREFIX_PATH`; without it, the GUI and the test `app`
  are silently left out.
- If `cmake` and `ctest` are not in the `PATH`, they are in the folder of Visual Studio, under
  `Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin`.
- Programs are in `build/windows/src/{app,cli}/Release`. A running `h2explorer.exe` blocks linking it. It may be the user's: ask, do
  not stop it.
- **Set `HOMM2_DIR` to the game folder for the tests**, the one that contains `DATA`. Otherwise most of them are skipped, which
  still looks like a success. The full game tests more than the free demo that CI uses, so both have to work: `isDemo()` in
  `tests/game_folder.h`. Game files are only read, never changed.
- The test `app` drives the real window without showing it, and saves pictures to `build/windows/tests/test_app_images`. Look at
  them after changing the GUI. It uses its own settings, not those of the user.
- If `app` runs into its time limit, a message box is probably waiting for a click. A full disk has caused that too.

CI builds and tests every push on Linux, Windows and macOS. Linux uses Ubuntu 22.04 with Qt 6.2 and GCC 11.

## Rules

- **Never commit or ship files of the original game**, nor pictures or sounds exported from it. This repository is public.
- No compiler warnings in our code, on any system.
- Keep Qt 6.2 working. It may be dropped if a useful feature needs a newer version, but that is the user's decision.
- Paths can have any characters. Use `u8string()` for texts, not `string()`, which can throw on Windows. Some older code still does.
- Exports with the default options stay as they are, other programs may read them. Compare them before and after changing exporters.
- New behavior gets a test, and README and ARCHITECTURE are updated in the same commit.

## Style

- Format new code as `external/fheroes2/.clang-format` does (`clang-format --style=file:external/fheroes2/.clang-format`, which comes
  with Visual Studio). Do not reformat whole files, the older code differs in a few places. Documents have up to about 130
  columns.
- Comments are short, in plain English, and say why something is done, not what.
- Texts in the program and in documents are plain and short as well.
- Commit subjects are like "Add options for the names and layouts of exports": imperative, no prefix, no period. The body says why.
- Commit and push only when asked. Leave changes and untracked files that are not yours alone and mention them: the user or
  another session may be working in the same folder.

## Easy to get wrong

- **fheroes2 has global state** (`Settings`, `World`, its caches). Call it from one thread at a time and never call `Game::Init`.
  Its corrected data works for only one game folder per process.
- **Original or corrected by fheroes2** (`h2::Variant`): frames and animations of the two must not be mixed.
- **Headers with `Q_OBJECT` must not include `<filesystem>` first**, otherwise `moc` of Qt 6.2 fails.
- **Cached pictures and titles**: increase `contentsVersion` in `src/app/file_cache.cpp` if they change, or old ones are shown.
- **The version** is in `CMakeLists.txt` and in `vcpkg.json`.
- **Updating fheroes2** has a list of things to check in ARCHITECTURE, "What depends on the fheroes2 version".
- **Updating `builtin-baseline`** in `vcpkg.json` means updating the copy of a port in `cmake/vcpkg-ports` as well.
- **New options** need a place in `Options` (loading, saving, and a default for damaged values), in the dialog, and in
  `testOptionsSettings()`.
