#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "h2core/asset.h"
#include "maps_tiles.h"
#include "mp2.h"

namespace Maps
{
    enum class ObjectGroup : uint8_t;
    struct ObjectInfo;
}

namespace h2::detail
{
    constexpr int tileSize = 32;

    // A sprite standing on a tile whose top left corner is at x, y. The caller sets 'animation' if it needs one.
    PicturePart objectPart( MP2::ObjectIcnType icnType, uint32_t icnIndex, int x, int y );

    // The images fheroes2 shows after the first one to animate a sprite, if it is animated.
    std::vector<int> objectAnimation( MP2::ObjectIcnType icnType, uint32_t icnIndex );

    // Heroes, monsters and boats are larger than a tile and have a position of their own.
    PicturePart heroPart( uint32_t icnIndex, int x, int y );
    PicturePart monsterPart( int monsterId, int x, int y );
    PicturePart boatPart( uint32_t icnIndex, int x, int y );
    PicturePart boatShadowPart( uint32_t icnIndex, int x, int y );

    // The first tile of the object is at the origin.
    Picture objectPicture( const Maps::ObjectInfo & object );

    // For example "Mines". Empty if there is no such group.
    std::string groupTitle( Maps::ObjectGroup group );

    // The name of an object by its number in the tables of fheroes2, for example "Gold Mine". The number must be valid.
    std::string objectName( Maps::ObjectGroup group, size_t index );
}
