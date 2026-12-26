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

    // A map taken apart into pictures and their places. Drawing it needs no knowledge of the rules of the game:
    // first all tiles, then all sprites from first to last.
    struct MapScene
    {
        enum class Layer
        {
            Ground, // rivers, roads and what else lies flat
            Shadows,
            Objects,
            Above // what heroes can walk behind
        };

        struct Tile
        {
            int image = 0; // in 'terrain'
            bool isMirroredX = false;
            bool isMirroredY = false;
        };

        struct Sprite
        {
            Layer layer = Layer::Ground;
            int x = 0; // of the top left corner on the map in pixels
            int y = 0;
            std::vector<int> images; // in 'images', one for each animation step, all of the same size
            int object = -1; // in Map::objects, -1 if it is only a decoration
        };

        std::vector<Image> terrain;
        std::vector<Tile> tiles; // row by row
        std::vector<Image> images;
        std::vector<Sprite> sprites;
    };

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

        // Parts of sprites that are always hidden are cut off, and tall sprites are split where something is in front of them.
        MapScene scene() const;

        // Sprites that the map uses but the game data does not have. They are left out of the picture.
        const std::vector<std::string> & missing() const;

    private:
        struct Contents;
        std::unique_ptr<const Contents> _contents;
    };
}
