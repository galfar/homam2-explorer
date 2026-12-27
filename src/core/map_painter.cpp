#include "h2core/map_painter.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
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
        uint32_t uid = 0; // of the object that it belongs to
        MapScene::Layer layer = MapScene::Layer::Ground;
    };

    // Draws all animation steps of an item in the same size, without the empty border. Returns nothing if it is invisible.
    std::vector<Image> cutOut( const Item & item, Rect & area )
    {
        const int steps = std::max( 1, static_cast<int>( item.part.animation.size() ) );
        area = { item.clip.right, item.clip.bottom, item.clip.left, item.clip.top };
        for ( int step = 0; step < steps; ++step ) {
            for ( const Image * image : imagesOf( item.part, *item.frames, step ) ) {
                const Rect rect = placement( item.part, *image );
                area = { std::min( area.left, rect.left ), std::min( area.top, rect.top ), std::max( area.right, rect.right ), std::max( area.bottom, rect.bottom ) };
            }
        }
        area = { std::max( area.left, item.clip.left ), std::max( area.top, item.clip.top ), std::min( area.right, item.clip.right ),
                 std::min( area.bottom, item.clip.bottom ) };
        if ( area.left >= area.right || area.top >= area.bottom ) {
            return {};
        }

        std::vector<Image> images;
        Rect visible{ area.right, area.bottom, area.left, area.top };
        for ( int step = 0; step < steps; ++step ) {
            Image image;
            image.width = area.right - area.left;
            image.height = area.bottom - area.top;
            image.pixels.resize( static_cast<size_t>( image.width ) * static_cast<size_t>( image.height ) );
            image.transform.resize( image.pixels.size(), 1 );
            for ( const Image * source : imagesOf( item.part, *item.frames, step ) ) {
                if ( !source->pixels.empty() ) {
                    const Rect rect = placement( item.part, *source );
                    detail::draw( *source, image, rect.left - area.left, rect.top - area.top, item.part.mirrored, item.pixels );
                }
            }
            for ( size_t i = 0; i < image.transform.size(); ++i ) {
                if ( image.transform[i] != 1 ) {
                    const int x = area.left + static_cast<int>( i ) % image.width;
                    const int y = area.top + static_cast<int>( i ) / image.width;
                    visible = { std::min( visible.left, x ), std::min( visible.top, y ), std::max( visible.right, x + 1 ), std::max( visible.bottom, y + 1 ) };
                }
            }
            images.push_back( std::move( image ) );
        }
        if ( visible.left >= visible.right ) {
            return {};
        }

        for ( Image & image : images ) {
            Image cropped;
            cropped.width = visible.right - visible.left;
            cropped.height = visible.bottom - visible.top;
            for ( int y = visible.top; y < visible.bottom; ++y ) {
                const auto begin = static_cast<std::ptrdiff_t>( y - area.top ) * image.width + visible.left - area.left;
                cropped.pixels.insert( cropped.pixels.end(), image.pixels.begin() + begin, image.pixels.begin() + begin + cropped.width );
                cropped.transform.insert( cropped.transform.end(), image.transform.begin() + begin, image.transform.begin() + begin + cropped.width );
            }
            image = std::move( cropped );
        }
        if ( std::all_of( images.begin(), images.end(), [&images]( const Image & image ) { return image == images.front(); } ) ) {
            images.resize( 1 );
        }
        area = visible;
        return images;
    }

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
            _layer = MapScene::Layer::Shadows;
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addGround( tile, x, y, Maps::SHADOW_LAYER ); } );
            for ( const Item & shadow : _shadows ) {
                add( shadow );
            }
            _layer = MapScene::Layer::Objects;
            forEachTile( [this]( const MapTile & tile, const int x, const int y ) { addGround( tile, x, y, Maps::OBJECT_LAYER ); } );
            addLarge( Band::Own );

            _layer = MapScene::Layer::Above;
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
                    _large.push_back( { { heroPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap, part.uid }, x, y } );
                }
                else if ( part.icnType == MP2::OBJ_ICN_TYPE_BOAT32 ) {
                    _shadows.push_back( { boatShadowPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap, part.uid } );
                    _large.push_back( { { boatPart( part.icnIndex, x, y ), nullptr, Pixels::All, _wholeMap, part.uid }, x, y } );
                }
                else {
                    PicturePart monster = monsterPart( part.icnIndex + 1, x, y );
                    // Neighbors do not move in step.
                    std::vector<int> & frames = monster.animation;
                    std::rotate( frames.begin(), frames.begin() + tileX * tileY % static_cast<int>( frames.size() ), frames.end() );
                    _shadows.push_back( { monster, nullptr, Pixels::OnlyShadow, _wholeMap, part.uid } );
                    _large.push_back( { { std::move( monster ), nullptr, Pixels::WithoutShadow, _wholeMap, part.uid }, x, y } );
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
            add( { std::move( picture ), nullptr, Pixels::All, _wholeMap, part.uid } );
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

        void addMissing( const std::string & text )
        {
            if ( std::find( _missing.begin(), _missing.end(), text ) == _missing.end() ) {
                _missing.push_back( text );
            }
        }

        void add( Item item )
        {
            try {
                item.layer = _layer;
                item.frames = &_sprites.load( item.part.file, Variant::Fheroes2 );
                // Fails if a frame does not exist.
                for ( int step = 0; step < std::max( 1, static_cast<int>( item.part.animation.size() ) ); ++step ) {
                    imagesOf( item.part, *item.frames, step );
                }
                _items.push_back( std::move( item ) );
            }
            catch ( const MissingFrame & error ) {
                addMissing( _sprites.artworkProblem().empty() ? error.what() : _sprites.artworkProblem() );
            }
            catch ( const std::runtime_error & error ) {
                addMissing( error.what() );
            }
        }

        const MapTiles & _tiles;
        SpriteCache & _sprites;
        std::vector<std::string> & _missing;
        const Rect _wholeMap;
        std::vector<Item> _items;
        std::vector<Large> _large;
        std::vector<Item> _shadows;
        MapScene::Layer _layer = MapScene::Layer::Ground;
    };
}

namespace h2
{
    struct MapPainter::Contents
    {
        std::shared_ptr<const MapTiles> tiles;
        std::array<std::vector<Image>, 4> terrain; // as stored, and mirrored in the three possible ways
        std::vector<Item> items;
        struct Object
        {
            int index; // in Map::objects
            int x;
            int y;
        };
        std::map<uint32_t, std::vector<Object>> objects; // by uid, which for example all tiles of a whirlpool share

        // Returns -1 if the item does not belong to an object.
        int objectOf( const Item & item ) const
        {
            const auto it = objects.find( item.uid );
            if ( it == objects.end() ) {
                return -1;
            }
            const auto distance = [&item]( const Object & object ) {
                return std::abs( object.x * tileSize - item.part.x ) + std::abs( object.y * tileSize - item.part.y );
            };
            return std::min_element( it->second.begin(), it->second.end(),
                                     [&distance]( const Object & a, const Object & b ) { return distance( a ) < distance( b ); } )
                ->index;
        }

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
        for ( size_t i = 0; i < map.objects.size(); ++i ) {
            const MapObject & object = map.objects[i];
            if ( object.uid != 0 ) {
                contents->objects[object.uid].push_back( { static_cast<int>( i ), object.x, object.y } );
            }
        }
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

    MapScene MapPainter::scene() const
    {
        MapScene scene;
        scene.terrain = _contents->terrain.front();
        for ( const MapTile & tile : _contents->tiles->tiles ) {
            scene.tiles.push_back( { tile.terrainIndex, ( tile.terrainFlags & 2 ) != 0, ( tile.terrainFlags & 1 ) != 0 } );
        }

        // Most sprites are used many times.
        std::map<std::string, int> known;
        for ( const Item & item : _contents->items ) {
            Rect area;
            std::vector<Image> images = cutOut( item, area );
            if ( images.empty() ) {
                continue;
            }
            MapScene::Sprite sprite;
            sprite.layer = item.layer;
            sprite.x = area.left;
            sprite.y = area.top;
            for ( Image & image : images ) {
                std::string key = std::to_string( image.width ) + ' ';
                key.append( image.pixels.begin(), image.pixels.end() );
                key.append( image.transform.begin(), image.transform.end() );
                const auto [it, isNew] = known.emplace( std::move( key ), static_cast<int>( scene.images.size() ) );
                if ( isNew ) {
                    scene.images.push_back( std::move( image ) );
                }
                sprite.images.push_back( it->second );
            }
            sprite.object = _contents->objectOf( item );
            scene.sprites.push_back( std::move( sprite ) );
        }
        return scene;
    }
}
