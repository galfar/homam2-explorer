#include "files.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <system_error>

#include <SDL_filesystem.h>
#include <SDL_stdinc.h>

#include "text.h"

namespace fs = std::filesystem;

namespace h2::detail
{
    fs::path findChild( const fs::path & dir, const std::string_view name )
    {
        std::error_code ec;
        for ( fs::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) ) {
            // u8string() because string() can fail for names in other languages.
            if ( equalsIgnoreCase( it->path().filename().u8string(), name ) ) {
                return it->path();
            }
        }
        return {};
    }

    fs::path programDir()
    {
        char * path = SDL_GetBasePath();
        if ( path == nullptr ) {
            throw std::runtime_error( "Cannot find the folder of this program" );
        }
        const fs::path dir = fs::u8path( path );
        SDL_free( path );
        return dir;
    }

    std::vector<uint8_t> readBytes( const fs::path & path, const size_t maxSize, const uint64_t offset )
    {
        std::error_code ec;
        const uintmax_t fileSize = fs::file_size( path, ec );
        std::ifstream file( path, std::ios::binary );
        file.seekg( static_cast<std::streamoff>( offset ) );
        std::vector<uint8_t> bytes( ec || offset > fileSize ? 0 : static_cast<size_t>( std::min<uintmax_t>( fileSize - offset, maxSize ) ) );
        if ( ec || offset > fileSize || !file.read( reinterpret_cast<char *>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) ) ) {
            throw std::runtime_error( path.u8string() + ": cannot read the file" );
        }
        return bytes;
    }
}
