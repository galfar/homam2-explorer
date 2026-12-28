#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "h2core/map.h"
#include "maps_tiles.h"
#include "mp2.h"

// What a map consists of, independent of the file format, and what the loaders share.
namespace h2::detail
{
    // A tile-sized piece of an object, or a whole hero, monster or boat.
    struct MapPart
    {
        uint32_t uid = 0; // the same for all parts of an object
        MP2::ObjectIcnType icnType = MP2::OBJ_ICN_TYPE_UNKNOWN;
        uint8_t icnIndex = 0;
        Maps::ObjectLayerType layer = Maps::OBJECT_LAYER; // only matters on the ground
    };

    struct MapTile
    {
        uint16_t terrainIndex = 0;
        uint8_t terrainFlags = 0;
        std::vector<MapPart> ground; // in drawing order within each layer
        std::vector<MapPart> top; // drawn over everything on the ground
    };

    constexpr int colorCount = 6; // blue, green, red, yellow, orange, purple

    struct MapTiles
    {
        int size = 0;
        std::vector<MapTile> tiles;
        std::map<uint32_t, int> owners; // from the uid of an object to the number of a color
        std::vector<size_t> hauntedTiles; // where ghosts fly around

        bool contains( const int x, const int y ) const
        {
            return x >= 0 && y >= 0 && x < size && y < size;
        }

        MapTile & at( const int x, const int y )
        {
            return tiles[static_cast<size_t>( y ) * static_cast<size_t>( size ) + static_cast<size_t>( x )];
        }
    };

    // Puts the parts on the ground into the order of the fheroes2 engine. Call it once all parts are there.
    void sortParts( MapTile & tile );

    // The part that decides what a tile is. Returns nullptr if there is nothing on the ground.
    MapPart * mainPart( MapTile & tile );

    // The rules of a map, as numbered by both file formats. Sets of colors have one bit per color.
    struct MapRules
    {
        std::string format;
        int difficulty = 0;
        int colors = 0;
        int humanColors = 0;
        int computerColors = 0;
        std::array<int, colorCount> races{}; // values of fheroes2's Race

        int victory = 0;
        bool computerCanWinToo = false;
        bool allowsNormalVictory = false;
        int victoryX = 0; // town or hero
        int victoryY = 0;
        int victoryValue = 0; // artifact or gold
        int alliedColors = 0; // one of the two sides

        int loss = 0;
        int lossX = 0;
        int lossY = 0;
        int lossDays = 0;
    };

    std::vector<Property> describeRules( const MapRules & rules, int mapSize );

    // Texts for the properties of objects.
    std::string colorName( int color ); // "None" if there is no such color
    std::vector<std::string> describeResources( int wood, int mercury, int ore, int sulfur, int crystal, int gems, int gold );
    std::string describeTroop( int monsterId, int count ); // empty if there is none
    std::string describeEventDay( int first, int period );

    // Adds a property unless it is empty.
    void addText( std::vector<Property> & properties, const char * name, std::string text );
    void addList( std::vector<Property> & properties, const char * name, std::vector<std::string> list );

    std::string toUtf8( std::string_view windows1252 );

    // Both start from the bytes of a file and throw std::runtime_error if it is damaged.
    // The ID is set by the caller.
    Map loadMp2( const std::vector<uint8_t> & bytes, bool isExpansion );
    Map loadFh2m( const std::vector<uint8_t> & bytes );

    // Reads the title and the size, for which the beginning of the file is enough.
    constexpr size_t mp2HeaderSize = 428;
    MapHeader readMp2Header( const std::vector<uint8_t> & bytes );
}
