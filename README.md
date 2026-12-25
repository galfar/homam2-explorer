# HoMaM2 Explorer

A tool for exploring the units, sprites, maps and other data of Heroes of Might and Magic II.
It is built on the file format and game logic code of [fheroes2](https://github.com/ihhub/fheroes2).

Early stage. So far there is:

- `h2explorer`, a GUI for browsing all sprites and terrain tiles and exporting them as PNG
- `h2x`, a command-line tool for unit data, archive contents and PNG export
See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design and the plan.

## Building

Get the fheroes2 submodule first:

```
git submodule update --init
```

**Windows**, with Visual Studio 2026 Community and its C++ workload (includes CMake and vcpkg).
Run in a Developer PowerShell. The first configuration also builds SDL2.

```
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

The GUI is built if CMake finds Qt 6. Point it to your Qt folder once, it is remembered in the build folder:

```
cmake --preset windows -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
```

**Linux and macOS**, with CMake 3.25+, Ninja, SDL2, SDL2_mixer and zlib from the package manager.
On Ubuntu: `sudo apt install ninja-build libsdl2-dev libsdl2-mixer-dev zlib1g-dev qt6-base-dev`.

```
cmake --preset unix
cmake --build --preset unix
ctest --preset unix
```

## Using the GUI

Start `h2explorer` and choose the game folder, the one that contains `DATA`. It is remembered for the next start.

Select a group or file in the tree to see everything inside it, and double-click a picture to open it.
The slider changes the thumbnail size or the zoom, Ctrl + mouse wheel also zooms. Ctrl+E exports the selection.

## Using h2x

```
h2x units sorceress
h2x unit phoenix --data "C:\Games\HoMM 2 Gold"
h2x files --data "C:\Games\HoMM 2 Gold"
h2x export PHOENIX.ICN --data "C:\Games\HoMM 2 Gold" --out sprites
```

The game folder is the one that contains `DATA`. Setting the `HOMM2_DIR` environment variable replaces `--data`,
and also enables the tests that check against real game data. Game files are only read, never changed.

## License

GPL v3, see [LICENSE](LICENSE). No game assets are included, you need your own copy of the game.
