#pragma once

#include <string>
#include <variant>
#include <vector>

#include "h2core/asset.h"
#include "json_writer.h"

namespace h2::detail
{
    // "Spell points" becomes "spellPoints".
    inline std::string jsonKey( const std::string & name )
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

    inline void writeProperties( JsonWriter & json, const std::vector<Property> & properties )
    {
        json.beginObject( "properties" );
        for ( const Property & property : properties ) {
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
    }
}
