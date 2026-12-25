#pragma once

#include <memory>
#include <string>
#include <vector>

#include "h2core/image.h"
#include "h2core/map.h"
#include "h2core/sprite_cache.h"

namespace h2
{
    constexpr int mapTileSize = 32; // pixels

    // Draws a map the way the map editor of fheroes2 shows it.
    class MapPainter
    {
    public:
        // The sprite cache must outlive the painter. Throws std::runtime_error if the terrain tiles are missing.
        MapPainter( const Map & map, SpriteCache & sprites );
        ~MapPainter();

        MapPainter( const MapPainter & ) = delete;
        MapPainter & operator=( const MapPainter & ) = delete;

        // Length of a side of the whole picture in pixels.
        int size() const;

        // Draws a part of the map at an animation step, see animationStepMs. The result is opaque.
        // What lies outside of the map is black.
        Image draw( int left, int top, int width, int height, int step = 0 ) const;

        // Sprites that the map uses but the game data does not have. They are left out of the picture.
        const std::vector<std::string> & missing() const;

    private:
        struct Contents;
        std::unique_ptr<const Contents> _contents;
    };
}
