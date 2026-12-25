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

    // Screen pixels per image pixel, from 1 to 16.
    void setZoom( int zoom );

signals:
    void zoomChanged( int zoom );

protected:
    void wheelEvent( QWheelEvent * event ) override;

private:
    QGraphicsPixmapItem * _item;
    int _zoom = 1;
};
