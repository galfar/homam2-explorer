#pragma once

#include <cstdint>

#include "h2core/game_data.h"

// Plays one sound at a time. Uses SDL, which the program needs anyway, rather than Qt Multimedia.
class SoundPlayer
{
public:
    SoundPlayer() = default;
    ~SoundPlayer();

    SoundPlayer( const SoundPlayer & ) = delete;
    SoundPlayer & operator=( const SoundPlayer & ) = delete;

    // Stops the previous sound and returns at once. Throws std::runtime_error if there is no usable audio device.
    void play( const h2::Sound & sound, double startSeconds = 0 );

    void stop();

    // In percent, for the next sound.
    void setVolume( int percent )
    {
        _volume = percent;
    }

    // Also frees the audio device. Some systems let only one player at a time have it.
    void close();

private:
    uint32_t _device = 0;
    uint32_t _sampleRate = 0;
    int _channels = 0;
    int _volume = 100;
};
