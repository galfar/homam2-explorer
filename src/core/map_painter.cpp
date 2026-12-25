#include "h2core/map_painter.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#include <utility>

#include "h2core/asset.h"
#include "map_object.h"
#include "map_tiles.h"
#include "picture.h"

namespace
{
    using namespace h2;
    using namespace h2::detail;

    static_assert( mapTileSize == tileSize );

    constexpr const char * terrainFile = "GROUND32.TIL";

    // From this number on, MONS32.ICN has the signs for random monsters instead of monsters.
    constexpr int firstRandomMonster = 66;

    // How many tiles a sprite can reach to each side of its own. None is that large.
    constexpr int maxColumns = 4;

    struct Item
    {
        PicturePart part;
        const std::vector<Image> * frames = nullptr;
        Pixels pixels = Pixels::All;
        Rect clip; // the part of the map that it may cover
    };

    std::vector<uint8_t> flip( const Image & image, const bool horizontally, const bool vertically )
    {
        const auto width = static_cast<size_t>( image.width );
        const auto height = static_cast<size_t>( image.height );
        std::vector<uint8_t> pixels( image.pixels.size() );
        for ( size_t y = 0; y < height; ++y ) {
            for ( size_t x = 0; x < width; ++x ) {
                pixels[y * width + x] = image.pixels[( vertically ? height - 1 - y : y ) * width + ( horizontally ? width - 1 - x : x )];
            }
        }
        return pixels;
    }

    // Puts all sprites of a map into drawing order. This follows Interface::GameArea::Redraw() of fheroes2.
    class Composer
    {
    public:
        Composer( const MapTiles & tiles, SpriteCache & sprites, std::vector<std::string> & missing )
            : _tiles( tiles )
            , _sprites( sprites )
            , _missing( missing )
            , _wholeMap{ 0, 0, tiles.size * tileSize, tiles.size * tileSize }
        {}

        std::vector<Item> compose()
        {
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { collectLarge( tile, x, y ); } );

            forEachTile( [this]( const MapTile & tile, const int x, const int y ) {
                addGround( tile, x, y, Maps::TERRAIN_LAYER );
                addGround( tile, x, y, Maps::BACKGROUND_LAYER );
            } );
            addLarge( Band::Below );
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addGround( tile, x, y, Maps::SHADOW_LAYER ); } );
            for ( const Item & shadow : _shadows ) {
                add( shadow );
            }
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addGround( tile, x, y, Maps::OBJECT_LAYER ); } );
            addLarge( Band::Own );

            // What is taller than two tiles also covers the upper parts of heroes and monsters.
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addTop( tile, x, y, false ); } );
            addLarge( Band::Above );
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addTop( tile, x, y, true ); } );

            for ( const size_t index : _tiles.hauntedTiles ) {
                const int number = static_cast<int>( index );
                PicturePart ghosts{ "OBJNHAUN.ICN", -1, number % _tiles.size * tileSize, number / _tiles.size * tileSize, false, {} };
                for ( int i = 0; i < 15; ++i ) {
                    ghosts.animation.push_back( i );
                }
                add( { std::move( ghosts ), nullptr, Pixels::All, _wholeMap } );
            }
            return std::move( _items );
        }

    private:
        // Sprites larger than a tile are cut into tiles, because what they are in front of depends on the row.
        // These are the rows relative to the tile that they stand on.
        enum class Band
        {
            Above,
            Own,
            Below
        };

        struct Large
        {
            Item item;
            int x; // of the tile that it stands on
            int y;
        };

        template <typename Function>
        void forEachTile( const Function & function ) const
        {
            for ( int y = 0; y < _tiles.size; ++y ) {
                for ( int x = 0; x < _tiles.size; ++x ) {
                    function( tileAt( x, y ), x, y );
                }
            }
        }

        const MapTile & tileAt( const int x, const int y ) const
        {
            return _tiles.tiles[static_cast<size_t>( y ) * static_cast<size_t>( _tiles.size ) + static_cast<size_t>( x )];
        }

        static bool isLarge( const MapPart & part )
        {
            return part.icnType == MP2::OBJ_ICN_TYPE_MINIHERO || part.icnType == MP2::OBJ_ICN_TYPE_BOAT32
                   || ( part.icnType == MP2::OBJ_ICN_TYPE_MONS32 && part.icnIndex < firstRandomMonster );
        }

        void collectLarge( const MapTile & tile, const int tileX, const int tileY )
        {
            const int x = tileX * tileSize;
            const int y = tileY * tileSize;
            for ( const MapPart & part : tile.ground ) {
                if ( !isLarge( part ) ) {
                    continue;
                }
                if ( part.icnType == MP2::OBJ_ICN_TYPE_MINIHERO ) {
                    _large.push_back( { { heroPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap }, x, y } );
                }
                else if ( part.icnType == MP2::OBJ_ICN_TYPE_BOAT32 ) {
                    _shadows.push_back( { boatShadowPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap } );
                    _large.push_back( { { boatPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap }, x, y } );
                }
                else {
                    PicturePart monster = monsterPart( part.icnIndex + 1, x, y );
                    // Neighbors do not move in step.
                    std::vector<int> & frames = monster.animation;
                    std::rotate( frames.begin(), frames.begin() + tileX * tileY % static_cast<int>( frames.size() ), frames.end() );
                    _shadows.push_back( { monster, nullptr, Pixels::OnlyShadow, _wholeMap } );
                    _large.push_back( { { std::move( monster ), nullptr, Pixels::WithoutShadow, _wholeMap }, x, y } );
                }
            }
        }

        void addLarge( const Band band )
        {
            // If sprites next to each other overlap, each is in front on its own tile.
            for ( auto large = _large.rbegin(); large != _large.rend(); ++large ) {
                addColumns( *large, band, -maxColumns, 0 );
            }
            for ( const Large & large : _large ) {
                addColumns( large, band, 0, maxColumns + 1 );
            }
        }

        // Adds the columns of tiles from 'first' up to 'end', relative to the tile that the sprite stands on.
        void addColumns( const Large & large, const Band band, const int first, const int end )
        {
            Item item = large.item;
            item.clip.left = std::max( item.clip.left, large.x + first * tileSize );
            item.clip.right = std::min( item.clip.right, large.x + end * tileSize );
            if ( band != Band::Above ) {
                item.clip.top = band == Band::Own ? large.y : large.y + tileSize;
            }
            if ( band != Band::Below ) {
                item.clip.bottom = band == Band::Own ? large.y + tileSize : large.y;
            }
            add( std::move( item ) );
        }

        void addPart( const MapPart & part, const int x, const int y )
        {
            if ( part.icnType == MP2::OBJ_ICN_TYPE_UNKNOWN || isLarge( part ) ) {
                return;
            }
            PicturePart picture = objectPart( part.icnType, part.icnIndex, x * tileSize, y * tileSize );
            picture.animation = objectAnimation( part.icnType, part.icnIndex );
            add( { std::move( picture ), nullptr, Pixels::All, _wholeMap } );
        }

        void addGround( const MapTile & tile, const int x, const int y, const Maps::ObjectLayerType layer )
        {
            for ( const MapPart & part : tile.ground ) {
                if ( part.layer == layer ) {
                    addPart( part, x, y );
                }
            }
        }

        void addTop( const MapTile & tile, const int x, const int y, const bool tall )
        {
            for ( const MapPart & part : tile.top ) {
                if ( isTall( part, x, y ) == tall ) {
                    addPart( part, x, y );
                }
            }
        }

        // Whether the object also has an upper part on the tile below.
        bool isTall( const MapPart & part, const int x, const int y ) const
        {
            if ( y + 1 >= _tiles.size ) {
                return false;
            }
            const std::vector<MapPart> & below = tileAt( x, y + 1 ).top;
            return std::any_of( below.begin(), below.end(),
                                [&part]( const MapPart & other ) { return other.uid == part.uid && other.icnType != MP2::OBJ_ICN_TYPE_FLAG32; } );
        }

        void add( Item item )
        {
            try {
                item.frames = &_sprites.load( item.part.file, Variant::Fheroes2 );
                // Fails if a frame does not exist.
                for ( int step = 0; step < std::max( 1, static_cast<int>( item.part.animation.size() ) ); ++step ) {
                    imagesOf( item.part, *item.frames, step );
                }
                _items.push_back( std::move( item ) );
            }
            catch ( const std::runtime_error & error ) {
                if ( std::find( _missing.begin(), _missing.end(), error.what() ) == _missing.end() ) {
                    _missing.emplace_back( error.what() );
                }
            }
        }

        const MapTiles & _tiles;
        SpriteCache & _sprites;
        std::vector<std::string> & _missing;
        const Rect _wholeMap;
        std::vector<Item> _items;
        std::vector<Large> _large;
        std::vector<Item> _shadows;
    };
}

namespace h2
{
    struct MapPainter::Contents
    {
        std::shared_ptr<const MapTiles> tiles;
        std::array<std::vector<Image>, 4> terrain; // as stored, and mirrored in the three possible ways
        std::vector<Item> items;
        std::vector<std::string> missing;
    };

    MapPainter::MapPainter( const Map & map, SpriteCache & sprites )
    {
        auto contents = std::make_unique<Contents>();
        contents->tiles = map.tiles;

        const std::vector<Image> & terrain = sprites.load( terrainFile, Variant::Original );
        for ( const Image & image : terrain ) {
            for ( size_t i = 0; i < contents->terrain.size(); ++i ) {
                Image mirrored = image;
                mirrored.pixels = flip( image, ( i & 2 ) != 0, ( i & 1 ) != 0 );
                contents->terrain[i].push_back( std::move( mirrored ) );
            }
        }

        contents->items = Composer( *map.tiles, sprites, contents->missing ).compose();
        _contents = std::move( contents );
    }

    MapPainter::~MapPainter() = default;

    int MapPainter::size() const
    {
        return _contents->tiles->size * tileSize;
    }

    const std::vector<std::string> & MapPainter::missing() const
    {
        return _contents->missing;
    }

    Image MapPainter::draw( const int left, const int top, const int width, const int height, const int step ) const
    {
        Image image;
        image.width = width;
        image.height = height;
        image.offsetX = left;
        image.offsetY = top;
        image.pixels.resize( static_cast<size_t>( width ) * static_cast<size_t>( height ) );

        const MapTiles & tiles = *_contents->tiles;
        const auto lastTile = [&tiles]( const int end ) { return std::min( tiles.size, ( end + tileSize - 1 ) / tileSize ); };
        for ( int y = std::max( 0, top / tileSize ); y < lastTile( top + height ); ++y ) {
            for ( int x = std::max( 0, left / tileSize ); x < lastTile( left + width ); ++x ) {
                const MapTile & tile = tiles.tiles[static_cast<size_t>( y ) * static_cast<size_t>( tiles.size ) + static_cast<size_t>( x )];
                const std::vector<Image> & images = _contents->terrain[tile.terrainFlags & 3U];
                if ( tile.terrainIndex < images.size() ) {
                    detail::draw( images[tile.terrainIndex], image, x * tileSize - left, y * tileSize - top );
                }
            }
        }

        for ( const Item & item : _contents->items ) {
            // Nothing reaches further than this, which saves looking at most images.
            constexpr int reach = maxColumns * tileSize;
            if ( item.part.x + reach < left || item.part.x - reach > left + width || item.part.y + reach < top || item.part.y - reach > top + height ) {
                continue;
            }
            const Rect clip{ item.clip.left - left, item.clip.top - top, item.clip.right - left, item.clip.bottom - top };
            for ( const Image * sprite : detail::imagesOf( item.part, *item.frames, step ) ) {
                if ( !sprite->pixels.empty() ) {
                    const detail::Rect rect = detail::placement( item.part, *sprite );
                    detail::draw( *sprite, image, rect.left - left, rect.top - top, item.part.mirrored, item.pixels, clip );
                }
            }
        }
        return image;
    }
}
