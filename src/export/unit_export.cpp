#include "h2export/unit_export.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "h2export/image_export.h"
#include "json_writer.h"

namespace
{
    namespace fs = std::filesystem;

    struct Rect
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    void writeFile( const fs::path & path, const void * data, const size_t size )
    {
        std::ofstream file( path, std::ios::binary );
        file.write( static_cast<const char *>( data ), static_cast<std::streamsize>( size ) );
        file.close();
        if ( !file ) {
            throw std::runtime_error( path.string() + ": cannot write the file" );
        }
    }

    // Puts the images next to each other in rows, in their original order. Returns the sheet and where each image is on it.
    std::pair<h2::RgbaImage, std::vector<Rect>> makeSheet( const std::vector<h2::Image> & images, const h2::Palette & palette )
    {
        constexpr int gap = 1; // keeps neighbours from bleeding into each other when the sheet is scaled

        int maxWidth = 1024;
        for ( const h2::Image & image : images ) {
            maxWidth = std::max( maxWidth, image.width );
        }

        h2::RgbaImage sheet;
        std::vector<Rect> rects;
        int x = 0;
        int y = 0;
        int rowHeight = 0;
        for ( const h2::Image & image : images ) {
            if ( x + image.width > maxWidth ) {
                x = 0;
                y += rowHeight + gap;
                rowHeight = 0;
            }
            rects.push_back( { x, y, image.width, image.height } );
            sheet.width = std::max( sheet.width, x + image.width );
            sheet.height = std::max( sheet.height, y + image.height );
            x += image.width + gap;
            rowHeight = std::max( rowHeight, image.height );
        }

        const size_t sheetRow = static_cast<size_t>( sheet.width ) * 4;
        sheet.pixels.resize( sheetRow * static_cast<size_t>( sheet.height ) );
        for ( size_t i = 0; i < images.size(); ++i ) {
            const h2::RgbaImage image = h2::toRgba( images[i], palette );
            const size_t imageRow = static_cast<size_t>( image.width ) * 4;
            for ( size_t row = 0; row < static_cast<size_t>( image.height ); ++row ) {
                const auto source = image.pixels.begin() + static_cast<std::ptrdiff_t>( row * imageRow );
                const size_t target = ( static_cast<size_t>( rects[i].y ) + row ) * sheetRow + static_cast<size_t>( rects[i].x ) * 4;
                std::copy( source, source + static_cast<std::ptrdiff_t>( imageRow ), sheet.pixels.begin() + static_cast<std::ptrdiff_t>( target ) );
            }
        }
        return { std::move( sheet ), std::move( rects ) };
    }
}

namespace h2
{
    void writeWav( const fs::path & path, const Sound & sound )
    {
        const auto size = static_cast<uint32_t>( sound.samples.size() );

        std::vector<uint8_t> wav;
        const auto text = [&wav]( const std::string_view value ) { wav.insert( wav.end(), value.begin(), value.end() ); };
        const auto number = [&wav]( const uint32_t value, const int bytes ) {
            for ( int i = 0; i < bytes; ++i ) {
                wav.push_back( static_cast<uint8_t>( value >> ( 8 * i ) ) );
            }
        };

        const uint32_t padding = size % 2; // chunks have an even size
        text( "RIFF" );
        number( 36 + size + padding, 4 );
        text( "WAVEfmt " );
        number( 16, 4 );
        number( 1, 2 ); // PCM
        number( 1, 2 ); // mono
        number( sound.sampleRate, 4 );
        number( sound.sampleRate, 4 ); // bytes per second
        number( 1, 2 ); // bytes per sample
        number( 8, 2 ); // bits per sample
        text( "data" );
        number( size, 4 );
        wav.insert( wav.end(), sound.samples.begin(), sound.samples.end() );
        wav.insert( wav.end(), padding, 0x80 );

        writeFile( path, wav.data(), wav.size() );
    }

    fs::path exportUnit( const GameData & data, const Palette & palette, const Unit & unit, const Variant variant, const fs::path & dir )
    {
        const bool isOriginal = variant == Variant::Original;

        // Everything is loaded before the first file is written.
        const std::vector<Image> images = data.unitSprites( unit, variant );
        const UnitAnimations animations = data.unitAnimations( unit, variant );

        const UnitSounds & s = unit.sounds;
        const std::array<std::pair<const char *, const std::string *>, 8> soundFiles
            = { { { "attack", &s.attack }, { "death", &s.death }, { "movement", &s.movement }, { "wince", &s.wince }, { "shot", &s.shot },
                  { "takeoff", &s.takeoff }, { "landing", &s.landing }, { "explosion", &s.explosion } } };
        std::vector<std::pair<std::string, Sound>> sounds; // some units use one file twice, writing it again does no harm
        for ( const auto & [key, file] : soundFiles ) {
            if ( !file->empty() ) {
                sounds.emplace_back( fs::path( *file ).stem().string() + ".wav", data.loadSound( *file ) );
            }
        }

        const auto [sheet, rects] = makeSheet( images, palette );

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

        json.value( "sheet", unit.id + ".png" );
        json.beginArray( "frames" );
        for ( size_t i = 0; i < images.size(); ++i ) {
            json.beginObject();
            json.value( "rect", std::vector<int>{ rects[i].x, rects[i].y, rects[i].width, rects[i].height } );
            json.value( "offset", std::vector<int>{ images[i].offsetX, images[i].offsetY } );
            json.endObject();
        }
        json.endArray();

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
                json.value( key, fs::path( *file ).stem().string() + ".wav" );
            }
        }
        json.endObject();
        json.endObject();

        const fs::path target = dir / ( isOriginal ? unit.id : unit.id + "-fheroes2" );
        fs::create_directories( target );
        writePng( target / ( unit.id + ".png" ), sheet );
        writeFile( target / ( unit.id + ".json" ), json.text().data(), json.text().size() );
        for ( const auto & [name, sound] : sounds ) {
            writeWav( target / name, sound );
        }
        return target;
    }
}
