// Checks every unit against an installed copy of the game.

#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <string>

#include "check.h"
#include "h2core/game_data.h"
#include "h2core/unit.h"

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

        // Opening the same folder again is fine, another one is not.
        const h2::GameData again( dir );
        CHECK( again.archives().size() == data.archives().size() );
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return failures == 0 ? 0 : 1;
}
