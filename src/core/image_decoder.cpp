#include "image_decoder.h"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>

#include "agg_file.h"
#include "image.h"
#include "image_tool.h"
#include "serialize.h"

namespace
{
    constexpr size_t fileHeaderSize = 6;
    constexpr size_t frameHeaderSize = 13;

    // fheroes2::decodeICNSprite() trusts its input. This walks through the same commands without
    // writing anything, to make sure the decoder stays within both the data and the image.
    bool isIcnFrameValid( const uint8_t * data, const uint8_t * end, const fheroes2::ICNHeader & header )
    {
        const bool isMonochromatic = ( header.animationFrames & 0x20 ) != 0;
        const size_t imageSize = static_cast<size_t>( header.width ) * header.height;
        size_t rowStart = 0;
        size_t x = 0;

        while ( data < end ) {
            const uint8_t command = *data++;
            size_t count = 0;
            size_t bytesToSkip = 0;

            if ( command == 0 ) {
                rowStart += header.width;
                x = 0;
                continue;
            }
            if ( command == 0x80 ) {
                return true;
            }

            if ( command < 0x80 ) {
                count = command;
                bytesToSkip = isMonochromatic ? 0 : command;
            }
            else if ( isMonochromatic || command < 0xC0 ) {
                x += command - 0x80;
                continue;
            }
            else if ( command == 0xC0 ) {
                if ( data == end ) {
                    return false;
                }
                count = *data++ & 0x03;
                if ( count == 0 ) {
                    if ( data == end ) {
                        return false;
                    }
                    count = *data++;
                }
            }
            else {
                count = command - 0xC0;
                if ( command == 0xC1 ) {
                    if ( data == end ) {
                        return false;
                    }
                    count = *data++;
                }
                bytesToSkip = 1;
            }

            if ( bytesToSkip > static_cast<size_t>( end - data ) || rowStart + x + count > imageSize ) {
                return false;
            }
            data += bytesToSkip;
            x += count;
        }
        return true;
    }
}

namespace h2::detail
{
    Image convertImage( const fheroes2::Image & source, const int offsetX, const int offsetY )
    {
        const size_t size = static_cast<size_t>( source.width() ) * static_cast<size_t>( source.height() );

        Image image;
        image.width = source.width();
        image.height = source.height();
        image.offsetX = offsetX;
        image.offsetY = offsetY;
        if ( size > 0 ) {
            image.pixels.assign( source.image(), source.image() + size );
            if ( !source.singleLayer() ) {
                image.transform.assign( source.transform(), source.transform() + size );
            }
        }
        return image;
    }

    std::vector<Image> decodeIcn( const std::vector<uint8_t> & bytes )
    {
        if ( bytes.size() < fileHeaderSize ) {
            throw std::runtime_error( "damaged, too short" );
        }

        ROStreamBuf stream( bytes );
        const size_t count = stream.getLE16();
        if ( fileHeaderSize + count * frameHeaderSize > bytes.size() ) {
            throw std::runtime_error( "damaged, frame headers are cut off" );
        }

        stream.seek( fileHeaderSize );
        std::vector<fheroes2::ICNHeader> headers( count );
        for ( fheroes2::ICNHeader & header : headers ) {
            stream >> header;
        }

        const size_t bodySize = bytes.size() - fileHeaderSize;
        const uint8_t * body = bytes.data() + fileHeaderSize;

        std::vector<Image> images;
        images.reserve( count );
        for ( size_t i = 0; i < count; ++i ) {
            const fheroes2::ICNHeader & header = headers[i];
            const size_t begin = header.offsetData;
            const size_t end = i + 1 < count ? headers[i + 1].offsetData : bodySize;

            if ( begin > end || end > bodySize || !isIcnFrameValid( body + begin, body + end, header ) ) {
                throw std::runtime_error( "frame " + std::to_string( i ) + " is damaged" );
            }

            if ( header.width == 0 || header.height == 0 ) {
                images.emplace_back();
                continue;
            }

            const fheroes2::Sprite sprite = fheroes2::decodeICNSprite( body + begin, body + end, header );
            images.push_back( convertImage( sprite, sprite.x(), sprite.y() ) );
        }
        return images;
    }

    std::vector<Image> decodeTil( const std::vector<uint8_t> & bytes )
    {
        if ( bytes.size() < fileHeaderSize ) {
            throw std::runtime_error( "damaged, too short" );
        }

        ROStreamBuf stream( bytes );
        const size_t count = stream.getLE16();
        const size_t width = stream.getLE16();
        const size_t height = stream.getLE16();
        if ( count == 0 || width == 0 || height == 0 || fileHeaderSize + count * width * height != bytes.size() ) {
            throw std::runtime_error( "damaged, the size does not match the header" );
        }

        std::vector<fheroes2::Image> tiles;
        fheroes2::decodeTILImages( bytes.data() + fileHeaderSize, count, static_cast<int32_t>( width ), static_cast<int32_t>( height ), tiles );

        std::vector<Image> images;
        images.reserve( count );
        for ( const fheroes2::Image & tile : tiles ) {
            images.push_back( convertImage( tile, 0, 0 ) );
        }
        return images;
    }

    std::vector<Image> decodeBmp( const std::vector<uint8_t> & bytes )
    {
        const fheroes2::Sprite sprite = fheroes2::decodeBMPFile( bytes );
        if ( sprite.empty() ) {
            throw std::runtime_error( "damaged, the size does not match the header" );
        }
        return { convertImage( sprite, 0, 0 ) };
    }

    Palette decodePalette( const std::vector<uint8_t> & bytes )
    {
        Palette palette;
        if ( bytes.size() != palette.colors.size() * 3 ) {
            throw std::runtime_error( "damaged, unexpected size" );
        }

        // The game uses 6 bits per channel.
        const auto channel = [&bytes]( const size_t i ) { return static_cast<uint8_t>( bytes[i] << 2 ); };
        for ( size_t i = 0; i < palette.colors.size(); ++i ) {
            palette.colors[i] = { channel( i * 3 ), channel( i * 3 + 1 ), channel( i * 3 + 2 ), 255 };
        }

        // Shading replaces each palette index by another one. Measure how much darker or lighter that makes
        // the whole palette, and express it as black or white of matching opacity.
        const auto brightness = [&palette]( const uint8_t index ) {
            const Color & c = palette.colors[index];
            return 0.299 * c.r + 0.587 * c.g + 0.114 * c.b;
        };

        palette.shades[0] = { 0, 0, 0, 0 };
        palette.shades[1] = { 0, 0, 0, 0 };
        for ( size_t id = 2; id < palette.shades.size(); ++id ) {
            fheroes2::Image all( static_cast<int32_t>( palette.colors.size() ), 1 );
            for ( size_t i = 0; i < palette.colors.size(); ++i ) {
                all.image()[i] = static_cast<uint8_t>( i );
                all.transform()[i] = 0;
            }
            fheroes2::ApplyTransform( all, 0, 0, all.width(), 1, static_cast<uint8_t>( id ) );

            double before = 0;
            double after = 0;
            for ( size_t i = 0; i < palette.colors.size(); ++i ) {
                before += brightness( static_cast<uint8_t>( i ) );
                after += brightness( all.image()[i] );
            }

            const double maximum = 255.0 * static_cast<double>( palette.colors.size() );
            if ( after < before ) {
                palette.shades[id] = { 0, 0, 0, static_cast<uint8_t>( 255 * ( before - after ) / before ) };
            }
            else {
                palette.shades[id] = { 255, 255, 255, static_cast<uint8_t>( 255 * ( after - before ) / ( maximum - before ) ) };
            }
        }
        return palette;
    }
}

namespace h2
{
    RgbaImage toRgba( const Image & image, const Palette & palette )
    {
        RgbaImage result;
        result.width = image.width;
        result.height = image.height;
        result.pixels.reserve( image.pixels.size() * 4 );

        for ( size_t i = 0; i < image.pixels.size(); ++i ) {
            const uint8_t transform = image.transform.empty() ? uint8_t{ 0 } : image.transform[i];
            const Color & color = transform == 0 ? palette.colors[image.pixels[i]] : palette.shades[transform % palette.shades.size()];
            result.pixels.insert( result.pixels.end(), { color.r, color.g, color.b, color.a } );
        }
        return result;
    }
}
