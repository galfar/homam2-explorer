#include "picture.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <stdexcept>
#include <string>

#include "image.h"

namespace
{
    using ShadeTable = std::array<std::array<uint8_t, 256>, 16>;

    // For each transform value, what it turns every color into.
    const ShadeTable & shadeTable()
    {
        static const ShadeTable table = []() {
            ShadeTable result{};
            for ( size_t id = 0; id < result.size(); ++id ) {
                fheroes2::Image all( 256, 1 );
                for ( size_t i = 0; i < 256; ++i ) {
                    all.image()[i] = static_cast<uint8_t>( i );
                    all.transform()[i] = 0;
                }
                if ( id > 1 ) {
                    fheroes2::ApplyTransform( all, 0, 0, 256, 1, static_cast<uint8_t>( id ) );
                }
                std::copy_n( all.image(), 256, result[id].begin() );
            }
            return result;
        }();
        return table;
    }
}

namespace h2::detail
{
    void draw( const Image & source, Image & target, const int x, const int y, const bool mirrored, const Pixels pixels )
    {
        draw( source, target, x, y, mirrored, pixels, { 0, 0, target.width, target.height } );
    }

    void draw( const Image & source, Image & target, const int x, const int y, const bool mirrored, const Pixels pixels, const Rect & clip )
    {
        const ShadeTable & shades = shadeTable();

        const int firstX = std::max( 0, std::max( 0, clip.left ) - x );
        const int lastX = std::min( source.width, std::min( target.width, clip.right ) - x );
        const int firstY = std::max( 0, std::max( 0, clip.top ) - y );
        const int lastY = std::min( source.height, std::min( target.height, clip.bottom ) - y );
        for ( int sourceY = firstY; sourceY < lastY; ++sourceY ) {
            const size_t sourceRow = static_cast<size_t>( sourceY ) * static_cast<size_t>( source.width );
            const size_t targetRow = static_cast<size_t>( y + sourceY ) * static_cast<size_t>( target.width );
            for ( int column = firstX; column < lastX; ++column ) {
                const size_t from = sourceRow + static_cast<size_t>( mirrored ? source.width - 1 - column : column );
                const size_t to = targetRow + static_cast<size_t>( x + column );

                const uint8_t transform = source.transform.empty() ? uint8_t{ 0 } : source.transform[from];
                if ( transform == 1 || pixels == ( transform == 0 ? Pixels::OnlyShadow : Pixels::WithoutShadow ) ) {
                    continue;
                }
                if ( transform == 0 ) {
                    target.pixels[to] = source.pixels[from];
                    if ( !target.transform.empty() ) {
                        target.transform[to] = 0;
                    }
                }
                else if ( target.transform.empty() || target.transform[to] == 0 ) {
                    target.pixels[to] = shades[transform % shades.size()][target.pixels[to]];
                }
                else {
                    target.transform[to] = transform;
                }
            }
        }
    }

    Rect placement( const PicturePart & part, const Image & image )
    {
        const int left = part.x + ( part.mirrored ? -image.offsetX - image.width : image.offsetX );
        const int top = part.y + image.offsetY;
        return { left, top, left + image.width, top + image.height };
    }

    std::vector<const Image *> imagesOf( const PicturePart & part, const std::vector<Image> & frames, const int step )
    {
        std::vector<const Image *> result;
        const auto add = [&]( const int frame ) {
            if ( frame < 0 || static_cast<size_t>( frame ) >= frames.size() ) {
                throw std::runtime_error( part.file + ": there is no frame " + std::to_string( frame ) );
            }
            result.push_back( &frames[static_cast<size_t>( frame )] );
        };

        if ( part.frame != -1 ) {
            add( part.frame );
        }
        if ( !part.animation.empty() ) {
            add( part.animation[static_cast<size_t>( step ) % part.animation.size()] );
        }
        return result;
    }
}
