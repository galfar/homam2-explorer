#include "media_browser.h"

#include <utility>

#include <QFileInfo>

#include "h2export/media_export.h"
#include "media_picture.h"
#include "media_view.h"

namespace
{
    void setTitle( QTreeWidgetItem * item, const h2::MediaFile & file )
    {
        const QString title = QString::fromStdString( file.title );
        item->setText( 0, title );
        // Some have only their file name. An exported one gets another extension.
        item->setData( 0, exportNameRole, file.title == file.file ? QFileInfo( title ).completeBaseName() : QString{} );
    }
}

MediaBrowser::MediaBrowser( QWidget * parent )
    : MediaBrowser( new MediaView, parent )
{}

MediaBrowser::MediaBrowser( MediaView * view, QWidget * parent )
    : Browser( view, view->imageView(), 260, parent )
    , _view( view )
{
    connect( _view, &MediaView::finished, this, &MediaBrowser::playNext );
}

void MediaBrowser::setContents( FileCache * cache, std::vector<h2::MediaGroup> catalog )
{
    tree()->clear();
    clearFilter();
    clearGallery();
    _view->clear();
    _cache = cache;
    _catalog = std::move( catalog );

    for ( const h2::MediaGroup & group : _catalog ) {
        auto * groupItem = new QTreeWidgetItem( tree(), { QString::fromStdString( group.title ) }, GroupItem );
        for ( const h2::MediaFile & file : group.files ) {
            auto * item = new QTreeWidgetItem( groupItem, FirstOwnItem );
            setTitle( item, file );
            item->setToolTip( 0, QString::fromStdString( file.file ) );
        }
    }
    if ( tree()->topLevelItemCount() > 0 ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
}

void MediaBrowser::setTitles( const std::vector<h2::MediaGroup> & catalog )
{
    bool isChanged = false;
    for ( size_t i = 0; i < _catalog.size(); ++i ) {
        QTreeWidgetItem * group = tree()->topLevelItem( static_cast<int>( i ) );
        for ( size_t k = 0; k < _catalog[i].files.size(); ++k ) {
            h2::MediaFile & file = _catalog[i].files[k];
            if ( const h2::MediaFile * other = h2::findMedia( catalog, file.id ); other != nullptr && other->title != file.title ) {
                file.title = other->title;
                setTitle( group->child( static_cast<int>( k ) ), file );
                isChanged = true;
            }
        }
    }
    if ( !isChanged ) {
        return;
    }
    if ( const QTreeWidgetItem * item = tree()->currentItem(); item != nullptr && item->type() != GroupItem ) {
        _view->setTitle( item->text( 0 ) );
    }
    refresh();
}

const h2::MediaFile & MediaBrowser::fileOf( const QTreeWidgetItem * item ) const
{
    // The tree has the same structure as the catalog.
    QTreeWidgetItem * group = item->parent();
    const h2::MediaGroup & files = _catalog.at( static_cast<size_t>( tree()->indexOfTopLevelItem( group ) ) );
    return files.files.at( static_cast<size_t>( group->indexOfChild( const_cast<QTreeWidgetItem *>( item ) ) ) );
}

void MediaBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr ) {
        return;
    }
    if ( item->type() != GroupItem ) {
        const h2::MediaFile & file = fileOf( item );
        // The view only plays what can be seen.
        showView( QString::fromStdString( file.file ) );
        _view->open( file );
        return;
    }

    std::vector<GalleryItem> items;
    for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
        items.push_back( { child->text( 0 ), mediaPictureLoader( fileOf( child ), _cache ) } );
    }
    const QString info = tr( "%1, files: %2" ).arg( item->text( 0 ) ).arg( items.size() );
    showGallery( std::move( items ), info );
}

// Stays in the group, because the others have the same music in another version.
void MediaBrowser::playNext()
{
    const QTreeWidgetItem * item = tree()->currentItem();
    if ( !_isPlaylist || item == nullptr || item->type() == GroupItem ) {
        return;
    }
    const QTreeWidgetItem * group = item->parent();
    for ( int i = group->indexOfChild( const_cast<QTreeWidgetItem *>( item ) ) + 1; i < group->childCount(); ++i ) {
        // The filter hides some.
        if ( !group->child( i )->isHidden() ) {
            tree()->setCurrentItem( group->child( i ) );
            _view->setPlaying( true ); // also if a selected file does not play by itself
            return;
        }
    }
}

void MediaBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr ) {
        return;
    }
    const std::vector<QTreeWidgetItem *> items = item->type() == GroupItem ? visibleChildren( item ) : std::vector<QTreeWidgetItem *>{ item };
    exportItems( tr( "Choose where to export" ), items,
                 [this]( const QTreeWidgetItem * file, const std::filesystem::path & dir, const h2::ExportOptions & options ) { h2::exportMedia( fileOf( file ), dir, options ); } );
}
