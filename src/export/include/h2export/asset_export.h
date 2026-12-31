#pragma once

#include <filesystem>

#include "h2core/asset.h"
#include "h2core/image.h"
#include "h2core/sprite_cache.h"
#include "h2export/export_options.h"

namespace h2
{
    // Writes everything about an asset to a folder of its own inside 'dir', and returns that folder:
    // texts and properties (ID.json) and its pictures as PNG, one file for each animation step.
    std::filesystem::path exportAsset( SpriteCache & sprites, const Palette & palette, const Asset & asset, const std::filesystem::path & dir,
                                       const ExportOptions & options = {} );
}
