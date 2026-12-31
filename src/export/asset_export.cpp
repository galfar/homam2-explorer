#include "h2export/asset_export.h"

#include <string>
#include <utility>
#include <vector>

#include "export_names.h"
#include "file_io.h"
#include "h2export/image_export.h"
#include "json_writer.h"
#include "property_json.h"

namespace h2
{
    std::filesystem::path exportAsset( SpriteCache & sprites, const Palette & palette, const Asset & asset, const std::filesystem::path & dir,
                                       const ExportOptions & options )
    {
        // Everything is drawn before the first file is written.
        std::vector<std::pair<std::string, RgbaImage>> files;

        detail::JsonWriter json;
        json.beginObject();
        json.value( "schema", 1 );
        json.value( "id", asset.id );
        json.value( "name", asset.name );
        json.value( "description", asset.description );

        detail::writeProperties( json, asset.properties );

        json.beginArray( "pictures" );
        for ( const Picture & picture : asset.pictures ) {
            const int steps = stepCount( picture );
            std::vector<std::string> names;
            Image image;
            for ( int step = 0; step < steps; ++step ) {
                image = compose( picture, sprites, step );
                const std::string number = steps > 1 ? "-" + detail::paddedNumber( static_cast<size_t>( step ) ) : std::string{};
                names.push_back( detail::exportFileName( options, asset.id, picture.name + number, ".png" ) );
                files.emplace_back( names.back(), toRgba( image, palette ) );
            }

            json.beginObject();
            json.value( "name", picture.name );
            // Relative to the top left corner of the tile that the object stands on, for objects of the map.
            json.value( "offset", std::vector<int>{ image.offsetX, image.offsetY } );
            if ( steps > 1 ) {
                json.value( "stepMs", animationStepMs );
            }
            json.beginArray( "files" );
            for ( const std::string & name : names ) {
                json.value( {}, name );
            }
            json.endArray();
            json.endObject();
        }
        json.endArray();
        json.endObject();

        const std::filesystem::path target = dir / std::filesystem::u8path( options.name.empty() ? asset.id : options.name );
        std::filesystem::create_directories( target );
        for ( const auto & [name, image] : files ) {
            writePng( target / std::filesystem::u8path( name ), image );
        }
        detail::writeFile( target / std::filesystem::u8path( detail::exportFileName( options, asset.id, {}, ".json" ) ), json.text().data(), json.text().size() );
        return target;
    }
}
