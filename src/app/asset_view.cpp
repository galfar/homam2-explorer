#include "asset_view.h"

#include <exception>
#include <string>
#include <variant>
#include <vector>

#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "image_store.h"
#include "image_view.h"

namespace
{
    QString valueText( const h2::Property & property )
    {
        if ( const int * number = std::get_if<int>( &property.value ) ) {
            return QString::number( *number );
        }
        if ( const std::string * text = std::get_if<std::string>( &property.value ) ) {
            return QString::fromStdString( *text );
        }
        QStringList parts;
        for ( const std::string & part : std::get<std::vector<std::string>>( property.value ) ) {
            parts << QString::fromStdString( part );
        }
        return parts.join( ", " );
    }

    // "small-icon" becomes "Small icon".
    QString pictureTitle( const h2::Picture & picture )
    {
        QString title = QString::fromStdString( picture.name ).replace( '-', ' ' );
        title[0] = title[0].toUpper();
        return title;
    }
}

AssetView::AssetView( QWidget * parent )
    : QWidget( parent )
    , _title( new QLabel )
    , _pictures( new QComboBox )
    , _image( new ImageView )
    , _error( new QLabel )
    , _description( new QLabel )
    , _properties( new QFormLayout )
{
    QFont titleFont = _title->font();
    titleFont.setPointSizeF( titleFont.pointSizeF() * 1.5 );
    titleFont.setBold( true );
    _title->setFont( titleFont );
    _title->setWordWrap( true );
    _image->setZoom( 3 );
    _error->setWordWrap( true );
    _error->hide();
    _description->setWordWrap( true );
    _description->setTextInteractionFlags( Qt::TextSelectableByMouse );
    _properties->setRowWrapPolicy( QFormLayout::WrapLongRows );
    _timer.setInterval( h2::animationStepMs );

    auto * left = new QVBoxLayout;
    left->addWidget( _error );
    left->addWidget( _image, 1 );

    auto * side = new QWidget;
    side->setFixedWidth( 300 );
    auto * right = new QVBoxLayout( side );
    right->setContentsMargins( 0, 0, 0, 0 );
    right->setSpacing( 12 );
    right->addWidget( _title );
    right->addWidget( _pictures );
    right->addWidget( _description );
    right->addLayout( _properties );
    right->addStretch();

    auto * layout = new QHBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addLayout( left, 1 );
    layout->addWidget( side );

    connect( _pictures, &QComboBox::currentIndexChanged, this, [this]() {
        _step = 0;
        showPicture();
        updateTimer();
    } );
    connect( &_timer, &QTimer::timeout, this, [this]() {
        ++_step;
        showPicture();
    } );
}

void AssetView::setAsset( ImageStore & store, const h2::Asset & asset )
{
    _store = &store;
    _asset = &asset;
    _step = 0;

    _title->setText( QString::fromStdString( asset.name ) );
    _description->setText( QString::fromStdString( asset.description ) );
    _description->setVisible( !asset.description.empty() );

    while ( _properties->rowCount() > 0 ) {
        _properties->removeRow( 0 );
    }
    for ( const h2::Property & property : asset.properties ) {
        auto * value = new QLabel( valueText( property ) );
        value->setWordWrap( true );
        value->setTextInteractionFlags( Qt::TextSelectableByMouse );
        _properties->addRow( QString::fromStdString( property.name ), value );
    }

    {
        const QSignalBlocker blocker( _pictures );
        _pictures->clear();
        for ( const h2::Picture & picture : asset.pictures ) {
            _pictures->addItem( pictureTitle( picture ) );
        }
        _pictures->setVisible( asset.pictures.size() > 1 );
    }
    showPicture();
    updateTimer();
}

void AssetView::clear()
{
    _store = nullptr;
    _asset = nullptr;
    _timer.stop();
}

void AssetView::showEvent( QShowEvent * event )
{
    QWidget::showEvent( event );
    updateTimer();
}

void AssetView::hideEvent( QHideEvent * event )
{
    QWidget::hideEvent( event );
    updateTimer();
}

void AssetView::showPicture()
{
    if ( _asset == nullptr || _pictures->currentIndex() < 0 ) {
        return;
    }
    QString error;
    QImage image;
    try {
        image = _store->draw( _asset->pictures[static_cast<size_t>( _pictures->currentIndex() )], _step );
    }
    catch ( const std::exception & exception ) {
        error = QString::fromStdString( exception.what() );
    }
    _image->setImage( image );
    _error->setText( error );
    _error->setVisible( !error.isEmpty() );
}

void AssetView::updateTimer()
{
    // Only pictures that move need the timer, and only while somebody can see them.
    const bool moves = _asset != nullptr && _pictures->currentIndex() >= 0
                       && h2::stepCount( _asset->pictures[static_cast<size_t>( _pictures->currentIndex() )] ) > 1;
    if ( !moves || !isVisible() ) {
        _timer.stop();
    }
    else if ( !_timer.isActive() ) {
        _timer.start();
    }
}
