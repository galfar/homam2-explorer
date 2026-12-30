#pragma once

#include <filesystem>
#include <optional>

#include "h2core/media.h"
#include "midi_player.h"

// Plays one piece of music at a time: recordings with SDL_mixer, MIDI with FluidSynth.
class MusicPlayer
{
public:
    MusicPlayer() = default;
    ~MusicPlayer();

    MusicPlayer( const MusicPlayer & ) = delete;
    MusicPlayer & operator=( const MusicPlayer & ) = delete;

    // Stops the previous music.
    void setMusic( h2::Music music );

    bool isMidi() const;

    // The instruments for MIDI. Stops MIDI that is playing, if this changes something.
    void setSoundFont( const std::filesystem::path & file );

    // In percent, also for what plays now.
    void setVolume( int percent );

    // Throws std::runtime_error if that fails.
    void play( double startSeconds );

    // 'seconds' is where the listener is now. Playing from there goes on without a gap.
    void pause( double seconds );

    // False once the end is reached.
    bool isPlaying() const;

    // In seconds, once a recording has started. 0 if unknown.
    double length() const;

    // Stops and frees the audio device. Some systems let only one player at a time have it.
    void close();

private:
    void open();

    h2::Music _data; // read while the music plays
    MidiPlayer _midi;
    int _volume = 100;
    std::optional<double> _pausedAt;
    void * _recording = nullptr; // a Mix_Music, which each version of SDL_mixer declares differently
    bool _isDeviceOpen = false; // for recordings
};
