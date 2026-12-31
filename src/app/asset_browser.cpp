#include "asset_browser.h"

#include <utility>

#include "asset_view.h"
#include "h2export/asset_export.h"
#include "image_store.h"

AssetBrowser::AssetBrowser( QWidget * parent )
    : AssetBrowser( new AssetView, parent )
{}

AssetBrowser::AssetBrowser( AssetView * view, QWidget * parent )
    : Browser( view, view->imageView(), 220, parent )
    , _view( view )
{}

void AssetBrowser::setContents( ImageStore * store, std::vector<h2::AssetGroup> catalog )
{
    tree()->clear();
    clearFilter();
    clearGallery();
    _view->clear();
    _store = store;
    _catalog = std::move( catalog );

    for ( const h2::AssetGroup & group : _catalog ) {
        auto * groupItem = new QTreeWidgetItem( tree(), { QString::fromStdString( group.title ) }, GroupItem );
        for ( const h2::Asset & asset : group.assets ) {
            new QTreeWidgetItem( groupItem, { QString::fromStdString( asset.name ) }, FirstOwnItem );
        }
    }
    if ( tree()->topLevelItemCount() > 0 ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
}

const h2::Asset & AssetBrowser::assetOf( const QTreeWidgetItem * item ) const
{
    // The tree has the same structure as the catalog.
    QTreeWidgetItem * group = item->parent();
    const h2::AssetGroup & assets = _catalog.at( static_cast<size_t>( tree()->indexOfTopLevelItem( group ) ) );
    return assets.assets.at( static_cast<size_t>( group->indexOfChild( const_cast<QTreeWidgetItem *>( item ) ) ) );
}

void AssetBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() == GroupItem && item->childCount() == 1 ) {
        // A gallery would have just one card.
        item = item->child( 0 );
    }
    if ( item->type() != GroupItem ) {
        _view->setAsset( *_store, assetOf( item ) );
        showView( tr( "ID: %1" ).arg( QString::fromStdString( assetOf( item ).id ) ) );
        return;
    }

    std::vector<GalleryItem> items;
    for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
        items.push_back( { child->text( 0 ), _store->imageLoader( assetOf( child ).pictures.front(), child->text( 0 ) ) } );
    }
    const QString info = tr( "%1, items: %2" ).arg( item->text( 0 ) ).arg( items.size() );
    showGallery( std::move( items ), info );
}

void AssetBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    const std::vector<QTreeWidgetItem *> items = item->type() == GroupItem ? visibleChildren( item ) : std::vector<QTreeWidgetItem *>{ item };
    h2::SpriteCache sprites( _store->data() );
    exportItems( tr( "Choose where to export, each item gets its own folder" ), items,
                 [&]( const QTreeWidgetItem * asset, const std::filesystem::path & dir, const h2::ExportOptions & options ) {
                     h2::exportAsset( sprites, _store->palette(), assetOf( asset ), dir, options );
                 } );
}
