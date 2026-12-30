#pragma once

#include <QColor>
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

    // For animations: draws the image at a position in the scene and leaves setArea() to the caller.
    void showImageAt( const QImage & image, const QPoint & position );

    // The part of the scene that can be scrolled to, and that has to fit.
    void setArea( const QRectF & area );

    int zoom() const
    {
        return _zoom;
    }

    // Screen pixels per image pixel, up to 16. Each step below 1 halves the size: 0 is 50 %, -1 is 25 % and so on.
    // Ends fitting.
    void setZoom( int zoom );

    int minimumZoom() const
    {
        return _minimumZoom;
    }

    // 1 unless changed, because small images are unreadable when they are shrunk.
    void setMinimumZoom( int zoom );

    bool isFitting() const
    {
        return _isFitting;
    }

    // Keeps the largest zoom at which everything is visible, also when the image or the size of the view changes.
    // It is one of the usual steps, so pixels stay even. What is too big for the smallest one still has to be scrolled.
    void setFitting( bool fitting );

    // Behind and around the image, a checkerboard if the color is invalid.
    void setBackground( const QColor & color );

    // The zoom as a scale, for example 0.5 for 50 %.
    double zoomFactor() const;

signals:
    void zoomChanged( int zoom );
    void fittingChanged( bool fitting );

protected:
    void drawBackground( QPainter * painter, const QRectF & rect ) override;
    void resizeEvent( QResizeEvent * event ) override;
    void wheelEvent( QWheelEvent * event ) override;

private:
    void applyZoom( int zoom );
    void fit();

    QGraphicsPixmapItem * _item;
    QRectF _area;
    int _zoom = 1;
    int _minimumZoom = 1;
    bool _isFitting = false;
};
