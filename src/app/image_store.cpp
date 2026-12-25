#include "image_store.h"

#include <algorithm>
#include <exception>

#include <QFileInfo>

namespace
{
    constexpr int cacheSizeKiB = 256 * 1024;

    QImage toQImage( const h2::RgbaImage & image )
    {
        // copy() because the QImage constructor only refers to the pixels.
        return image.pixels.empty() ? QImage{} : QImage( image.pixels.data(), image.width, image.height, image.width * 4, QImage::Format_RGBA8888 ).copy();
    }
}

ImageStore::ImageStore( const QString & gameDir )
    : _data( QFileInfo( gameDir ).filesystemFilePath() )
    , _palette( _data.palette() )
    , _cache( cacheSizeKiB )
{}

Frames ImageStore::convert( const std::vector<h2::Image> & images ) const
{
    Frames frames;
    frames.reserve( images.size() );
    for ( const h2::Image & image : images ) {
        frames.push_back( { toQImage( h2::toRgba( image, _palette ) ), { image.offsetX, image.offsetY } } );
    }
    return frames;
}

const ImageStore::Entry & ImageStore::entry( const QString & file )
{
    if ( const Entry * cached = _cache.object( file ) ) {
        return *cached;
    }

    auto frames = std::make_shared<Frames>();
    auto created = std::make_unique<Entry>();
    qsizetype bytes = 0;
    try {
        *frames = convert( _data.loadImages( file.toStdString() ) );
        for ( const Frame & frame : *frames ) {
            bytes += frame.image.sizeInBytes();
        }
    }
    catch ( const std::exception & error ) {
        created->error = QString::fromStdString( error.what() );
    }
    created->frames = std::move( frames );

    // QCache deletes an object right away if it is larger than the whole cache.
    const qsizetype cost = std::clamp<qsizetype>( bytes / 1024, 1, cacheSizeKiB );
    Entry * result = created.release();
    _cache.insert( file, result, cost );
    return *result;
}

std::shared_ptr<const Frames> ImageStore::load( const QString & file )
{
    return entry( file ).frames;
}

QString ImageStore::error( const QString & file )
{
    return entry( file ).error;
}

int representativeFrame( const Frames & frames )
{
    const auto area = []( const Frame & frame ) { return frame.image.width() * frame.image.height(); };

    std::vector<int> areas;
    for ( const Frame & frame : frames ) {
        if ( !frame.image.isNull() ) {
            areas.push_back( area( frame ) );
        }
    }
    if ( areas.empty() ) {
        return -1;
    }

    // The median, because a few frames can be much larger than the rest, such as long-range attacks.
    const auto middle = areas.begin() + static_cast<std::ptrdiff_t>( areas.size() / 2 );
    std::nth_element( areas.begin(), middle, areas.end() );
    const int typical = *middle;

    const auto it = std::find_if( frames.begin(), frames.end(), [&]( const Frame & frame ) { return area( frame ) * 2 >= typical; } );
    return static_cast<int>( it - frames.begin() );
}
