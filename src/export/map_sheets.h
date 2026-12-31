#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "h2core/image.h"
#include "h2core/map.h"
#include "h2core/map_painter.h"
#include "h2export/export_options.h"
#include "sprite_sheet.h"

namespace h2::detail
{
    // The pictures of a map, put together into two large ones.
    struct MapSheets
    {
        std::string terrainFile;
        Image terrain; // rows of tiles without gaps
        int terrainColumns = 0;

        std::string spritesFile;
        Image sprites;
        std::vector<SheetRect> rects; // where each of MapScene::images is
    };

    MapSheets makeMapSheets( const MapScene & scene, const std::string & mapId, const ExportOptions & options );

    // Writes a map for the Tiled editor (https://www.mapeditor.org), version 1.9 or newer.
    void writeTiledMap( const std::filesystem::path & path, const Map & map, const MapScene & scene, const MapSheets & sheets );
}
