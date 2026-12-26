#pragma once

#include <QGraphicsView>
#include <QImage>

class QGraphicsPixmapItem;

// Shows one image with zooming (Ctrl + mouse wheel) and dragging.
class ImageView : public QGraphicsView
{
    Q_OBJECT

public:
    explicit ImageView( QWidget * parent = nullptr );

    // Shows an image on its own, centered.
    void setImage( const QImage & image );

    // For animations: draws the image at a position in the scene and leaves setSceneRect() to the caller.
    void showImageAt( const QImage & image, const QPoint & position );

    int zoom() const
    {
        return _zoom;
    }

    // Screen pixels per image pixel, up to 16. Each step below 1 halves the size: 0 is 50 %, -1 is 25 % and so on.
    void setZoom( int zoom );

    int minimumZoom() const
    {
        return _minimumZoom;
    }

    // 1 unless changed, because small images are unreadable when they are shrunk.
    void setMinimumZoom( int zoom );

    // The zoom as a scale, for example 0.5 for 50 %.
    double zoomFactor() const;

signals:
    void zoomChanged( int zoom );

protected:
    void drawBackground( QPainter * painter, const QRectF & rect ) override;
    void wheelEvent( QWheelEvent * event ) override;

private:
    QGraphicsPixmapItem * _item;
    int _zoom = 1;
    int _minimumZoom = 1;
};
