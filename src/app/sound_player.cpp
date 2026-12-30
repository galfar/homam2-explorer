#include "sound_player.h"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>

#include "volume.h"

// Qt programs have their own main(), so SDL must not replace it.
#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace
{
    [[noreturn]] void fail()
    {
        throw std::runtime_error( std::string( "Cannot play sounds: " ) + SDL_GetError() );
    }

    // The original samples have only 8 bits, too few to make them quieter without noise.
    std::vector<float> convert( const h2::Sound & sound, const size_t start, const float factor )
    {
        std::vector<float> samples;
        const std::vector<uint8_t> & bytes = sound.samples;
        if ( sound.bitsPerSample == 16 ) {
            samples.reserve( ( bytes.size() - start ) / 2 );
            for ( size_t i = start; i + 1 < bytes.size(); i += 2 ) {
                samples.push_back( static_cast<float>( static_cast<int16_t>( bytes[i] | bytes[i + 1] << 8 ) ) / 32768 * factor );
            }
        }
        else {
            samples.reserve( bytes.size() - start );
            for ( size_t i = start; i < bytes.size(); ++i ) {
                samples.push_back( static_cast<float>( bytes[i] - 128 ) / 128 * factor );
            }
        }
        return samples;
    }
}

SoundPlayer::~SoundPlayer()
{
    close();
}

void SoundPlayer::close()
{
    if ( _device != 0 ) {
        SDL_CloseAudioDevice( _device );
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        _device = 0;
    }
}

void SoundPlayer::stop()
{
    if ( _device != 0 ) {
        SDL_ClearQueuedAudio( _device );
    }
}

void SoundPlayer::play( const h2::Sound & sound, const double startSeconds )
{
    if ( _device == 0 || _sampleRate != sound.sampleRate || _channels != sound.channels ) {
        close();

        SDL_SetMainReady();
        if ( SDL_InitSubSystem( SDL_INIT_AUDIO ) != 0 ) {
            fail();
        }
        SDL_AudioSpec format{};
        format.freq = static_cast<int>( sound.sampleRate );
        format.format = AUDIO_F32SYS;
        format.channels = static_cast<Uint8>( sound.channels );
        format.samples = 1024;
        // SDL converts to whatever the device needs, because no format changes are allowed here.
        _device = SDL_OpenAudioDevice( nullptr, 0, &format, nullptr, 0 );
        if ( _device == 0 ) {
            const std::string error = SDL_GetError();
            SDL_QuitSubSystem( SDL_INIT_AUDIO );
            throw std::runtime_error( "Cannot play sounds: " + error );
        }
        _sampleRate = sound.sampleRate;
        _channels = sound.channels;
        SDL_PauseAudioDevice( _device, 0 );
    }

    const size_t start = std::min( static_cast<size_t>( std::max( startSeconds, 0.0 ) * sound.sampleRate ) * sound.blockSize(), sound.samples.size() );
    const std::vector<float> samples = convert( sound, start, volumeFactor( _volume ) );
    SDL_ClearQueuedAudio( _device );
    if ( SDL_QueueAudio( _device, samples.data(), static_cast<Uint32>( samples.size() * sizeof( float ) ) ) != 0 ) {
        fail();
    }
}
