#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "audio.h"
#include "h2core/media.h"
#include "text.h"

namespace
{
    using Bytes = std::vector<uint8_t>;

    uint32_t readBE( const Bytes & bytes, const size_t offset, const size_t count )
    {
        uint32_t value = 0;
        for ( size_t i = 0; i < count; ++i ) {
            value = value << 8 | bytes.at( offset + i );
        }
        return value;
    }

    bool hasText( const Bytes & bytes, const size_t offset, const std::string_view text )
    {
        return offset <= bytes.size() && text.size() <= bytes.size() - offset && std::memcmp( bytes.data() + offset, text.data(), text.size() ) == 0;
    }

    // Seven bits per byte, the highest bit says that more follow.
    uint32_t readVariableLength( const Bytes & bytes, size_t & position )
    {
        uint32_t value = 0;
        for ( int i = 0; i < 4; ++i ) {
            const uint8_t byte = bytes.at( position++ );
            value = value << 7 | ( byte & 0x7F );
            if ( byte < 0x80 ) {
                break;
            }
        }
        return value;
    }

    // Follows the events of a file with a single track, which is what the converter makes. Calls 'wait' with the ticks before
    // each event and how many seconds one of them takes. That can change on the way.
    template <typename Wait>
    void followMidi( const Bytes & midi, const Wait & wait )
    {
        constexpr size_t trackStart = 22; // after both headers
        const uint32_t ticksPerQuarter = readBE( midi, 12, 2 );
        if ( ticksPerQuarter == 0 || !hasText( midi, 14, "MTrk" ) ) {
            return;
        }

        double microsecondsPerQuarter = 500000;
        uint8_t status = 0;
        for ( size_t position = trackStart; position < midi.size(); ) {
            wait( readVariableLength( midi, position ), microsecondsPerQuarter / ticksPerQuarter / 1000000 );
            // An event of the same type as the previous one can leave out the type.
            if ( midi.at( position ) >= 0x80 ) {
                status = midi[position++];
            }
            if ( status == 0xFF ) {
                const uint8_t type = midi.at( position++ );
                const uint32_t length = readVariableLength( midi, position );
                if ( type == 0x2F ) {
                    break; // end of the track
                }
                if ( type == 0x51 && length == 3 ) {
                    microsecondsPerQuarter = readBE( midi, position, 3 );
                }
                position += length;
            }
            else if ( status == 0xF0 || status == 0xF7 ) {
                const uint32_t length = readVariableLength( midi, position );
                position += length;
            }
            else {
                position += ( status & 0xE0 ) == 0xC0 ? 1 : 2;
            }
        }
    }

    double midiSeconds( const Bytes & midi )
    {
        double seconds = 0;
        followMidi( midi, [&seconds]( const uint32_t ticks, const double secondsPerTick ) { seconds += ticks * secondsPerTick; } );
        return seconds;
    }

    // Each page of an OGG file says how many samples there are up to its end.
    double oggSeconds( const Bytes & ogg )
    {
        constexpr std::string_view pageStart = "OggS";
        constexpr std::string_view vorbis = "\x01vorbis";
        const auto readLE32 = [&ogg]( const size_t offset ) {
            return ogg.at( offset ) | static_cast<uint32_t>( ogg.at( offset + 1 ) ) << 8 | static_cast<uint32_t>( ogg.at( offset + 2 ) ) << 16
                   | static_cast<uint32_t>( ogg.at( offset + 3 ) ) << 24;
        };
        const auto header = std::search( ogg.begin(), ogg.end(), vorbis.begin(), vorbis.end() );
        const auto lastPage = std::find_end( ogg.begin(), ogg.end(), pageStart.begin(), pageStart.end() );
        if ( header == ogg.end() || lastPage == ogg.end() ) {
            return 0;
        }
        const uint32_t sampleRate = readLE32( static_cast<size_t>( header - ogg.begin() ) + 12 );
        const uint32_t sampleCount = readLE32( static_cast<size_t>( lastPage - ogg.begin() ) + 6 );
        return sampleRate == 0 ? 0 : static_cast<double>( sampleCount ) / sampleRate;
    }

    double flacSeconds( const Bytes & flac )
    {
        if ( !hasText( flac, 0, "fLaC" ) ) {
            return 0;
        }
        const uint32_t sampleRate = readBE( flac, 18, 3 ) >> 4;
        return sampleRate == 0 ? 0 : static_cast<double>( readBE( flac, 22, 4 ) ) / sampleRate;
    }
}

namespace h2
{
    Music loadMusic( const MediaFile & file )
    {
        Music music;
        music.bytes = readMedia( file );
        const size_t dot = file.file.rfind( '.' );
        music.extension = dot == std::string::npos ? std::string{} : detail::toLower( std::string_view( file.file ).substr( dot ) );
        if ( music.extension == ".xmi" ) {
            music.extension = ".mid";
            music.bytes = ::Music::Xmi2Mid( music.bytes );
            if ( music.bytes.empty() ) {
                throw std::runtime_error( file.file + ": damaged music" );
            }
        }

        try {
            music.seconds = music.extension == ".mid"    ? midiSeconds( music.bytes )
                            : music.extension == ".ogg"  ? oggSeconds( music.bytes )
                            : music.extension == ".flac" ? flacSeconds( music.bytes )
                                                         : 0;
        }
        catch ( const std::out_of_range & ) {
            // The file ends too early. A player may still be able to use it.
        }
        return music;
    }

    int midiTicks( const std::vector<uint8_t> & midi, const double seconds )
    {
        double left = std::max( seconds, 0.0 );
        double position = 0;
        try {
            followMidi( midi, [&]( const uint32_t ticks, const double secondsPerTick ) {
                const double passed = std::min( ticks * secondsPerTick, left );
                if ( passed > 0 ) {
                    position += passed / secondsPerTick;
                    left -= passed;
                }
            } );
        }
        catch ( const std::out_of_range & ) {
            // The end is missing.
        }
        return static_cast<int>( position + 0.5 );
    }
}
