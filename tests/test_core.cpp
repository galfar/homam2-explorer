// Tests that need no game data.

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "check.h"
#include "h2core/agg_archive.h"
#include "h2core/game_data.h"
#include "h2core/image.h"
#include "h2core/media.h"
#include "h2core/unit.h"
#include "h2core/sequence.h"
#include "h2export/image_export.h"
#include "h2export/media_export.h"

namespace
{
    namespace fs = std::filesystem;

    void append( std::vector<uint8_t> & out, const uint32_t value, const int bytes )
    {
        for ( int i = 0; i < bytes; ++i ) {
            out.push_back( static_cast<uint8_t>( value >> ( 8 * i ) ) );
        }
    }

    // One file "A" holding { 1, 2, 3 }. The hash of a single character c is 2 * c.
    std::vector<uint8_t> tinyArchive( const uint32_t hash, const uint32_t size )
    {
        std::vector<uint8_t> bytes;
        append( bytes, 1, 2 );
        append( bytes, hash, 4 );
        append( bytes, 14, 4 );
        append( bytes, size, 4 );
        bytes.insert( bytes.end(), { 1, 2, 3 } );
        bytes.push_back( 'A' );
        bytes.resize( bytes.size() + 14 );
        return bytes;
    }

    fs::path writeFile( const fs::path & path, const std::vector<uint8_t> & bytes )
    {
        std::ofstream( path, std::ios::binary ).write( reinterpret_cast<const char *>( bytes.data() ), static_cast<std::streamsize>( bytes.size() ) );
        return path;
    }

    void testUnits()
    {
        CHECK( h2::units().size() == 66 );

        std::set<std::string> ids;
        for ( const h2::Unit & unit : h2::units() ) {
            ids.insert( unit.id );
            CHECK( unit.hp > 0 );
            CHECK( unit.damageMin <= unit.damageMax );
            CHECK( !unit.spriteFile.empty() );
            CHECK( !unit.animationFile.empty() );
        }
        CHECK( ids.size() == h2::units().size() );

        const h2::Unit * phoenix = h2::findUnit( "PHOENIX" );
        CHECK( phoenix != nullptr );
        if ( phoenix != nullptr ) {
            CHECK( phoenix->race == h2::Race::Sorceress );
            CHECK( phoenix->attack == 12 && phoenix->defense == 10 );
            CHECK( phoenix->damageMin == 20 && phoenix->damageMax == 40 );
            CHECK( phoenix->hp == 100 );
            CHECK( phoenix->cost.gold == 1500 && phoenix->cost.mercury == 1 );
            CHECK( phoenix->spriteFile == "PHOENIX.ICN" );
        }

        CHECK( h2::findUnit( "Grand Elf" ) != nullptr );
        CHECK( h2::findUnit( "Grand Elf" ) == h2::findUnit( "grand-elf" ) );
        CHECK( h2::findUnit( "nonsense" ) == nullptr );
    }

    void testArchive( const fs::path & dir )
    {
        const h2::AggArchive archive( writeFile( dir / "good.agg", tinyArchive( 2 * 'A', 3 ) ) );
        CHECK( archive.entries().size() == 1 );
        CHECK( archive.find( "b" ) == nullptr );

        const h2::ArchiveEntry * entry = archive.find( "a" );
        CHECK( entry != nullptr );
        if ( entry != nullptr ) {
            CHECK( ( archive.read( *entry ) == std::vector<uint8_t>{ 1, 2, 3 } ) );
        }

        CHECK_THROWS( h2::AggArchive( dir / "missing.agg" ) );
        CHECK_THROWS( h2::AggArchive( writeFile( dir / "empty.agg", {} ) ) );
        CHECK_THROWS( h2::AggArchive( writeFile( dir / "hash.agg", tinyArchive( 1, 3 ) ) ) );
        CHECK_THROWS( h2::AggArchive( writeFile( dir / "size.agg", tinyArchive( 2 * 'A', 1000 ) ) ) );
        CHECK_THROWS( h2::AggArchive( writeFile( dir / "count.agg", { 0xFF, 0xFF, 0, 0 } ) ) );
    }

    void testImages( const fs::path & dir )
    {
        h2::Palette palette;
        palette.colors[7] = { 10, 20, 30, 255 };
        palette.shades[1] = { 0, 0, 0, 0 };
        palette.shades[3] = { 0, 0, 0, 99 };

        h2::Image image;
        image.width = 3;
        image.height = 1;
        image.pixels = { 7, 7, 7 };
        image.transform = { 0, 1, 3 };

        const h2::RgbaImage rgba = h2::toRgba( image, palette );
        CHECK( ( rgba.pixels == std::vector<uint8_t>{ 10, 20, 30, 255, 0, 0, 0, 0, 0, 0, 0, 99 } ) );

        h2::writePng( dir / "image.png", rgba );
        std::ifstream file( dir / "image.png", std::ios::binary );
        std::vector<char> start( 24 );
        file.read( start.data(), 24 );
        CHECK( std::string( start.data() + 1, 3 ) == "PNG" );
        CHECK( start[19] == 3 && start[23] == 1 );

        CHECK_THROWS( h2::writePng( dir / "empty.png", h2::RgbaImage{} ) );
        CHECK_THROWS( h2::writePng( dir / "missing" / "image.png", rgba ) );
    }

    void testSequences()
    {
        h2::UnitAnimations animations;
        animations.moveSpeed = 400;
        animations.animations = { { "move-start", { 2 }, { 1 } }, { "move", { 3, 4 }, { 5, 9 } }, { "static", { 1 }, {} }, { "attack-front", { 5, 6 }, {} },
                                  { "attack-front-end", { 7 }, {} }, { "idle-1", { 8 }, {} } };
        const h2::UnitSequences sequences = h2::unitSequences( animations );
        CHECK( sequences.parts.size() == animations.animations.size() );
        for ( const h2::Sequence & action : sequences.actions ) {
            CHECK( action.frameMs > 0 && !action.frames.empty() && action.shiftX.size() == action.frames.size() );
        }

        const auto find = [&sequences]( const std::string & title ) {
            for ( const h2::Sequence & action : sequences.actions ) {
                if ( action.title == title ) {
                    return action;
                }
            }
            return h2::Sequence{};
        };
        CHECK( ( find( "Attack" ).frames == std::vector<int>{ 5, 6, 7 } ) );
        CHECK( ( find( "Move" ).frames == std::vector<int>{ 3, 4 } ) );
        CHECK( find( "Move" ).frameMs >= 200 && find( "Move" ).loops );
        // Joined from its parts because there is no "move-one".
        CHECK( ( find( "Move one tile" ).frames == std::vector<int>{ 2, 3, 4 } ) );
        CHECK( ( find( "Move one tile" ).shiftX == std::vector<int>{ 1, 5, 9 } ) );
        CHECK( find( "Move one tile" ).frameMs == find( "Move" ).frameMs );
        CHECK( find( "Idle 1" ).frames.size() == 1 );
        CHECK( find( "Shoot" ).frames.empty() );
    }

    void testWav( const fs::path & dir )
    {
        h2::writeWav( dir / "sound.wav", { 22050, { 0x80, 0xFF, 0x00 } } );
        std::ifstream file( dir / "sound.wav", std::ios::binary );
        const std::vector<char> bytes( ( std::istreambuf_iterator<char>( file ) ), std::istreambuf_iterator<char>() );
        CHECK( bytes.size() == 44 + 4 ); // padded to an even size
        CHECK( std::string( bytes.data(), 4 ) == "RIFF" && bytes[4] == 40 && std::string( bytes.data() + 36, 4 ) == "data" && bytes[40] == 3 );

        const h2::Sound stereo{ 44100, std::vector<uint8_t>( 44100 * 2 ), 2, 16 };
        CHECK( stereo.blockSize() == 4 && stereo.seconds() == 0.5 );
        CHECK( h2::toWav( stereo )[22] == 2 && h2::toWav( stereo )[34] == 16 );
    }

    // One second has 192 ticks at first, and 96 after the first 96 of them.
    void testMidiTicks()
    {
        std::vector<uint8_t> midi{ 'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0, 96, 'M', 'T', 'r', 'k', 0, 0, 0, 18, 0, 0xFF, 0x51, 3, 0x07, 0xA1, 0x20, 96, 0xFF, 0x51, 3,
                                   0x0F, 0x42, 0x40, 96, 0xFF, 0x2F, 0 };
        CHECK( h2::midiTicks( midi, -1 ) == 0 && h2::midiTicks( midi, 0 ) == 0 );
        CHECK( h2::midiTicks( midi, 0.25 ) == 48 && h2::midiTicks( midi, 0.5 ) == 96 );
        CHECK( h2::midiTicks( midi, 1 ) == 144 && h2::midiTicks( midi, 1.5 ) == 192 && h2::midiTicks( midi, 9 ) == 192 );
        midi.resize( 32 );
        CHECK( h2::midiTicks( midi, 1 ) == 96 );
        CHECK( h2::midiTicks( {}, 1 ) == 0 );
    }

    // What is not a video must give an error, not a crash.
    void testBadVideos()
    {
        CHECK_THROWS( h2::Video{ std::vector<uint8_t>{} } );
        CHECK_THROWS( h2::Video{ std::vector<uint8_t>( 1000, 0x55 ) } );
        std::vector<uint8_t> bytes( 1000, 0xFF );
        std::copy_n( "SMK2", 4, bytes.begin() );
        CHECK_THROWS( h2::Video{ bytes } );
    }
}

int main()
{
    const fs::path dir = fs::current_path() / "test_core_files";
    fs::create_directories( dir );

    testUnits();
    testArchive( dir );
    testImages( dir );
    testSequences();
    testWav( dir );
    testMidiTicks();
    testBadVideos();

    // A folder without game data, and one that does not exist.
    CHECK_THROWS( h2::GameData{ dir } );
    CHECK_THROWS( h2::GameData{ dir / "missing" } );

    return failures == 0 ? 0 : 1;
}
