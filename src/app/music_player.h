#pragma once

#include <filesystem>
#include <string>

#include "h2core/media.h"

// Plays one piece of music at a time with SDL_mixer. MIDI needs a SoundFont. Without one, Windows plays it, and SDL_mixer
// looks for the one of the system elsewhere.
class MusicPlayer
{
public:
    MusicPlayer() = default;
    ~MusicPlayer();

    MusicPlayer( const MusicPlayer & ) = delete;
    MusicPlayer & operator=( const MusicPlayer & ) = delete;

    // Stops the previous music.
    void setMusic( h2::Music music );

    // For MIDI, empty for the default. Stops MIDI that is playing, if this changes something.
    void setSoundFont( const std::filesystem::path & file );

    bool isMidi() const;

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
    std::string _soundFont; // path in UTF-8
    void * _music = nullptr; // a Mix_Music, which each version of SDL_mixer declares differently
    bool _isDeviceOpen = false;
};
