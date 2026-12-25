// Checks every unit against an installed copy of the game.

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "check.h"
#include "h2core/catalog.h"
#include "h2core/game_data.h"
#include "h2core/sequence.h"
#include "h2core/unit.h"

namespace
{
    void collect( const h2::ImageGroup & group, std::vector<h2::ImageFile> & files )
    {
        files.insert( files.end(), group.files.begin(), group.files.end() );
        for ( const h2::ImageGroup & child : group.groups ) {
            collect( child, files );
        }
    }

    // Every frame that the animations use must exist, and have a shift.
    void checkFrames( const h2::GameData & data, const h2::Unit & unit, const h2::Variant variant )
    {
        const int frameCount = static_cast<int>( data.unitSprites( unit, variant ).size() );
        const h2::UnitSequences sequences = h2::unitSequences( data.unitAnimations( unit, variant ) );
        CHECK( !sequences.actions.empty() );
        for ( const auto & list : { sequences.actions, sequences.parts } ) {
            for ( const h2::Sequence & sequence : list ) {
                CHECK( sequence.shiftX.size() == sequence.frames.size() );
                for ( const int frame : sequence.frames ) {
                    if ( frame < 0 || frame >= frameCount ) {
                        std::cerr << unit.name << ": " << sequence.title << " uses missing frame " << frame << '\n';
                        ++failures;
                    }
                }
            }
        }
    }

    void testAllImages( const h2::GameData & data )
    {
        std::vector<h2::ImageFile> files;
        collect( h2::spriteCatalog( data ), files );
        collect( h2::tileCatalog( data ), files );

        size_t imageCount = 0;
        for ( const h2::ImageFile & file : files ) {
            for ( const h2::Image & image : data.loadImages( file.file ) ) {
                const size_t size = static_cast<size_t>( image.width ) * static_cast<size_t>( image.height );
                CHECK( image.pixels.size() == size );
                CHECK( image.transform.empty() || image.transform.size() == size );
                ++imageCount;
            }
            if ( file.file == "MONH0028.ICN" ) {
                CHECK( file.title == "Phoenix" );
            }
        }
        std::cout << files.size() << " image files with " << imageCount << " images\n";

        const h2::Palette palette = data.palette();
        std::cout << "Shade opacity:";
        for ( const h2::Color & shade : palette.shades ) {
            std::cout << ' ' << ( shade.r == 0 ? '-' : '+' ) << static_cast<int>( shade.a );
        }
        std::cout << '\n';
        // Shadows get weaker from 2 to 5.
        CHECK( palette.shades[2].a > palette.shades[5].a && palette.shades[5].a > 0 );
    }
}

int main()
{
    const char * dir = std::getenv( "HOMM2_DIR" );
    if ( dir == nullptr || *dir == '\0' ) {
        std::cout << "HOMM2_DIR is not set, skipping\n";
        return 77;
    }

    try {
        const h2::GameData data( dir );

        for ( const h2::AggArchive & archive : data.archives() ) {
            CHECK( !archive.entries().empty() );
        }

        int correctedCount = 0;
        for ( const h2::Unit & unit : h2::units() ) {
            for ( const h2::Variant variant : { h2::Variant::Original, h2::Variant::Fheroes2 } ) {
                checkFrames( data, unit, variant );
            }
            if ( !( data.unitSprites( unit ) == data.unitSprites( unit, h2::Variant::Fheroes2 ) ) ) {
                std::cout << "fheroes2 corrects the sprites of " << unit.name << '\n';
                ++correctedCount;
            }

            const h2::UnitSounds & s = unit.sounds;
            for ( const std::string & sound : { s.attack, s.death, s.movement, s.wince, s.shot, s.takeoff, s.landing, s.explosion } ) {
                if ( !sound.empty() && data.loadSound( sound ).samples.empty() ) {
                    std::cerr << unit.name << ": " << sound << " is empty\n";
                    ++failures;
                }
            }
        }

        // Swordsman, Master Swordsman, Iron Golem, Steel Golem, Phoenix and Champion.
        CHECK( correctedCount == 6 );
        // The extra frame is made with artwork that comes with fheroes2.
        const std::vector<h2::Image> swordsman = data.unitSprites( *h2::findUnit( "swordsman" ), h2::Variant::Fheroes2 );
        CHECK( swordsman.size() == 46 && !( swordsman[45].pixels == swordsman[3].pixels ) );

        testAllImages( data );
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return failures == 0 ? 0 : 1;
}
