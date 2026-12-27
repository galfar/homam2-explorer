#include "h2core/sprite_cache.h"

namespace h2
{
    const std::vector<Image> & SpriteCache::load( const std::string & file, const Variant variant )
    {
        const auto key = std::make_pair( file, variant );
        const auto it = _files.find( key );
        if ( it != _files.end() ) {
            return it->second;
        }
        try {
            return _files.emplace( key, _data.loadImages( file, variant ) ).first->second;
        }
        catch ( const ArtworkError & error ) {
            _artworkProblem = error.what();
            return _files.emplace( key, _data.loadImages( file, Variant::Original ) ).first->second;
        }
    }
}
