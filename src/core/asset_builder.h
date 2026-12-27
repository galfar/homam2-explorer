#pragma once

#include <map>
#include <string>
#include <string_view>

#include "h2core/asset.h"

// What the catalogs have in common.
namespace h2::detail
{
    // Makes a name usable as an ID: "Fire Bolt" becomes "fire-bolt".
    std::string makeId( std::string_view name );

    bool hasFiles( const GameData & data, const Picture & picture );

    enum class Additions
    {
        None,
        Some,
        All
    };

    // Tells how many of an asset's images fheroes2 has added to the original files.
    class AdditionFinder
    {
    public:
        // The game data must outlive this object.
        explicit AdditionFinder( const GameData & data )
            : _data( data )
        {}

        Additions find( const Asset & asset );

    private:
        const GameData & _data;
        std::map<std::string, int> _frameCounts; // of the original files
    };

    // The first of the properties of something that is not only from the original game.
    Property newKind(); // nothing like it is in the original game
    Property newVariant(); // of something in the original game
    Property someNewImages();
}
