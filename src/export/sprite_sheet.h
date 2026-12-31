#pragma once

#include <string>
#include <vector>

#include "h2core/image.h"
#include "h2export/export_options.h"
#include "json_writer.h"

namespace h2::detail
{
    struct SheetRect
    {
        int x = 0;
        int y = 0;
        int width = 0;
        int height = 0;
    };

    struct SheetFrame
    {
        SheetRect rect; // the whole cell
        int offsetX = 0; // where to draw it, like the offset of an image
        int offsetY = 0;
    };

    struct SpriteSheet
    {
        RgbaImage image; // empty if there are no pixels at all
        std::vector<SheetFrame> frames;

        // 0 if they differ.
        int cellWidth = 0;
        int cellHeight = 0;
        int columns = 0;
    };

    // Puts the images next to each other in rows, in their original order.
    SpriteSheet makeSpriteSheet( const std::vector<Image> & images, const Palette & palette, CellSize cells );

    // Adds the name of the sheet and where the frames are on it.
    void writeSpriteSheet( JsonWriter & json, const SpriteSheet & sheet, const std::string & file );
}
