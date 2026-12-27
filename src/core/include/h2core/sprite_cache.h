#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "h2core/game_data.h"

namespace h2
{
    // Keeps the image files that pictures and maps are put together from, because many share the same few files.
    class SpriteCache
    {
    public:
        // The game data must outlive the cache.
        explicit SpriteCache( const GameData & data )
            : _data( data )
        {}

        // See GameData::loadImages(). The images stay valid as long as the cache.
        // Without fheroes2's own images, Variant::Fheroes2 gives what the original file has. Then artworkProblem() is set.
        const std::vector<Image> & load( const std::string & file, Variant variant );

        // Why frames that only fheroes2 has are missing, empty if they are not.
        const std::string & artworkProblem() const
        {
            return _artworkProblem;
        }

    private:
        const GameData & _data;
        std::map<std::pair<std::string, Variant>, std::vector<Image>> _files;
        std::string _artworkProblem;
    };
}
