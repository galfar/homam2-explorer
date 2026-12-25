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
    void play( const h2::Sound & sound );

private:
    void close();

    uint32_t _device = 0;
    uint32_t _sampleRate = 0;
};
