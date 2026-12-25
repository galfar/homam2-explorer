#include "h2core/sprite_cache.h"

namespace h2
{
    const std::vector<Image> & SpriteCache::load( const std::string & file, const Variant variant )
    {
        const auto key = std::make_pair( file, variant );
        const auto it = _files.find( key );
        return it != _files.end() ? it->second : _files.emplace( key, _data.loadImages( file, variant ) ).first->second;
    }
}
