#include <algorithm>
#include <stdexcept>
#include <utility>

#include "h2core/media.h"
#include "smacker.h"

namespace
{
    // libsmacker trusts the sizes in a file. It ends the program if there is not enough memory for them, and writes past the
    // end of its buffers if they contradict each other. So everything it relies on is checked here first.
    class FileChecker
    {
    public:
        explicit FileChecker( const std::vector<uint8_t> & bytes )
            : _bytes( bytes )
        {}

        bool isValid() const
        {
            constexpr uint32_t maxSide = 4096;
            if ( _bytes.size() < headerSize || _bytes[0] != 'S' || _bytes[1] != 'M' || _bytes[2] != 'K' ) {
                return false;
            }
            const uint32_t width = number( 4 );
            const uint32_t height = number( 8 );
            const uint32_t frameCount = number( 12 );
            // For a smooth way back to the first frame.
            const uint32_t ringFrameCount = number( 20 ) & 1;
            // Each frame has a size (4 bytes) and a type (1 byte). The packed trees and the frames follow.
            const uint64_t storedCount = static_cast<uint64_t>( frameCount ) + ringFrameCount;
            const uint64_t types = headerSize + storedCount * 4;
            uint64_t position = types + storedCount + number( 52 );
            // Pictures consist of blocks of 4 x 4 pixels.
            if ( width == 0 || width > maxSide || width % 4 != 0 || height == 0 || height > maxSide || height % 4 != 0 || frameCount == 0
                 || position > _bytes.size() ) {
                return false;
            }
            for ( size_t tree = 0; tree < 4; ++tree ) {
                if ( number( 56 + tree * 4 ) > maxBuffer ) {
                    return false;
                }
            }
            for ( size_t track = 0; track < trackCount; ++track ) {
                if ( ( trackFlags( track ) & existsFlag ) != 0 && ( trackBuffer( track ) < 4 || trackBuffer( track ) > maxBuffer ) ) {
                    return false;
                }
            }
            for ( uint64_t i = 0; i < storedCount; ++i ) {
                const uint64_t size = number( static_cast<size_t>( headerSize + i * 4 ) ) & ~uint32_t{ 3 };
                if ( size > _bytes.size() - position || !isFrameValid( position, position + size, _bytes[static_cast<size_t>( types + i )] ) ) {
                    return false;
                }
                position += size;
            }
            return true;
        }

    private:
        static constexpr size_t headerSize = 104;
        static constexpr size_t trackCount = 7;
        static constexpr uint32_t maxBuffer = 64 << 20;
        static constexpr uint32_t packedFlag = 0x80000000;
        static constexpr uint32_t existsFlag = 0x40000000;

        uint32_t number( const size_t offset ) const
        {
            return _bytes[offset] | static_cast<uint32_t>( _bytes[offset + 1] ) << 8 | static_cast<uint32_t>( _bytes[offset + 2] ) << 16
                   | static_cast<uint32_t>( _bytes[offset + 3] ) << 24;
        }

        uint32_t trackBuffer( const size_t track ) const
        {
            return number( 24 + track * 4 );
        }

        uint32_t trackFlags( const size_t track ) const
        {
            return number( 72 + track * 4 );
        }

        // A frame starts with an optional palette and the sounds that its type names.
        bool isFrameValid( uint64_t position, const uint64_t end, const uint8_t type ) const
        {
            if ( ( type & 1 ) != 0 ) {
                if ( position == end || _bytes[static_cast<size_t>( position )] == 0 ) {
                    return false;
                }
                position += uint64_t{ 4 } * _bytes[static_cast<size_t>( position )];
            }
            for ( size_t track = 0; track < trackCount; ++track ) {
                if ( ( type & ( 2 << track ) ) == 0 ) {
                    continue;
                }
                if ( position + 4 > end ) {
                    return false;
                }
                const uint32_t size = number( static_cast<size_t>( position ) );
                if ( size < 4 || size > end - position ) {
                    return false;
                }
                const bool isPacked = ( trackFlags( track ) & packedFlag ) != 0;
                if ( isPacked && size < 8 ) {
                    return false;
                }
                const uint32_t unpackedSize = isPacked ? number( static_cast<size_t>( position + 4 ) ) : size - 4;
                if ( unpackedSize > trackBuffer( track ) ) {
                    return false;
                }
                position += size;
            }
            return position <= end;
        }

        const std::vector<uint8_t> & _bytes;
    };

    struct CloseVideo
    {
        void operator()( const smk video ) const
        {
            smk_close( video );
        }
    };
}

namespace h2
{
    struct Video::Contents
    {
        std::unique_ptr<smk_t, CloseVideo> video;
        int width = 0;
        int storedHeight = 0;
        int lineRepeat = 1;
        int frameCount = 0;
        int position = 0;
        double framesPerSecond = 0;
        Sound sound;

        // Decodes the first or the next frame.
        void decode( const bool isFirst )
        {
            if ( ( isFirst ? smk_first( video.get() ) : smk_next( video.get() ) ) < 0 ) {
                throw std::runtime_error( "the video is damaged" );
            }
            position = isFirst ? 0 : position + 1;
        }
    };

    Video::Video( const std::vector<uint8_t> & bytes, const bool withSound )
        : _contents( std::make_unique<Contents>() )
    {
        if ( !FileChecker( bytes ).isValid() ) {
            throw std::runtime_error( "the video is damaged, or it is not one" );
        }
        // libsmacker copies what it needs.
        _contents->video.reset( smk_open_memory( bytes.data(), static_cast<unsigned long>( bytes.size() ) ) );
        const smk video = _contents->video.get();

        unsigned long frameCount = 0;
        double microseconds = 0;
        unsigned long width = 0;
        unsigned long height = 0;
        unsigned char scaleMode = SMK_FLAG_Y_NONE;
        unsigned char trackMask = 0;
        unsigned char channels[7] = {};
        unsigned char bits[7] = {};
        unsigned long rates[7] = {};
        if ( video == nullptr || smk_info_all( video, nullptr, &frameCount, &microseconds ) < 0 || smk_info_video( video, &width, &height, &scaleMode ) < 0
             || smk_info_audio( video, &trackMask, channels, bits, rates ) < 0 ) {
            throw std::runtime_error( "the video is damaged" );
        }
        _contents->width = static_cast<int>( width );
        _contents->storedHeight = static_cast<int>( height );
        // These videos store only every other line.
        _contents->lineRepeat = scaleMode == SMK_FLAG_Y_NONE ? 1 : 2;
        _contents->frameCount = static_cast<int>( frameCount );
        _contents->framesPerSecond = microseconds >= 1 ? 1000000 / microseconds : 15;

        // The sound is spread over all frames. More than one track would be other languages.
        for ( unsigned char track = 0; withSound && track < 7; ++track ) {
            if ( ( trackMask & ( 1 << track ) ) == 0 || channels[track] < 1 || channels[track] > 2 || ( bits[track] != 8 && bits[track] != 16 ) || rates[track] == 0 ) {
                continue;
            }
            Sound & sound = _contents->sound;
            sound.sampleRate = static_cast<uint32_t>( rates[track] );
            sound.channels = channels[track];
            sound.bitsPerSample = bits[track];
            smk_enable_audio( video, track, 1 );
            for ( int i = 0; i < _contents->frameCount; ++i ) {
                _contents->decode( i == 0 );
                if ( const unsigned long size = smk_get_audio_size( video, track ); size > 0 ) {
                    const unsigned char * samples = smk_get_audio( video, track );
                    sound.samples.insert( sound.samples.end(), samples, samples + size );
                }
            }
            sound.samples.resize( sound.samples.size() / sound.blockSize() * sound.blockSize() );
            smk_enable_audio( video, track, 0 );
            break;
        }

        smk_enable_video( video, 1 );
        _contents->decode( true );
    }

    Video::~Video() = default;

    int Video::width() const
    {
        return _contents->width;
    }

    int Video::height() const
    {
        return _contents->storedHeight * _contents->lineRepeat;
    }

    bool Video::isSoundOnly() const
    {
        return _contents->width <= 20;
    }

    int Video::frameCount() const
    {
        return _contents->frameCount;
    }

    double Video::framesPerSecond() const
    {
        return _contents->framesPerSecond;
    }

    const Sound & Video::sound() const
    {
        return _contents->sound;
    }

    int Video::position() const
    {
        return _contents->position;
    }

    void Video::seek( const int frame )
    {
        const int target = std::clamp( frame, 0, _contents->frameCount - 1 );
        if ( target < _contents->position ) {
            _contents->decode( true );
        }
        while ( _contents->position < target ) {
            _contents->decode( false );
        }
    }

    Image Video::image() const
    {
        Image image;
        image.width = width();
        image.height = height();
        const unsigned char * pixels = smk_get_video( _contents->video.get() );
        if ( _contents->lineRepeat == 1 ) {
            image.pixels.assign( pixels, pixels + static_cast<size_t>( image.width ) * static_cast<size_t>( image.height ) );
            return image;
        }
        for ( int y = 0; y < image.height; ++y ) {
            const unsigned char * row = pixels + static_cast<size_t>( y / _contents->lineRepeat ) * static_cast<size_t>( image.width );
            image.pixels.insert( image.pixels.end(), row, row + image.width );
        }
        return image;
    }

    Palette Video::palette() const
    {
        Palette palette;
        const unsigned char * bytes = smk_get_palette( _contents->video.get() );
        for ( Color & color : palette.colors ) {
            color = { bytes[0], bytes[1], bytes[2] };
            bytes += 3;
        }
        return palette;
    }
}
