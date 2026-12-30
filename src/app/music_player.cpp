#include "music_player.h"

#include <stdexcept>
#include <string>
#include <utility>

#include "volume.h"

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

bool MusicPlayer::isMidi() const
{
    return _data.extension == ".mid";
}

void MusicPlayer::setSoundFont( const std::filesystem::path & file )
{
    _midi.setSoundFont( file );
    if ( !isPlaying() ) {
        _pausedAt.reset(); // it cannot go on
    }
}

void MusicPlayer::setVolume( const int percent )
{
    _volume = percent;
    _midi.setVolume( percent );
    if ( _isDeviceOpen ) {
        Mix_VolumeMusic( static_cast<int>( volumeFactor( percent ) * MIX_MAX_VOLUME + 0.5F ) );
    }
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
        setVolume( _volume ); // opening resets it
    }
    if ( _recording == nullptr ) {
        _recording = Mix_LoadMUS_RW( SDL_RWFromConstMem( _data.bytes.data(), static_cast<int>( _data.bytes.size() ) ), 1 );
        if ( _recording == nullptr ) {
            fail();
        }
    }
}

void MusicPlayer::close()
{
    _midi.close();
    _pausedAt.reset();
    if ( _recording != nullptr ) {
        Mix_HaltMusic();
        Mix_FreeMusic( static_cast<Mix_Music *>( _recording ) );
        _recording = nullptr;
    }
    if ( _isDeviceOpen ) {
        Mix_CloseAudio();
        SDL_QuitSubSystem( SDL_INIT_AUDIO );
        _isDeviceOpen = false;
    }
}

void MusicPlayer::play( const double startSeconds )
{
    const bool goesOn = _pausedAt == startSeconds;
    _pausedAt.reset();
    if ( isMidi() ) {
        if ( goesOn ) {
            _midi.resume();
        }
        else {
            _midi.play( _data.bytes, startSeconds );
        }
        return;
    }
    if ( goesOn ) {
        Mix_ResumeMusic();
        return;
    }
    open();
    if ( Mix_PlayMusic( static_cast<Mix_Music *>( _recording ), 0 ) != 0 ) {
        fail();
    }
    if ( startSeconds > 0 ) {
        Mix_RewindMusic();
        if ( Mix_SetMusicPosition( startSeconds ) != 0 ) {
            fail();
        }
    }
}

void MusicPlayer::pause( const double seconds )
{
    if ( !isPlaying() || _pausedAt ) {
        return;
    }
    _pausedAt = seconds;
    if ( isMidi() ) {
        _midi.pause();
    }
    else {
        Mix_PauseMusic();
    }
}

bool MusicPlayer::isPlaying() const
{
    return isMidi() ? _midi.isPlaying() : _recording != nullptr && Mix_PlayingMusic() != 0;
}

double MusicPlayer::length() const
{
#if SDL_MIXER_VERSION_ATLEAST( 2, 6, 0 )
    if ( _recording != nullptr ) {
        const double seconds = Mix_MusicDuration( static_cast<Mix_Music *>( _recording ) );
        return seconds > 0 ? seconds : 0;
    }
#endif
    return 0;
}
