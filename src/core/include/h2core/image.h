#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace h2
{
    // An image as stored in the game: palette indices plus an optional transform value per pixel.
    struct Image
    {
        int width = 0;
        int height = 0;

        // Where to draw the image relative to the position of the object it belongs to.
        int offsetX = 0;
        int offsetY = 0;

        std::vector<uint8_t> pixels;

        // 0 draws the pixel, 1 is transparent, 2 and more shade whatever lies below (mostly shadows).
        // Empty if the image is fully opaque.
        std::vector<uint8_t> transform;
    };

    inline bool operator==( const Image & a, const Image & b )
    {
        return a.width == b.width && a.height == b.height && a.offsetX == b.offsetX && a.offsetY == b.offsetY && a.pixels == b.pixels
               && a.transform == b.transform;
    }

    struct Color
    {
        uint8_t r = 0;
        uint8_t g = 0;
        uint8_t b = 0;
        uint8_t a = 255;
    };

    struct Palette
    {
        std::array<Color, 256> colors;

        // Translucent colors that approximate the shading transforms 2 to 15.
        std::array<Color, 16> shades;
    };

    struct RgbaImage
    {
        int width = 0;
        int height = 0;
        std::vector<uint8_t> pixels; // 4 bytes per pixel in RGBA order, alpha not premultiplied
    };

    RgbaImage toRgba( const Image & image, const Palette & palette );
}
