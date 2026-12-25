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

        for ( const h2::Unit & unit : h2::units() ) {
            const int frameCount = static_cast<int>( data.spriteFrameCount( unit.spriteFile ) );
            bool framesValid = true;
            for ( const h2::Animation & animation : data.unitAnimations( unit ).animations ) {
                for ( const int frame : animation.frames ) {
                    framesValid = framesValid && frame >= 0 && frame < frameCount;
                }
            }
            if ( !framesValid ) {
                std::cerr << unit.name << ": an animation uses a frame outside " << unit.spriteFile << '\n';
                ++failures;
            }

            CHECK( !data.unitAnimations( unit, h2::Variant::Fheroes2 ).animations.empty() );

            const h2::UnitSounds & s = unit.sounds;
            for ( const std::string & sound : { s.attack, s.death, s.movement, s.wince, s.shot, s.takeoff, s.landing, s.explosion } ) {
                if ( !sound.empty() && data.readFile( sound ).empty() ) {
                    std::cerr << unit.name << ": " << sound << " is empty\n";
                    ++failures;
                }
            }
        }

        testAllImages( data );
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return failures == 0 ? 0 : 1;
}
