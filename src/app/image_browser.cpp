#include "image_browser.h"

#include <algorithm>
#include <exception>
#include <filesystem>

#include <QDebug>
#include <QDir>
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
    constexpr int frameRole = Qt::UserRole + 1; // the first one if there are several
    constexpr int countRole = Qt::UserRole + 2;
    constexpr int sampleRole = Qt::UserRole + 3;

    QString fileOf( const QTreeWidgetItem * item )
    {
        return item->data( 0, fileRole ).toString();
    }

    // The items of all files in a group, or the item itself.
    std::vector<QTreeWidgetItem *> filesIn( QTreeWidgetItem * item )
    {
        if ( item->type() != Browser::GroupItem ) {
            return { item };
        }
        std::vector<QTreeWidgetItem *> files;
        for ( int i = 0; i < item->childCount(); ++i ) {
            const std::vector<QTreeWidgetItem *> inner = filesIn( item->child( i ) );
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
        item->setData( 0, exportNameRole, title == name ? QFileInfo( name ).completeBaseName() : title );
        for ( const h2::ImageRange & range : file.ranges ) {
            auto * rangeItem = new QTreeWidgetItem( item, { QString::fromStdString( range.title ) }, SubgroupItem );
            rangeItem->setData( 0, fileRole, name );
            rangeItem->setData( 0, frameRole, range.first );
            rangeItem->setData( 0, countRole, range.count );
            rangeItem->setData( 0, sampleRole, range.sample );
            rangeItem->setChildIndicatorPolicy( QTreeWidgetItem::ShowIndicator );
        }
        // The frames are added when the item is first expanded.
        item->setChildIndicatorPolicy( QTreeWidgetItem::ShowIndicator );
    }
}

void ImageBrowser::addFrames( QTreeWidgetItem * parent )
{
    if ( ( parent->type() != FileItem && parent->type() != SubgroupItem ) || parent->childCount() > 0 || _store == nullptr ) {
        return;
    }
    const QString file = fileOf( parent );
    int first = 0;
    int end = static_cast<int>( _store->load( file )->size() );
    if ( parent->type() == SubgroupItem ) {
        first = parent->data( 0, frameRole ).toInt();
        end = std::min( end, first + parent->data( 0, countRole ).toInt() );
    }
    for ( int i = first; i < end; ++i ) {
        auto * item = new QTreeWidgetItem( parent, { tr( "Frame %1" ).arg( i ) }, FrameItem );
        item->setData( 0, fileRole, file );
        item->setData( 0, frameRole, i );
        // Sorts well.
        item->setData( 0, exportNameRole, QString( "Frame %1" ).arg( i, 3, 10, QChar( '0' ) ) );
    }
    parent->setChildIndicatorPolicy( QTreeWidgetItem::DontShowIndicatorWhenChildless );
}

QTreeWidgetItem * ImageBrowser::singleFrame( QTreeWidgetItem * item )
{
    QTreeWidgetItem * inner = item;
    while ( inner->type() != FrameItem ) {
        addFrames( inner );
        if ( inner->childCount() != 1 ) {
            return item;
        }
        inner = inner->child( 0 );
    }
    return inner;
}

void ImageBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    // A big image would be hard to see on the only card of a gallery.
    item = singleFrame( item );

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
    if ( item->type() == FileItem || item->type() == SubgroupItem ) {
        for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
            const bool isRange = child->type() == SubgroupItem;
            const int number = child->data( 0, isRange ? sampleRole : frameRole ).toInt();
            items.push_back( { isRange ? child->text( 0 ) : QString::number( number ), _store->imageLoader( file, number ) } );
        }
        const QString error = _store->error( file );
        if ( !error.isEmpty() ) {
            info = error;
        }
        else if ( item->type() == SubgroupItem ) {
            info = tr( "%1, %2, frames: %3" ).arg( file ).arg( item->text( 0 ) ).arg( item->childCount() );
        }
        else {
            info = tr( "%1, frames: %2" ).arg( file ).arg( _store->load( file )->size() );
        }
    }
    else {
        for ( QTreeWidgetItem * child : visibleChildren( item ) ) {
            // A group is represented by its first file.
            const std::vector<QTreeWidgetItem *> files = filesIn( child );
            items.push_back( { child->text( 0 ), _store->imageLoader( files.empty() ? QString{} : fileOf( files.front() ) ) } );
        }
        info = tr( "%1, files: %2" ).arg( item->text( 0 ) ).arg( filesIn( item ).size() );
    }
    showGallery( std::move( items ), info );
}

void ImageBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() != FrameItem ) {
        const bool isRange = item->type() == SubgroupItem;
        const size_t first = isRange ? item->data( 0, frameRole ).toUInt() : 0;
        const size_t count = isRange ? item->data( 0, countRole ).toUInt() : static_cast<size_t>( -1 );
        exportItems( tr( "Choose where to export, each file gets its own folder" ), filesIn( item ),
                     [&]( const QTreeWidgetItem * file, const std::filesystem::path & dir, const h2::ExportOptions & options ) {
                         h2::exportImages( _store->data(), _store->palette(), fileOf( file ).toStdString(), dir, options, first, count );
                     } );
        return;
    }

    const QString file = fileOf( item );
    const int number = item->data( 0, frameRole ).toInt();
    const QString name = exportNameOf( item );
    const QString suggestion = name.isEmpty() ? QString( "%1_%2.png" ).arg( QFileInfo( file ).completeBaseName() ).arg( number, 3, 10, QChar( '0' ) ) : name + ".png";
    const QString path = QFileDialog::getSaveFileName( this, tr( "Export frame" ), QDir( lastExportFolder() ).filePath( suggestion ), tr( "PNG image (*.png)" ) );
    if ( path.isEmpty() ) {
        return;
    }
    setLastExportFolder( QFileInfo( path ).absolutePath() );
    try {
        const std::vector<h2::Image> images = _store->data().loadImages( file.toStdString() );
        h2::writePng( QFileInfo( path ).filesystemFilePath(), h2::toRgba( images.at( static_cast<size_t>( number ) ), _store->palette() ) );
    }
    catch ( const std::exception & error ) {
        qWarning().noquote() << "Not exported:" << error.what();
        QMessageBox::warning( this, tr( "Export failed" ), QString::fromStdString( error.what() ) );
    }
}
