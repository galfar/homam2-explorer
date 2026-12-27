// Checks spells, artifacts and map objects against an installed copy of the game.

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <map>
#include <set>
#include <string>
#include <variant>
#include <vector>

#include "check.h"
#include "game_folder.h"
#include "h2core/asset.h"
#include "h2core/game_data.h"
#include "h2core/sprite_cache.h"
#include "h2core/unit.h"

namespace
{
    bool isVisible( const h2::Image & image )
    {
        for ( const uint8_t transform : image.transform ) {
            if ( transform != 1 ) {
                return true;
            }
        }
        return false;
    }

    const h2::Property * findProperty( const h2::Asset & asset, const std::string & name )
    {
        for ( const h2::Property & property : asset.properties ) {
            if ( property.name == name ) {
                return &property;
            }
        }
        return nullptr;
    }

    // Every picture must be complete at every animation step. Returns the number of assets.
    size_t checkCatalog( const std::vector<h2::AssetGroup> & catalog, h2::SpriteCache & sprites, std::set<std::string> & ids, const bool isDemo )
    {
        size_t count = 0;
        for ( const h2::AssetGroup & group : catalog ) {
            CHECK( !group.assets.empty() );
            size_t animated = 0;
            for ( const h2::Asset & asset : group.assets ) {
                if ( asset.id.empty() || asset.name.empty() || !ids.insert( asset.id ).second ) {
                    std::cerr << group.title << ": bad or repeated ID '" << asset.id << "'\n";
                    ++failures;
                }
                if ( asset.name.find( '|' ) != std::string::npos || asset.description.find( "%{" ) != std::string::npos ) {
                    std::cerr << asset.id << ": text with a placeholder: " << asset.name << ", " << asset.description << '\n';
                    ++failures;
                }

                CHECK( !asset.pictures.empty() );
                for ( const h2::Picture & picture : asset.pictures ) {
                    try {
                        const int steps = h2::stepCount( picture );
                        animated += steps > 1 ? 1 : 0;
                        const h2::Image first = h2::compose( picture, sprites );
                        if ( !isVisible( first ) ) {
                            std::cerr << asset.id << ": picture '" << picture.name << "' is empty\n";
                            ++failures;
                        }
                        for ( int i = 1; i < steps; ++i ) {
                            const h2::Image image = h2::compose( picture, sprites, i );
                            CHECK( image.width == first.width && image.height == first.height );
                        }
                    }
                    catch ( const std::exception & error ) {
                        if ( isMissingAsExpected( error.what(), isDemo, true ) ) {
                            continue;
                        }
                        std::cerr << asset.id << ": " << error.what() << '\n';
                        ++failures;
                    }
                }
            }
            std::cout << "  " << group.title << ": " << group.assets.size() << ", animated pictures: " << animated << '\n';
            count += group.assets.size();
        }
        return count;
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
        h2::SpriteCache sprites( data );
        const bool demo = isDemo( dir );

        std::set<std::string> ids;
        for ( const h2::Unit & unit : h2::units() ) {
            ids.insert( unit.id );
        }

        // Made first, because the result must not depend on whether the engine of fheroes2 is already running.
        const std::vector<h2::AssetGroup> objects = h2::mapObjectCatalog( data );
        const std::vector<h2::AssetGroup> spells = h2::spellCatalog( data );
        CHECK( checkCatalog( spells, sprites, ids, demo ) == 65 );
        const std::vector<h2::AssetGroup> artifacts = h2::artifactCatalog( data );
        CHECK( checkCatalog( artifacts, sprites, ids, demo ) == ( data.hasPriceOfLoyalty() ? 100 : 82 ) );
        const size_t objectCount = checkCatalog( objects, sprites, ids, demo );
        std::cout << "Map objects: " << objectCount << '\n';
        // Those without the expansion's files are left out.
        CHECK( objectCount == 1313 || ( !data.hasPriceOfLoyalty() && objectCount > 1000 ) );

        const h2::Asset * lightning = h2::findAsset( spells, "Chain Lightning" );
        CHECK( lightning != nullptr && lightning == h2::findAsset( spells, "chain-lightning" ) );
        if ( lightning != nullptr ) {
            const h2::Property * points = findProperty( *lightning, "Spell points" );
            CHECK( points != nullptr && std::get<int>( points->value ) == 15 );
        }

        // Icon, small icon and the artifact on the map.
        const h2::Asset * bow = h2::findAsset( artifacts, "golden bow" );
        CHECK( bow != nullptr && bow->pictures.size() == 3 );

        CHECK( h2::findAsset( objects, "Gold Mine 1" ) != nullptr );

        // What fheroes2 has added is marked, original images are not mentioned.
        const auto markOf = []( const h2::Asset & asset ) {
            for ( const char * name : { "Origin", "Images" } ) {
                if ( const h2::Property * property = findProperty( asset, name ) ) {
                    return std::string( name ) + ": " + std::get<std::string>( property->value );
                }
            }
            return std::string{};
        };
        const std::string newKind = "Origin: added by fheroes2";
        const std::string newVariant = "Origin: variant added by fheroes2";
        const std::string someImages = "Images: partly from fheroes2";
        const auto checkMark = [&]( const std::vector<h2::AssetGroup> & catalog, const char * name, const std::string & expected ) {
            const h2::Asset * asset = h2::findAsset( catalog, name );
            if ( asset == nullptr || markOf( *asset ) != expected ) {
                std::cerr << name << ": expected '" << expected << "', got '" << ( asset == nullptr ? "nothing" : markOf( *asset ) ) << "'\n";
                ++failures;
            }
        };
        checkMark( objects, "Black Cat", newKind );
        checkMark( objects, "Barrel", newKind );
        checkMark( objects, "Abyss", newKind );
        checkMark( objects, "Witch Doctor's Hut 1", {} );
        checkMark( objects, "Witch Doctor's Hut 2", newVariant );
        checkMark( objects, "Mercenary Camp 2", newVariant );
        checkMark( objects, "Magic Book", newKind ); // the original game has none on the map
        checkMark( objects, "Stone Liths 4", newVariant );
        checkMark( objects, "Observation Tower 1", {} );
        checkMark( objects, "Observation Tower 2", newVariant );
        checkMark( objects, "Abandoned Mine 2", {} );
        checkMark( objects, "Abandoned Mine 8", newVariant );
        checkMark( objects, "Sphinx", someImages );
        checkMark( objects, "Gold Mine 1", {} );
        checkMark( artifacts, "Magic Book", someImages ); // its icons are original
        checkMark( artifacts, "Golden Bow", {} );
        if ( data.hasPriceOfLoyalty() ) {
            checkMark( artifacts, "Scroll of the Depths", newKind );
        }
        std::map<std::string, int> marks;
        for ( const h2::AssetGroup & group : objects ) {
            for ( const h2::Asset & asset : group.assets ) {
                ++marks[markOf( asset )];
            }
        }
        std::cout << "New map objects: " << marks[newKind] << ", new variants: " << marks[newVariant] << ", new images: " << marks[someImages] << '\n';
        CHECK( marks[newKind] == 4 && marks[newVariant] == 16 && marks[someImages] == 75 );
        CHECK( h2::findAsset( objects, "no such object" ) == nullptr );
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return failures == 0 ? 0 : 1;
}
