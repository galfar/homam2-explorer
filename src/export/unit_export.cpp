#include "h2export/unit_export.h"
#include "h2export/media_export.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "export_names.h"
#include "file_io.h"
#include "h2export/image_export.h"
#include "json_writer.h"
#include "sprite_sheet.h"

namespace fs = std::filesystem;

namespace h2
{
    fs::path exportUnit( const GameData & data, const Palette & palette, const Unit & unit, const Variant variant, const fs::path & dir,
                         const ExportOptions & options )
    {
        const bool isOriginal = variant == Variant::Original;

        // Everything is loaded before the first file is written.
        const std::vector<Image> images = data.unitSprites( unit, variant );
        const UnitAnimations animations = data.unitAnimations( unit, variant );

        const UnitSounds & s = unit.sounds;
        const std::array<std::pair<const char *, const std::string *>, 8> soundFiles
            = { { { "attack", &s.attack }, { "death", &s.death }, { "movement", &s.movement }, { "wince", &s.wince }, { "shot", &s.shot },
                  { "takeoff", &s.takeoff }, { "landing", &s.landing }, { "explosion", &s.explosion } } };
        const auto soundName = [&options]( const std::string & key, const std::string & file ) {
            return options.name.empty() ? fs::path( file ).stem().string() + ".wav" : detail::exportFileName( options, {}, key, ".wav" );
        };
        std::vector<std::pair<std::string, Sound>> sounds; // some units use one file twice, writing it again does no harm
        for ( const auto & [key, file] : soundFiles ) {
            if ( !file->empty() ) {
                sounds.emplace_back( soundName( key, *file ), data.loadSound( *file ) );
            }
        }

        const detail::SpriteSheet sheet = detail::makeSpriteSheet( images, palette, options.cells );
        const std::string sheetName = detail::exportFileName( options, unit.id, {}, ".png" );

        detail::JsonWriter json;
        json.beginObject();
        json.value( "schema", 1 );
        json.value( "id", unit.id );
        json.value( "name", unit.name );
        json.value( "pluralName", unit.pluralName );
        json.value( "race", raceName( unit.race ) );
        json.value( "level", unit.level );

        json.beginObject( "source" );
        json.value( "icn", unit.spriteFile );
        json.value( "frm", unit.animationFile );
        json.value( "variant", isOriginal ? "original" : "fheroes2" );
        json.endObject();

        json.beginObject( "stats" );
        json.value( "attack", unit.attack );
        json.value( "defense", unit.defense );
        json.value( "damage", std::vector<int>{ static_cast<int>( unit.damageMin ), static_cast<int>( unit.damageMax ) } );
        json.value( "hp", unit.hp );
        json.value( "speed", unit.speed );
        json.value( "shots", unit.shots );
        json.value( "growth", unit.growth );
        json.endObject();

        json.beginArray( "abilities" );
        for ( const std::string & ability : unit.abilities ) {
            json.value( {}, ability );
        }
        json.endArray();

        json.beginObject( "cost" );
        const Cost & c = unit.cost;
        const std::array<std::pair<const char *, uint32_t>, 7> cost = { { { "gold", c.gold }, { "wood", c.wood }, { "mercury", c.mercury }, { "ore", c.ore },
                                                                         { "sulfur", c.sulfur }, { "crystal", c.crystal }, { "gems", c.gems } } };
        for ( const auto & [resource, amount] : cost ) {
            if ( amount > 0 ) {
                json.value( resource, amount );
            }
        }
        json.endObject();

        json.beginObject( "timing" );
        json.value( "moveMs", animations.moveSpeed );
        json.value( "shootMs", animations.shootSpeed );
        json.value( "flightPixels", animations.flightSpeed );
        json.endObject();

        detail::writeSpriteSheet( json, sheet, sheetName );

        json.beginObject( "animations" );
        for ( const Animation & animation : animations.animations ) {
            json.beginObject( animation.name );
            json.value( "frames", animation.frames );
            if ( !animation.shiftX.empty() ) {
                json.value( "shiftX", animation.shiftX );
            }
            json.endObject();
        }
        json.endObject();

        json.beginObject( "sounds" );
        for ( const auto & [key, file] : soundFiles ) {
            if ( !file->empty() ) {
                json.value( key, soundName( key, *file ) );
            }
        }
        json.endObject();
        json.endObject();

        const fs::path target = dir / fs::u8path( !options.name.empty() ? options.name : isOriginal ? unit.id : unit.id + "-fheroes2" );
        fs::create_directories( target );
        writePng( target / fs::u8path( sheetName ), sheet.image );
        detail::writeFile( target / fs::u8path( detail::exportFileName( options, unit.id, {}, ".json" ) ), json.text().data(), json.text().size() );
        for ( const auto & [name, sound] : sounds ) {
            writeWav( target / fs::u8path( name ), sound );
        }
        return target;
    }
}
