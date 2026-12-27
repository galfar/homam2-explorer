#include "h2core/agg_archive.h"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <utility>

#include "agg_file.h"
#include "text.h"

namespace
{
    // Layout: uint16 count, then count * { hash, offset, size }, file contents,
    // and finally count * 15-byte zero-terminated names. All numbers are little-endian.
    constexpr uint64_t countSize = 2;
    constexpr uint64_t recordSize = 12;
    constexpr uint64_t nameSize = 15;

    uint32_t readLE32( const uint8_t * data )
    {
        return static_cast<uint32_t>( data[0] ) | static_cast<uint32_t>( data[1] ) << 8 | static_cast<uint32_t>( data[2] ) << 16 | static_cast<uint32_t>( data[3] ) << 24;
    }

    std::vector<uint8_t> readBytes( std::ifstream & file, const uint64_t offset, const uint64_t size )
    {
        std::vector<uint8_t> bytes( static_cast<size_t>( size ) );
        file.seekg( static_cast<std::streamoff>( offset ) );
        file.read( reinterpret_cast<char *>( bytes.data() ), static_cast<std::streamsize>( size ) );
        return bytes;
    }
}

namespace h2
{
    AggArchive::AggArchive( std::filesystem::path path )
        : _path( std::move( path ) )
    {
        const auto fail = [this]( const char * reason ) { throw std::runtime_error( _path.string() + ": " + reason ); };

        std::ifstream file( _path, std::ios::binary | std::ios::ate );
        if ( !file ) {
            fail( "cannot open the file" );
        }

        const uint64_t fileSize = static_cast<uint64_t>( file.tellg() );
        if ( fileSize < countSize ) {
            fail( "not an AGG archive" );
        }

        const std::vector<uint8_t> countBytes = readBytes( file, 0, countSize );
        const uint64_t count = countBytes[0] | countBytes[1] << 8;
        if ( count == 0 || countSize + count * ( recordSize + nameSize ) > fileSize ) {
            fail( "not an AGG archive" );
        }

        const std::vector<uint8_t> records = readBytes( file, countSize, count * recordSize );
        const std::vector<uint8_t> names = readBytes( file, fileSize - count * nameSize, count * nameSize );
        if ( !file ) {
            fail( "cannot read the index" );
        }

        _entries.reserve( static_cast<size_t>( count ) );

        for ( size_t i = 0; i < count; ++i ) {
            const uint8_t * record = records.data() + i * recordSize;
            const auto nameBegin = names.begin() + static_cast<std::ptrdiff_t>( i * nameSize );
            const auto nameEnd = nameBegin + static_cast<std::ptrdiff_t>( nameSize );

            ArchiveEntry entry;
            entry.name.assign( nameBegin, std::find( nameBegin, nameEnd, uint8_t{ 0 } ) );
            entry.offset = readLE32( record + 4 );
            entry.size = readLE32( record + 8 );

            if ( readLE32( record ) != fheroes2::calculateAggFilenameHash( entry.name ) ) {
                fail( "damaged index, a file name does not match its hash" );
            }
            if ( uint64_t{ entry.offset } + entry.size > fileSize ) {
                fail( "damaged index, an entry lies outside the archive" );
            }

            _entries.push_back( std::move( entry ) );
        }

        std::sort( _entries.begin(), _entries.end(), []( const ArchiveEntry & a, const ArchiveEntry & b ) { return a.name < b.name; } );
    }

    const ArchiveEntry * AggArchive::find( const std::string_view name ) const
    {
        const auto it = std::find_if( _entries.begin(), _entries.end(), [name]( const ArchiveEntry & entry ) { return detail::equalsIgnoreCase( entry.name, name ); } );
        return it == _entries.end() ? nullptr : &*it;
    }

    std::vector<uint8_t> AggArchive::read( const ArchiveEntry & entry, const uint32_t maxSize ) const
    {
        std::ifstream file( _path, std::ios::binary );
        std::vector<uint8_t> bytes = readBytes( file, entry.offset, std::min( entry.size, maxSize ) );
        if ( !file ) {
            throw std::runtime_error( _path.string() + ": cannot read " + entry.name );
        }

        return bytes;
    }
}
