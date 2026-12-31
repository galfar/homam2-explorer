// Compares sprite sheets with the images they are made of.

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "check.h"
#include "h2core/catalog.h"
#include "h2core/game_data.h"
#include "h2core/unit.h"
#include "sprite_sheet.h"

namespace
{
    using h2::CellSize;
    using h2::detail::SheetFrame;
    using h2::detail::SpriteSheet;

    size_t leftOut = 0; // pixels of the last sheet

    // Whether drawing the cells of the sheet at their offsets gives the same as drawing the images at theirs. Only a few pixels
    // of an image may be outside of its cell, and only if the cells are cropped.
    bool matches( const std::vector<h2::Image> & images, const h2::Palette & palette, const SpriteSheet & sheet, const bool isCropped = true )
    {
        if ( sheet.frames.size() != images.size() ) {
            return false;
        }
        const auto isVisible = []( const std::vector<uint8_t> & pixels, const size_t i ) { return pixels[i * 4 + 3] != 0; };
        size_t onSheet = 0;
        leftOut = 0;
        for ( size_t i = 0; i < images.size(); ++i ) {
            const h2::RgbaImage image = h2::toRgba( images[i], palette );
            const size_t before = leftOut;
            const SheetFrame & frame = sheet.frames[i];
            for ( int y = 0; y < image.height; ++y ) {
                for ( int x = 0; x < image.width; ++x ) {
                    const size_t from = static_cast<size_t>( y ) * static_cast<size_t>( image.width ) + static_cast<size_t>( x );
                    if ( !isVisible( image.pixels, from ) ) {
                        continue;
                    }
                    const int cellX = x + images[i].offsetX - frame.offsetX;
                    const int cellY = y + images[i].offsetY - frame.offsetY;
                    if ( cellX < 0 || cellY < 0 || cellX >= frame.rect.width || cellY >= frame.rect.height ) {
                        if ( !isCropped || ++leftOut - before > 16 ) {
                            return false;
                        }
                        continue;
                    }
                    const size_t to = static_cast<size_t>( frame.rect.y + cellY ) * static_cast<size_t>( sheet.image.width ) + static_cast<size_t>( frame.rect.x + cellX );
                    if ( !std::equal( image.pixels.begin() + static_cast<std::ptrdiff_t>( from * 4 ), image.pixels.begin() + static_cast<std::ptrdiff_t>( from * 4 + 4 ),
                                      sheet.image.pixels.begin() + static_cast<std::ptrdiff_t>( to * 4 ) ) ) {
                        return false;
                    }
                    ++onSheet;
                }
            }
        }
        // Nothing else is on the sheet, so nothing can overlap either.
        size_t all = 0;
        for ( size_t i = 0; i < sheet.image.pixels.size() / 4; ++i ) {
            all += isVisible( sheet.image.pixels, i ) ? 1 : 0;
        }
        return all == onSheet;
    }

    // Whether the cells have the same size, are in a grid, and have the object at the same place.
    bool isGrid( const SpriteSheet & sheet )
    {
        for ( size_t i = 0; i < sheet.frames.size(); ++i ) {
            const SheetFrame & frame = sheet.frames[i];
            const int number = static_cast<int>( i );
            if ( frame.rect.x != number % sheet.columns * sheet.cellWidth || frame.rect.y != number / sheet.columns * sheet.cellHeight
                 || frame.rect.width != sheet.cellWidth || frame.rect.height != sheet.cellHeight ) {
                return false;
            }
        }
        return true;
    }

    bool isAligned( const SpriteSheet & sheet )
    {
        return std::all_of( sheet.frames.begin(), sheet.frames.end(), [&sheet]( const SheetFrame & frame ) {
            return frame.offsetX == sheet.frames.front().offsetX && frame.offsetY == sheet.frames.front().offsetY;
        } );
    }

    h2::Image block( const int width, const int height, const int offsetX, const int offsetY, const int border = 0 )
    {
        h2::Image image;
        image.width = width + 2 * border;
        image.height = height + 2 * border;
        image.offsetX = offsetX - border;
        image.offsetY = offsetY - border;
        for ( int y = 0; y < image.height; ++y ) {
            for ( int x = 0; x < image.width; ++x ) {
                const bool isInside = x >= border && y >= border && x < width + border && y < height + border;
                image.pixels.push_back( static_cast<uint8_t>( x * 7 + y * 3 ) );
                image.transform.push_back( isInside ? 0 : 1 );
            }
        }
        return image;
    }

    void testBlocks()
    {
        h2::Palette palette;
        for ( size_t i = 0; i < palette.colors.size(); ++i ) {
            palette.colors[i].r = static_cast<uint8_t>( i );
        }
        palette.shades[1].a = 0; // the transparent one
        // The first one is not used, the second one is empty, and the fourth one has a wide empty border.
        const std::vector<h2::Image> images = { block( 1, 1, 500, 0 ), h2::Image{}, block( 10, 20, -5, -20 ), block( 14, 18, -3, -18, 100 ), block( 8, 21, -4, -20 ) };

        const SpriteSheet original = h2::detail::makeSpriteSheet( images, palette, CellSize::Original );
        CHECK( matches( images, palette, original, false ) );
        CHECK( original.frames[3].rect.width == 214 && original.frames[3].offsetX == -103 && original.cellHeight == 0 );

        const SpriteSheet rows = h2::detail::makeSpriteSheet( images, palette, CellSize::SameHeight );
        CHECK( matches( images, palette, rows ) );
        CHECK( rows.cellHeight == 21 && rows.cellWidth == 0 && rows.image.height == 21 );
        CHECK( rows.frames[0].rect.width == 0 && rows.frames[2].rect.width == 10 && rows.frames[3].rect.width == 14 && rows.frames[3].offsetY == -20 );

        const SpriteSheet grid = h2::detail::makeSpriteSheet( images, palette, CellSize::SameSize );
        CHECK( matches( images, palette, grid ) && isGrid( grid ) && isAligned( grid ) );
        CHECK( grid.cellWidth == 16 && grid.cellHeight == 21 && grid.columns == 5 && grid.image.width == 80 );

        // A speck far away does not count, but one nearby does, and so do specks if there is nothing else.
        h2::Image speck = block( 10, 10, 0, 0, 100 );
        speck.transform[3] = 0;
        speck.transform[static_cast<size_t>( 95 * speck.width + 105 )] = 0;
        const SpriteSheet clean = h2::detail::makeSpriteSheet( { speck }, palette, CellSize::SameSize );
        CHECK( matches( { speck }, palette, clean ) && leftOut == 1 && clean.cellWidth == 10 && clean.cellHeight == 15 );
        h2::Image dots = block( 100, 1, 0, 0 );
        std::fill( dots.transform.begin() + 1, dots.transform.end() - 1, uint8_t{ 1 } );
        const SpriteSheet dotted = h2::detail::makeSpriteSheet( { dots }, palette, CellSize::SameSize );
        CHECK( matches( { dots }, palette, dotted ) && leftOut == 0 && dotted.cellWidth == 100 );

        // Parts of a large picture do not get cells as large as the picture.
        const std::vector<h2::Image> parts = { block( 10, 10, 0, 0 ), block( 12, 8, 500, 300 ), block( 5, 5, 200, 400 ) };
        const SpriteSheet apart = h2::detail::makeSpriteSheet( parts, palette, CellSize::SameSize );
        CHECK( matches( parts, palette, apart ) && isGrid( apart ) && apart.cellWidth == 12 && apart.cellHeight == 10 );

        CHECK( h2::detail::makeSpriteSheet( {}, palette, CellSize::SameSize ).image.pixels.empty() );
        CHECK( h2::detail::makeSpriteSheet( { h2::Image{} }, palette, CellSize::SameSize ).image.pixels.empty() );
    }

    void listFiles( const h2::ImageGroup & group, std::vector<std::string> & files )
    {
        for ( const h2::ImageGroup & child : group.groups ) {
            listFiles( child, files );
        }
        for ( const h2::ImageFile & file : group.files ) {
            files.push_back( file.file );
        }
    }

    void testFile( const std::string & name, const std::vector<h2::Image> & images, const h2::Palette & palette, const bool isUnit )
    {
        for ( const CellSize cells : { CellSize::Original, CellSize::SameHeight, CellSize::SameSize } ) {
            const SpriteSheet sheet = h2::detail::makeSpriteSheet( images, palette, cells );
            const bool isRight = matches( images, palette, sheet, cells != CellSize::Original )
                                 && ( cells != CellSize::SameSize || sheet.image.pixels.empty() || ( isGrid( sheet ) && ( !isUnit || isAligned( sheet ) ) ) );
            if ( leftOut > 0 && cells == CellSize::SameSize ) {
                std::cout << name << ": " << leftOut << " pixels left out, cells of " << sheet.cellWidth << " x " << sheet.cellHeight << '\n';
            }
            // Programs often cannot load larger pictures.
            if ( !isRight || sheet.image.width > 8192 || sheet.image.height > 8192 ) {
                std::cerr << name << ": wrong sheet, " << sheet.image.width << " x " << sheet.image.height << '\n';
                ++failures;
            }
        }
    }
}

int main()
{
    testBlocks();

    const char * dir = std::getenv( "HOMM2_DIR" );
    if ( dir == nullptr || *dir == '\0' ) {
        std::cout << "HOMM2_DIR is not set, only the layout was tested\n";
        return failures == 0 ? 77 : 1;
    }

    try {
        const h2::GameData data( dir );
        for ( const h2::Unit & unit : h2::units() ) {
            testFile( unit.id, data.unitSprites( unit ), data.palette(), true );
        }
        std::vector<std::string> files;
        listFiles( h2::spriteCatalog( data ), files );
        listFiles( h2::tileCatalog( data ), files );
        for ( const std::string & file : files ) {
            testFile( file, data.loadImages( file ), data.palette(), false );
        }
        std::cout << files.size() << " files\n";
    }
    catch ( const std::exception & error ) {
        std::cerr << error.what() << '\n';
        return 1;
    }
    return failures == 0 ? 0 : 1;
}
