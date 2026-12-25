#pragma once

#include <cstdint>
#include <vector>

#include "h2core/image.h"

namespace fheroes2
{
    class Image;
}

// Decoders for the contents of image files. All throw std::runtime_error if the data is damaged.
namespace h2::detail
{
    Image convertImage( const fheroes2::Image & source, int offsetX, int offsetY );

    std::vector<Image> decodeIcn( const std::vector<uint8_t> & bytes );
    std::vector<Image> decodeTil( const std::vector<uint8_t> & bytes );
    std::vector<Image> decodeBmp( const std::vector<uint8_t> & bytes );

    Palette decodePalette( const std::vector<uint8_t> & bytes );
}
