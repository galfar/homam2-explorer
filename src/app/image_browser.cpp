#include "image_browser.h"

#include <exception>
#include <functional>

#include <QApplication>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressDialog>
#include <QSignalBlocker>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "gallery.h"
#include "h2export/image_export.h"
#include "image_store.h"
#include "image_view.h"

namespace
{
    // Item types. Data: file name, and for frames also the frame number.
    enum ItemType
    {
        GroupItem = QTreeWidgetItem::UserType,
        FileItem,
        FrameItem
    };

    // One step of the zoom slider, in percent. Single images only have whole multiples, to keep all pixels the same size.
    constexpr int galleryZoomStep = 25;
    constexpr int viewZoomStep = 100;

    constexpr int fileRole = Qt::UserRole;
    constexpr int frameRole = Qt::UserRole + 1;

    QString fileOf( const QTreeWidgetItem * item )
    {
        return item->data( 0, fileRole ).toString();
    }

    std::vector<QString> filesIn( const QTreeWidgetItem * item )
    {
        if ( item->type() != GroupItem ) {
            return { fileOf( item ) };
        }
        std::vector<QString> files;
        for ( int i = 0; i < item->childCount(); ++i ) {
            const std::vector<QString> inner = filesIn( item->child( i ) );
            files.insert( files.end(), inner.begin(), inner.end() );
        }
        return files;
    }
}

ImageBrowser::ImageBrowser( QWidget * parent )
    : QWidget( parent )
    , _filter( new QLineEdit )
    , _tree( new QTreeWidget )
    , _stack( new QStackedWidget )
    , _gallery( new Gallery )
    , _view( new ImageView )
    , _info( new QLabel )
    , _zoom( new QSlider( Qt::Horizontal ) )
    , _zoomLabel( new QLabel )
{
    _filter->setPlaceholderText( tr( "Filter" ) );
    _filter->setClearButtonEnabled( true );
    _tree->setHeaderHidden( true );
    _stack->addWidget( _gallery );
    _stack->addWidget( _view );
    _info->setTextInteractionFlags( Qt::TextSelectableByMouse );
    _zoom->setFixedWidth( 180 );
    _zoom->setPageStep( 1 );
    // Room for the longest text, so that the slider does not move while it is dragged.
    _zoomLabel->setMinimumWidth( _zoomLabel->fontMetrics().horizontalAdvance( "1600%" ) );
    _zoomLabel->setAlignment( Qt::AlignRight | Qt::AlignVCenter );

    auto * left = new QWidget;
    auto * leftLayout = new QVBoxLayout( left );
    leftLayout->setContentsMargins( 0, 0, 0, 0 );
    leftLayout->addWidget( _filter );
    leftLayout->addWidget( _tree );

    auto * bottom = new QHBoxLayout;
    bottom->addWidget( _info, 1 );
    bottom->addWidget( new QLabel( tr( "Zoom" ) ) );
    bottom->addWidget( _zoom );
    bottom->addWidget( _zoomLabel );

    auto * right = new QWidget;
    auto * rightLayout = new QVBoxLayout( right );
    rightLayout->setContentsMargins( 0, 0, 0, 0 );
    rightLayout->addWidget( _stack, 1 );
    rightLayout->addLayout( bottom );

    auto * splitter = new QSplitter;
    splitter->addWidget( left );
    splitter->addWidget( right );
    splitter->setStretchFactor( 1, 1 );
    splitter->setSizes( { 280, 900 } );

    auto * layout = new QVBoxLayout( this );
    layout->addWidget( splitter );

    connect( _tree, &QTreeWidget::currentItemChanged, this, [this]( QTreeWidgetItem * item ) { showItem( item ); } );
    connect( _tree, &QTreeWidget::itemExpanded, this, &ImageBrowser::addFrames );
    connect( _filter, &QLineEdit::textChanged, this, &ImageBrowser::applyFilter );
    connect( _gallery, &Gallery::activated, this, [this]( const QModelIndex & index ) { openGalleryItem( index.row() ); } );
    connect( _zoom, &QSlider::valueChanged, this, &ImageBrowser::zoomSliderMoved );
    connect( _gallery, &Gallery::zoomStepRequested, this, [this]( const int step ) { _zoom->setValue( _zoom->value() + step ); } );
    connect( _view, &ImageView::zoomChanged, this, [this]( const int zoom ) {
        if ( _stack->currentWidget() == _view ) {
            _zoom->setValue( zoom );
        }
    } );

    _view->setZoom( 2 );
    showGallery( true );
}

void ImageBrowser::setContents( ImageStore * store, const h2::ImageGroup & catalog )
{
    _tree->clear();
    _filter->clear();
    _store = store;
    _gallery->setStore( store );
    addGroup( nullptr, catalog );
    if ( _tree->topLevelItemCount() > 0 ) {
        _tree->topLevelItem( 0 )->setExpanded( true );
        _tree->setCurrentItem( _tree->topLevelItem( 0 ) );
    }
}

void ImageBrowser::addGroup( QTreeWidgetItem * parent, const h2::ImageGroup & group )
{
    // Like the constructors of QTreeWidgetItem, but at the top level if there is no parent.
    const auto add = [this, parent]( const QString & text, const int type ) {
        return parent == nullptr ? new QTreeWidgetItem( _tree, { text }, type ) : new QTreeWidgetItem( parent, { text }, type );
    };

    for ( const h2::ImageGroup & child : group.groups ) {
        addGroup( add( QString::fromStdString( child.title ), GroupItem ), child );
    }
    for ( const h2::ImageFile & file : group.files ) {
        const QString name = QString::fromStdString( file.file );
        const QString title = QString::fromStdString( file.title );
        QTreeWidgetItem * item = add( title == name ? name : title + " (" + name + ")", FileItem );
        item->setData( 0, fileRole, name );
        // The frames are added when the item is first expanded.
        item->setChildIndicatorPolicy( QTreeWidgetItem::ShowIndicator );
    }
}

void ImageBrowser::addFrames( QTreeWidgetItem * fileItem )
{
    if ( fileItem->type() != FileItem || fileItem->childCount() > 0 || _store == nullptr ) {
        return;
    }
    const QString file = fileOf( fileItem );
    const int count = static_cast<int>( _store->load( file )->size() );
    for ( int i = 0; i < count; ++i ) {
        auto * item = new QTreeWidgetItem( fileItem, { tr( "Frame %1" ).arg( i ) }, FrameItem );
        item->setData( 0, fileRole, file );
        item->setData( 0, frameRole, i );
    }
    fileItem->setChildIndicatorPolicy( QTreeWidgetItem::DontShowIndicatorWhenChildless );
}

void ImageBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        _gallery->setItems( {} );
        _info->clear();
        return;
    }

    const QString file = fileOf( item );

    if ( item->type() == FrameItem ) {
        const int number = item->data( 0, frameRole ).toInt();
        const auto frames = _store->load( file );
        if ( number >= static_cast<int>( frames->size() ) ) {
            return;
        }
        const Frame & frame = ( *frames )[static_cast<size_t>( number )];
        _view->setImage( frame.image );
        showGallery( false );
        const QString position = tr( "%1, frame %2 of %3" ).arg( file ).arg( number ).arg( frames->size() );
        _info->setText( frame.image.isNull() ? tr( "%1, empty" ).arg( position )
                                             : tr( "%1, %2 × %3 pixels, offset %4, %5" )
                                                   .arg( position )
                                                   .arg( frame.image.width() )
                                                   .arg( frame.image.height() )
                                                   .arg( frame.offset.x() )
                                                   .arg( frame.offset.y() ) );
        return;
    }

    std::vector<GalleryItem> items;
    if ( item->type() == FileItem ) {
        addFrames( item );
        for ( int i = 0; i < item->childCount(); ++i ) {
            items.push_back( { QString::number( i ), file, i } );
        }
        const QString error = _store->error( file );
        _info->setText( error.isEmpty() ? tr( "%1, frames: %2" ).arg( file ).arg( item->childCount() ) : error );
    }
    else {
        for ( int i = 0; i < item->childCount(); ++i ) {
            QTreeWidgetItem * child = item->child( i );
            if ( child->isHidden() ) {
                continue;
            }
            // A group is represented by its first file.
            const std::vector<QString> files = filesIn( child );
            items.push_back( { child->text( 0 ), files.empty() ? QString{} : files.front(), -1 } );
        }
        _info->setText( tr( "%1, files: %2" ).arg( item->text( 0 ) ).arg( filesIn( item ).size() ) );
    }
    _gallery->setItems( std::move( items ) );
    showGallery( true );
}

void ImageBrowser::openGalleryItem( int row )
{
    QTreeWidgetItem * parent = _tree->currentItem();
    if ( parent == nullptr ) {
        return;
    }
    // Rows match the children that the filter has not hidden.
    for ( int i = 0; i < parent->childCount(); ++i ) {
        QTreeWidgetItem * child = parent->child( i );
        if ( !child->isHidden() && row-- == 0 ) {
            _tree->setCurrentItem( child );
            return;
        }
    }
}

void ImageBrowser::applyFilter( const QString & text )
{
    // Shows files that match, everything in groups that match, and the groups around them.
    const std::function<bool( QTreeWidgetItem *, bool )> update = [&]( QTreeWidgetItem * item, const bool parentMatches ) {
        const bool matches = parentMatches || item->text( 0 ).contains( text, Qt::CaseInsensitive );
        bool visible = matches;
        if ( item->type() == GroupItem ) {
            for ( int i = 0; i < item->childCount(); ++i ) {
                visible = update( item->child( i ), matches ) || visible;
            }
            if ( !text.isEmpty() && visible ) {
                item->setExpanded( true );
            }
        }
        item->setHidden( !visible );
        return visible;
    };
    for ( int i = 0; i < _tree->topLevelItemCount(); ++i ) {
        update( _tree->topLevelItem( i ), false );
    }

    // The gallery shows the same items as the tree.
    if ( QTreeWidgetItem * current = _tree->currentItem(); current != nullptr && current->type() == GroupItem ) {
        showItem( current );
    }
}

void ImageBrowser::showGallery( const bool gallery )
{
    // The slider belongs to whichever of the two is visible, and each keeps its own zoom.
    const QSignalBlocker blocker( _zoom );
    _stack->setCurrentWidget( gallery ? static_cast<QWidget *>( _gallery ) : _view );
    _zoom->setRange( gallery ? 2 : 1, 16 );
    _zoom->setValue( gallery ? _gallery->zoom() / galleryZoomStep : _view->zoom() );
    updateZoomLabel();
}

void ImageBrowser::zoomSliderMoved( const int value )
{
    if ( _stack->currentWidget() == _gallery ) {
        _gallery->setZoom( value * galleryZoomStep );
    }
    else {
        _view->setZoom( value );
    }
    updateZoomLabel();
}

void ImageBrowser::updateZoomLabel()
{
    const int step = _stack->currentWidget() == _gallery ? galleryZoomStep : viewZoomStep;
    _zoomLabel->setText( QString( "%1%" ).arg( _zoom->value() * step ) );
}

void ImageBrowser::exportSelection()
{
    const QTreeWidgetItem * item = _tree->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() != FrameItem ) {
        exportFiles( filesIn( item ) );
        return;
    }

    const QString file = fileOf( item );
    const int number = item->data( 0, frameRole ).toInt();
    const QString suggestion = QString( "%1_%2.png" ).arg( QFileInfo( file ).completeBaseName() ).arg( number, 3, 10, QChar( '0' ) );
    const QString path = QFileDialog::getSaveFileName( this, tr( "Export frame" ), suggestion, tr( "PNG image (*.png)" ) );
    if ( path.isEmpty() ) {
        return;
    }
    try {
        const std::vector<h2::Image> images = _store->data().loadImages( file.toStdString() );
        h2::writePng( QFileInfo( path ).filesystemFilePath(), h2::toRgba( images.at( static_cast<size_t>( number ) ), _store->palette() ) );
    }
    catch ( const std::exception & error ) {
        QMessageBox::warning( this, tr( "Export failed" ), QString::fromStdString( error.what() ) );
    }
}

void ImageBrowser::exportFiles( const std::vector<QString> & files )
{
    const QString dir = QFileDialog::getExistingDirectory( this, tr( "Choose where to export, each file gets its own folder" ) );
    if ( dir.isEmpty() ) {
        return;
    }

    QProgressDialog progress( tr( "Exporting…" ), tr( "Cancel" ), 0, static_cast<int>( files.size() ), this );
    progress.setWindowModality( Qt::WindowModal );

    QStringList errors;
    for ( const QString & file : files ) {
        if ( progress.wasCanceled() ) {
            break;
        }
        try {
            h2::exportImages( _store->data(), _store->palette(), file.toStdString(), QFileInfo( dir ).filesystemFilePath() );
        }
        catch ( const std::exception & error ) {
            errors << QString::fromStdString( error.what() );
        }
        progress.setValue( progress.value() + 1 );
    }
    if ( !errors.isEmpty() ) {
        QMessageBox::warning( this, tr( "Some files were not exported" ), errors.mid( 0, 10 ).join( '\n' ) );
    }
}
