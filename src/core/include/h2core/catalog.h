#pragma once

#include <string>
#include <vector>

#include "h2core/game_data.h"

namespace h2
{
    struct ImageFile
    {
        std::string file; // for example "PHOENIX.ICN"
        std::string title; // for example "Phoenix"; the same as 'file' if nothing better is known
    };

    // Image files sorted into groups for browsing.
    struct ImageGroup
    {
        std::string title;
        std::vector<ImageGroup> groups;
        std::vector<ImageFile> files;
    };

    // Every ICN and BMP file.
    ImageGroup spriteCatalog( const GameData & data );

    // Every TIL file.
    ImageGroup tileCatalog( const GameData & data );
}
