#include "h2core/game_data.h"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <system_error>

#include "agg.h"
#include "bin_info.h"
#include "files.h"
#include "game_assets.h"
#include "h2d.h"
#include "icn.h"
#include "image.h"
#include "image_decoder.h"
#include "settings.h"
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
        constexpr size_t shiftsOffset = 5;
        constexpr size_t shiftedAnimations = 7; // the first ones, which are all about movement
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
                h2::Animation animation{ animationNames[i], { begin, begin + static_cast<std::ptrdiff_t>( count ) }, {} };
                for ( size_t frame = 0; i < shiftedAnimations && frame < count; ++frame ) {
                    animation.shiftX.push_back( static_cast<int8_t>( bytes[shiftsOffset + i * maxFrames + frame] ) );
                }
                result.animations.push_back( std::move( animation ) );
            }
        }
        return result;
    }

    int findIcn( const std::string_view file )
    {
        for ( int id = ICN::UNKNOWN + 1; id < ICN::LAST_VALID_FILE_ICN; ++id ) {
            if ( h2::detail::equalsIgnoreCase( ICN::getIcnFileName( id ), file ) ) {
                return id;
            }
        }
        throw std::runtime_error( std::string( file ) + ": not an ICN file that fheroes2 knows" );
    }

    const std::string noArtwork = "fheroes2's own images are not available: ";

    void initEngine( const fs::path & gameDir )
    {
        // fheroes2 caches its search folders and never resets its archives.
        static fs::path openedDir;
        static std::unique_ptr<AGG::AGGInitializer> initializer;
        static std::string artworkProblem;

        if ( initializer ) {
            if ( openedDir != gameDir ) {
                throw std::runtime_error( "Only one game folder can be used per process, already using " + openedDir.string() );
            }
            return;
        }

        if ( !artworkProblem.empty() ) {
            throw h2::ArtworkError( artworkProblem );
        }
        // fheroes2 would take the file of another installation, which can have the wrong version.
        h2::checkArtwork();

        // fheroes2 looks for all files in this folder first, then next to its own program. Making the first one ours
        // ensures that it finds our resurrection.h2d, even if another version of fheroes2 is installed in the game folder.
        const std::string dir = h2::detail::programDir().string();
#if defined( _WIN32 )
        _putenv_s( "FHEROES2_DATA", dir.c_str() );
#else
        setenv( "FHEROES2_DATA", dir.c_str(), 1 );
#endif

        Settings::Get().SetProgramPath( ( gameDir / "h2explorer" ).string().c_str() );

        std::unique_ptr<AGG::AGGInitializer> created;
        try {
            created = std::make_unique<AGG::AGGInitializer>();
        }
        catch ( const std::logic_error & error ) {
            throw std::runtime_error( std::string( "Cannot start fheroes2: " ) + error.what() );
        }
        try {
            const fheroes2::h2d::H2DInitializer ownAssets;
        }
        catch ( const std::logic_error & ) {
            artworkProblem = noArtwork + "files/data/resurrection.h2d is damaged or belongs to another version of the program";
            throw h2::ArtworkError( artworkProblem );
        }

        // fheroes2 also searches its own install locations, so make sure it picked our folder.
        std::error_code ec;
        if ( !fs::equivalent( fs::path( created->getOriginalAGGFilePath() ).parent_path().parent_path(), gameDir, ec ) ) {
            throw std::runtime_error( "fheroes2 opened " + created->getOriginalAGGFilePath() + " instead of the data in " + gameDir.string() );
        }

        initializer = std::move( created );
        openedDir = gameDir;
    }
}

namespace h2
{
    void checkArtwork()
    {
        std::error_code ec;
        if ( !fs::exists( detail::programDir() / "files" / "data" / "resurrection.h2d", ec ) ) {
            throw ArtworkError( noArtwork + "files/data/resurrection.h2d is missing next to the program" );
        }
    }

    GameData::GameData( const fs::path & gameDir )
    {
        std::error_code ec;
        _gameDir = fs::canonical( gameDir, ec );
        if ( ec ) {
            throw std::runtime_error( gameDir.string() + ": no such folder" );
        }

        const fs::path dataDir = detail::findChild( _gameDir, "data" );
        const fs::path mainArchive = dataDir.empty() ? fs::path{} : detail::findChild( dataDir, "heroes2.agg" );
        if ( mainArchive.empty() ) {
            throw std::runtime_error( _gameDir.string() + ": DATA/HEROES2.AGG not found, this is not a Heroes II folder" );
        }

        if ( const fs::path expansion = detail::findChild( dataDir, "heroes2x.agg" ); !expansion.empty() ) {
            _archives.emplace_back( expansion );
        }
        _archives.emplace_back( mainArchive );
    }

    bool GameData::hasFile( const std::string_view name ) const
    {
        return std::any_of( _archives.begin(), _archives.end(), [name]( const AggArchive & archive ) { return archive.find( name ) != nullptr; } );
    }

    std::vector<uint8_t> GameData::readFile( const std::string_view name, const uint32_t maxSize ) const
    {
        for ( const AggArchive & archive : _archives ) {
            if ( const ArchiveEntry * entry = archive.find( name ) ) {
                return archive.read( *entry, maxSize );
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
                result.animations.push_back( { animationNames[i], info.animationFrames[i], i < info.frameXOffset.size() ? info.frameXOffset[i] : std::vector<int>{} } );
            }
        }
        return result;
    }

    std::vector<Image> GameData::unitSprites( const Unit & unit, const Variant variant ) const
    {
        return loadImages( unit.spriteFile, variant );
    }

    Sound GameData::loadSound( const std::string_view name ) const
    {
        if ( name.size() < 4 || !detail::equalsIgnoreCase( name.substr( name.size() - 4 ), ".82m" ) ) {
            throw std::runtime_error( std::string( name ) + ": not a sound file" );
        }
        // The files have no header, all use the same format.
        return { 22050, readFile( name ) };
    }

    std::vector<Image> GameData::loadImages( const std::string_view name, const Variant variant ) const
    {
        if ( variant == Variant::Fheroes2 ) {
            const int icnId = findIcn( name );
            // This finds damaged files, which fheroes2 does not check for.
            loadImages( name );
            initEngine( _gameDir );
            if ( icnId == ICN::MINIMON ) {
                // fheroes2 corrects the colors of the Minotaur King only when it loads these.
                Assets::getImageCount( ICN::MINI_MONSTER_IMAGE );
            }

            std::vector<Image> result;
            const uint32_t count = Assets::getImageCount( icnId );
            result.reserve( count );
            for ( uint32_t i = 0; i < count; ++i ) {
                const fheroes2::Sprite & sprite = Assets::getImage( icnId, i );
                result.push_back( detail::convertImage( sprite, sprite.x(), sprite.y() ) );
            }
            return result;
        }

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
        const std::vector<uint8_t> bytes = readFile( icnName, 6 );
        if ( bytes.size() < 6 ) {
            throw std::runtime_error( std::string( icnName ) + ": damaged" );
        }
        return bytes[0] | static_cast<uint32_t>( bytes[1] ) << 8;
    }
}
