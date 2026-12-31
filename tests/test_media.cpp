#include <cstdint>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

#include "check.h"
#include "h2core/media.h"
#include "h2export/media_export.h"

namespace
{
    std::vector<const h2::MediaFile *> allFiles( const std::vector<h2::MediaGroup> & catalog, std::set<std::string> & ids )
    {
        std::vector<const h2::MediaFile *> files;
        for ( const h2::MediaGroup & group : catalog ) {
            CHECK( !group.files.empty() );
            for ( const h2::MediaFile & file : group.files ) {
                CHECK( ids.insert( file.id ).second );
                CHECK( !file.title.empty() && h2::findMedia( catalog, file.id ) == &file );
                files.push_back( &file );
            }
        }
        return files;
    }

    void testVideo( const h2::MediaFile & file )
    {
        const std::vector<uint8_t> bytes = h2::readMedia( file );
        h2::Video video( bytes );
        CHECK( video.width() > 0 && video.height() > 0 && video.framesPerSecond() > 0.9 && video.framesPerSecond() < 60 );
        const h2::Image first = video.image();
        CHECK( first.pixels.size() == static_cast<size_t>( video.width() * video.height() ) );

        // The sound is as long as the pictures. A few videos have a longer one.
        const double seconds = video.frameCount() / video.framesPerSecond();
        if ( !video.sound().samples.empty() && video.sound().seconds() < seconds - 1.5 ) {
            std::cout << file.file << ": " << seconds << " s of pictures, " << video.sound().seconds() << " s of sound\n";
        }

        // Going back gives the same picture as going forward.
        const int middle = video.frameCount() / 2;
        video.seek( middle );
        const h2::Image forward = video.image();
        video.seek( video.frameCount() - 1 );
        CHECK( video.position() == video.frameCount() - 1 );
        video.seek( middle );
        CHECK( video.position() == middle && video.image() == forward );
        video.seek( 0 );
        CHECK( video.image() == first );
    }

    // None of these may crash, and most must be recognized.
    void testDamagedVideo( const std::vector<uint8_t> & bytes )
    {
        int errorCount = 0;
        for ( size_t i = 1; i <= 40; ++i ) {
            for ( const bool isShortened : { true, false } ) {
                std::vector<uint8_t> damaged = bytes;
                if ( isShortened ) {
                    damaged.resize( bytes.size() * i / 41 );
                }
                else {
                    // The header, or everything. Damage in the pictures is not always recognized.
                    const size_t limit = i % 2 == 0 ? 104 : damaged.size();
                    for ( size_t k = 0; k < 20; ++k ) {
                        damaged[( i * 7919 + k * 104729 ) % limit] ^= static_cast<uint8_t>( i * 37 + k + 1 );
                    }
                }
                try {
                    h2::Video video( damaged );
                    video.seek( video.frameCount() - 1 );
                }
                catch ( const std::runtime_error & ) {
                    ++errorCount;
                }
            }
        }
        std::cout << "Damaged videos rejected: " << errorCount << " of 80\n";
        CHECK( errorCount >= 40 );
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
        std::set<std::string> ids;

        const std::vector<h2::MediaGroup> sounds = h2::soundCatalog( data );
        for ( const h2::MediaFile * file : allFiles( sounds, ids ) ) {
            CHECK( h2::loadSound( *file ).seconds() > 0.01 );
        }
        CHECK( h2::findMedia( sounds, "phoeattk.82m" )->title == "Phoenix: attack" );
        CHECK( h2::findMedia( sounds, "nonsense" ) == nullptr );

        const std::vector<h2::MediaGroup> music = h2::musicCatalog( data );
        const std::vector<const h2::MediaFile *> tracks = allFiles( music, ids );
        CHECK( !tracks.empty() );
        // The castles of The Succession Wars. fheroes2 has other titles, but only for these.
        const std::vector<h2::MediaGroup> fheroes2Music = h2::musicCatalog( data, h2::Variant::Fheroes2 );
        std::set<std::string> castles;
        for ( const auto & [id, title, fheroes2Title] :
              { std::tuple{ "music-midi0005", "Sorceress Castle", "Sorceress Castle / Warlock Castle" },
                std::tuple{ "music-midi0006", "Warlock Castle", "Necromancer Castle" },
                std::tuple{ "music-midi0007", "Necromancer Castle", "Barbarian Castle" }, std::tuple{ "music-midi0008", "Knight Castle", "Wizard Castle" },
                std::tuple{ "music-midi0009", "Barbarian Castle", "Knight Castle" }, std::tuple{ "music-midi0010", "Wizard Castle", "MIDI0010.XMI" } } ) {
            const h2::MediaFile * file = h2::findMedia( music, id );
            const h2::MediaFile * fheroes2File = h2::findMedia( fheroes2Music, id );
            CHECK( file != nullptr && file->title == title );
            CHECK( fheroes2File != nullptr && fheroes2File->title == fheroes2Title );
            castles.insert( id );
        }
        for ( const h2::MediaFile * file : tracks ) {
            CHECK( castles.count( file->id ) == 1 || h2::findMedia( fheroes2Music, file->id )->title == file->title );
        }
        for ( const h2::MediaFile * file : tracks ) {
            const h2::Music track = h2::loadMusic( *file );
            CHECK( track.extension == ".mp3" || ( track.seconds > 1 && track.seconds < 1000 ) );
            if ( track.extension == ".mid" ) {
                const int end = h2::midiTicks( track.bytes, track.seconds );
                const int middle = h2::midiTicks( track.bytes, track.seconds / 2 );
                CHECK( middle > 0 && middle < end && h2::midiTicks( track.bytes, 5000 ) == end );
            }
        }

        const std::vector<h2::MediaGroup> videos = h2::videoCatalog( data );
        const std::vector<const h2::MediaFile *> clips = allFiles( videos, ids );
        std::cout << clips.size() << " videos\n";
        uint32_t smallest = UINT32_MAX;
        const h2::MediaFile * shortest = nullptr;
        for ( const h2::MediaFile * file : clips ) {
            try {
                testVideo( *file );
            }
            catch ( const std::exception & error ) {
                std::cerr << file->file << ": " << error.what() << '\n';
                ++failures;
            }
            if ( file->size < smallest && file->size > 100000 ) {
                smallest = file->size;
                shortest = file;
            }
        }
        if ( shortest != nullptr ) {
            testDamagedVideo( h2::readMedia( *shortest ) );
            const std::filesystem::path path = h2::exportMedia( *shortest, "test_media_files" );
            CHECK( path.extension() == ".avi" && std::filesystem::file_size( path ) > 10000 );
        }
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }

    return failures == 0 ? 0 : 1;
}
