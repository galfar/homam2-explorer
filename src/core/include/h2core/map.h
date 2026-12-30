#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "h2core/asset.h"
#include "h2core/game_data.h"
#include "h2core/image.h"

namespace h2
{
    namespace detail
    {
        struct MapTiles;
    }

    // What mapCatalog() reads from a map file.
    struct MapHeader
    {
        std::string name; // the title chosen by the author, can be empty
        int size = 0; // all maps are squares, this is the length of a side in tiles, 0 if the version is not supported
    };

    // A map file, as listed by mapCatalog().
    struct MapFile
    {
        std::filesystem::path path;
        std::string id; // made from the file name, for example "4horse-mx2"
        std::string name; // the title chosen by the author, or the name of the scenario if it belongs to a campaign
        int size = 0; // as in MapHeader
    };

    struct MapGroup
    {
        std::string title;
        std::vector<MapFile> maps;
    };

    // Something a hero can interact with, including heroes and monsters themselves.
    struct MapObject
    {
        std::string group; // for example "Mines"
        std::string name; // for example "Gold Mine"
        int x = 0; // in tiles
        int y = 0;
        std::vector<Property> properties; // what the author has set, such as the text of a sign
        uint32_t uid = 0; // its sprites have the same number, 0 if it has none
    };

    // The state of a map as its author has saved it: random objects are not replaced by real ones.
    // All texts are UTF-8. Files do not say which character set they use, Windows-1252 is assumed.
    struct Map
    {
        std::string id;
        std::string name;
        std::string description;
        int size = 0;
        std::vector<Property> properties;
        std::vector<MapObject> objects; // from top to bottom

        std::shared_ptr<const detail::MapTiles> tiles; // for MapPainter and drawOverview()
    };

    // A map that a newer version of fheroes2 has saved. The message names both versions of the map format.
    class UnsupportedMapVersion : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // The maps in the MAPS folder of the game, and those in the format of fheroes2 also from the folders 'fheroes2Dirs', see
    // h2::fheroes2Dirs(). If several folders have a file of the same name, the first one counts. Unreadable files are left
    // out, but not those of an unsupported version, so that loadMap() can tell what is wrong with them.
    // This reads a part of every file, so 'progress' is called before each one. Exceptions from it end the search.
    using MapProgress = std::function<void( size_t done, size_t total )>;
    // 'cache' can avoid the reading: it returns a header that it has remembered, or calls 'read' and returns the result.
    // It has to let the exceptions of 'read' pass. The size and the date in 'file' are already known on most platforms.
    using MapHeaderCache = std::function<MapHeader( const std::filesystem::directory_entry & file, const std::function<MapHeader()> & read )>;
    std::vector<MapGroup> mapCatalog( const GameData & data, const std::vector<std::filesystem::path> & fheroes2Dirs = {}, const MapProgress & progress = {},
                                      const MapHeaderCache & cache = {} );

    // Finds a map by ID, file name or title, ignoring case. Returns nullptr if there is none.
    const MapFile * findMap( const std::vector<MapGroup> & catalog, std::string_view name );

    // Whether the extension is one of a map: .mp2, .mx2, .h2c, .hxc or .fh2m.
    bool isMapFile( const std::filesystem::path & path );

    // Throws std::runtime_error if the file cannot be read or is damaged.
    Map loadMap( const std::filesystem::path & path );

    // A small picture like the one in the corner of the game's screen, with one pixel per tile.
    Image drawOverview( const Map & map );
}
