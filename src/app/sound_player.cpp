#include "sound_player.h"

#include <algorithm>
#include <stdexcept>
#include <string>

// Qt programs have their own main(), so SDL must not replace it.
#define SDL_MAIN_HANDLED
#include <SDL.h>

namespace
{
    [[noreturn]] void fail()
    {
        throw std::runtime_error( std::string( "Cannot play sounds: " ) + SDL_GetError() );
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
    if ( _device == 0 || _sampleRate != sound.sampleRate || _channels != sound.channels || _bitsPerSample != sound.bitsPerSample ) {
        close();

        SDL_SetMainReady();
        if ( SDL_InitSubSystem( SDL_INIT_AUDIO ) != 0 ) {
            fail();
        }
        SDL_AudioSpec format{};
        format.freq = static_cast<int>( sound.sampleRate );
        format.format = sound.bitsPerSample == 16 ? AUDIO_S16LSB : AUDIO_U8;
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
        _bitsPerSample = sound.bitsPerSample;
        SDL_PauseAudioDevice( _device, 0 );
    }

    const size_t start = std::min( static_cast<size_t>( std::max( startSeconds, 0.0 ) * sound.sampleRate ) * sound.blockSize(), sound.samples.size() );
    SDL_ClearQueuedAudio( _device );
    if ( SDL_QueueAudio( _device, sound.samples.data() + start, static_cast<Uint32>( sound.samples.size() - start ) ) != 0 ) {
        fail();
    }
}
