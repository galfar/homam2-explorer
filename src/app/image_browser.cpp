#include "image_browser.h"

#include <exception>
#include <filesystem>

#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>

#include "export_dialog.h"
#include "h2export/image_export.h"
#include "image_store.h"
#include "image_view.h"

namespace
{
    // Data: file name, and for frames also the frame number.
    constexpr int FileItem = Browser::FirstOwnItem;
    constexpr int FrameItem = FileItem + 1;

    constexpr int fileRole = Qt::UserRole;
    constexpr int frameRole = Qt::UserRole + 1;

    QString fileOf( const QTreeWidgetItem * item )
    {
        return item->data( 0, fileRole ).toString();
    }

    std::vector<QString> filesIn( const QTreeWidgetItem * item )
    {
        if ( item->type() != Browser::GroupItem ) {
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
    : ImageBrowser( new ImageView, parent )
{}

ImageBrowser::ImageBrowser( ImageView * view, QWidget * parent )
    : Browser( view, view, 280, parent )
    , _view( view )
{
    _view->setZoom( 2 );
    connect( tree(), &QTreeWidget::itemExpanded, this, &ImageBrowser::addFrames );
}

void ImageBrowser::setContents( ImageStore * store, const h2::ImageGroup & catalog )
{
    tree()->clear();
    clearFilter();
    clearGallery();
    _store = store;
    addGroup( nullptr, catalog );
    if ( tree()->topLevelItemCount() > 0 ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
}

void ImageBrowser::addGroup( QTreeWidgetItem * parent, const h2::ImageGroup & group )
{
    // Like the constructors of QTreeWidgetItem, but at the top level if there is no parent.
    const auto add = [this, parent]( const QString & text, const int type ) {
        return parent == nullptr ? new QTreeWidgetItem( tree(), { text }, type ) : new QTreeWidgetItem( parent, { text }, type );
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
        const QString position = tr( "%1, frame %2 of %3" ).arg( file ).arg( number ).arg( frames->size() );
        showView( frame.image.isNull() ? tr( "%1, empty" ).arg( position )
                                             : tr( "%1, %2 × %3 pixels, offset %4, %5" )
                                                   .arg( position )
                                                   .arg( frame.image.width() )
                                                   .arg( frame.image.height() )
                                                   .arg( frame.offset.x() )
                                                   .arg( frame.offset.y() ) );
        return;
    }

    std::vector<GalleryItem> items;
    QString info;
    if ( item->type() == FileItem ) {
        addFrames( item );
        for ( int i = 0; i < item->childCount(); ++i ) {
            items.push_back( { QString::number( i ), _store->imageLoader( file, i ) } );
        }
        const QString error = _store->error( file );
        info = error.isEmpty() ? tr( "%1, frames: %2" ).arg( file ).arg( item->childCount() ) : error;
    }
    else {
        for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
            // A group is represented by its first file.
            const std::vector<QString> files = filesIn( child );
            items.push_back( { child->text( 0 ), _store->imageLoader( files.empty() ? QString{} : files.front() ) } );
        }
        info = tr( "%1, files: %2" ).arg( item->text( 0 ) ).arg( filesIn( item ).size() );
    }
    showGallery( std::move( items ), info );
}

void ImageBrowser::exportSelection()
{
    const QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() != FrameItem ) {
        const std::vector<QString> files = filesIn( item );
        exportToFolder( this, tr( "Choose where to export, each file gets its own folder" ), files.size(),
                        [&]( const size_t i, const std::filesystem::path & dir ) { h2::exportImages( _store->data(), _store->palette(), files[i].toStdString(), dir ); } );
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
