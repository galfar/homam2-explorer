#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <functional>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "h2core/asset.h"
#include "h2core/fheroes2_folder.h"
#include "h2core/game_data.h"
#include "h2core/map.h"
#include "h2core/media.h"
#include "h2core/sprite_cache.h"
#include "h2core/unit.h"
#include "h2export/asset_export.h"
#include "h2export/image_export.h"
#include "h2export/map_export.h"
#include "h2export/media_export.h"
#include "h2export/unit_export.h"

namespace
{
    constexpr const char * usage = R"(h2x - Heroes of Might and Magic II data explorer

Usage:
  h2x units [RACE]           List units, optionally of one race
  h2x unit NAME [--data DIR] Show one unit, with its animations if game data is available
  h2x spells [--data DIR]    List spells
  h2x artifacts [--data DIR] List artifacts
  h2x objects [--data DIR]   List objects of the adventure map
  h2x maps [--data DIR]      List maps
  h2x sounds [--data DIR]    List sounds
  h2x music [--data DIR]     List music
  h2x videos [--data DIR]    List videos
  h2x files [--data DIR]     List the files in the game archives
  h2x export NAME [--data DIR] [--out DIR]
                             Save a unit as sprite sheet, JSON and WAV files, a spell, artifact
                             or map object as PNG and JSON files, a map (its file name, or the
                             path of any other map file) as PNG and JSON files, or the images
                             of an ICN, TIL or BMP file as PNG, in a new folder inside the
                             --out folder (default: current). Sounds are saved as WAV, videos
                             as AVI, and music as MIDI or as it is, directly in that folder

With --fheroes2, 'unit' and 'export' use a unit's sprites and animations as corrected by fheroes2,
and 'music' has the titles of the castles where fheroes2 plays the MIDI music.

The --data folder is the game folder, the one that contains DATA.
The HOMM2_DIR environment variable is used if --data is not given.
The maps of an installed fheroes2 are included. If it is not found, use --fheroes2-dir DIR.
)";

    struct UsageError : std::runtime_error
    {
        using std::runtime_error::runtime_error;
    };

    std::string gameDirFromEnvironment()
    {
        const char * dir = std::getenv( "HOMM2_DIR" );
        return dir == nullptr ? std::string{} : std::string{ dir };
    }

    void printField( const std::string_view label, const std::string & value )
    {
        if ( !value.empty() ) {
            std::cout << "  " << std::left << std::setw( 12 ) << label << value << '\n';
        }
    }

    std::string formatCost( const h2::Cost & cost )
    {
        std::string text = std::to_string( cost.gold ) + " gold";
        const auto add = [&text]( const uint32_t amount, const char * resource ) {
            if ( amount > 0 ) {
                text += ", " + std::to_string( amount ) + " " + resource;
            }
        };
        add( cost.wood, "wood" );
        add( cost.mercury, "mercury" );
        add( cost.ore, "ore" );
        add( cost.sulfur, "sulfur" );
        add( cost.crystal, "crystal" );
        add( cost.gems, "gems" );
        return text;
    }

    void listUnits( const std::string & race )
    {
        size_t count = 0;
        for ( const h2::Unit & unit : h2::units() ) {
            if ( race.empty() || race == h2::raceName( unit.race ) ) {
                std::cout << std::left << std::setw( 18 ) << unit.id << std::setw( 13 ) << h2::raceName( unit.race ) << "level " << unit.level << '\n';
                ++count;
            }
        }
        if ( count == 0 ) {
            throw std::runtime_error( "No units of race '" + race + "'" );
        }
    }

    const h2::Unit & requireUnit( const std::string & name )
    {
        const h2::Unit * unit = h2::findUnit( name );
        if ( unit == nullptr ) {
            throw std::runtime_error( "No unit named '" + name + "', see 'h2x units'" );
        }
        return *unit;
    }

    void showUnit( const std::string & name, const std::string & gameDir, const h2::Variant variant )
    {
        const h2::Unit * unit = &requireUnit( name );

        std::cout << unit->name << " (" << h2::raceName( unit->race ) << ", level " << unit->level << ")\n";
        printField( "Attack", std::to_string( unit->attack ) );
        printField( "Defense", std::to_string( unit->defense ) );
        printField( "Damage", std::to_string( unit->damageMin ) + "-" + std::to_string( unit->damageMax ) );
        printField( "Hit points", std::to_string( unit->hp ) );
        printField( "Speed", std::to_string( unit->speed ) );
        printField( "Shots", unit->shots > 0 ? std::to_string( unit->shots ) : std::string{} );
        printField( "Growth", std::to_string( unit->growth ) );
        printField( "Cost", formatCost( unit->cost ) );
        for ( const std::string & ability : unit->abilities ) {
            printField( "Ability", ability );
        }

        std::cout << "\nFiles\n";
        printField( "Sprites", unit->spriteFile );
        printField( "Animation", unit->animationFile );
        printField( "Attack", unit->sounds.attack );
        printField( "Death", unit->sounds.death );
        printField( "Movement", unit->sounds.movement );
        printField( "Wince", unit->sounds.wince );
        printField( "Shot", unit->sounds.shot );
        printField( "Takeoff", unit->sounds.takeoff );
        printField( "Landing", unit->sounds.landing );
        printField( "Explosion", unit->sounds.explosion );

        if ( gameDir.empty() ) {
            return;
        }

        const h2::GameData data( gameDir );
        std::cout << "\nAnimations (" << data.unitSprites( *unit, variant ).size() << " frames in " << unit->spriteFile << ")\n";
        for ( const h2::Animation & animation : data.unitAnimations( *unit, variant ).animations ) {
            std::cout << "  " << std::left << std::setw( 18 ) << animation.name;
            for ( const int frame : animation.frames ) {
                std::cout << ' ' << frame;
            }
            std::cout << '\n';
        }
    }

    h2::GameData openGameData( const std::string & gameDir )
    {
        if ( gameDir.empty() ) {
            throw UsageError( "The game folder is needed: use --data DIR or set HOMM2_DIR" );
        }
        return h2::GameData( gameDir );
    }

    std::vector<h2::MapGroup> openMapCatalog( const h2::GameData & data, const std::string & fheroes2Dir )
    {
        if ( !fheroes2Dir.empty() && !h2::isFheroes2Dir( fheroes2Dir ) ) {
            throw std::runtime_error( fheroes2Dir + " has no files of fheroes2" );
        }
        return h2::mapCatalog( data, h2::fheroes2Dirs( fheroes2Dir ) );
    }

    void exportItem( const std::string & name, const std::string & gameDir, const std::string & fheroes2Dir, const std::string & outDir, const h2::Variant variant )
    {
        const h2::GameData data = openGameData( gameDir );
        if ( const h2::Unit * unit = h2::findUnit( name ) ) {
            std::cout << "Saved " << unit->name << " to " << h2::exportUnit( data, data.palette(), *unit, variant, outDir ).string() << '\n';
            return;
        }
        if ( variant != h2::Variant::Original ) {
            throw UsageError( "--fheroes2 only works with units" );
        }

        const std::filesystem::path path = std::filesystem::u8path( name );
        if ( h2::isMapFile( path ) ) {
            const std::vector<h2::MapGroup> catalog = openMapCatalog( data, fheroes2Dir );
            const h2::MapFile * file = h2::findMap( catalog, name );
            const h2::Map map = h2::loadMap( file == nullptr ? path : file->path );
            h2::SpriteCache sprites( data );
            std::cout << "Saved " << map.name << " to " << h2::exportMap( sprites, data.palette(), map, outDir ).string() << '\n';
            return;
        }

        using MakeCatalog = std::function<std::vector<h2::MediaGroup>( const h2::GameData & )>;
        const MakeCatalog musicCatalog = [variant]( const h2::GameData & source ) { return h2::musicCatalog( source, variant ); };
        for ( const MakeCatalog & makeCatalog : { MakeCatalog( h2::soundCatalog ), musicCatalog, MakeCatalog( h2::videoCatalog ) } ) {
            const std::vector<h2::MediaGroup> catalog = makeCatalog( data );
            // Titles are left out, because a spell and its sound have the same.
            if ( const h2::MediaFile * file = h2::findMedia( catalog, name ); file != nullptr && ( name.find( '.' ) != std::string::npos || file->id == name ) ) {
                std::cout << "Saved " << file->title << " to " << h2::exportMedia( *file, outDir ).string() << '\n';
                return;
            }
        }

        // Unlike all other names, file names have an extension.
        if ( name.find( '.' ) == std::string::npos ) {
            for ( const auto & makeCatalog : { h2::spellCatalog, h2::artifactCatalog, h2::mapObjectCatalog } ) {
                const std::vector<h2::AssetGroup> catalog = makeCatalog( data );
                if ( const h2::Asset * asset = h2::findAsset( catalog, name ) ) {
                    h2::SpriteCache sprites( data );
                    std::cout << "Saved " << asset->name << " to " << h2::exportAsset( sprites, data.palette(), *asset, outDir ).string() << '\n';
                    return;
                }
            }
            throw std::runtime_error( "Nothing named '" + name + "', see 'h2x units', 'spells', 'artifacts', 'objects', 'maps', 'sounds', 'music' and 'videos'" );
        }

        const size_t count = h2::exportImages( data, data.palette(), name, outDir );
        std::cout << "Saved " << count << " images to " << ( std::filesystem::path( outDir ) / std::filesystem::path( name ).stem() ).string() << '\n';
    }

    void listAssets( const std::vector<h2::AssetGroup> & catalog )
    {
        for ( const h2::AssetGroup & group : catalog ) {
            std::cout << group.title << ": " << group.assets.size() << '\n';
            for ( const h2::Asset & asset : group.assets ) {
                std::cout << "  " << std::left << std::setw( 28 ) << asset.id << asset.name << '\n';
            }
        }
    }

    void listMaps( const std::vector<h2::MapGroup> & catalog )
    {
        for ( const h2::MapGroup & group : catalog ) {
            std::cout << group.title << ": " << group.maps.size() << '\n';
            for ( const h2::MapFile & map : group.maps ) {
                std::cout << "  " << std::left << std::setw( 28 ) << map.path.filename().u8string() << std::right << std::setw( 3 ) << map.size << "  " << map.name
                          << '\n';
            }
        }
    }

    void listMedia( const std::vector<h2::MediaGroup> & catalog )
    {
        for ( const h2::MediaGroup & group : catalog ) {
            std::cout << group.title << ": " << group.files.size() << '\n';
            for ( const h2::MediaFile & file : group.files ) {
                std::cout << "  " << std::left << std::setw( 24 ) << file.id << std::setw( 16 ) << file.file << file.title << '\n';
            }
        }
    }

    void listFiles( const std::string & gameDir )
    {
        const h2::GameData data = openGameData( gameDir );
        for ( const h2::AggArchive & archive : data.archives() ) {
            std::cout << archive.path().filename().string() << ": " << archive.entries().size() << " files\n";
            for ( const h2::ArchiveEntry & entry : archive.entries() ) {
                std::cout << "  " << std::left << std::setw( 14 ) << entry.name << std::right << std::setw( 9 ) << entry.size << '\n';
            }
        }
    }

    void run( const std::vector<std::string> & args )
    {
        std::string gameDir = gameDirFromEnvironment();
        std::string fheroes2Dir;
        std::string outDir = ".";
        h2::Variant variant = h2::Variant::Original;
        std::vector<std::string> positional;

        for ( size_t i = 0; i < args.size(); ++i ) {
            if ( args[i] == "--data" || args[i] == "--fheroes2-dir" || args[i] == "--out" ) {
                if ( i + 1 == args.size() ) {
                    throw UsageError( args[i] + " needs a folder" );
                }
                ( args[i] == "--data" ? gameDir : args[i] == "--out" ? outDir : fheroes2Dir ) = args[i + 1];
                ++i;
            }
            else if ( args[i] == "--fheroes2" ) {
                variant = h2::Variant::Fheroes2;
            }
            else if ( args[i].size() > 1 && args[i].front() == '-' && args[i] != "--help" ) {
                throw UsageError( "Unknown option " + args[i] );
            }
            else {
                positional.push_back( args[i] );
            }
        }

        const std::string command = positional.empty() ? std::string{} : positional[0];

        if ( command == "--help" || command == "help" ) {
            std::cout << usage;
        }
        else if ( command == "units" && positional.size() <= 2 ) {
            listUnits( positional.size() == 2 ? positional[1] : std::string{} );
        }
        else if ( command == "unit" && positional.size() == 2 ) {
            showUnit( positional[1], gameDir, variant );
        }
        else if ( command == "spells" && positional.size() == 1 ) {
            listAssets( h2::spellCatalog( openGameData( gameDir ) ) );
        }
        else if ( command == "artifacts" && positional.size() == 1 ) {
            listAssets( h2::artifactCatalog( openGameData( gameDir ) ) );
        }
        else if ( command == "objects" && positional.size() == 1 ) {
            listAssets( h2::mapObjectCatalog( openGameData( gameDir ) ) );
        }
        else if ( command == "maps" && positional.size() == 1 ) {
            listMaps( openMapCatalog( openGameData( gameDir ), fheroes2Dir ) );
        }
        else if ( command == "sounds" && positional.size() == 1 ) {
            listMedia( h2::soundCatalog( openGameData( gameDir ) ) );
        }
        else if ( command == "music" && positional.size() == 1 ) {
            listMedia( h2::musicCatalog( openGameData( gameDir ), variant ) );
        }
        else if ( command == "videos" && positional.size() == 1 ) {
            listMedia( h2::videoCatalog( openGameData( gameDir ) ) );
        }
        else if ( command == "files" && positional.size() == 1 ) {
            listFiles( gameDir );
        }
        else if ( command == "export" && positional.size() == 2 ) {
            exportItem( positional[1], gameDir, fheroes2Dir, outDir, variant );
        }
        else {
            throw UsageError( command.empty() ? "No command given" : "Wrong command or arguments" );
        }
    }
}

int main( int argc, char ** argv )
{
    try {
        run( { argv + 1, argv + argc } );
        return 0;
    }
    catch ( const UsageError & error ) {
        std::cerr << error.what() << "\n\n" << usage;
        return 2;
    }
    catch ( const std::exception & error ) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
