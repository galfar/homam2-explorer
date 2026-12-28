#include "media_picture.h"

#include <algorithm>
#include <cstdlib>
#include <exception>
#include <vector>

#include <QPainter>

#include "file_cache.h"
#include "image_store.h"
#include "problem_log.h"
#include "timing.h"

namespace
{
    // Readable on light and dark backgrounds.
    const QColor waveColor( 64, 128, 208 );

    constexpr QSize thumbnailSize( 128, 64 );

    // From 0 to 1.
    double loudness( const h2::Sound & sound, const size_t offset )
    {
        if ( sound.bitsPerSample == 16 ) {
            const auto value = static_cast<int16_t>( sound.samples[offset] | sound.samples[offset + 1] << 8 );
            return std::abs( value / 32768.0 );
        }
        return std::abs( ( sound.samples[offset] - 128 ) / 128.0 );
    }

    QImage makePicture( const h2::MediaFile & file )
    {
        const StepTiming timing( "Draw the picture of " + QString::fromStdString( file.file ) );
        switch ( file.kind ) {
        case h2::MediaKind::Sound:
            return drawWaveform( h2::loadSound( file ), thumbnailSize );
        case h2::MediaKind::Music:
            return drawNote( 64 );
        case h2::MediaKind::Video: {
            const std::vector<uint8_t> bytes = h2::readMedia( file );
            h2::Video video( bytes, false );
            if ( video.isSoundOnly() ) {
                return drawWaveform( h2::Video( bytes ).sound(), thumbnailSize );
            }
            // Many videos start with a black picture.
            video.seek( std::min( video.frameCount() / 4, 20 ) );
            return opaqueImage( video.image(), video.palette() ).convertToFormat( QImage::Format_RGB32 ).scaled( 160, 120, Qt::KeepAspectRatio, Qt::SmoothTransformation );
        }
        }
        return {};
    }
}

QImage drawWaveform( const h2::Sound & sound, const QSize & size )
{
    QImage image( size, QImage::Format_ARGB32_Premultiplied );
    image.fill( Qt::transparent );
    QPainter painter( &image );
    painter.setPen( waveColor );

    const size_t blockCount = sound.samples.size() / sound.blockSize();
    const auto width = static_cast<size_t>( size.width() );
    const int middle = size.height() / 2;
    for ( size_t x = 0; x < width; ++x ) {
        double loudest = 0;
        for ( size_t block = blockCount * x / width; block < blockCount * ( x + 1 ) / width; ++block ) {
            loudest = std::max( loudest, loudness( sound, block * sound.blockSize() ) );
        }
        const int height = static_cast<int>( loudest * ( middle - 1 ) );
        painter.drawLine( static_cast<int>( x ), middle - height, static_cast<int>( x ), middle + height );
    }
    return image;
}

QImage drawNote( const int size )
{
    QImage image( size, size, QImage::Format_ARGB32_Premultiplied );
    image.fill( Qt::transparent );
    QPainter painter( &image );
    painter.setRenderHint( QPainter::Antialiasing );
    painter.scale( size / 64.0, size / 64.0 );
    painter.setPen( Qt::NoPen );
    painter.setBrush( waveColor );
    // Two heads, two stems and the beam that connects them.
    painter.drawEllipse( QRectF( 8, 42, 16, 12 ) );
    painter.drawEllipse( QRectF( 38, 36, 16, 12 ) );
    painter.drawRect( QRectF( 21, 16, 3, 32 ) );
    painter.drawRect( QRectF( 51, 10, 3, 32 ) );
    painter.drawPolygon( QPolygonF( { { 21, 16 }, { 54, 10 }, { 54, 18 }, { 21, 24 } } ) );
    return image;
}

std::function<QImage()> mediaPictureLoader( const h2::MediaFile & file, FileCache * cache )
{
    return [file, cache, isMade = false, image = QImage{}]() mutable {
        if ( !isMade ) {
            isMade = true;
            try {
                const auto make = [&file]() { return makePicture( file ); };
                // All music has the same picture. The files in an archive or CD image begin at different places.
                image = file.kind == h2::MediaKind::Music ? make() : cache->picture( file.path, static_cast<qint64>( file.offset ), make );
            }
            catch ( const std::exception & error ) {
                // The reason is shown when the file is opened.
                logProblem( QString::fromStdString( file.title ), error );
            }
        }
        return image;
    };
}
