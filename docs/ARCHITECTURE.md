# HoMaM2 Explorer: feasibility and architecture

Status: milestone 0 is done except for a macOS build, milestones 1 and 2 are done. The findings below are from 2026-12-25 and refer to fheroes2 `master` at `89bd46b`.
The submodule is pinned to release 1.1.18.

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

**Not tested yet:** `.mp2` maps, macOS builds.
Linux was tested on Ubuntu 22.04 (GCC 11, SDL2 2.0.20, SDL2_mixer 2.0.4), including the game data check.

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
| Music | XMI | `Music::Xmi2Mid` | Converts to MIDI |
| Video | SMK | `engine/smk_decoder` | Direct |
| Maps | FH2M | `Maps::Map_Format::loadMap` | Direct |
| Maps | MP2, MX2 | `World::LoadMapMP2` | Goes through the global `World` |
| Map rendering | | `maps_tiles_render` | **Write our own.** Upstream's needs the game's UI objects |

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
    GUI --> EXP["h2export: PNG, JSON, WAV, MIDI"]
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

- **Original**: AGG bytes, sprite decoder and our own `*FRM.BIN` reader. The default.
- **As in fheroes2**: `Assets::getImage` and `Bin_Info::GetMonsterInfo`. Offered as a toggle in the Units tab.
  Some corrections use fheroes2's own artwork, `resurrection.h2d`, which the build copies next to each program.

### Pixels

Sprites have a palette index and a *transform* value per pixel: 0 draws, 1 is transparent, higher values recolour
what lies underneath (mostly shadows). `h2core` keeps both layers. Conversion to RGBA happens at display or export,
with shadows approximated as semi-transparent black. The opacity is measured from fheroes2's shading tables. Keeping indices also allows palette cycling (water, lava).

### Asset model

Each tab is a `Browser`, which is all the main window knows about it. The Sprites and Tiles tabs share one widget
(`ImageBrowser`) and differ only in their catalog. The game has no grouping of its own, so `h2core/catalog.h` derives one
from file names. The Units tab (`UnitBrowser`) has a viewer of its own. The gallery, zoom slider, tree filter and export
dialog are shared.

If the tabs of milestone 4 turn out to repeat the same tree and gallery code, a common provider could look like this:

```cpp
struct AssetNode { AssetId id; std::string title; std::vector<AssetNode> children; };

class AssetProvider {
public:
    virtual ~AssetProvider() = default;
    virtual std::string title() const = 0;                       // "Units"
    virtual AssetNode tree() const = 0;                          // Sorceress > Phoenix
    virtual Thumbnail thumbnail( const AssetId & id ) = 0;       // one gallery cell
    virtual AssetData load( const AssetId & id ) = 0;            // variant: Unit, SpriteSet, Sound, Map, ...
    virtual std::vector<ExportFormat> formats( const AssetId & id ) const = 0;
};
```

In the GUI, a leaf opens the viewer for its data type. A non-leaf node opens one shared gallery: a virtualised
`QListView` over its direct children, with thumbnails loaded on demand. Types without a useful picture, such as
sounds, use a table instead.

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

Milestone 0 carries the remaining platform risk. Milestone 1 needs real game data and is already a useful tool.

## Risks

| Risk | Mitigation |
|---|---|
| Linux or macOS build trouble | CI on all three from milestone 0. fheroes2 itself supports all of them |
| An upstream refactor breaks the adapter | Pinned release, one adapter library, tests that run on every bump |
| MP2 loading depends on more game state than expected | Scheduled last. FH2M does not have this dependency |
| Upstream decoders trust their input | `h2core` validates every file before decoding, and reports bad ones |
| No game data in CI | Use `resurrection.h2d`, the bundled maps and small synthetic files. Test original assets locally |

## Licensing

- fheroes2 is GPL v2 *or later*, so it combines with this repository's GPL v3. The result must stay GPL.
- Qt is compatible: its open source modules are LGPL v3 or GPL v3, and this project is GPL v3 either way.
- fheroes2's own artwork is CC BY-SA 4.0 and needs attribution if redistributed.
- Original game assets are copyrighted. Never commit or ship them. Users point the application at their own copy.
