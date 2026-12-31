#pragma once

#include <string>

namespace h2
{
    // How the frames are laid out on a sheet. With equal cells, the empty borders of the frames are cut off, and what the
    // frames show stays at the same place in each cell. So a program that knows nothing about their offsets can play them.
    enum class CellSize
    {
        Original, // each frame takes just its own size
        SameHeight,
        SameSize // a grid without gaps
    };

    struct ExportOptions
    {
        // Of the folder, and what the names of all files in it begin with, for example "Units - Knight - Archer". UTF-8, and
        // without anything that is not allowed in file names. If it is empty, they are named after the source.
        std::string name;

        CellSize cells = CellSize::Original;

        // Whether to write the images of a file as one sheet. Those of units always are.
        bool asSheet = false;
    };
}
