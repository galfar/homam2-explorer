#include "h2export/map_export.h"

#include <string>
#include <vector>

#include "export_names.h"
#include "file_io.h"
#include "h2core/asset.h"
#include "h2core/map_painter.h"
#include "h2export/image_export.h"
#include "json_writer.h"
#include "map_sheets.h"
#include "property_json.h"

namespace h2
{
    std::filesystem::path exportMap( SpriteCache & sprites, const Palette & palette, const Map & map, const std::filesystem::path & dir,
                                     const ExportOptions & options )
    {
        // Drawn before the first file is written.
        const MapPainter painter( map, sprites );
        const Image image = painter.draw( 0, 0, painter.size(), painter.size() );
        const MapScene scene = painter.scene();
        const detail::MapSheets sheets = detail::makeMapSheets( scene, map.id, options );

        detail::JsonWriter json;
        json.beginObject();
        json.value( "schema", 1 );
        json.value( "id", map.id );
        json.value( "name", map.name );
        json.value( "description", map.description );
        json.value( "tileSize", mapTileSize );
        detail::writeProperties( json, map.properties );

        json.beginArray( "objects" );
        for ( const MapObject & object : map.objects ) {
            json.beginObject();
            json.value( "group", object.group );
            json.value( "name", object.name );
            json.value( "tile", std::vector<int>{ object.x, object.y } );
            if ( !object.properties.empty() ) {
                detail::writeProperties( json, object.properties );
            }
            json.endObject();
        }
        json.endArray();

        json.value( "stepMs", animationStepMs );
        json.beginObject( "terrain" );
        json.value( "sheet", sheets.terrainFile );
        json.value( "columns", sheets.terrainColumns );
        const auto writeRows = [&]( const char * key, const auto & valueOf ) {
            json.beginArray( key );
            for ( size_t begin = 0; begin < scene.tiles.size(); begin += static_cast<size_t>( map.size ) ) {
                std::vector<int> row;
                for ( size_t i = begin; i < begin + static_cast<size_t>( map.size ); ++i ) {
                    row.push_back( valueOf( scene.tiles[i] ) );
                }
                json.value( {}, row );
            }
            json.endArray();
        };
        writeRows( "tiles", []( const MapScene::Tile & tile ) { return tile.image; } );
        writeRows( "mirrored", []( const MapScene::Tile & tile ) { return ( tile.isMirroredX ? 1 : 0 ) + ( tile.isMirroredY ? 2 : 0 ); } );
        json.endObject();

        json.beginObject( "sprites" );
        json.value( "sheet", sheets.spritesFile );
        json.beginArray( "images" );
        for ( const detail::SheetRect & rect : sheets.rects ) {
            json.value( {}, std::vector<int>{ rect.x, rect.y, rect.width, rect.height } );
        }
        json.endArray();
        json.beginArray( "placed" );
        for ( const MapScene::Sprite & sprite : scene.sprites ) {
            json.beginLineObject();
            json.value( "position", std::vector<int>{ sprite.x, sprite.y } );
            json.value( "images", sprite.images );
            if ( sprite.object >= 0 ) {
                json.value( "object", sprite.object );
            }
            json.endObject();
        }
        json.endArray();
        json.endObject();
        json.endObject();

        const std::filesystem::path target = dir / std::filesystem::u8path( options.name.empty() ? map.id : options.name );
        const auto pathOf = [&]( const std::string & part, const std::string & extension ) {
            return target / std::filesystem::u8path( detail::exportFileName( options, map.id, part, extension ) );
        };
        std::filesystem::create_directories( target );
        writePng( pathOf( {}, ".png" ), image, palette );
        writePng( pathOf( "overview", ".png" ), drawOverview( map ), palette );
        writePng( target / std::filesystem::u8path( sheets.terrainFile ), sheets.terrain, palette );
        writePng( target / std::filesystem::u8path( sheets.spritesFile ), sheets.sprites, palette );
        detail::writeTiledMap( pathOf( {}, ".tmj" ), map, scene, sheets );
        detail::writeFile( pathOf( {}, ".json" ), json.text().data(), json.text().size() );
        return target;
    }
}
