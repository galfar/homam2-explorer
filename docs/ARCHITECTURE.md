# HoMaM2 Explorer: feasibility and architecture

Status: all milestones are done. The findings below are from 2026-12-25 and refer to fheroes2 `master` at `89bd46b`.
The submodule is pinned to release 1.1.19.

## Verdict

Feasible, with fheroes2 doing most of the format work.

| Decision | Choice |
|---|---|
| fheroes2 integration | Git submodule pinned to a release tag, compiled by **our own** CMake target |
| What we link | The whole engine and game layer, minus its `main()` |
| Isolation | One adapter library, `h2core`. Nothing else includes a fheroes2 header |
| GUI | C++17, Qt 6 Widgets |
| Platforms | Windows, Linux, macOS from one CMake project |
| First milestone | Raw sprite browser with PNG export, then the Units tab |

## What was tested

Built with MSVC 14.51 on Windows, outside this repository.

| Test | Result |
|---|---|
| Compile all 223 game-layer sources except `main()` | No errors. No header in the game layer or engine includes SDL (console-only code aside) |
| Link them into a console program that never starts the game | Works, 0.8 MB executable plus the SDL DLLs |
| Query all Sorceress units from it | Stats, abilities, cost, sprite, animation and sound file names all correct in form |
| Parse the 13 `.fh2m` maps shipped with fheroes2 | All load, and every object resolves to its sprite parts |
| Build the engine's decoders without SDL | Works after moving three functions out of `image_tool.cpp` and replacing four small `system.cpp` helpers. 229 of 229 images in `resurrection.h2d` decode |

Milestone 0 added a check of all 66 units against the GOG release: every animation frame exists in the original
sprite file, and every sound file is present.

Milestone 1 added a check that all 986 image files (15,654 images) of the GOG release decode.

Milestone 2 added a check that every frame used by the animations exists, for all units and both variants. fheroes2
corrects the sprites of six units: Swordsman, Master Swordsman, Champion, Phoenix, Iron Golem and Steel Golem.

Milestone 4 added a check that all 65 spells, 100 artifacts and 1,313 map objects have complete pictures at every animation step.

Milestone 5 loads all 149 maps of the GOG release and the 13 of fheroes2. Every one was also drawn with the renderer of
fheroes2's own map editor, in a temporary program that is not part of this repository: **all 162 pictures were identical
to ours, pixel by pixel**. That comparison covered one animation step per map, a different one for most of them.
It was repeated with fheroes2 1.1.19, with the same result, also for a generated map full of the objects that this version adds.

Milestone 3 decodes all 180 videos of the GOG release, 174 of them from its CD image. All were exported and compared with
FFmpeg's own decoder for the original files: **every picture and every sound sample was identical**
(leaving out the extra last frame that some videos have for looping). About 3,400 damaged
videos were decoded with AddressSanitizer without a memory error.

**Not tested yet:** the GUI on ARM Macs by hand (CI builds it and runs the tests), any macOS older than 15, and Qt 6.12 on Linux.
Linux was tested on Ubuntu 22.04 (GCC 11, Qt 6.2, SDL2 2.0.20, SDL2_mixer 2.0.4), including the game data checks. The exports
of all 162 maps, pictures and JSON, have the same contents as on Windows.

## What fheroes2 gives us

| Asset | Format | Upstream code | Reuse |
|---|---|---|---|
| Archives | AGG, H2D | `engine/agg_file`, `engine/h2d_file` | Direct. `AGGFile` cannot list its entries, see below |
| Sprites | ICN | `decodeICNSprite` | Direct |
| Terrain tiles | TIL | `decodeTILImages` | Direct |
| Unit animation | `*FRM.BIN` | `agg/bin_info`, `battle/battle_animation` | Direct |
| Unit stats, abilities, sounds | C++ tables | `monster/monster_info` | Direct |
| Spells, artifacts | C++ tables | `spell/`, `resource/artifact*` | Direct |
| Map objects | C++ tables | `maps/map_object_info` | Direct |
| Sounds | 82M (8-bit mono PCM, 22050 Hz) | `agg/m82` | Add a WAV header |
| Music | XMI | `Music::Xmi2Mid` | Converts to MIDI, which FluidSynth plays |
| Video | SMK | `thirdparty/libsmacker` | Direct. `engine/smk_decoder` can only read from a path |
| Maps | FH2M | `Maps::Map_Format::loadMap` | Direct |
| Maps | MP2, MX2 | `MP2::loadTile`, `MP2::loadAddon` | Tiles only. `World::LoadMapMP2` starts a game: it replaces random objects and fills the global `World` |
| Map rendering | | `maps_tiles_render` | **Our own.** Upstream's needs the game's UI objects and the global `World` |

Stats are fheroes2's own tables, not values read from the original executable.

## Why link everything

The obvious idea is to pick only the relevant files. It does not work: `monster_info.cpp`, `bin_info.cpp`,
`icn.cpp`, `spell.cpp` and `mp2.cpp` each transitively need **191 of the 223** game files. The paths lead
through `Settings`, `Monster`, `Heroes` and `World`.

Stubbing the missing symbols is possible (47 for a useful selection), but it means maintaining fake versions
of upstream functions. Linking everything costs under 1 MB and a few minutes on a clean build, and needs no patches.

## Integration options

| Option | For | Against |
|---|---|---|
| **Submodule, own CMake target** | Exact pin, easy bumps, no patches, upstream source to hand | Contributors need `--recursive` (45 MB) |
| CMake `FetchContent` | No submodule commands | Same result, but source hidden in the build folder |
| Fork | Free to restructure | Permanent merge work. Only if patches become unavoidable |
| Copy files in | Self-contained | Drifts, and the 191-file closure applies |
| Reimplement the formats | Any language, no SDL | ICN, TIL and AGG are easy. Unit data, map objects and MP2 are not |

`add_subdirectory(fheroes2)` is not an option: its CMake reads `${CMAKE_SOURCE_DIR}/version.txt`, which would
resolve to our root, and it builds the game only as an executable. Our wrapper globs its sources and excludes
`src/fheroes2/game/fheroes2.cpp`.

Upstream is active (489 commits in the last year), but the files we rely on are calm: `bin_info` and
`monster_info.h` had 0 changes, `image.h` 0, `agg_file.h` 2, `map_format_info.h` 4, `icn.h` 7.
Bump on upstream releases, not on `master`.

Two small upstream contributions would help, neither blocking:

1. `AGGFile::getAllFileNames()`, which `H2DReader` already has. Until then `h2core` parses the AGG index itself.
2. Moving the ICN, TIL and BMP decoders out of `image_tool.cpp`, so they do not need SDL.

## GUI and language options

C++ libraries are not directly callable from most languages, so anything other than C++ needs a binding layer.
Because `h2core` has a small plain-data API, that layer stays possible later.

| Option | Binding | Assessment |
|---|---|---|
| **Qt 6 Widgets, C++** | None | Best fit: tree views, virtualised lists, docking, zoomable graphics view, PNG and JSON built in |
| PySide6, Python | nanobind | Runner-up. Fastest UI iteration, harder to package on three platforms |
| Avalonia, C# | C ABI | Good UI toolkit, but every type is marshalled by hand |
| Tauri or Electron | C ABI or a helper process | Heavy for a pixel-oriented desktop tool |
| wxWidgets, C++ | None | Works, but weaker model/view and graphics support |
| Dear ImGui, C++ | None | Quick to start, less natural for a document-style application |

Use Qt 6.12 LTS. Qt 6.2 (Ubuntu 22.04) is supported as long as that costs nothing: if a useful feature needs a
newer version, drop 6.2. It supports MSVC 2026 and 2022 on Windows. Widgets rather than QML, because the UI is trees,
tables and lists.

## Structure

```mermaid
flowchart TD
    GUI["app: Qt 6 Widgets GUI"] --> CORE
    GUI --> FS["FluidSynth"]
    GUI --> EXP["h2export: PNG, JSON, WAV, MIDI, AVI"]
    CLI["cli: h2x"] --> EXP
    CLI --> CORE
    EXP --> CORE["h2core: adapter, plain C++ types"]
    CORE --> FH["fheroes2 static library (submodule)"]
    FH --> SDL["SDL2, SDL2_mixer, zlib"]
```

```
external/fheroes2/        submodule, never edited
cmake/fheroes2.cmake      wrapper target
src/core/                 h2core
src/export/               h2export
src/cli/                  h2x
src/app/                  Qt GUI
tests/
```

### Rules for `h2core`

1. **Public headers use only standard C++ and our own types.** fheroes2 has generic header names (`image.h`,
   `system.h`, `color.h`, `thread.h`) in 20+ include folders, which must not leak into Qt code.
2. **All fheroes2 calls run on one worker thread.** Its caches, `Settings` and `World` are unsynchronised globals.
   Callers receive immutable copies.
3. **One game folder per process for the fheroes2 variant.** fheroes2 caches its search paths on first use and does
   not reset its archive index. Its data code is therefore only started when that variant is asked for. Original
   data does not have this limit, so the GUI can switch folders.
4. **Never call `Game::Init`** or create a display.

### Original and fheroes2 sprites

fheroes2 alters many sprites after loading, and generates others that exist in no file. It also adjusts
animation frames and projectile offsets: the walk cycles of the Swordsman and Golem families use extra frames
that fheroes2 adds to the sprites, so **its animations and the original sprites must not be mixed**. An explorer should make this visible, so `h2core` has two sources:

- **Original**: AGG bytes, sprite decoder and our own `*FRM.BIN` reader. The default of `h2x`.
- **As in fheroes2**: `Assets::getImage` and `Bin_Info::GetMonsterInfo`. Chosen in the options, and the default if fheroes2 is installed.
  Some corrections use fheroes2's own artwork, `resurrection.h2d`, which the build copies next to each program.

### What depends on the fheroes2 version

The program knows what the fheroes2 release in the submodule knows. New artifacts, map objects and map versions need a new
submodule version and a new build. Replacing `resurrection.h2d` alone does nothing useful.

| Part | Where it comes from | With something newer |
|---|---|---|
| Lists of units, spells, artifacts and map objects | Tables compiled into the program | New entries appear after an update of the submodule |
| fheroes2's own images | `files/data/resurrection.h2d` next to the program. The build copies it from the submodule | It has to be the version that belongs to the program |
| Reader of FH2M maps | fheroes2's reader, which refuses versions newer than its own | See below |

**The maps of fheroes2 are not included.** `h2::fheroes2Dirs` finds an installed fheroes2 and `h2::mapCatalog` reads its maps.
fheroes2 stores nowhere where it or the game data is. It looks into the folder of `FHEROES2_DATA`, of its program and of the user, so we
try those, the entry of its installer in the Windows registry, and where Linux packages, Flatpak and macOS put it. The user can
choose the folder of the program instead. Its folder never replaces our `resurrection.h2d`, which can be of another version.

**FH2M versions.** The map editor of fheroes2 always saves the newest version, so a map can be too new even if it uses no new
objects. For example, release 1.1.18 reads versions up to 13, and 1.1.19 saves version 14. `h2::loadMap` then throws
`UnsupportedMapVersion`, whose message names both versions. fheroes2 keeps the version it supports to itself, so we read it from
the start of an empty map that it saves. The catalog lists such maps by file name, so that opening one shows the reason. Older
versions are converted by fheroes2.

**Missing `resurrection.h2d`.** fheroes2 does not start without this file, or with one that does not match. `h2::GameData` then
throws `ArtworkError` for the fheroes2 variant, and `h2::SpriteCache` uses the original files instead. Only what is not in them
is missing: the affected objects have a note instead of a picture, and maps are drawn without these parts. The Units tab does not
fall back, because it would show original sprites as corrected ones.

**Recognizing additions.** fheroes2 appends its images to those of the original files. A picture part whose frame number is beyond
the end of the original file is therefore an addition. Assets that have any get one more property, all others are original:

| Property | When | Map objects in 1.1.19 |
|---|---|---|
| Origin: added by fheroes2 | All images are additions, and the object type is above `MP2::OBJ_RESURRECTION_OBJECT_TYPE` or it is an artifact | 4, such as the Black Cat |
| Origin: variant added by fheroes2 | All images are additions, but the type is an original one. Also abandoned mines and observation towers with some additions | 16, such as Stone Liths 4 |
| Images: partly from fheroes2 | Some images are additions. fheroes2 has repaired or completed an original object | 75, such as the Sphinx and many roads |

- The object type alone is not enough: new variants of original objects keep the old type, and two lakes have a new type and only
  original images.
- New variants that reuse original images look like repaired objects, so `addOrigin()` in `map_object.cpp` lists their types.
- Images that fheroes2 changes in place are not recognized.

Icons are read from the original files, which do not have those that fheroes2 adds. Artifacts of the level `ART_TYPE_RESURRECTION`
therefore use the fheroes2 variant, and are left out without the expansion, because fheroes2 extends only its icon files. The first
one is the Scroll of the Depths of 1.1.19. The map editor cannot place it yet, so it has no picture of the map.

When bumping the submodule, check these: the numbers in `test_assets.cpp`, `test_maps.cpp` and `test_app.cpp`, the types that
`addOrigin()` lists, the icons of new artifacts, and how maps are drawn compared with fheroes2's map editor.

### Problems in the log

What cannot be shown is reported in the window and by `logProblem()` in the log, each problem once per opened game folder. That the
images of fheroes2 are missing is one problem, no matter how many objects need them.

### Cache

`FileCache` in the app keeps what is slow to read but small, in the SQLite database `cache.sqlite` next to the log:

| Table | Contents | Saves |
|---|---|---|
| `maps` | Title and size of each map | Opening every map file when a game folder opens |
| `pictures` | PNG of map overviews, waveforms and video thumbnails | Loading whole maps and videos for the galleries |

- An entry belongs to a path, and for archives and CD images also to a place inside. It counts only while the size and the date of
  the file are the same.
- Everything is thrown away when the version of fheroes2 or `contentsVersion` in `file_cache.cpp` changes. Increase the latter when
  the tables or the pictures change.
- Files that cannot be read are not remembered, so their problems still get into the log.
- `h2core` knows nothing about the database, `mapCatalog()` only takes a function that may avoid the reading.
- A database connection belongs to one thread. The thread that opens the game folder therefore has a `FileCache` of its own.
- Decoded sprites are not in it: there are about 250 MB of them, and a single file is decoded quickly.

### Pixels

Sprites have a palette index and a *transform* value per pixel: 0 draws, 1 is transparent, higher values recolour
what lies underneath (mostly shadows). `h2core` keeps both layers. Conversion to RGBA happens at display or export,
with shadows approximated as semi-transparent black. The opacity is measured from fheroes2's shading tables. Keeping indices also allows palette cycling (water, lava).

### Asset model

Each tab is a `Browser`: a filterable tree next to either a gallery or a view of the selected item. Subclasses
fill the tree and provide the view.

| Tabs | Class | Contents |
|---|---|---|
| Units | `UnitBrowser` | `h2::units()`, with a viewer for animations, stats and sounds |
| Spells, Artifacts, Map objects | `AssetBrowser` | An `h2::Asset` catalog |
| Maps | `MapBrowser` | `h2::mapCatalog()`, with a viewer that draws the visible part of a map |
| Sounds, Music, Videos | `MediaBrowser` | An `h2::MediaGroup` catalog, with one player for all three |
| Sprites, Tiles | `ImageBrowser` | Files of the archives. The game has no grouping of its own, so `h2core/catalog.h` derives one from file names |

An `h2::Asset` has an ID, a name, a description, a list of named properties, and pictures. The GUI, the JSON export and
`h2x` work with these lists and do not know what a spell or an artifact is.

A picture is a list of *parts*: an image of an ICN file and where it goes. Most map objects consist of several, one for each
tile. `h2::compose` draws them for a given animation step. Map objects use the sprites as in fheroes2, because its object
tables refer to images that it adds to the original files. Spells and artifacts show the original icons.

### Maps

`h2::loadMap` reads both formats into the same structure: texts and rules, a list of objects, and for each tile its terrain
and the image parts on it. Nothing goes through fheroes2's `World`, so any number of maps can be open.

| Format | How it is read |
|---|---|
| FH2M | fheroes2 parses the file and converts older versions. Its object tables say which parts an object has. It picks the images of some roads at random while converting, so we reset its random numbers to always get the same map |
| MP2, MX2, H2C, HXC | Our own reader, because upstream's is tied to `World`. The file already lists the parts of each tile. Objects are recognized by them |

`h2::MapPainter` puts all parts into drawing order once, then draws any area at any animation step by going through that
list. The order follows `Interface::GameArea::Redraw`: ground layers, shadows, objects, then the upper parts of tall ones.
Heroes, monsters and boats are larger than their tile and are cut into tiles, which are drawn at different points of that order.

The GUI draws only the visible part, which takes a few milliseconds. Zoomed out it shows a shrunken picture of the whole map.

Not shown: the moving water and lava, which the game does by changing the palette. Texts are read as Windows-1252, since
the files do not say which character set they use. Maps in Polish or Russian, for example, will have wrong letters.

### Sounds, music and videos

An `h2::MediaFile` says where a file is: on its own, in an archive or in the CD image. `homm2.gog` of the GOG release is such
an image (raw sectors of 2352 bytes, ISO 9660) and has all campaign videos, so `h2core` reads it directly. The titles of units'
and spells' sounds and of music come from fheroes2's tables. Videos have none, so theirs are derived from file names.

`MediaView` plays all three. Its clock is the time since playing started. SDL plays sounds, SDL_mixer plays recorded music and
FluidSynth plays MIDI.
When a file ends, `MediaView` tells `MediaBrowser`, which selects the next one if music plays as a playlist.
The audio device is freed when a tab is hidden, because some systems let only one player have it.

- **FluidSynth plays MIDI** directly, because SDL_mixer cannot seek in it. `MidiPlayer` lets it make the samples and gives them
  to SDL. FluidSynth seeks in ticks, so `h2::midiTicks()` converts the time. Notes that began before that place are not heard.
- **MIDI needs a SoundFont**: the one from the options, else `files/soundfonts` of an installed fheroes2, which has just the
  instruments of this game, else `SDL_SOUNDFONTS` or the default of the system. On Windows that is `gm.dls`, the instruments
  that Windows itself plays MIDI with. The FluidSynth from vcpkg can read such files.
- **The castles' MIDI music in The Succession Wars has two sets of titles.** The original game plays the files in the order that
  The Price of Loyalty has too. `XMI::FromMUS()` of fheroes2 regards that as a mistake and assigns them to other castles, which
  match the recordings of the CD. `h2::musicCatalog()` gets a `Variant` for this, and always the order of the expansion for `Original`.
- **The volume** follows the same curve as in fheroes2. Sounds are converted to floating point for it, because the 8 bits they
  have are too few to make them quieter without noise.
- **Headers with `Q_OBJECT` must not include `<filesystem>` first.** `moc` of Qt 6.2 fails with a parse error then.
- **vcpkg's SDL2_mixer cannot play MP3 or FLAC.** `cmake/vcpkg-ports` has a copy of the port that can. Update it
  together with the `builtin-baseline`.
- **libsmacker trusts its input.** It ends the program or writes past its buffers if sizes in a file are wrong, so `h2::Video`
  checks all of them first.
- **Narration is stored as video** with black pictures of 20 x 20 pixels, one per second. These are shown as a waveform.
- **Export** uses AVI with ZMBV, a lossless format for pictures with a palette. It needs only zlib, which is linked anyway.

### Map export

`MapPainter::scene()` takes the map apart into pictures and places, in the order in which `MapPainter` draws them. All rules of
the game are applied there: tall sprites are already split where something is in front of them, and all pictures of an
animation have the same size. The JSON file and the one for Tiled are both written from that.

Tests rebuild an exported map from each of the two files. Outside of shadows it must be the same as the picture of the whole
map, pixel by pixel. Tiled 1.12 draws the same as our own reader for three maps, among them the largest of the game.

### Export names and sheets

`h2::ExportOptions` has the name and the layout for one exported item. Without a name, files are named after the source, which is
what `h2x` does. `Browser::exportItems()` makes the names from the tree: `exportPath()` replaces what file systems do not allow and
numbers equal names. They only depend on the tree, so exporting the same item again replaces its files.

`makeSpriteSheet()` lays out the frames of units, sprites and tiles:

- `rect` in the JSON file is always the whole cell, and `offset` belongs to the cell. So the same code can read all layouts.
- Equal cells are the smallest box around all frames, each at its offset. For units this is about 1.3 times as wide as the widest
  frame, but then the offset is the same for all and can be ignored.
- If the box is more than three times as large as the largest frame, the file has parts of a large picture instead of an
  animation, such as the buildings of `CASTLEK.ICN`. Then each part starts at the top left corner of its cell.
- Specks of up to 8 pixels that are 32 or more away from the rest do not count. Otherwise a cell of the Elf would have
  320 x 273 pixels instead of 98 x 81. The unused first frame of units does not count either if it is outside.

A test draws all sheets of all files at their offsets and compares them with the images.

### Unit export

A folder with a sprite sheet, WAV files and one JSON file. Animations refer to frames by index (shortened example):

```json
{
  "schema": 1,
  "id": "archer",
  "name": "Archer",
  "race": "knight",
  "source": { "icn": "ARCHER.ICN", "frm": "ARCHRFRM.BIN", "variant": "original" },
  "stats": { "attack": 5, "defense": 3, "damage": [2, 3], "hp": 10, "speed": 2, "shots": 12, "growth": 8 },
  "cost": { "gold": 150 },
  "timing": { "moveMs": 465, "shootMs": 850, "flightPixels": 0 },
  "sheet": "archer.png",
  "frames": [ { "rect": [2, 0, 34, 66], "offset": [-18, -65] } ],
  "animations": { "shoot-top": { "frames": [16, 17, 18, 19, 20, 21, 22] } },
  "sounds": { "attack": "ARCHATTK.wav" }
}
```

`cost` lists every non-zero resource. Movement animations also have `shiftX`, the distance walked in each frame, which is
part of the frame offsets. The README describes the format for users.

Sounds are played with SDL, which is linked anyway, so Qt Multimedia is not needed.

## Plan

| # | Milestone | Done when | Size |
|---|---|---|---|
| 0 | Skeleton: submodule, wrapper target, `h2core`, CI | `h2x unit phoenix` prints stats on all three platforms in CI | S |
| 1 | Raw browser: AGG list, ICN, TIL, palettes, tree, gallery | Any sprite can be viewed and exported as PNG | M |
| 2 | Units tab | Animations play, stats and sounds shown, PNG and JSON export | M |
| 3 | Sound, music, video | All three play and export | S to M |
| 4 | Spells, artifacts, map objects | Each has a tab, using the existing gallery | S |
| 5 | Maps | FH2M rendered first, then MP2 and MX2 | L |
| 6 | AppImage for Linux | One file with Qt and SDL included starts on Ubuntu 22.04 and newer, and CI builds it | S to M |

Milestone 0 carries the remaining platform risk. Milestone 1 needs real game data and is already a useful tool.

Notes on the AppImage, which `packaging/linux/build-appimage.sh` makes with `linuxdeploy` and its Qt plugin:

- It does not include glibc and libstdc++, so the system it is built on is the oldest one it runs on. CI uses an
  `ubuntu:22.04` container.
- It has the same programs as the ZIP file, built with Qt 6.2, but includes Qt 6.8. Newer Qt 6 versions stay compatible, and
  CI runs the test of the app with this one too.
- The Wayland plugins of Qt are added explicitly.
- `libjack` is added too. `linuxdeploy` leaves it out because most systems have it, but FluidSynth does not load without it.
- It includes the SoundFont of fheroes2 (2.6 MB), so MIDI sounds the same as in fheroes2. `SDL_SOUNDFONTS` replaces it, and the
  one of an installed fheroes2 or the options comes first. FluidSynth needs `libsndfile` for this format (SF3).
- With `h2x` as the first argument it starts the command line program.
- The three bytes that mark a file as an AppImage are removed at the end. AppImageLauncher 2.2, the last stable version, takes
  over the start of marked files and fails with the current runtime. The old runtime would work with it, but needs
  `libfuse2`, which newer systems do not install. The price: AppImage tools do not recognize the file.
  Starting it from a terminal and from file managers works with AppImageLauncher installed (tried on Ubuntu 22.04).
- All tools have fixed versions and checksums. When updating them, also update the checksums.

Notes on the package for macOS, which `cpack` makes with `cmake/package.cmake` and `cmake/deploy_macos.cmake`:

- The libraries come from vcpkg and Qt from qt.io. Those of Homebrew only run on the macOS version they were made for or newer,
  and it has none for Intel any more. CMake is told to ignore its folders.
- Our own triplets in `cmake/vcpkg-triplets` build for macOS 12, the oldest one that Qt 6.8 supports, and link everything into
  the programs. Only FluidSynth stays a separate library because of its license (LGPL).
- `macdeployqt` copies Qt and FluidSynth into the app. Afterwards the unused database drivers and the library folders of the
  build machine are removed.
- The app includes the SoundFont of fheroes2 like the AppImage. The one of an installed fheroes2 or the options comes first.
- The signature is made without a certificate. ARM Macs need at least that. Without notarization, which needs a paid account at
  Apple, macOS blocks a downloaded app until the user allows it.
- There is one package for each processor. A common one would need all libraries to be built twice and merged.

## Risks

| Risk | Mitigation |
|---|---|
| Linux or macOS build trouble | CI on all three from milestone 0. fheroes2 itself supports all of them |
| An upstream refactor breaks the adapter | Pinned release, one adapter library, tests that run on every bump |
| Our MP2 reader or renderer differs from fheroes2 | Compared with its map editor, see above. Repeat this when the submodule is bumped |
| Upstream decoders trust their input | `h2core` validates every file before decoding, and reports bad ones |
| CI cannot have the full game | It downloads the free demo, whose license allows giving it to others. The expansion, most maps, recorded music and most videos are only tested locally |

## Licensing

- fheroes2 is GPL v2 *or later*, so it combines with this repository's GPL v3. The result must stay GPL.
- Qt is compatible: its open source modules are LGPL v3 or GPL v3, and this project is GPL v3 either way.
- fheroes2's own artwork is CC BY-SA 4.0 and needs attribution if redistributed.
- The SoundFont in the AppImage and the app for macOS is a part of GeneralUser GS, whose license allows use in software and changes. It is a separate
  data file next to the programs.
- Original game assets are copyrighted. Never commit or ship them. Users point the application at their own copy.
