# HoMaM2 Explorer

A tool for exploring the units, sprites, maps and other data of Heroes of Might and Magic II.
It is built on the file format and game logic code of [fheroes2](https://github.com/ihhub/fheroes2).

This is an unofficial fan project, not affiliated with or endorsed by Ubisoft or the fheroes2 project.
Heroes of Might and Magic is a trademark of Ubisoft Entertainment.

Early stage. So far there is:

- `h2explorer`, a GUI for units with their animations, stats and sounds, for spells, artifacts and map objects,
  for maps, for sounds, music and videos, and for all sprites and terrain tiles
- `h2x`, a command-line tool to list and export the same data

See [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) for the design and the plan.

## Download

Get the packages for Windows (x64), macOS (Apple and Intel processors) and Linux (x64) from the [Releases page](https://github.com/galfar/homam2-explorer/releases).
Unpack a ZIP file anywhere and start `h2explorer`.

- **Windows**: everything needed is included. The program is not signed, so Windows may warn you when you start it for the
  first time. Choose "More info" and "Run anyway".
- **macOS**: everything needed is included, for macOS 12 or newer. Take the ZIP with `arm64` for Macs with an Apple processor
  (M1 and later), and the one with `x64` for Intel. Start "HoMaM2 Explorer". The app is not notarized by Apple, so macOS blocks
  it at first. Close the message, then choose "Open Anyway" in System Settings, Privacy & Security.
- **Linux, AppImage**: one file with everything included, for Ubuntu 22.04 and other systems of that age or newer. Make it
  executable (`chmod +x homam2-explorer-*.AppImage`) and start it. With `h2x` as the first argument it is the
  command line program: `./homam2-explorer-*.AppImage h2x unit phoenix`.
  If AppImageLauncher opens and says "Not an AppImage", start the file from a terminal instead.
- **Linux, ZIP**: smaller, for the same systems. Qt and SDL come from the package manager:
  `sudo apt install libqt6widgets6 qt6-qpa-plugins libqt6sql6-sqlite libsdl2-2.0-0 libsdl2-mixer-2.0-0 libfluidsynth3`

Every push is built too. Those packages are artifacts of the runs on the
[Actions page](https://github.com/galfar/homam2-explorer/actions/workflows/build.yml), which needs a GitHub account.

The ZIPs for Windows and macOS and the AppImage include [Qt](https://www.qt.io) under the LGPL v3. The AppImage and the app
for macOS also have the SoundFont of fheroes2 for MIDI music, which is based on GeneralUser GS by S. Christian Collins. The
folder `licenses` has the details and the texts.

## Building

Get the fheroes2 submodule first:

```
git submodule update --init
```

**Windows**, with Visual Studio 2026 Community and its C++ workload (includes CMake and vcpkg).
Run in a Developer PowerShell. The first configuration also builds SDL2 and FluidSynth.

```
cmake --preset windows
cmake --build --preset windows
ctest --preset windows
```

The GUI is built if CMake finds Qt 6. Point it to your Qt folder once, it is remembered in the build folder:

```
cmake --preset windows -DCMAKE_PREFIX_PATH=C:/Qt/6.12.1/msvc2022_64
```

**Qt Creator** works too. Open `CMakeLists.txt` and choose a kit for MSVC. If CMake reports that `vcpkg install` failed,
your vcpkg may be older than the `builtin-baseline` in `vcpkg.json`: update it (`git pull`, or `scoop update vcpkg`), delete
the build folder and configure again.

**Linux and macOS**, with CMake 3.25+, Ninja, SDL2, SDL2_mixer, FluidSynth and zlib from the package manager.
On Ubuntu: `sudo apt install ninja-build libsdl2-dev libsdl2-mixer-dev libfluidsynth-dev zlib1g-dev qt6-base-dev libqt6sql6-sqlite`.
Homebrew has no binaries for Intel Macs any more. There, use vcpkg and the Qt from qt.io like the "Configure (macOS)" step of
[build.yml](.github/workflows/build.yml). The package for macOS is also made that way: run `cpack` in the build folder.

```
cmake --preset unix
cmake --build --preset unix
ctest --preset unix
```

## Using the GUI

Start `h2explorer` and choose the game folder, the one that contains `DATA`. It is remembered for the next start.
Settings are stored in `%APPDATA%\galfar.github.io\HoMaM2 Explorer.ini` on Windows and in
`~/.config/galfar.github.io/HoMaM2 Explorer.conf` on Linux. On macOS they are in
`~/Library/Preferences/io.github.galfar.HoMaM2 Explorer.plist`. The group `window` has the size and place of the window, the size
of the options dialog, the selected tab and the widths of the lists. Delete it to get the default layout back.

If you have fheroes2 too, its maps and those you made with its map editor are included. It is found in the usual places and
in the game folder. If yours is somewhere else, for example unpacked from a ZIP file, choose it in the options.

"Options…" in the File menu has the folders of the game and fheroes2, the speed of the unit animations, how sounds and music
play, the background of the pictures, and how exports are named and laid out. "Apply" shows the effect while the dialog stays open.

If something goes wrong, look into the log file. It is `%LOCALAPPDATA%\galfar.github.io\HoMaM2 Explorer\h2explorer.log` on
Windows and `~/.local/share/galfar.github.io/HoMaM2 Explorer/h2explorer.log` on Linux. On macOS it is in
`~/Library/Application Support/galfar.github.io/HoMaM2 Explorer`.
It also has the times that opening, showing and exporting things took. Start with `--timings` to see their single steps too.

The titles of the maps and the small pictures of maps, sounds and videos are remembered in the file `cache.sqlite` next to the log,
so that they appear faster the next time. They are read again when a game file changes. You can delete the file while the program
is not running.

Select a group or file in the tree to see everything inside it, and double-click a picture to open it.
Zoom with the slider or Ctrl + mouse wheel. "Fit" keeps single pictures at the largest zoom step at which all of them is visible.
Ctrl+E or a right click in the tree exports the selection, the last export folder is remembered.

The Units tab plays a unit's animations. "Actions" are what you see in battle, "Stored animations" are the pieces
they are made of in the game files. fheroes2 corrects some mistakes in the original sprites and animations,
and the options switch between both versions. If fheroes2 is installed, the corrected one is shown.

The Map objects tab shows everything the map editor of fheroes2 can place, including objects fheroes2 has added.

The Tiles tab has the terrain grouped by kind, such as grass or lava.

The Maps tab lists the maps in the `MAPS` folder of the game, the scenarios of each campaign in the order in which they are
played, and the maps of fheroes2 if it is installed.
Choose an object from the list to find it on the map, or click on the map to see what is there. Maps look as they do in
the map editor, so random towns, heroes and monsters are not replaced by real ones. They are only animated at 100% or more.

The Sounds, Music and Videos tabs play what you select, unless you turn that off in the options. There you can also let music
play as a playlist: when a track ends, the next one in its group starts. Music comes from the `MUSIC` folder, where the GOG
release has recordings of the CD, and as MIDI from the game archives. MIDI needs a SoundFont, a file with the
sounds of the instruments. The one of fheroes2 is used if it is installed, and you can choose another one in the options.
Without any, the instruments of Windows or the default SoundFont of the system are used. The options also have the volume of
sounds and music.
In The Succession Wars, the original game and fheroes2 play the MIDI music of the castles differently: what is heard at the Knight
in the game belongs to the Wizard in fheroes2. The titles follow fheroes2 if it is installed, and the options switch
between both.
Videos come from the `DATA` and `ANIM` folders and from `homm2.gog`, the CD image of the GOG release. "Small versions" are
what the game showed on slow computers.

## Using h2x

```
h2x units sorceress
h2x unit phoenix --data "C:\Games\HoMM 2 Gold"
h2x files --data "C:\Games\HoMM 2 Gold"
h2x export phoenix --data "C:\Games\HoMM 2 Gold" --out units
h2x spells --data "C:\Games\HoMM 2 Gold"
h2x export chain-lightning --data "C:\Games\HoMM 2 Gold" --out spells
h2x export PHOENIX.ICN --data "C:\Games\HoMM 2 Gold" --out sprites
h2x maps --data "C:\Games\HoMM 2 Gold"
h2x export BROKENA.MP2 --data "C:\Games\HoMM 2 Gold" --out maps
h2x videos --data "C:\Games\HoMM 2 Gold"
h2x export video-intro --data "C:\Games\HoMM 2 Gold" --out videos
```

A map can also be the path of a file that is somewhere else. Maps of an installed fheroes2 are included, use `--fheroes2-dir`
if it is not found.

Add `--fheroes2` to `unit` or to the export of a unit to get the version corrected by fheroes2, and to `music` to get its
titles of the castles' MIDI music.

The game folder is the one that contains `DATA`. Setting the `HOMM2_DIR` environment variable replaces `--data`,
and also enables the tests that check against real game data. Game files are only read, never changed.

The tests also work with the free demo of the game, which is what the automatic builds use.
`external/fheroes2/script/demo` has scripts to download it.

## Export options

The options have a page for exports from the program. `h2x` always uses the first choice of each.

File names:

- **Short, from the game data**: `archer/archer.png`, `GOBLIN/001.png`
- **Tab and path in the tree**: `Units - Knight - Archer/Units - Knight - Archer.png`,
  `Sprites - Units - Barbarian - Goblin/Sprites - Units - Barbarian - Goblin - Frame 001.png`
- **Folders like in the tree**: `Units/Knight/Archer/Archer.png`

If items next to each other have the same name, the second one gets a "(2)". Unlike the short names, the other two do not say
whether a unit is the original or the one corrected by fheroes2, so one replaces the other in the same folder.

Sprites and tiles are saved as a file for each frame, or as one sheet for each file of the game, together with a JSON file.
Units always are a sheet. The cells of sheets can be:

- **As large as each frame**, which wastes no space.
- **All with the same height**, so that all rows are equally high.
- **All with the same size**, a grid without gaps for engines that only know the size of the cells. In the JSON file, `cell` is
  their width and height, and `columns` how many are in a row.

Equal cells fit the largest frame without its empty borders, and the unit stands at the same place in each, so animations do not
jump. Tiny specks far away from a unit, which a few original pictures have by mistake, are left out.

## Exported units

Each unit gets a folder with a sprite sheet (PNG), its sounds (WAV) and a JSON file with stats and animations:

- `frames` lists where each sprite is on the sheet (`rect`: x, y, width, height), and its `offset` from the unit's position.
- `animations` refer to `frames` by index. While a unit walks, its position is part of the offsets.
  Subtract `shiftX` from them to show it walking on the spot.
- `timing` has the milliseconds for a move by one tile (`moveMs`) and for a shot (`shootMs`).

Sheets of sprites and tiles have the same `frames`. `source` is the file in the game data, and `firstFrame` the number that the
first one has there.

## Exported spells, artifacts and map objects

Each gets a folder with its pictures (PNG) and a JSON file with its texts and properties:

- `pictures` lists the files of each picture. Animated ones have a file for each step, `stepMs` is the time between them.
- `offset` is where the picture goes relative to the top left corner of the tile that a map object stands on.

## Exported maps

Each map gets a folder with a picture of the whole map (PNG), a small overview with one pixel for each tile, and all that
another program needs to draw the map: a JSON file and two pictures, one with the terrain and one with all sprites.

The `.tmj` file is the same map for [Tiled](https://www.mapeditor.org) 1.9 or newer, and for game engines that read its
format including tiles that are parts of a larger picture. The hidden layer "Places" has the `objects` described below.

The JSON file:

- `properties` has the players, the conditions for victory and defeat, timed events and rumors.
- `objects` lists what heroes can interact with. `tile` is the position (x, y) counted from the top left corner, and the
  `properties` of an object are what the author of the map has set, such as the army of a town or the text of a sign.
- `terrain` has a row for each row of the map. `tiles` are the numbers of the pictures on the `sheet`, which has `columns`
  pictures of `tileSize` pixels in each row. `mirrored` is 1 for left to right, 2 for top to bottom and 3 for both.
- `sprites` go on top of the terrain. `images` lists where each picture is on the `sheet` (x, y, width, height), and `placed`
  where they go. Draw them from first to last, then everything is in front of what it should cover.
  - `position` is the top left corner on the map in pixels.
  - `images` are numbers in the list above. Moving sprites have several, `stepMs` is the time between them.
  - `object` is the number of the object in `objects` that the sprite belongs to, counted from 0. Mountains, trees and other
    decorations have none.

Shadows are translucent black. The game picks other colors from its palette instead, so shaded places look slightly
different from the picture of the whole map. Moving water is not included.

## Exported sounds, music and videos

Each is a single file:

- Sounds are WAV files.
- Music from the archives is converted to MIDI. Recordings are copied as they are.
- Videos are AVI files without any loss of quality. FFmpeg, VLC and mpv can play them, the players that come with Windows
  usually cannot. To convert one: `ffmpeg -i video-intro.avi video-intro.mp4`

## License

GPL v3, see [LICENSE](LICENSE). No game assets are included, you need your own copy of the game.

The build copies `resurrection.h2d`, artwork made by the fheroes2 project, next to the programs. It is licensed under
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/).
