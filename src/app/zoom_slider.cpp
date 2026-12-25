#include "zoom_slider.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSlider>

#include "gallery.h"
#include "image_view.h"

namespace
{
    // One step of the slider, in percent. Single images only have whole multiples, to keep all pixels the same size.
    constexpr int galleryStep = 25;
    constexpr int viewStep = 100;
}

ZoomSlider::ZoomSlider( Gallery * gallery, ImageView * view, QWidget * parent )
    : QWidget( parent )
    , _gallery( gallery )
    , _view( view )
    , _slider( new QSlider( Qt::Horizontal ) )
    , _label( new QLabel )
{
    _slider->setFixedWidth( 180 );
    _slider->setPageStep( 1 );
    // Room for the longest text, so that the slider does not move while it is dragged.
    _label->setMinimumWidth( _label->fontMetrics().horizontalAdvance( "1600%" ) );
    _label->setAlignment( Qt::AlignRight | Qt::AlignVCenter );

    auto * layout = new QHBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addWidget( new QLabel( tr( "Zoom" ) ) );
    layout->addWidget( _slider );
    layout->addWidget( _label );

    connect( _slider, &QSlider::valueChanged, this, &ZoomSlider::applyValue );
    connect( _gallery, &Gallery::zoomStepRequested, this, [this]( const int step ) { _slider->setValue( _slider->value() + step ); } );
    connect( _view, &ImageView::zoomChanged, this, [this]( const int zoom ) {
        if ( !_controlsGallery ) {
            _slider->setValue( zoom );
        }
    } );

    control( true );
}

void ZoomSlider::control( const bool gallery )
{
    const QSignalBlocker blocker( _slider );
    _controlsGallery = gallery;
    _slider->setRange( gallery ? 2 : 1, 16 );
    _slider->setValue( gallery ? _gallery->zoom() / galleryStep : _view->zoom() );
    updateLabel();
}

void ZoomSlider::applyValue()
{
    if ( _controlsGallery ) {
        _gallery->setZoom( _slider->value() * galleryStep );
    }
    else {
        _view->setZoom( _slider->value() );
    }
    updateLabel();
}

void ZoomSlider::updateLabel()
{
    _label->setText( QString( "%1%" ).arg( _slider->value() * ( _controlsGallery ? galleryStep : viewStep ) ) );
}
