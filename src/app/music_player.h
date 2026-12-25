#pragma once

#include "h2core/media.h"

// Plays one piece of music at a time with SDL_mixer. On Windows, the system plays MIDI. Elsewhere this needs a sound font.
class MusicPlayer
{
public:
    MusicPlayer() = default;
    ~MusicPlayer();

    MusicPlayer( const MusicPlayer & ) = delete;
    MusicPlayer & operator=( const MusicPlayer & ) = delete;

    // Stops the previous music.
    void setMusic( h2::Music music );

    // Throws std::runtime_error if that fails. MIDI can only start at the beginning, or where it was paused.
    void play( double startSeconds );
    void pause();

    // False once the end is reached.
    bool isPlaying() const;

    // In seconds, once the music has started. 0 if unknown.
    double length() const;

    // Stops and frees the audio device. Some systems let only one player at a time have it.
    void close();

private:
    void open();

    h2::Music _data; // read while the music plays
    void * _music = nullptr; // a Mix_Music, which each version of SDL_mixer declares differently
    bool _isDeviceOpen = false;
};
