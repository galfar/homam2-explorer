#include "h2core/asset.h"

#include <algorithm>
#include <limits>
#include <numeric>

#include "asset_builder.h"
#include "h2core/sprite_cache.h"
#include "picture.h"
#include "text.h"

namespace h2
{
    int stepCount( const Picture & picture )
    {
        int count = 1;
        for ( const PicturePart & part : picture.parts ) {
            if ( !part.animation.empty() ) {
                count = std::lcm( count, static_cast<int>( part.animation.size() ) );
            }
        }
        return count;
    }

    Image compose( const Picture & picture, SpriteCache & sprites, const int step )
    try {
        struct Placed
        {
            const Image * image;
            detail::Rect rect;
            bool mirrored;
        };

        // The size covers all animation steps, so that the picture does not jump.
        constexpr int limit = std::numeric_limits<int>::max();
        detail::Rect bounds{ limit, limit, -limit, -limit };
        std::vector<Placed> placed;
        for ( const PicturePart & part : picture.parts ) {
            const std::vector<Image> & frames = sprites.load( part.file, picture.variant );
            const int partSteps = std::max( 1, static_cast<int>( part.animation.size() ) );
            for ( int i = 0; i < partSteps; ++i ) {
                for ( const Image * image : detail::imagesOf( part, frames, i ) ) {
                    if ( image->pixels.empty() ) {
                        continue;
                    }
                    const detail::Rect rect = detail::placement( part, *image );
                    bounds = { std::min( bounds.left, rect.left ), std::min( bounds.top, rect.top ), std::max( bounds.right, rect.right ),
                               std::max( bounds.bottom, rect.bottom ) };
                    if ( i == step % partSteps ) {
                        placed.push_back( { image, rect, part.mirrored } );
                    }
                }
            }
        }

        Image result;
        if ( bounds.left >= bounds.right ) {
            return result;
        }
        result.width = bounds.right - bounds.left;
        result.height = bounds.bottom - bounds.top;
        result.offsetX = bounds.left;
        result.offsetY = bounds.top;
        const size_t size = static_cast<size_t>( result.width ) * static_cast<size_t>( result.height );
        result.pixels.resize( size );
        result.transform.assign( size, 1 );

        for ( const Placed & item : placed ) {
            detail::draw( *item.image, result, item.rect.left - bounds.left, item.rect.top - bounds.top, item.mirrored );
        }
        return result;
    }
    catch ( const detail::MissingFrame & ) {
        if ( sprites.artworkProblem().empty() ) {
            throw;
        }
        throw ArtworkError( sprites.artworkProblem(), "This picture is not in the original game files, and " );
    }

    const Asset * findAsset( const std::vector<AssetGroup> & catalog, const std::string_view idOrName )
    {
        for ( const AssetGroup & group : catalog ) {
            for ( const Asset & asset : group.assets ) {
                if ( detail::equalsIgnoreCase( asset.id, idOrName ) || detail::equalsIgnoreCase( asset.name, idOrName ) ) {
                    return &asset;
                }
            }
        }
        return nullptr;
    }

    std::string detail::makeId( const std::string_view name )
    {
        std::string id;
        for ( const char c : toLower( name ) ) {
            if ( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) ) {
                id += c;
            }
            else if ( c != '\'' && !id.empty() && id.back() != '-' ) {
                id += '-';
            }
        }
        if ( !id.empty() && id.back() == '-' ) {
            id.pop_back();
        }
        return id;
    }

    detail::Additions detail::AdditionFinder::find( const Asset & asset )
    {
        size_t parts = 0;
        size_t additions = 0;
        for ( const Picture & picture : asset.pictures ) {
            for ( const PicturePart & part : picture.parts ) {
                auto it = _frameCounts.find( part.file );
                if ( it == _frameCounts.end() ) {
                    int count = static_cast<int>( _data.spriteFrameCount( part.file ) );
                    if ( part.file == "OBJNARTI.ICN" ) {
                        count = std::max( count, 206 ); // the demo has only some of the original images
                    }
                    it = _frameCounts.emplace( part.file, count ).first;
                }
                ++parts;
                additions += part.frame >= it->second ? 1 : 0;
            }
        }
        return additions == 0 ? Additions::None : additions == parts ? Additions::All : Additions::Some;
    }

    Property detail::newKind()
    {
        return { "Origin", "added by fheroes2" };
    }

    Property detail::newVariant()
    {
        return { "Origin", "variant added by fheroes2" };
    }

    Property detail::someNewImages()
    {
        return { "Images", "partly from fheroes2" };
    }

    bool detail::hasFiles( const GameData & data, const Picture & picture )
    {
        return std::all_of( picture.parts.begin(), picture.parts.end(), [&data]( const PicturePart & part ) { return data.hasFile( part.file ); } );
    }
}
