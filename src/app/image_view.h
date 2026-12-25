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

    void setImage( const QImage & image );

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
