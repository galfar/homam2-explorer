#include "h2export/map_export.h"

#include <string>
#include <vector>

#include "file_io.h"
#include "h2core/map_painter.h"
#include "h2export/image_export.h"
#include "json_writer.h"
#include "property_json.h"

namespace h2
{
    std::filesystem::path exportMap( SpriteCache & sprites, const Palette & palette, const Map & map, const std::filesystem::path & dir )
    {
        // Drawn before the first file is written.
        const MapPainter painter( map, sprites );
        const Image image = painter.draw( 0, 0, painter.size(), painter.size() );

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
        json.endObject();

        const std::filesystem::path target = dir / map.id;
        std::filesystem::create_directories( target );
        writePng( target / ( map.id + ".png" ), image, palette );
        writePng( target / ( map.id + "-overview.png" ), drawOverview( map ), palette );
        detail::writeFile( target / ( map.id + ".json" ), json.text().data(), json.text().size() );
        return target;
    }
}
