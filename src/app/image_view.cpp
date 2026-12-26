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
    setBackgroundBrush( checkerboard() );
}

void ImageView::setImage( const QImage & image )
{
    showImageAt( image, {} );
    setSceneRect( _item->boundingRect() );
}

void ImageView::showImageAt( const QImage & image, const QPoint & position )
{
    _item->setPixmap( QPixmap::fromImage( image ) );
    _item->setPos( position );
}

void ImageView::setZoom( const int zoom )
{
    const int limited = std::clamp( zoom, _minimumZoom, 16 );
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
    setZoom( _zoom );
}

double ImageView::zoomFactor() const
{
    return _zoom >= 1 ? _zoom : std::ldexp( 1.0, _zoom - 1 );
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
