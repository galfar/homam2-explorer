#pragma once

#include <stdexcept>
#include <vector>

#include "h2core/asset.h"
#include "h2core/image.h"

namespace h2::detail
{
    enum class Pixels
    {
        All,
        WithoutShadow,
        OnlyShadow
    };

    struct Rect
    {
        int left = 0;
        int top = 0;
        int right = 0; // exclusive
        int bottom = 0;
    };

    // Draws an image onto another one, cutting off what does not fit.
    void draw( const Image & source, Image & target, int x, int y, bool mirrored = false, Pixels pixels = Pixels::All );

    // The same, but only changes the pixels of the target that are inside of 'clip'.
    void draw( const Image & source, Image & target, int x, int y, bool mirrored, Pixels pixels, const Rect & clip );

    // The area that an image covers when it is drawn as this part.
    Rect placement( const PicturePart & part, const Image & image );

    class MissingFrame : public std::runtime_error
    {
    public:
        using std::runtime_error::runtime_error;
    };

    // The images to draw for a part at an animation step, from the contents of its file.
    // Throws MissingFrame if one does not exist.
    std::vector<const Image *> imagesOf( const PicturePart & part, const std::vector<Image> & frames, int step );
}
