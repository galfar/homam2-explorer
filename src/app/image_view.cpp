#include "image_view.h"

#include <algorithm>
#include <cmath>

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPainter>
#include <QPixmap>
#include <QWheelEvent>

namespace
{
    constexpr int maximumZoom = 16;

    double factorOf( const int zoom )
    {
        return zoom >= 1 ? zoom : std::ldexp( 1.0, zoom - 1 );
    }

    QBrush checkerboard()
    {
        constexpr int square = 8;
        constexpr int gray_lighter = 210;
        constexpr int gray_darker = 170;

        QPixmap tile( 2 * square, 2 * square );
        tile.fill( QColor( gray_lighter, gray_lighter, gray_lighter ) );
        QPainter painter( &tile );
        painter.fillRect( 0, 0, square, square, QColor( gray_darker, gray_darker, gray_darker ) );
        painter.fillRect( square, square, square, square, QColor( gray_darker, gray_darker, gray_darker ) );
        return QBrush( tile );
    }
}

ImageView::ImageView( QWidget * parent )
    : QGraphicsView( parent )
{
    setScene( new QGraphicsScene( this ) );
    _item = scene()->addPixmap( {} );
    setDragMode( QGraphicsView::ScrollHandDrag );
    setTransformationAnchor( QGraphicsView::AnchorUnderMouse );
    setResizeAnchor( QGraphicsView::AnchorViewCenter );
    setBackground( {} );
}

void ImageView::setBackground( const QColor & color )
{
    setBackgroundBrush( color.isValid() ? QBrush( color ) : checkerboard() );
}

void ImageView::setImage( const QImage & image )
{
    showImageAt( image, {} );
    setArea( _item->boundingRect() );
}

void ImageView::showImageAt( const QImage & image, const QPoint & position )
{
    _item->setPixmap( QPixmap::fromImage( image ) );
    _item->setPos( position );
}

void ImageView::setArea( const QRectF & area )
{
    _area = area;
    setSceneRect( area );
    fit();
}

void ImageView::setZoom( const int zoom )
{
    setFitting( false );
    applyZoom( zoom );
}

void ImageView::setFitting( const bool fitting )
{
    if ( fitting == _isFitting ) {
        return;
    }
    _isFitting = fitting;
    fit();
    emit fittingChanged( fitting );
}

void ImageView::fit()
{
    if ( !_isFitting || _area.isEmpty() ) {
        return;
    }
    // Without scroll bars, which are not needed when everything fits.
    const QSize space = maximumViewportSize();
    int zoom = maximumZoom;
    while ( zoom > _minimumZoom && ( _area.width() * factorOf( zoom ) > space.width() || _area.height() * factorOf( zoom ) > space.height() ) ) {
        --zoom;
    }
    applyZoom( zoom );
}

void ImageView::applyZoom( const int zoom )
{
    const int limited = std::clamp( zoom, _minimumZoom, maximumZoom );
    if ( limited == _zoom ) {
        return;
    }
    _zoom = limited;
    setTransform( QTransform::fromScale( zoomFactor(), zoomFactor() ) );
    emit zoomChanged( _zoom );
}

void ImageView::setMinimumZoom( const int zoom )
{
    _minimumZoom = zoom;
    applyZoom( _zoom );
    fit();
}

double ImageView::zoomFactor() const
{
    return factorOf( _zoom );
}

void ImageView::drawBackground( QPainter * painter, const QRectF & )
{
    // The squares do not grow with the zoom, but they move with the image: scrolling moves what is already painted, and
    // only the rest is painted again.
    painter->save();
    painter->resetTransform();
    painter->setBrushOrigin( mapFromScene( 0, 0 ) );
    painter->fillRect( viewport()->rect(), backgroundBrush() );
    painter->restore();
}

void ImageView::resizeEvent( QResizeEvent * event )
{
    QGraphicsView::resizeEvent( event );
    fit();
}

void ImageView::wheelEvent( QWheelEvent * event )
{
    if ( !event->modifiers().testFlag( Qt::ControlModifier ) ) {
        QGraphicsView::wheelEvent( event );
        return;
    }
    if ( const int delta = event->angleDelta().y(); delta != 0 ) {
        setZoom( _zoom + ( delta > 0 ? 1 : -1 ) );
    }
    event->accept();
}
