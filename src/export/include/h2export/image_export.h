#pragma once

#include <cstddef>
#include <filesystem>
#include <string>

#include "h2core/game_data.h"
#include "h2core/image.h"
#include "h2export/export_options.h"

namespace h2
{
    // Overwrites an existing file. Throws std::runtime_error if the image is empty or cannot be written.
    void writePng( const std::filesystem::path & path, const RgbaImage & image );

    // Opaque images keep their palette, which makes much smaller files.
    void writePng( const std::filesystem::path & path, const Image & image, const Palette & palette );

    // Writes every image of an ICN, TIL or BMP file as DIR/NAME/000.png, 001.png and so on.
    // Empty images are left out, but keep their number. As a sheet, they are all in DIR/NAME/NAME.png, and DIR/NAME/NAME.json
    // says where. Returns the number of images written.
    // With 'count', only that many images are written, beginning with 'first'.
    size_t exportImages( const GameData & data, const Palette & palette, const std::string & file, const std::filesystem::path & dir,
                         const ExportOptions & options = {}, size_t first = 0, size_t count = static_cast<size_t>( -1 ) );
}
