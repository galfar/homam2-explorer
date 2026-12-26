#pragma once

#include <string>
#include <vector>

#include "h2core/game_data.h"

namespace h2
{
    // Images of a file that belong together, such as all tiles of one kind of terrain.
    struct ImageRange
    {
        std::string title;
        int first = 0;
        int count = 0;
        int sample = 0; // a typical one
    };

    struct ImageFile
    {
        std::string file; // for example "PHOENIX.ICN"
        std::string title; // for example "Phoenix"; the same as 'file' if nothing better is known
        std::vector<ImageRange> ranges{}; // empty if the file is not divided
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
