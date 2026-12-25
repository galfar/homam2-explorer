#pragma once

#include <string>
#include <string_view>

#include "h2core/asset.h"

// What the catalogs have in common.
namespace h2::detail
{
    // Makes a name usable as an ID: "Fire Bolt" becomes "fire-bolt".
    std::string makeId( std::string_view name );

    bool hasFiles( const GameData & data, const Picture & picture );
}
