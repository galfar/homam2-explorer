#include "h2export/media_export.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <zlib.h>

#include "export_names.h"
#include "file_io.h"

namespace fs = std::filesystem;

namespace
{
    // Builds RIFF files, which consist of nested chunks: four letters, the size, and the contents.
    class RiffWriter
    {
    public:
        void text( const std::string_view value )
        {
            _bytes.insert( _bytes.end(), value.begin(), value.end() );
        }

        void number( const uint32_t value, const int byteCount )
        {
            for ( int i = 0; i < byteCount; ++i ) {
                _bytes.push_back( static_cast<uint8_t>( value >> ( 8 * i ) ) );
            }
        }

        void data( const uint8_t * begin, const size_t size )
        {
            _bytes.insert( _bytes.end(), begin, begin + size );
        }

        // Returns what end() needs.
        size_t begin( const std::string_view id )
        {
            text( id );
            number( 0, 4 );
            return _bytes.size();
        }

        void end( const size_t start )
        {
            const size_t size = _bytes.size() - start;
            for ( size_t i = 0; i < 4; ++i ) {
                _bytes[start - 4 + i] = static_cast<uint8_t>( size >> ( 8 * i ) );
            }
            // Chunks start at even positions.
            if ( size % 2 != 0 ) {
                _bytes.push_back( 0 );
            }
        }

        const std::vector<uint8_t> & bytes() const
        {
            return _bytes;
        }

        std::vector<uint8_t> take()
        {
            return std::move( _bytes );
        }

    private:
        std::vector<uint8_t> _bytes;
    };

    // The description of uncompressed sound, which WAV and AVI files share.
    void writeSoundFormat( RiffWriter & riff, const h2::Sound & sound )
    {
        const auto blockSize = static_cast<uint32_t>( sound.blockSize() );
        riff.number( 1, 2 ); // PCM
        riff.number( static_cast<uint32_t>( sound.channels ), 2 );
        riff.number( sound.sampleRate, 4 );
        riff.number( sound.sampleRate * blockSize, 4 );
        riff.number( blockSize, 2 );
        riff.number( static_cast<uint32_t>( sound.bitsPerSample ), 2 );
    }

    // Compresses frames as ZMBV. A key frame has the palette and all pixels. Other frames have the difference to the previous one:
    // for each block of pixels a motion vector, which we do not use, and whether anything has changed.
    class ZmbvEncoder
    {
    public:
        ZmbvEncoder()
        {
            if ( deflateInit( &_stream, Z_DEFAULT_COMPRESSION ) != Z_OK ) {
                throw std::runtime_error( "compression failed" );
            }
        }

        ~ZmbvEncoder()
        {
            deflateEnd( &_stream );
        }

        ZmbvEncoder( const ZmbvEncoder & ) = delete;
        ZmbvEncoder & operator=( const ZmbvEncoder & ) = delete;

        std::vector<uint8_t> encode( const h2::Image & image, const h2::Palette & palette, const bool isKey )
        {
            std::vector<uint8_t> colors;
            for ( const h2::Color & color : palette.colors ) {
                colors.insert( colors.end(), { color.r, color.g, color.b } );
            }

            constexpr uint8_t keyFlag = 1;
            constexpr uint8_t paletteFlag = 2;
            std::vector<uint8_t> frame;
            std::vector<uint8_t> raw;
            if ( isKey ) {
                // Version 0.1, zlib compression, 8 bits per pixel, size of the blocks.
                frame = { keyFlag, 0, 1, 1, 4, blockSize, blockSize };
                raw = colors;
                raw.insert( raw.end(), image.pixels.begin(), image.pixels.end() );
                deflateReset( &_stream );
            }
            else {
                const bool hasNewColors = colors != _colors;
                frame = { hasNewColors ? paletteFlag : uint8_t{ 0 } };
                if ( hasNewColors ) {
                    for ( size_t i = 0; i < colors.size(); ++i ) {
                        raw.push_back( colors[i] ^ _colors[i] );
                    }
                }
                appendChanges( image, raw );
            }
            _colors = std::move( colors );
            _pixels = image.pixels;
            compress( raw, frame );
            return frame;
        }

    private:
        static constexpr uint8_t blockSize = 16;

        void appendChanges( const h2::Image & image, std::vector<uint8_t> & raw ) const
        {
            const auto width = static_cast<size_t>( image.width );
            const auto height = static_cast<size_t>( image.height );
            std::vector<uint8_t> vectors;
            std::vector<uint8_t> changes;
            for ( size_t top = 0; top < height; top += blockSize ) {
                for ( size_t left = 0; left < width; left += blockSize ) {
                    const size_t right = std::min( left + blockSize, width );
                    const size_t bottom = std::min( top + blockSize, height );
                    bool hasChanged = false;
                    for ( size_t y = top; y < bottom && !hasChanged; ++y ) {
                        const auto row = static_cast<std::ptrdiff_t>( y * width );
                        hasChanged = !std::equal( image.pixels.begin() + row + static_cast<std::ptrdiff_t>( left ), image.pixels.begin() + row + static_cast<std::ptrdiff_t>( right ),
                                                  _pixels.begin() + row + static_cast<std::ptrdiff_t>( left ) );
                    }
                    vectors.push_back( hasChanged ? 1 : 0 );
                    vectors.push_back( 0 );
                    for ( size_t y = top; y < bottom && hasChanged; ++y ) {
                        for ( size_t i = y * width + left; i < y * width + right; ++i ) {
                            changes.push_back( image.pixels[i] ^ _pixels[i] );
                        }
                    }
                }
            }
            vectors.resize( ( vectors.size() + 3 ) / 4 * 4 );
            raw.insert( raw.end(), vectors.begin(), vectors.end() );
            raw.insert( raw.end(), changes.begin(), changes.end() );
        }

        // All frames up to the next key frame are one stream, but each can be read without the following ones.
        void compress( std::vector<uint8_t> & raw, std::vector<uint8_t> & frame )
        {
            const size_t start = frame.size();
            frame.resize( start + deflateBound( &_stream, static_cast<uLong>( raw.size() ) ) + 64 );
            _stream.next_in = raw.data();
            _stream.avail_in = static_cast<uInt>( raw.size() );
            _stream.next_out = frame.data() + start;
            _stream.avail_out = static_cast<uInt>( frame.size() - start );
            if ( deflate( &_stream, Z_SYNC_FLUSH ) != Z_OK || _stream.avail_in != 0 || _stream.avail_out == 0 ) {
                throw std::runtime_error( "compression failed" );
            }
            frame.resize( frame.size() - _stream.avail_out );
        }

        z_stream _stream{};
        std::vector<uint8_t> _colors;
        std::vector<uint8_t> _pixels;
    };
}

namespace h2
{
    std::vector<uint8_t> toWav( const Sound & sound )
    {
        RiffWriter riff;
        const size_t file = riff.begin( "RIFF" );
        riff.text( "WAVE" );
        const size_t format = riff.begin( "fmt " );
        writeSoundFormat( riff, sound );
        riff.end( format );
        const size_t samples = riff.begin( "data" );
        riff.data( sound.samples.data(), sound.samples.size() );
        riff.end( samples );
        riff.end( file );
        return riff.take();
    }

    void writeWav( const fs::path & path, const Sound & sound )
    {
        const std::vector<uint8_t> wav = toWav( sound );
        detail::writeFile( path, wav.data(), wav.size() );
    }

    void writeAvi( const fs::path & path, Video & video )
    {
        constexpr int keyFrameDistance = 100; // players can only jump to key frames
        constexpr uint32_t keyFrameFlag = 0x10;

        const Sound & sound = video.sound();
        const bool hasSound = !sound.samples.empty();
        const auto width = static_cast<uint32_t>( video.width() );
        const auto height = static_cast<uint32_t>( video.height() );
        const auto frameCount = static_cast<uint32_t>( video.frameCount() );
        const auto microseconds = static_cast<uint32_t>( std::lround( 1000000 / video.framesPerSecond() ) );

        RiffWriter riff;
        const size_t file = riff.begin( "RIFF" );
        riff.text( "AVI " );

        const size_t headers = riff.begin( "LIST" );
        riff.text( "hdrl" );
        const size_t mainHeader = riff.begin( "avih" );
        for ( const uint32_t value : { microseconds, 0U, 0U, 0x110U /* has an index, interleaved */, frameCount, 0U, hasSound ? 2U : 1U, 0U, width, height, 0U, 0U, 0U, 0U } ) {
            riff.number( value, 4 );
        }
        riff.end( mainHeader );

        const auto writeStreamHeader = [&riff]( const std::string_view type, const std::string_view codec, const uint32_t scale, const uint32_t rate, const uint32_t length,
                                                const uint32_t sampleSize, const uint32_t right, const uint32_t bottom ) {
            const size_t header = riff.begin( "strh" );
            riff.text( type );
            riff.text( codec );
            for ( const uint32_t value : { 0U, 0U, 0U, scale, rate, 0U, length, 0U, 0xFFFFFFFFU, sampleSize } ) {
                riff.number( value, 4 );
            }
            for ( const uint32_t value : { 0U, 0U, right, bottom } ) {
                riff.number( value, 2 );
            }
            riff.end( header );
        };

        const size_t videoStream = riff.begin( "LIST" );
        riff.text( "strl" );
        writeStreamHeader( "vids", "ZMBV", microseconds, 1000000, frameCount, 0, width, height );
        const size_t videoFormat = riff.begin( "strf" );
        riff.number( 40, 4 );
        riff.number( width, 4 );
        riff.number( height, 4 );
        riff.number( 1, 2 );
        riff.number( 8, 2 );
        riff.text( "ZMBV" );
        for ( const uint32_t value : { width * height, 0U, 0U, 0U, 0U } ) {
            riff.number( value, 4 );
        }
        riff.end( videoFormat );
        riff.end( videoStream );

        if ( hasSound ) {
            const size_t soundStream = riff.begin( "LIST" );
            riff.text( "strl" );
            const auto blockSize = static_cast<uint32_t>( sound.blockSize() );
            writeStreamHeader( "auds", std::string_view( "\0\0\0\0", 4 ), 1, sound.sampleRate, static_cast<uint32_t>( sound.samples.size() ) / blockSize, blockSize, 0, 0 );
            const size_t soundFormat = riff.begin( "strf" );
            writeSoundFormat( riff, sound );
            riff.end( soundFormat );
            riff.end( soundStream );
        }
        riff.end( headers );

        const size_t contents = riff.begin( "LIST" );
        const size_t indexBase = riff.bytes().size();
        riff.text( "movi" );
        RiffWriter index;
        const auto writeChunk = [&]( const std::string_view id, const uint8_t * data, const size_t size, const uint32_t flags ) {
            index.text( id );
            index.number( flags, 4 );
            index.number( static_cast<uint32_t>( riff.bytes().size() - indexBase ), 4 );
            index.number( static_cast<uint32_t>( size ), 4 );
            const size_t chunk = riff.begin( id );
            riff.data( data, size );
            riff.end( chunk );
        };

        ZmbvEncoder encoder;
        size_t soundPosition = 0;
        for ( int i = 0; i < video.frameCount(); ++i ) {
            if ( hasSound ) {
                // What is heard during this frame. The last one takes the rest.
                const auto blocks = static_cast<size_t>( ( i + 1 ) / video.framesPerSecond() * sound.sampleRate );
                const size_t end = i + 1 == video.frameCount() ? sound.samples.size() : std::min( blocks * sound.blockSize(), sound.samples.size() );
                if ( end > soundPosition ) {
                    writeChunk( "01wb", sound.samples.data() + soundPosition, end - soundPosition, keyFrameFlag );
                    soundPosition = end;
                }
            }
            video.seek( i );
            const bool isKey = i % keyFrameDistance == 0;
            const std::vector<uint8_t> frame = encoder.encode( video.image(), video.palette(), isKey );
            writeChunk( "00dc", frame.data(), frame.size(), isKey ? keyFrameFlag : 0 );
            if ( riff.bytes().size() > 0x7F000000 ) {
                throw std::runtime_error( path.u8string() + ": the video is too long for this format" );
            }
        }
        riff.end( contents );

        const size_t indexChunk = riff.begin( "idx1" );
        riff.data( index.bytes().data(), index.bytes().size() );
        riff.end( indexChunk );
        riff.end( file );
        detail::writeFile( path, riff.bytes().data(), riff.bytes().size() );
    }

    fs::path exportMedia( const MediaFile & file, const fs::path & dir, const ExportOptions & options )
    {
        const auto prepare = [&]( const std::string & extension ) {
            fs::create_directories( dir );
            return dir / fs::u8path( detail::exportFileName( options, file.id, {}, extension ) );
        };
        switch ( file.kind ) {
        case MediaKind::Sound: {
            const Sound sound = loadSound( file );
            const fs::path path = prepare( ".wav" );
            writeWav( path, sound );
            return path;
        }
        case MediaKind::Music: {
            const Music music = loadMusic( file );
            const fs::path path = prepare( music.extension );
            detail::writeFile( path, music.bytes.data(), music.bytes.size() );
            return path;
        }
        case MediaKind::Video: {
            Video video( readMedia( file ) );
            const fs::path path = prepare( ".avi" );
            writeAvi( path, video );
            return path;
        }
        }
        throw std::runtime_error( file.file + ": unknown kind of file" );
    }
}
