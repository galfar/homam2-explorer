#include "h2core/game_data.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <system_error>

#include "agg.h"
#include "bin_info.h"
#include "image_decoder.h"
#include "text.h"

namespace
{
    namespace fs = std::filesystem;

    // In the order of Bin_Info::MonsterAnimInfo::ANIM_TYPE.
    constexpr std::array<const char *, 34> animationNames
        = { "move-start",     "move-tile-start", "move",           "move-tile-end",      "move-stop",         "move-one",           "temporary",
            "static",         "idle-1",          "idle-2",         "idle-3",             "idle-4",            "idle-5",             "death",
            "wince",          "wince-end",       "attack-top",     "attack-top-end",     "breath-top",        "breath-top-end",     "attack-front",
            "attack-front-end", "breath-front",  "breath-front-end", "attack-bottom",    "attack-bottom-end", "breath-bottom",      "breath-bottom-end",
            "shoot-top",      "shoot-top-end",   "shoot-front",    "shoot-front-end",    "shoot-bottom",      "shoot-bottom-end" };
    static_assert( Bin_Info::MonsterAnimInfo::SHOOT3_END + 1 == animationNames.size() );

    // Reads the parts of a *FRM.BIN file that do not depend on the unit.
    h2::UnitAnimations parseAnimations( const std::vector<uint8_t> & bytes )
    {
        constexpr size_t fileSize = 821;
        constexpr size_t speedsOffset = 162;
        constexpr size_t frameCountsOffset = 243;
        constexpr size_t framesOffset = 277;
        constexpr size_t maxFrames = 16;
        static_assert( framesOffset + animationNames.size() * maxFrames == fileSize );

        if ( bytes.size() != fileSize ) {
            throw std::runtime_error( "unexpected size" );
        }

        const auto readLE32 = [&bytes]( const size_t offset ) {
            return static_cast<uint32_t>( bytes[offset] ) | static_cast<uint32_t>( bytes[offset + 1] ) << 8 | static_cast<uint32_t>( bytes[offset + 2] ) << 16
                   | static_cast<uint32_t>( bytes[offset + 3] ) << 24;
        };

        h2::UnitAnimations result;
        result.moveSpeed = readLE32( speedsOffset );
        result.shootSpeed = readLE32( speedsOffset + 4 );
        result.flightSpeed = readLE32( speedsOffset + 8 );

        for ( size_t i = 0; i < animationNames.size(); ++i ) {
            const size_t count = bytes[frameCountsOffset + i];
            if ( count > maxFrames ) {
                throw std::runtime_error( "too many frames in an animation" );
            }
            if ( count > 0 ) {
                const auto begin = bytes.begin() + static_cast<std::ptrdiff_t>( framesOffset + i * maxFrames );
                result.animations.push_back( { animationNames[i], { begin, begin + static_cast<std::ptrdiff_t>( count ) } } );
            }
        }
        return result;
    }

    // The original files use upper case names, which matters on case-sensitive file systems.
    fs::path findChild( const fs::path & dir, const std::string_view name )
    {
        std::error_code ec;
        for ( fs::directory_iterator it( dir, ec ), end; !ec && it != end; it.increment( ec ) ) {
            if ( h2::detail::equalsIgnoreCase( it->path().filename().string(), name ) ) {
                return it->path();
            }
        }
        return {};
    }

    void initEngine( const fs::path & gameDir )
    {
        // fheroes2 caches its search folders and never resets its archives.
        static fs::path openedDir;
        static std::unique_ptr<AGG::AGGInitializer> initializer;

        if ( initializer ) {
            if ( openedDir != gameDir ) {
                throw std::runtime_error( "Only one game folder can be used per process, already using " + openedDir.string() );
            }
            return;
        }

        const std::string dir = gameDir.string();
#if defined( _WIN32 )
        _putenv_s( "FHEROES2_DATA", dir.c_str() );
#else
        setenv( "FHEROES2_DATA", dir.c_str(), 1 );
#endif

        auto created = std::make_unique<AGG::AGGInitializer>();

        // fheroes2 also searches its own install locations, so make sure it picked our folder.
        std::error_code ec;
        if ( !fs::equivalent( fs::path( created->getOriginalAGGFilePath() ).parent_path().parent_path(), gameDir, ec ) ) {
            throw std::runtime_error( "fheroes2 opened " + created->getOriginalAGGFilePath() + " instead of the data in " + dir );
        }

        initializer = std::move( created );
        openedDir = gameDir;
    }
}

namespace h2
{
    GameData::GameData( const fs::path & gameDir )
    {
        std::error_code ec;
        _gameDir = fs::canonical( gameDir, ec );
        if ( ec ) {
            throw std::runtime_error( gameDir.string() + ": no such folder" );
        }

        const fs::path dataDir = findChild( _gameDir, "data" );
        const fs::path mainArchive = dataDir.empty() ? fs::path{} : findChild( dataDir, "heroes2.agg" );
        if ( mainArchive.empty() ) {
            throw std::runtime_error( _gameDir.string() + ": DATA/HEROES2.AGG not found, this is not a Heroes II folder" );
        }

        if ( const fs::path expansion = findChild( dataDir, "heroes2x.agg" ); !expansion.empty() ) {
            _archives.emplace_back( expansion );
        }
        _archives.emplace_back( mainArchive );
    }

    std::vector<uint8_t> GameData::readFile( const std::string_view name ) const
    {
        for ( const AggArchive & archive : _archives ) {
            if ( const ArchiveEntry * entry = archive.find( name ) ) {
                return archive.read( *entry );
            }
        }
        throw std::runtime_error( std::string( name ) + ": not in the game archives" );
    }

    UnitAnimations GameData::unitAnimations( const Unit & unit, const Variant variant ) const
    {
        if ( variant == Variant::Original ) {
            const std::vector<uint8_t> bytes = readFile( unit.animationFile );
            try {
                return parseAnimations( bytes );
            }
            catch ( const std::runtime_error & error ) {
                throw std::runtime_error( unit.animationFile + ": " + error.what() );
            }
        }

        initEngine( _gameDir );

        const Bin_Info::MonsterAnimInfo info = Bin_Info::GetMonsterInfo( static_cast<uint32_t>( unit.engineId ) );
        if ( !info.isValid() ) {
            throw std::runtime_error( unit.animationFile + ": missing or damaged" );
        }

        UnitAnimations result;
        result.moveSpeed = info.moveSpeed;
        result.shootSpeed = info.shootSpeed;
        result.flightSpeed = info.flightSpeed;

        for ( size_t i = 0; i < info.animationFrames.size() && i < animationNames.size(); ++i ) {
            if ( !info.animationFrames[i].empty() ) {
                result.animations.push_back( { animationNames[i], info.animationFrames[i] } );
            }
        }
        return result;
    }

    std::vector<Image> GameData::loadImages( const std::string_view name ) const
    {
        const std::string extension = detail::toLower( name.substr( std::min( name.rfind( '.' ), name.size() ) ) );
        const std::vector<uint8_t> bytes = readFile( name );

        try {
            if ( extension == ".icn" ) {
                return detail::decodeIcn( bytes );
            }
            if ( extension == ".til" ) {
                return detail::decodeTil( bytes );
            }
            if ( extension == ".bmp" ) {
                return detail::decodeBmp( bytes );
            }
        }
        catch ( const std::runtime_error & error ) {
            throw std::runtime_error( std::string( name ) + ": " + error.what() );
        }
        throw std::runtime_error( std::string( name ) + ": not an image file" );
    }

    Palette GameData::palette() const
    {
        try {
            return detail::decodePalette( readFile( "KB.PAL" ) );
        }
        catch ( const std::runtime_error & error ) {
            throw std::runtime_error( std::string( "Cannot load the palette KB.PAL: " ) + error.what() );
        }
    }

    uint32_t GameData::spriteFrameCount( const std::string_view icnName ) const
    {
        const std::vector<uint8_t> bytes = readFile( icnName );
        if ( bytes.size() < 6 ) {
            throw std::runtime_error( std::string( icnName ) + ": damaged" );
        }
        return bytes[0] | static_cast<uint32_t>( bytes[1] ) << 8;
    }
}
