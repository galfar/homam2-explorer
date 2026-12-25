#include "h2export/asset_export.h"

#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "file_io.h"
#include "h2export/image_export.h"
#include "json_writer.h"

namespace
{
    // "Spell points" becomes "spellPoints".
    std::string jsonKey( const std::string & name )
    {
        std::string key;
        bool startsWord = false;
        for ( const char c : name ) {
            if ( c == ' ' ) {
                startsWord = true;
                continue;
            }
            const bool isUpper = c >= 'A' && c <= 'Z';
            const bool isLower = c >= 'a' && c <= 'z';
            if ( startsWord && isLower ) {
                key += static_cast<char>( c - 'a' + 'A' );
            }
            else if ( !startsWord && isUpper ) {
                key += static_cast<char>( c - 'A' + 'a' );
            }
            else {
                key += c;
            }
            startsWord = false;
        }
        return key;
    }
}

namespace h2
{
    std::filesystem::path exportAsset( SpriteCache & sprites, const Palette & palette, const Asset & asset, const std::filesystem::path & dir )
    {
        // Everything is drawn before the first file is written.
        std::vector<std::pair<std::string, RgbaImage>> files;

        detail::JsonWriter json;
        json.beginObject();
        json.value( "schema", 1 );
        json.value( "id", asset.id );
        json.value( "name", asset.name );
        json.value( "description", asset.description );

        json.beginObject( "properties" );
        for ( const Property & property : asset.properties ) {
            const std::string key = jsonKey( property.name );
            if ( const int * number = std::get_if<int>( &property.value ) ) {
                json.value( key, *number );
            }
            else if ( const std::string * text = std::get_if<std::string>( &property.value ) ) {
                json.value( key, *text );
            }
            else {
                json.beginArray( key );
                for ( const std::string & part : std::get<std::vector<std::string>>( property.value ) ) {
                    json.value( {}, part );
                }
                json.endArray();
            }
        }
        json.endObject();

        json.beginArray( "pictures" );
        for ( const Picture & picture : asset.pictures ) {
            const int steps = stepCount( picture );
            std::vector<std::string> names;
            Image image;
            for ( int step = 0; step < steps; ++step ) {
                image = compose( picture, sprites, step );
                names.push_back( asset.id + "-" + picture.name + ( steps > 1 ? "-" + detail::paddedNumber( static_cast<size_t>( step ) ) : std::string{} ) + ".png" );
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

        const std::filesystem::path target = dir / asset.id;
        std::filesystem::create_directories( target );
        for ( const auto & [name, image] : files ) {
            writePng( target / name, image );
        }
        detail::writeFile( target / ( asset.id + ".json" ), json.text().data(), json.text().size() );
        return target;
    }
}
