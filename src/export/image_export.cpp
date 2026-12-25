#include "h2export/image_export.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <vector>

#include <zlib.h>

namespace
{
    void appendBE32( std::vector<uint8_t> & out, const uint32_t value )
    {
        for ( const int shift : { 24, 16, 8, 0 } ) {
            out.push_back( static_cast<uint8_t>( value >> shift ) );
        }
    }

    // A chunk is its size, a four-letter type, the data, and a checksum of type and data.
    void appendChunk( std::vector<uint8_t> & out, const std::string_view type, const std::vector<uint8_t> & data )
    {
        appendBE32( out, static_cast<uint32_t>( data.size() ) );
        const size_t begin = out.size();
        out.insert( out.end(), type.begin(), type.end() );
        out.insert( out.end(), data.begin(), data.end() );
        appendBE32( out, static_cast<uint32_t>( crc32( 0, out.data() + begin, static_cast<uInt>( out.size() - begin ) ) ) );
    }
}

namespace h2
{
    void writePng( const std::filesystem::path & path, const RgbaImage & image )
    {
        const size_t rowSize = static_cast<size_t>( image.width ) * 4;
        if ( image.width <= 0 || image.height <= 0 || image.pixels.size() != rowSize * static_cast<size_t>( image.height ) ) {
            throw std::runtime_error( path.string() + ": cannot write an empty image" );
        }

        // Every row starts with a filter type, 0 means the row is stored as it is.
        std::vector<uint8_t> rows;
        rows.reserve( ( rowSize + 1 ) * static_cast<size_t>( image.height ) );
        for ( auto row = image.pixels.begin(); row != image.pixels.end(); row += static_cast<std::ptrdiff_t>( rowSize ) ) {
            rows.push_back( 0 );
            rows.insert( rows.end(), row, row + static_cast<std::ptrdiff_t>( rowSize ) );
        }

        uLongf compressedSize = compressBound( static_cast<uLong>( rows.size() ) );
        std::vector<uint8_t> compressed( compressedSize );
        if ( compress( compressed.data(), &compressedSize, rows.data(), static_cast<uLong>( rows.size() ) ) != Z_OK ) {
            throw std::runtime_error( path.string() + ": compression failed" );
        }
        compressed.resize( compressedSize );

        std::vector<uint8_t> header;
        appendBE32( header, static_cast<uint32_t>( image.width ) );
        appendBE32( header, static_cast<uint32_t>( image.height ) );
        header.insert( header.end(), { 8, 6, 0, 0, 0 } ); // 8 bits per channel, RGBA, no interlacing

        std::vector<uint8_t> png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        appendChunk( png, "IHDR", header );
        appendChunk( png, "IDAT", compressed );
        appendChunk( png, "IEND", {} );

        std::ofstream file( path, std::ios::binary );
        file.write( reinterpret_cast<const char *>( png.data() ), static_cast<std::streamsize>( png.size() ) );
        file.close();
        if ( !file ) {
            throw std::runtime_error( path.string() + ": cannot write the file" );
        }
    }

    size_t exportImages( const GameData & data, const Palette & palette, const std::string & file, const std::filesystem::path & dir )
    {
        const std::vector<Image> images = data.loadImages( file );

        const std::filesystem::path target = dir / std::filesystem::path( file ).stem();
        std::filesystem::create_directories( target );

        size_t written = 0;
        for ( size_t i = 0; i < images.size(); ++i ) {
            if ( images[i].pixels.empty() ) {
                continue;
            }
            std::string number = std::to_string( i );
            number.insert( 0, 3 - std::min<size_t>( number.size(), 3 ), '0' );
            writePng( target / ( number + ".png" ), toRgba( images[i], palette ) );
            ++written;
        }
        return written;
    }
}
