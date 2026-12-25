#include "sound_player.h"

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

void SoundPlayer::play( const h2::Sound & sound )
{
    if ( _device == 0 || _sampleRate != sound.sampleRate ) {
        close();

        SDL_SetMainReady();
        if ( SDL_InitSubSystem( SDL_INIT_AUDIO ) != 0 ) {
            fail();
        }
        SDL_AudioSpec format{};
        format.freq = static_cast<int>( sound.sampleRate );
        format.format = AUDIO_U8;
        format.channels = 1;
        format.samples = 1024;
        // SDL converts to whatever the device needs, because no format changes are allowed here.
        _device = SDL_OpenAudioDevice( nullptr, 0, &format, nullptr, 0 );
        if ( _device == 0 ) {
            const std::string error = SDL_GetError();
            SDL_QuitSubSystem( SDL_INIT_AUDIO );
            throw std::runtime_error( "Cannot play sounds: " + error );
        }
        _sampleRate = sound.sampleRate;
        SDL_PauseAudioDevice( _device, 0 );
    }

    SDL_ClearQueuedAudio( _device );
    if ( SDL_QueueAudio( _device, sound.samples.data(), static_cast<Uint32>( sound.samples.size() ) ) != 0 ) {
        fail();
    }
}
