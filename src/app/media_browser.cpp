#include "media_browser.h"

#include <utility>

#include "export_dialog.h"
#include "h2export/media_export.h"
#include "media_picture.h"
#include "media_view.h"

MediaBrowser::MediaBrowser( QWidget * parent )
    : MediaBrowser( new MediaView, parent )
{}

MediaBrowser::MediaBrowser( MediaView * view, QWidget * parent )
    : Browser( view, view->imageView(), 260, parent )
    , _view( view )
{}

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
            auto * item = new QTreeWidgetItem( groupItem, { QString::fromStdString( file.title ) }, FirstOwnItem );
            item->setToolTip( 0, QString::fromStdString( file.file ) );
        }
    }
    if ( tree()->topLevelItemCount() > 0 ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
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

void MediaBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr ) {
        return;
    }
    const std::vector<QTreeWidgetItem *> items = item->type() == GroupItem ? visibleChildren( item ) : std::vector<QTreeWidgetItem *>{ item };
    exportToFolder( this, tr( "Choose where to export" ), items.size(),
                    [&]( const size_t i, const std::filesystem::path & dir ) { h2::exportMedia( fileOf( items[i] ), dir ); } );
}
