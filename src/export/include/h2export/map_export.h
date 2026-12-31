#pragma once

#include <filesystem>

#include "h2core/image.h"
#include "h2core/map.h"
#include "h2core/sprite_cache.h"
#include "h2export/export_options.h"

namespace h2
{
    // Writes a map to a folder of its own inside 'dir', and returns that folder: a picture of the whole map (ID.png),
    // a small one with a pixel for each tile (ID-overview.png), and its texts, rules and objects (ID.json).
    // The JSON file also has all that is needed to draw the map from the pictures in ID-terrain.png and ID-sprites.png.
    // ID.tmj has the same for the Tiled editor.
    std::filesystem::path exportMap( SpriteCache & sprites, const Palette & palette, const Map & map, const std::filesystem::path & dir,
                                     const ExportOptions & options = {} );
}
