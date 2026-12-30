// Checks the maps that come with fheroes2 and, with an installed copy of the game, all of its maps and how they are drawn.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "check.h"
#include "game_folder.h"
#include "h2core/fheroes2_folder.h"
#include "h2core/game_data.h"
#include "h2core/map.h"
#include "h2core/map_painter.h"
#include "h2core/sprite_cache.h"
#include "h2export/map_export.h"

namespace fs = std::filesystem;

namespace
{
    std::vector<char> readFile( const fs::path & path )
    {
        std::ifstream file( path, std::ios::binary );
        return { std::istreambuf_iterator<char>( file ), {} };
    }

    void checkMap( const h2::Map & map )
    {
        const auto complain = [&map]( const std::string & text ) {
            std::cerr << map.id << ": " << text << '\n';
            ++failures;
        };
        if ( map.id.empty() || map.name.empty() || map.properties.empty() ) {
            complain( "incomplete" );
        }
        if ( map.size != 36 && map.size != 72 && map.size != 108 && map.size != 144 ) {
            complain( "strange size " + std::to_string( map.size ) );
        }
        bool hasTownOrHero = false;
        for ( const h2::MapObject & object : map.objects ) {
            if ( object.group.empty() || object.name.empty() ) {
                complain( "nameless object at " + std::to_string( object.x ) + ", " + std::to_string( object.y ) );
            }
            if ( object.x < 0 || object.x >= map.size || object.y < 0 || object.y >= map.size ) {
                complain( object.name + " is outside of the map" );
            }
            hasTownOrHero = hasTownOrHero || object.group == "Towns" || object.group == "Heroes";
        }
        if ( !hasTownOrHero ) {
            complain( "nobody can play it" );
        }
        const h2::Image overview = h2::drawOverview( map );
        CHECK( overview.width == map.size && overview.height == map.size );
        CHECK( overview.pixels.size() == static_cast<size_t>( map.size ) * static_cast<size_t>( map.size ) );
        CHECK( std::set<uint8_t>( overview.pixels.begin(), overview.pixels.end() ).size() > 3 );
    }

    void checkDamagedFiles( const fs::path & path )
    {
        const fs::path damaged = fs::path( "damaged" ).replace_extension( path.extension() );
        const std::vector<char> original = readFile( path );
        CHECK( !original.empty() );
        for ( const size_t size : { size_t{ 0 }, size_t{ 5 }, size_t{ 300 }, size_t{ 1000 }, original.size() / 2 } ) {
            std::ofstream( damaged, std::ios::binary ).write( original.data(), static_cast<std::streamsize>( size ) );
            bool failed = false;
            try {
                h2::loadMap( damaged );
            }
            catch ( const std::runtime_error & ) {
                failed = true;
            }
            if ( !failed ) {
                std::cerr << path << " loads with only " << size << " bytes\n";
                ++failures;
            }
        }
        // Changed bytes may or may not make the map unreadable, but must not crash.
        for ( size_t seed = 1; seed <= 20; ++seed ) {
            std::vector<char> bytes = original;
            for ( size_t i = 0; i < 30; ++i ) {
                bytes[( seed * 7919 + i * 104729 * seed ) % bytes.size()] = static_cast<char>( seed * 37 + i );
            }
            std::ofstream( damaged, std::ios::binary ).write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
            try {
                h2::drawOverview( h2::loadMap( damaged ) );
            }
            catch ( const std::runtime_error & ) {
            }
        }
        fs::remove( damaged );
    }

    // Maps of a newer format must be told apart from damaged ones, with both versions.
    void checkNewerVersion( const fs::path & path )
    {
        std::vector<char> bytes = readFile( path );
        bytes.at( 6 ) = 3; // the version follows the magic word, this makes it 768 or more
        bytes.at( 7 ) = 9;
        const fs::path newer = "newer.fh2m";
        std::ofstream( newer, std::ios::binary ).write( bytes.data(), static_cast<std::streamsize>( bytes.size() ) );
        std::string message;
        try {
            h2::loadMap( newer );
        }
        catch ( const std::runtime_error & error ) {
            message = error.what();
        }
        std::cout << "  " << message << '\n';
        CHECK( message.find( "newer.fh2m: " ) == 0 && message.find( "format version 777," ) != std::string::npos );
        CHECK( message.find( "up to 14" ) != std::string::npos ); // changes with the version of fheroes2
        fs::remove( newer );
    }

    // What the app draws piece by piece must be the same as the whole.
    void checkPieces( const h2::MapPainter & painter )
    {
        constexpr int step = 3;
        const h2::Image whole = painter.draw( 0, 0, painter.size(), painter.size(), step );
        for ( const int left : { -50, 333, painter.size() - 200 } ) {
            for ( const int top : { -50, 517, painter.size() - 100 } ) {
                const h2::Image piece = painter.draw( left, top, 301, 203, step );
                size_t wrong = 0;
                for ( int y = 0; y < piece.height; ++y ) {
                    for ( int x = 0; x < piece.width; ++x ) {
                        const bool inside = left + x >= 0 && left + x < whole.width && top + y >= 0 && top + y < whole.height;
                        const uint8_t expected
                            = inside ? whole.pixels[static_cast<size_t>( top + y ) * static_cast<size_t>( whole.width ) + static_cast<size_t>( left + x )] : uint8_t{ 0 };
                        wrong += piece.pixels[static_cast<size_t>( y ) * static_cast<size_t>( piece.width ) + static_cast<size_t>( x )] != expected ? 1 : 0;
                    }
                }
                CHECK( wrong == 0 );
            }
        }
    }

    void checkObjects( const h2::Map & map )
    {
        const auto findObject = [&map]( const std::string & name, const int x, const int y ) {
            return std::any_of( map.objects.begin(), map.objects.end(),
                                [&]( const h2::MapObject & object ) { return object.name == name && object.x == x && object.y == y; } );
        };
        CHECK( map.name == "Broken Alliance" && map.size == 72 );
        CHECK( std::get<std::string>( map.properties.at( 0 ).value ) == "The Succession Wars" );
        CHECK( findObject( "Wizard castle", 69, 63 ) );
        CHECK( findObject( "Purple Wizard", 69, 64 ) );
        for ( const h2::MapObject & object : map.objects ) {
            if ( object.x == 27 && object.y == 40 ) {
                CHECK( object.properties.size() == 3 );
                CHECK( std::get<std::string>( object.properties.at( 0 ).value ) == "Peacekeeper" );
                CHECK( std::get<std::vector<std::string>>( object.properties.at( 2 ).value ) == std::vector<std::string>{ "3 Red Dragons" } );
            }
        }
    }

    // Finds fheroes2 in FHEROES2_DATA, which CMake sets, or takes the folder that the user has chosen.
    void checkFheroes2Dirs()
    {
        const auto has = []( const std::vector<fs::path> & dirs, const fs::path & dir ) {
            return std::any_of( dirs.begin(), dirs.end(), [&dir]( const fs::path & other ) { return fs::equivalent( dir, other ); } );
        };
        const fs::path source = fs::path( MAPS_DIR ).parent_path();
        CHECK( h2::isFheroes2Dir( source ) && !h2::isGameDir( source ) );
        CHECK( has( h2::fheroes2Dirs(), source ) );

        const fs::path root = "test_maps_fheroes2";
        fs::remove_all( root );
        const fs::path installed = root / "fheroes2";
        fs::create_directories( installed / "MAPS" );
        CHECK( !h2::isFheroes2Dir( installed ) && !h2::isFheroes2Dir( root / "gone" ) );
        fs::copy_file( fs::path( MAPS_DIR ) / "Lost_Temple.fh2m", installed / "MAPS" / "Lost_Temple.fh2m" );
        CHECK( h2::isFheroes2Dir( installed ) );
        CHECK( h2::fheroes2Dirs( installed ).front() == installed && !has( h2::fheroes2Dirs( installed ), source ) );
        // Its SoundFont, or none if there is only something else.
        const fs::path soundFont = h2::findSoundFont( { root, source } );
        CHECK( soundFont.filename() == "fheroes2.sf3" && h2::isSoundFont( soundFont ) );
        fs::create_directories( installed / "files" / "soundfonts" );
        std::ofstream( installed / "files" / "soundfonts" / "a.sf2" ) << "RIFF";
        CHECK( h2::findSoundFont( { installed } ).empty() && !h2::isSoundFont( installed ) && !h2::isSoundFont( {} ) );
        fs::copy_file( soundFont, installed / "files" / "soundfonts" / "b.sf2" );
        CHECK( h2::findSoundFont( { installed, source } ).filename() == "b.sf2" );
        // A folder that is gone does not count.
        CHECK( has( h2::fheroes2Dirs( root / "gone" ), source ) );

        // The application of macOS.
        const fs::path bundle = root / "fheroes2.app";
        fs::create_directories( bundle / "Contents" / "Resources" / "h2d" );
        std::ofstream( bundle / "Contents" / "Resources" / "h2d" / "resurrection.h2d" ) << 'x';
        CHECK( h2::isFheroes2Dir( bundle ) );
        CHECK( h2::fheroes2Dirs( bundle ).front() == bundle / "Contents" / "Resources" );

        fs::create_directories( installed / "data" );
        std::ofstream( installed / "data" / "heroes2.agg" ) << 'x';
        CHECK( h2::isGameDir( installed ) );
        fs::remove_all( root );
    }
}

int main()
{
    size_t bundled = 0;
    for ( const auto & entry : fs::directory_iterator( MAPS_DIR ) ) {
        if ( h2::isMapFile( entry.path() ) ) {
            checkMap( h2::loadMap( entry.path() ) );
            ++bundled;
        }
    }
    CHECK( bundled >= 13 );
    checkFheroes2Dirs();
    checkDamagedFiles( fs::path( MAPS_DIR ) / "Lost_Temple.fh2m" );
    checkNewerVersion( fs::path( MAPS_DIR ) / "Lost_Temple.fh2m" );
    CHECK( !h2::isMapFile( "GROUND32.TIL" ) );

    const char * dir = std::getenv( "HOMM2_DIR" );
    if ( dir == nullptr ) {
        std::cout << "HOMM2_DIR is not set, only the maps of fheroes2 were loaded\n";
        return failures == 0 ? 77 : 1;
    }

    try {
        const h2::GameData data( dir );
        const std::vector<h2::MapGroup> catalog = h2::mapCatalog( data, h2::fheroes2Dirs() );
        // Opening the game changes the variable for the code of fheroes2, but not what is found.
        CHECK( h2::findMap( catalog, "Lost_Temple.fh2m" ) != nullptr );
        // Only maps in its own format come from there, and none of them twice.
        const std::vector<h2::MapGroup> doubled = h2::mapCatalog( data, { fs::path( MAPS_DIR ).parent_path(), data.gameDir(), fs::path( MAPS_DIR ).parent_path() } );
        CHECK( doubled.size() == catalog.size() && doubled.front().maps.size() == catalog.front().maps.size() );
        h2::SpriteCache sprites( data );
        const bool demo = isDemo( dir );
        std::set<std::string> ids;
        for ( const h2::MapGroup & group : catalog ) {
            std::cout << "  " << group.title << ": " << group.maps.size() << '\n';
            for ( const h2::MapFile & file : group.maps ) {
                try {
                    const h2::Map map = h2::loadMap( file.path );
                    CHECK( map.id == file.id && map.name == file.name && map.size == file.size );
                    CHECK( ids.insert( map.id ).second );
                    checkMap( map );
                    const h2::MapPainter painter( map, sprites );
                    for ( const std::string & missing : painter.missing() ) {
                        if ( isMissingAsExpected( missing, demo, data.hasPriceOfLoyalty() ) ) {
                            continue;
                        }
                        std::cerr << map.id << ": missing " << missing << '\n';
                        ++failures;
                    }
                }
                catch ( const std::exception & error ) {
                    std::cerr << file.id << ": " << error.what() << '\n';
                    ++failures;
                }
            }
        }

        if ( !demo ) {
            // The first and last scenario of each campaign, and those where one changes sides.
            const std::vector<std::pair<const char *, const char *>> scenarios
                = { { "campg01.h2c", "Force of Arms" }, { "campg10.h2c", "Final Justice" },    { "campg05b.h2c", "Betrayal" },
                    { "campe01.h2c", "First Blood" },   { "campe11.h2c", "Apocalypse" },       { "campe05b.h2c", "Betrayal" },
                    { "camp1_01.hxc", "Uprising" },     { "camp1_08.hxc", "Corruption's Heart" } };
            for ( const auto & [file, name] : scenarios ) {
                const h2::MapFile * map = h2::findMap( catalog, file );
                CHECK( map != nullptr && ( !map || map->name == name ) );
            }
            const auto countOf = [&catalog]( const std::string & title ) {
                const auto it = std::find_if( catalog.begin(), catalog.end(), [&title]( const h2::MapGroup & group ) { return group.title == title; } );
                return it == catalog.end() ? 0 : it->maps.size();
            };
            CHECK( countOf( "Campaign: Roland" ) == 11 && countOf( "Campaign: Archibald" ) == 12 );
            CHECK( data.hasPriceOfLoyalty() == ( countOf( "Campaign: Price of Loyalty" ) == 8 && countOf( "Campaign: Descendants" ) == 8
                                                 && countOf( "Campaign: Wizard's Isle" ) == 4 && countOf( "Campaign: Voyage Home" ) == 4 ) );
        }

        const h2::MapFile * broken = h2::findMap( catalog, "brokena.mp2" );
        CHECK( broken != nullptr );
        CHECK( broken == h2::findMap( catalog, "broken alliance" ) && broken == h2::findMap( catalog, "brokena-mp2" ) );
        CHECK( h2::findMap( catalog, "nonsense" ) == nullptr );
        if ( broken != nullptr ) {
            checkObjects( h2::loadMap( broken->path ) );
            checkDamagedFiles( broken->path );
            checkPieces( h2::MapPainter( h2::loadMap( broken->path ), sprites ) );
        }

        // Exporting twice gives the same files, although fheroes2 chooses some roads of this map at random.
        const h2::MapFile * roads = h2::findMap( catalog, "4_dimensions.fh2m" );
        CHECK( roads != nullptr );
        if ( roads != nullptr ) {
            const fs::path first = h2::exportMap( sprites, data.palette(), h2::loadMap( roads->path ), "test_maps_1" );
            const fs::path second = h2::exportMap( sprites, data.palette(), h2::loadMap( roads->path ), "test_maps_2" );
            for ( const char * name : { "4-dimensions-fh2m.png", "4-dimensions-fh2m-overview.png", "4-dimensions-fh2m.json" } ) {
                const std::vector<char> bytes = readFile( first / name );
                CHECK( !bytes.empty() && bytes == readFile( second / name ) );
            }
            fs::remove_all( "test_maps_1" );
            fs::remove_all( "test_maps_2" );
        }
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
