#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <utility>
#include <variant>

#include "file_io.h"
#include "h2core/asset.h"
#include "json_writer.h"
#include "map_sheets.h"
#include "property_json.h"

// The format is described at https://doc.mapeditor.org/en/stable/reference/json-map-format/
namespace
{
    using namespace h2;
    using namespace h2::detail;

    // Added to the number of a tile.
    constexpr uint32_t mirroredX = 0x80000000;
    constexpr uint32_t mirroredY = 0x40000000;

    void writeTiledProperties( JsonWriter & json, const std::vector<Property> & properties )
    {
        if ( properties.empty() ) {
            return;
        }
        json.beginArray( "properties" );
        for ( const Property & property : properties ) {
            json.beginLineObject();
            json.value( "name", jsonKey( property.name ) );
            if ( const int * number = std::get_if<int>( &property.value ) ) {
                json.value( "type", "int" );
                json.value( "value", *number );
            }
            else {
                // Tiled has no lists of texts.
                std::string text;
                if ( const std::string * single = std::get_if<std::string>( &property.value ) ) {
                    text = *single;
                }
                else {
                    for ( const std::string & part : std::get<std::vector<std::string>>( property.value ) ) {
                        text += ( text.empty() ? "" : "\n" ) + part;
                    }
                }
                json.value( "type", "string" );
                json.value( "value", text );
            }
            json.endObject();
        }
        json.endArray();
    }

    void beginLayer( JsonWriter & json, const int id, const char * name, const char * type, const bool isVisible )
    {
        json.beginObject();
        json.value( "id", id );
        json.value( "name", name );
        json.value( "type", type );
        json.value( "x", 0 );
        json.value( "y", 0 );
        json.value( "opacity", 1 );
        json.value( "visible", isVisible );
    }
}

namespace h2::detail
{
    void writeTiledMap( const std::filesystem::path & path, const Map & map, const MapScene & scene, const MapSheets & sheets )
    {
        // In Tiled, the animation belongs to the tile. So each animation gets a tile of its own after those of the images.
        std::map<std::vector<int>, int> animations;
        std::vector<const std::vector<int> *> animationTiles;
        for ( const MapScene::Sprite & sprite : scene.sprites ) {
            if ( sprite.images.size() > 1 ) {
                const auto [it, isNew] = animations.emplace( sprite.images, static_cast<int>( scene.images.size() + animationTiles.size() ) );
                if ( isNew ) {
                    animationTiles.push_back( &it->first );
                }
            }
        }
        const auto tileOf = [&animations]( const MapScene::Sprite & sprite ) {
            return sprite.images.size() > 1 ? animations.at( sprite.images ) : sprite.images.front();
        };
        constexpr int firstTerrain = 1;
        const int firstSprite = firstTerrain + static_cast<int>( scene.terrain.size() );

        JsonWriter json;
        json.beginObject();
        json.value( "type", "map" );
        json.value( "version", "1.10" );
        json.value( "orientation", "orthogonal" );
        json.value( "renderorder", "right-down" );
        json.value( "infinite", false );
        json.value( "width", map.size );
        json.value( "height", map.size );
        json.value( "tilewidth", mapTileSize );
        json.value( "tileheight", mapTileSize );
        std::vector<Property> properties{ { "Name", map.name }, { "Description", map.description } };
        properties.insert( properties.end(), map.properties.begin(), map.properties.end() );
        writeTiledProperties( json, properties );

        json.beginArray( "tilesets" );
        json.beginObject();
        json.value( "firstgid", firstTerrain );
        json.value( "name", "terrain" );
        json.value( "image", sheets.terrainFile );
        json.value( "imagewidth", sheets.terrain.width );
        json.value( "imageheight", sheets.terrain.height );
        json.value( "tilewidth", mapTileSize );
        json.value( "tileheight", mapTileSize );
        json.value( "tilecount", scene.terrain.size() );
        json.value( "columns", sheets.terrainColumns );
        json.value( "margin", 0 );
        json.value( "spacing", 0 );
        json.endObject();

        // Its tiles have different sizes, each is a part of the same picture.
        if ( !scene.images.empty() ) {
            json.beginObject();
            json.value( "firstgid", firstSprite );
            json.value( "name", "sprites" );
            int width = 0;
            int height = 0;
            for ( const SheetRect & rect : sheets.rects ) {
                width = std::max( width, rect.width );
                height = std::max( height, rect.height );
            }
            json.value( "tilewidth", width );
            json.value( "tileheight", height );
            json.value( "tilecount", scene.images.size() + animationTiles.size() );
            json.value( "columns", 0 );
            json.value( "margin", 0 );
            json.value( "spacing", 0 );
            json.beginArray( "tiles" );
            const auto beginTile = [&]( const size_t id, const size_t image ) {
                const SheetRect & rect = sheets.rects[image];
                json.beginLineObject();
                json.value( "id", id );
                json.value( "image", sheets.spritesFile );
                json.value( "imagewidth", sheets.sprites.width );
                json.value( "imageheight", sheets.sprites.height );
                json.value( "x", rect.x );
                json.value( "y", rect.y );
                json.value( "width", rect.width );
                json.value( "height", rect.height );
            };
            for ( size_t i = 0; i < scene.images.size(); ++i ) {
                beginTile( i, i );
                json.endObject();
            }
            for ( size_t i = 0; i < animationTiles.size(); ++i ) {
                beginTile( scene.images.size() + i, static_cast<size_t>( animationTiles[i]->front() ) );
                json.beginArray( "animation" );
                for ( const int image : *animationTiles[i] ) {
                    json.beginObject();
                    json.value( "tileid", image );
                    json.value( "duration", animationStepMs );
                    json.endObject();
                }
                json.endArray();
                json.endObject();
            }
            json.endArray();
            json.endObject();
        }
        json.endArray();

        json.beginArray( "layers" );
        int layerId = 1;
        beginLayer( json, layerId++, "Terrain", "tilelayer", true );
        json.value( "width", map.size );
        json.value( "height", map.size );
        std::vector<uint32_t> tiles;
        for ( const MapScene::Tile & tile : scene.tiles ) {
            tiles.push_back( static_cast<uint32_t>( firstTerrain + tile.image ) | ( tile.isMirroredX ? mirroredX : 0 ) | ( tile.isMirroredY ? mirroredY : 0 ) );
        }
        json.value( "data", tiles );
        json.endObject();

        int objectId = 1;
        constexpr std::array<std::pair<MapScene::Layer, const char *>, 4> spriteLayers = { { { MapScene::Layer::Ground, "Ground" },
                                                                                            { MapScene::Layer::Shadows, "Shadows" },
                                                                                            { MapScene::Layer::Objects, "Objects" },
                                                                                            { MapScene::Layer::Above, "Above" } } };
        for ( const auto & [layer, name] : spriteLayers ) {
            beginLayer( json, layerId++, name, "objectgroup", true );
            json.value( "draworder", "index" );
            json.beginArray( "objects" );
            for ( const MapScene::Sprite & sprite : scene.sprites ) {
                if ( sprite.layer != layer ) {
                    continue;
                }
                const SheetRect & rect = sheets.rects[static_cast<size_t>( sprite.images.front() )];
                json.beginLineObject();
                json.value( "id", objectId++ );
                json.value( "gid", firstSprite + tileOf( sprite ) );
                // Tiled would show names as labels, thousands of them.
                json.value( "name", "" );
                json.value( "type", sprite.object < 0 ? std::string() : map.objects[static_cast<size_t>( sprite.object )].name );
                // Tiled places pictures by their bottom left corner.
                json.value( "x", sprite.x );
                json.value( "y", sprite.y + rect.height );
                json.value( "width", rect.width );
                json.value( "height", rect.height );
                json.value( "rotation", 0 );
                json.value( "visible", true );
                json.endObject();
            }
            json.endArray();
            json.endObject();
        }

        // Hidden, because the frames around the tiles would cover the picture.
        beginLayer( json, layerId++, "Places", "objectgroup", false );
        json.value( "draworder", "index" );
        json.beginArray( "objects" );
        for ( const MapObject & object : map.objects ) {
            json.beginObject();
            json.value( "id", objectId++ );
            json.value( "name", object.name );
            json.value( "type", object.group );
            json.value( "x", object.x * mapTileSize );
            json.value( "y", object.y * mapTileSize );
            json.value( "width", mapTileSize );
            json.value( "height", mapTileSize );
            json.value( "rotation", 0 );
            json.value( "visible", true );
            writeTiledProperties( json, object.properties );
            json.endObject();
        }
        json.endArray();
        json.endObject();
        json.endArray();

        json.value( "nextlayerid", layerId );
        json.value( "nextobjectid", objectId );
        json.endObject();
        writeFile( path, json.text().data(), json.text().size() );
    }
}
