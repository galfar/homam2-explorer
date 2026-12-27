// Checks that only the additions of fheroes2 have no pictures if its file resurrection.h2d is missing.

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "check.h"
#include "game_folder.h"
#include "h2core/asset.h"
#include "h2core/game_data.h"
#include "h2core/map.h"
#include "h2core/map_painter.h"
#include "h2core/sprite_cache.h"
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
        h2::SpriteCache sprites( data );
        const bool demo = isDemo( dir );

        const std::vector<h2::AssetGroup> objects = h2::mapObjectCatalog( data );
        size_t missing = 0;
        for ( const h2::AssetGroup & group : objects ) {
            for ( const h2::Asset & asset : group.assets ) {
                try {
                    h2::compose( asset.pictures.front(), sprites );
                }
                catch ( const std::exception & error ) {
                    CHECK( std::string( error.what() ).find( "resurrection.h2d is missing" ) != std::string::npos );
                    ++missing;
                }
            }
        }
        std::cout << "Map objects without a picture: " << missing << '\n';
        CHECK( missing > 50 && ( missing < 100 || demo ) );

        const auto hasPicture = [&]( const char * name ) {
            const h2::Asset * asset = h2::findAsset( objects, name );
            CHECK( asset != nullptr );
            try {
                return asset != nullptr && !h2::compose( asset->pictures.front(), sprites ).pixels.empty();
            }
            catch ( const std::exception & ) {
                return false;
            }
        };
        CHECK( !hasPicture( "Black Cat" ) );
        CHECK( hasPicture( "Gold Mine 1" ) );

        // Those of the game need nothing else. The images do not replace the corrected ones silently.
        const h2::Unit & unit = *h2::findUnit( "swordsman" );
        CHECK( !data.unitSprites( unit ).empty() );
        CHECK_THROWS( data.unitSprites( unit, h2::Variant::Fheroes2 ) );

        // Maps are drawn without the images that are missing.
        const std::vector<h2::MapGroup> maps = h2::mapCatalog( data );
        const h2::MapFile * file = h2::findMap( maps, "brokena-mp2" );
        CHECK( file != nullptr );
        if ( file != nullptr ) {
            const h2::MapPainter painter( h2::loadMap( file->path ), sprites );
            CHECK( !painter.draw( 0, 0, 320, 320 ).pixels.empty() );
            CHECK( painter.missing().size() <= 1 );
        }
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
