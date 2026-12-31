#include "h2export/image_export.h"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include <zlib.h>

#include "export_names.h"
#include "file_io.h"
#include "sprite_sheet.h"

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

    // Pixels are RGBA colors (4 bytes) or, together with a palette, indices into it (1 byte).
    void writePixels( const std::filesystem::path & path, const int width, const int height, const std::vector<uint8_t> & pixels, const size_t pixelSize,
                      const h2::Palette * palette )
    {
        const size_t rowSize = static_cast<size_t>( width ) * pixelSize;
        if ( width <= 0 || height <= 0 || pixels.size() != rowSize * static_cast<size_t>( height ) ) {
            throw std::runtime_error( path.u8string() + ": cannot write an empty image" );
        }

        // Every row starts with a filter type, 0 means the row is stored as it is.
        std::vector<uint8_t> rows;
        rows.reserve( ( rowSize + 1 ) * static_cast<size_t>( height ) );
        for ( auto row = pixels.begin(); row != pixels.end(); row += static_cast<std::ptrdiff_t>( rowSize ) ) {
            rows.push_back( 0 );
            rows.insert( rows.end(), row, row + static_cast<std::ptrdiff_t>( rowSize ) );
        }

        uLongf compressedSize = compressBound( static_cast<uLong>( rows.size() ) );
        std::vector<uint8_t> compressed( compressedSize );
        if ( compress( compressed.data(), &compressedSize, rows.data(), static_cast<uLong>( rows.size() ) ) != Z_OK ) {
            throw std::runtime_error( path.u8string() + ": compression failed" );
        }
        compressed.resize( compressedSize );

        std::vector<uint8_t> header;
        appendBE32( header, static_cast<uint32_t>( width ) );
        appendBE32( header, static_cast<uint32_t>( height ) );
        // 8 bits per channel or index, RGBA or indexed, no interlacing.
        header.insert( header.end(), { 8, static_cast<uint8_t>( palette == nullptr ? 6 : 3 ), 0, 0, 0 } );

        std::vector<uint8_t> png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
        appendChunk( png, "IHDR", header );
        if ( palette != nullptr ) {
            std::vector<uint8_t> colors;
            for ( const h2::Color & color : palette->colors ) {
                colors.insert( colors.end(), { color.r, color.g, color.b } );
            }
            appendChunk( png, "PLTE", colors );
        }
        appendChunk( png, "IDAT", compressed );
        appendChunk( png, "IEND", {} );

        h2::detail::writeFile( path, png.data(), png.size() );
    }
}

namespace h2
{
    void writePng( const std::filesystem::path & path, const RgbaImage & image )
    {
        writePixels( path, image.width, image.height, image.pixels, 4, nullptr );
    }

    void writePng( const std::filesystem::path & path, const Image & image, const Palette & palette )
    {
        if ( !image.transform.empty() ) {
            writePng( path, toRgba( image, palette ) );
            return;
        }
        writePixels( path, image.width, image.height, image.pixels, 1, &palette );
    }

    size_t exportImages( const GameData & data, const Palette & palette, const std::string & file, const std::filesystem::path & dir,
                         const ExportOptions & options, const size_t first, const size_t count )
    {
        std::vector<Image> images = data.loadImages( file );
        const size_t begin = std::min( first, images.size() );
        const size_t end = begin + std::min( count, images.size() - begin );
        const bool isRange = count < images.size();
        images = { std::make_move_iterator( images.begin() + static_cast<std::ptrdiff_t>( begin ) ),
                   std::make_move_iterator( images.begin() + static_cast<std::ptrdiff_t>( end ) ) };
        const auto written = static_cast<size_t>( std::count_if( images.begin(), images.end(), []( const Image & image ) { return !image.pixels.empty(); } ) );

        const std::string id = std::filesystem::path( file ).stem().u8string();
        const std::filesystem::path target = dir / std::filesystem::u8path( options.name.empty() ? id : options.name );

        if ( options.asSheet ) {
            const detail::SpriteSheet sheet = detail::makeSpriteSheet( images, palette, options.cells );
            if ( sheet.image.pixels.empty() ) {
                return 0;
            }
            // Several ranges of a file can be in the same folder. A chosen name already tells them apart.
            const std::string part = isRange && options.name.empty() ? detail::paddedNumber( begin ) : std::string{};
            const std::string sheetName = detail::exportFileName( options, id, part, ".png" );
            detail::JsonWriter json;
            json.beginObject();
            json.value( "schema", 1 );
            json.value( "source", file );
            json.value( "firstFrame", begin );
            detail::writeSpriteSheet( json, sheet, sheetName );
            json.endObject();
            std::filesystem::create_directories( target );
            writePng( target / std::filesystem::u8path( sheetName ), sheet.image );
            detail::writeFile( target / std::filesystem::u8path( detail::exportFileName( options, id, part, ".json" ) ), json.text().data(), json.text().size() );
            return written;
        }

        std::filesystem::create_directories( target );
        for ( size_t i = 0; i < images.size(); ++i ) {
            if ( !images[i].pixels.empty() ) {
                const std::string number = detail::paddedNumber( begin + i );
                const std::string name = options.name.empty() ? number + ".png" : detail::exportFileName( options, id, "Frame " + number, ".png" );
                writePng( target / std::filesystem::u8path( name ), toRgba( images[i], palette ) );
            }
        }
        return written;
    }
}
