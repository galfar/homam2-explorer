#pragma once

#include <algorithm>
#include <string>
#include <string_view>

namespace h2::detail
{
    // ASCII only, which is all the game's file names and English texts need.
    inline char lower( const char c )
    {
        return ( c >= 'A' && c <= 'Z' ) ? static_cast<char>( c - 'A' + 'a' ) : c;
    }

    inline std::string toLower( const std::string_view text )
    {
        std::string result( text );
        std::transform( result.begin(), result.end(), result.begin(), lower );
        return result;
    }

    inline bool equalsIgnoreCase( const std::string_view a, const std::string_view b )
    {
        return std::equal( a.begin(), a.end(), b.begin(), b.end(), []( const char x, const char y ) { return lower( x ) == lower( y ); } );
    }
}
