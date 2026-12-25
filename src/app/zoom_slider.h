#pragma once

#include <QWidget>

class Gallery;
class ImageView;
class QLabel;
class QSlider;

// Controls the zoom of a gallery or of a view of single images, whichever is shown. Each keeps its own zoom.
class ZoomSlider : public QWidget
{
    Q_OBJECT

public:
    ZoomSlider( Gallery * gallery, ImageView * view, QWidget * parent = nullptr );

    void control( bool gallery );

private:
    void applyValue();
    void updateLabel();

    Gallery * _gallery;
    ImageView * _view;
    QSlider * _slider;
    QLabel * _label;
    bool _controlsGallery = true;
};
