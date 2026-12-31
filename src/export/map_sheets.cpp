#include "map_sheets.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "export_names.h"

namespace
{
    void copyInto( h2::Image & sheet, const h2::Image & image, const int left, const int top )
    {
        for ( int y = 0; y < image.height; ++y ) {
            const auto from = static_cast<std::ptrdiff_t>( y ) * image.width;
            const auto to = static_cast<std::ptrdiff_t>( top + y ) * sheet.width + left;
            std::copy_n( image.pixels.begin() + from, image.width, sheet.pixels.begin() + to );
            if ( !sheet.transform.empty() ) {
                std::copy_n( image.transform.begin() + from, image.width, sheet.transform.begin() + to );
            }
        }
    }
}

namespace h2::detail
{
    MapSheets makeMapSheets( const MapScene & scene, const std::string & mapId, const ExportOptions & options )
    {
        MapSheets sheets;
        sheets.terrainFile = exportFileName( options, mapId, "terrain", ".png" );
        sheets.terrainColumns = 24;
        const int terrainCount = static_cast<int>( scene.terrain.size() );
        sheets.terrain.width = sheets.terrainColumns * mapTileSize;
        sheets.terrain.height = ( terrainCount + sheets.terrainColumns - 1 ) / sheets.terrainColumns * mapTileSize;
        sheets.terrain.pixels.resize( static_cast<size_t>( sheets.terrain.width ) * static_cast<size_t>( sheets.terrain.height ) );
        for ( int i = 0; i < terrainCount; ++i ) {
            copyInto( sheets.terrain, scene.terrain[static_cast<size_t>( i )], i % sheets.terrainColumns * mapTileSize, i / sheets.terrainColumns * mapTileSize );
        }

        // Rows of sprites with about the same height. The gap keeps neighbors from shining through when a program scales them.
        constexpr int gap = 1;
        sheets.spritesFile = exportFileName( options, mapId, "sprites", ".png" );
        std::vector<size_t> order( scene.images.size() );
        std::iota( order.begin(), order.end(), size_t{ 0 } );
        std::stable_sort( order.begin(), order.end(), [&scene]( const size_t a, const size_t b ) { return scene.images[a].height > scene.images[b].height; } );
        int area = 0;
        int width = 256;
        for ( const Image & image : scene.images ) {
            area += ( image.width + gap ) * ( image.height + gap );
            width = std::max( width, image.width );
        }
        width = std::max( width, static_cast<int>( std::sqrt( area ) ) );

        sheets.rects.resize( scene.images.size() );
        int x = 0;
        int y = 0;
        int rowHeight = 1; // a map without any sprites still gets a valid picture
        for ( const size_t i : order ) {
            const Image & image = scene.images[i];
            if ( x > 0 && x + image.width > width ) {
                x = 0;
                y += rowHeight + gap;
                rowHeight = 1;
            }
            sheets.rects[i] = { x, y, image.width, image.height };
            x += image.width + gap;
            rowHeight = std::max( rowHeight, image.height );
        }
        sheets.sprites.width = width;
        sheets.sprites.height = y + rowHeight;
        sheets.sprites.pixels.resize( static_cast<size_t>( width ) * static_cast<size_t>( sheets.sprites.height ) );
        sheets.sprites.transform.resize( sheets.sprites.pixels.size(), 1 );
        for ( size_t i = 0; i < scene.images.size(); ++i ) {
            copyInto( sheets.sprites, scene.images[i], sheets.rects[i].x, sheets.rects[i].y );
        }
        return sheets;
    }
}
