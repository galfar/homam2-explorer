#pragma once

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace h2::detail
{
    // Overwrites an existing file. Throws std::runtime_error if it cannot be written.
    inline void writeFile( const std::filesystem::path & path, const void * data, const size_t size )
    {
        std::ofstream file( path, std::ios::binary );
        file.write( static_cast<const char *>( data ), static_cast<std::streamsize>( size ) );
        file.close();
        if ( !file ) {
            throw std::runtime_error( path.u8string() + ": cannot write the file" );
        }
    }

    // With at least three digits, so that numbered files sort well.
    inline std::string paddedNumber( const size_t number )
    {
        std::string text = std::to_string( number );
        text.insert( 0, 3 - std::min<size_t>( text.size(), 3 ), '0' );
        return text;
    }
}
