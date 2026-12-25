#include "music_player.h"

#include <stdexcept>
#include <string>
#include <utility>

// Qt programs have their own main(), so SDL must not replace it.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <SDL_mixer.h>

namespace
{
    [[noreturn]] void fail()
    {
        throw std::runtime_error( std::string( "Cannot play this music: " ) + Mix_GetError() );
    }
}

MusicPlayer::~MusicPlayer()
{
    close();
}

void MusicPlayer::setMusic( h2::Music music )
{
    close();
    _data = std::move( music );
}

void MusicPlayer::open()
{
    if ( !_isDeviceOpen ) {
        SDL_SetMainReady();
        if ( SDL_InitSubSystem( SDL_INIT_AUDIO ) != 0 ) {
            fail();
        }
        if ( Mix_OpenAudio( 44100, AUDIO_S16SYS, 2, 2048 ) != 0 ) {
            const std::string error = Mix_GetError();
            SDL_QuitSubSystem( SDL_INIT_AUDIO );
            throw std::runtime_error( "Cannot play music: " + error );
        }
        _isDeviceOpen = true;
    }
    if ( _music == nullptr ) {
        _music = Mix_LoadMUS_RW( SDL_RWFromConstMem( _data.bytes.data(), static_cast<int>( _data.bytes.size() ) ), 1 );
        if ( _music == nullptr ) {
            fail();
        }
    }
}

void MusicPlayer::close()
{
    if ( _music != nullptr ) {
        Mix_HaltMusic();
        Mix_FreeMusic( static_cast<Mix_Music *>( _music ) );
        _music = nullptr;
    }
    if ( _isDeviceOpen ) {
        Mix_CloseAudio();
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        _isDeviceOpen = false;
    }
}

void MusicPlayer::play( const double startSeconds )
{
    const bool isMidi = _data.extension == ".mid";
    if ( _music != nullptr && isMidi && startSeconds > 0 && Mix_PausedMusic() != 0 ) {
        Mix_ResumeMusic();
        return;
    }
    open();
    if ( Mix_PlayMusic( static_cast<Mix_Music *>( _music ), 0 ) != 0 ) {
        fail();
    }
    if ( !isMidi && startSeconds > 0 ) {
        Mix_RewindMusic();
        if ( Mix_SetMusicPosition( startSeconds ) != 0 ) {
            fail();
        }
    }
}

double MusicPlayer::length() const
{
#if SDL_MIXER_VERSION_ATLEAST( 2, 6, 0 )
    if ( _music != nullptr ) {
        const double seconds = Mix_MusicDuration( static_cast<Mix_Music *>( _music ) );
        return seconds > 0 ? seconds : 0;
    }
#endif
    return 0;
}

void MusicPlayer::pause()
{
    if ( _music != nullptr ) {
        Mix_PauseMusic();
    }
}

bool MusicPlayer::isPlaying() const
{
    return _music != nullptr && Mix_PlayingMusic() != 0;
}
