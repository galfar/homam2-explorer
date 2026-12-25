#pragma once

#include <filesystem>

#include "h2core/game_data.h"
#include "h2core/image.h"
#include "h2core/unit.h"

namespace h2
{
    // Overwrites an existing file. Throws std::runtime_error if it cannot be written.
    void writeWav( const std::filesystem::path & path, const Sound & sound );

    // Writes everything about a unit to a folder of its own inside 'dir', and returns that folder:
    // all sprites on one sheet (ID.png), stats and animations (ID.json), and the sounds as WAV files.
    // The folder is named after the unit's ID, with "-fheroes2" added for that variant.
    std::filesystem::path exportUnit( const GameData & data, const Palette & palette, const Unit & unit, Variant variant, const std::filesystem::path & dir );
}
