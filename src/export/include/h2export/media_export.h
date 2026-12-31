#pragma once

#include <cstdint>
#include <filesystem>
#include <vector>

#include "h2core/media.h"
#include "h2export/export_options.h"

namespace h2
{
    // A complete WAV file.
    std::vector<uint8_t> toWav( const Sound & sound );

    void writeWav( const std::filesystem::path & path, const Sound & sound );

    // Writes an AVI file without any loss of quality: the pictures are compressed as ZMBV, a format made for screen
    // recordings with a palette, and the sound is not compressed. FFmpeg, VLC and mpv can play it.
    // 'video' is at its last frame afterwards. Throws std::runtime_error if it is damaged or the file cannot be written.
    void writeAvi( const std::filesystem::path & path, Video & video );

    // Saves a file in a common format inside 'dir' and returns its path: sounds as WAV, videos as AVI, and music as MIDI
    // or, if it is a recording, as it is.
    std::filesystem::path exportMedia( const MediaFile & file, const std::filesystem::path & dir, const ExportOptions & options = {} );
}
