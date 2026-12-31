#include "sprite_sheet.h"

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdint>
#include <utility>

namespace
{
    struct Box
    {
        int left = INT_MAX;
        int top = INT_MAX;
        int right = INT_MIN;
        int bottom = INT_MIN;

        bool isEmpty() const
        {
            return left >= right || top >= bottom;
        }

        int width() const
        {
            return isEmpty() ? 0 : right - left;
        }

        int height() const
        {
            return isEmpty() ? 0 : bottom - top;
        }

        bool contains( const Box & other ) const
        {
            return other.left >= left && other.top >= top && other.right <= right && other.bottom <= bottom;
        }

        void add( const Box & other )
        {
            left = std::min( left, other.left );
            top = std::min( top, other.top );
            right = std::max( right, other.right );
            bottom = std::max( bottom, other.bottom );
        }
    };

    // Where something begins and ends, by the number of visible pixels in each row or column. Leaves out tiny specks that are far
    // away from everything else: the original pictures have a few by mistake, such as the dying Elf.
    std::pair<int, int> visibleRange( const std::vector<int> & counts )
    {
        constexpr int minimumDistance = 32;
        constexpr int maximumSpeck = 8;

        struct Part
        {
            int begin = 0;
            int end = 0;
            int pixels = 0;
        };
        std::vector<Part> parts;
        for ( int i = 0; i < static_cast<int>( counts.size() ); ++i ) {
            const int count = counts[static_cast<size_t>( i )];
            if ( count == 0 ) {
                continue;
            }
            if ( parts.empty() || i - parts.back().end >= minimumDistance ) {
                parts.push_back( { i, i, 0 } );
            }
            parts.back().end = i + 1;
            parts.back().pixels += count;
        }
        if ( parts.empty() ) {
            return {};
        }
        const auto isLarge = []( const Part & part ) { return part.pixels > maximumSpeck; };
        const auto first = std::find_if( parts.begin(), parts.end(), isLarge );
        const auto last = std::find_if( parts.rbegin(), parts.rend(), isLarge );
        if ( first == parts.end() ) {
            return { parts.front().begin, parts.back().end }; // there is nothing else
        }
        return { first->begin, last->end };
    }

    // The part of the image that is not transparent, relative to the position of its object.
    Box visiblePart( const h2::Image & image )
    {
        const auto isVisible = [&image]( const int x, const int y ) {
            return image.transform.empty() || image.transform[static_cast<size_t>( y ) * static_cast<size_t>( image.width ) + static_cast<size_t>( x )] != 1;
        };
        std::vector<int> rows( static_cast<size_t>( image.height ) );
        for ( int y = 0; y < image.height; ++y ) {
            for ( int x = 0; x < image.width; ++x ) {
                rows[static_cast<size_t>( y )] += isVisible( x, y ) ? 1 : 0;
            }
        }
        const auto [top, bottom] = visibleRange( rows );
        std::vector<int> columns( static_cast<size_t>( image.width ) );
        for ( int y = top; y < bottom; ++y ) {
            for ( int x = 0; x < image.width; ++x ) {
                columns[static_cast<size_t>( x )] += isVisible( x, y ) ? 1 : 0;
            }
        }
        const auto [left, right] = visibleRange( columns );
        if ( left == right ) {
            return {};
        }
        return { left + image.offsetX, top + image.offsetY, right + image.offsetX, bottom + image.offsetY };
    }

    // What each cell shows, relative to the position of the object.
    std::vector<Box> cellsOf( const std::vector<h2::Image> & images, const h2::CellSize size )
    {
        std::vector<Box> cells;
        if ( size == h2::CellSize::Original ) {
            for ( const h2::Image & image : images ) {
                cells.push_back( { image.offsetX, image.offsetY, image.offsetX + image.width, image.offsetY + image.height } );
            }
            return cells;
        }

        Box all;
        int width = 0;
        int height = 0;
        // The first one comes last, see below.
        cells.resize( images.size() );
        for ( size_t i = images.size(); i-- > 0; ) {
            Box part = visiblePart( images[i] );
            // The first image of units is a single pixel that is not used. For some, it is far away from all the others.
            if ( i == 0 && images.size() > 1 && images[i].width == 1 && images[i].height == 1 && !all.contains( part ) ) {
                part = {};
            }
            cells[i] = part;
            all.add( part );
            width = std::max( width, part.width() );
            height = std::max( height, part.height() );
        }
        // Some files have the parts of a large picture, such as the buildings of a castle. Their offsets are far apart and would make
        // the cells huge, so each part starts at the top left corner of its cell. For animations, the factor is always below 3.
        const bool isAligned = static_cast<int64_t>( all.width() ) * all.height() <= static_cast<int64_t>( 3 ) * width * height;
        for ( Box & cell : cells ) {
            if ( cell.isEmpty() ) {
                cell = isAligned ? Box{ all.left, all.top, all.left, all.top } : Box{ 0, 0, 0, 0 };
            }
            if ( isAligned ) {
                cell.top = all.top;
                cell.bottom = all.bottom;
            }
            else {
                cell.bottom = cell.top + height;
            }
            if ( size == h2::CellSize::SameSize ) {
                cell.left = isAligned ? all.left : cell.left;
                cell.right = cell.left + ( isAligned ? all.width() : width );
            }
        }
        return cells;
    }
}

namespace h2::detail
{
    SpriteSheet makeSpriteSheet( const std::vector<Image> & images, const Palette & palette, const CellSize cells )
    {
        // Keeps neighbors from bleeding into each other when the sheet is scaled. Programs that need equal cells usually do not
        // expect gaps between them.
        const int gapX = cells == CellSize::SameSize ? 0 : 1;
        const int gapY = cells == CellSize::Original ? 1 : 0;

        const std::vector<Box> boxes = cellsOf( images, cells );
        int maxWidth = 1024;
        double area = 0;
        for ( const Box & box : boxes ) {
            maxWidth = std::max( maxWidth, box.width() );
            area += static_cast<double>( box.width() ) * box.height();
        }
        // Large ones become about square.
        maxWidth = std::max( maxWidth, static_cast<int>( std::sqrt( area ) ) );

        SpriteSheet sheet;
        int x = 0;
        int y = 0;
        int rowHeight = 0;
        for ( const Box & box : boxes ) {
            if ( x + box.width() > maxWidth ) {
                x = 0;
                y += rowHeight + gapY;
                rowHeight = 0;
            }
            sheet.frames.push_back( { { x, y, box.width(), box.height() }, box.left, box.top } );
            sheet.image.width = std::max( sheet.image.width, x + box.width() );
            sheet.image.height = std::max( sheet.image.height, y + box.height() );
            x += box.width() + gapX;
            rowHeight = std::max( rowHeight, box.height() );
        }
        if ( cells != CellSize::Original ) {
            for ( const Box & box : boxes ) {
                sheet.cellHeight = std::max( sheet.cellHeight, box.height() );
            }
            if ( cells == CellSize::SameSize && sheet.image.width > 0 ) {
                sheet.cellWidth = boxes.front().width();
                sheet.columns = sheet.image.width / sheet.cellWidth;
            }
        }

        const size_t sheetRow = static_cast<size_t>( sheet.image.width ) * 4;
        sheet.image.pixels.resize( sheetRow * static_cast<size_t>( sheet.image.height ) );
        for ( size_t i = 0; i < images.size(); ++i ) {
            const RgbaImage image = toRgba( images[i], palette );
            const SheetFrame & frame = sheet.frames[i];
            // Only transparent pixels and specks can be outside of the cell.
            const int left = std::max( 0, frame.offsetX - images[i].offsetX );
            const int right = std::min( image.width, frame.offsetX + frame.rect.width - images[i].offsetX );
            const int top = std::max( 0, frame.offsetY - images[i].offsetY );
            const int bottom = std::min( image.height, frame.offsetY + frame.rect.height - images[i].offsetY );
            for ( int row = top; row < bottom && left < right; ++row ) {
                const auto source = image.pixels.begin() + ( static_cast<std::ptrdiff_t>( row ) * image.width + left ) * 4;
                const auto target = static_cast<std::ptrdiff_t>( frame.rect.y + images[i].offsetY + row - frame.offsetY ) * sheet.image.width
                                    + ( frame.rect.x + images[i].offsetX + left - frame.offsetX );
                std::copy( source, source + static_cast<std::ptrdiff_t>( right - left ) * 4, sheet.image.pixels.begin() + target * 4 );
            }
        }
        return sheet;
    }

    void writeSpriteSheet( JsonWriter & json, const SpriteSheet & sheet, const std::string & file )
    {
        json.value( "sheet", file );
        if ( sheet.cellWidth > 0 ) {
            json.value( "cell", std::vector<int>{ sheet.cellWidth, sheet.cellHeight } );
            json.value( "columns", sheet.columns );
        }
        else if ( sheet.cellHeight > 0 ) {
            json.value( "rowHeight", sheet.cellHeight );
        }
        json.beginArray( "frames" );
        for ( const SheetFrame & frame : sheet.frames ) {
            json.beginObject();
            json.value( "rect", std::vector<int>{ frame.rect.x, frame.rect.y, frame.rect.width, frame.rect.height } );
            json.value( "offset", std::vector<int>{ frame.offsetX, frame.offsetY } );
            json.endObject();
        }
        json.endArray();
    }
}
