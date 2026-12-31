#include "map_browser.h"

#include <algorithm>
#include <exception>
#include <functional>
#include <utility>

#include <QDir>

#include "file_cache.h"
#include "h2export/map_export.h"
#include "image_store.h"
#include "map_view.h"
#include "problem_log.h"
#include "timing.h"

namespace
{
    QImage drawOverview( const std::filesystem::path & path, const h2::Palette & palette )
    {
        const StepTiming timing( "Draw the overview of " + QString::fromStdString( path.filename().u8string() ) );
        const h2::Map map = h2::loadMap( path );
        // The largest maps have 144 tiles. All others are enlarged to the same size.
        const int side = map.size * std::max( 1, 144 / map.size );
        return opaqueImage( h2::drawOverview( map ), palette ).scaled( side, side );
    }

    // Gets the overview when it is first needed. The result is null if the map cannot be loaded.
    std::function<QImage()> overviewLoader( const h2::MapFile & file, const h2::Palette & palette, FileCache * cache )
    {
        return [path = file.path, palette, cache, isDrawn = false, image = QImage{}]() mutable {
            if ( !isDrawn ) {
                isDrawn = true;
                try {
                    image = cache->picture( path, 0, [&]() { return drawOverview( path, palette ); } );
                }
                catch ( const std::exception & error ) {
                    // The reason is shown when the map is opened.
                    logProblem( QString::fromStdString( path.filename().u8string() ), error );
                }
            }
            return image;
        };
    }
}

MapBrowser::MapBrowser( QWidget * parent )
    : MapBrowser( new MapView, parent )
{}

MapBrowser::MapBrowser( MapView * view, QWidget * parent )
    : Browser( view, view->imageView(), 220, parent )
    , _view( view )
{}

void MapBrowser::setContents( ImageStore * store, FileCache * cache, std::vector<h2::MapGroup> catalog )
{
    tree()->clear();
    clearFilter();
    clearGallery();
    _view->clear();
    _store = store;
    _cache = cache;
    _catalog = std::move( catalog );

    for ( const h2::MapGroup & group : _catalog ) {
        auto * groupItem = new QTreeWidgetItem( tree(), { QString::fromStdString( group.title ) }, GroupItem );
        for ( const h2::MapFile & map : group.maps ) {
            auto * item = new QTreeWidgetItem( groupItem, { QString::fromStdString( map.name ) }, FirstOwnItem );
            item->setToolTip( 0, QString::fromStdString( map.path.filename().u8string() ) );
        }
    }
    if ( tree()->topLevelItemCount() > 0 ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
}

const h2::MapFile & MapBrowser::mapOf( const QTreeWidgetItem * item ) const
{
    // The tree has the same structure as the catalog.
    QTreeWidgetItem * group = item->parent();
    const h2::MapGroup & maps = _catalog.at( static_cast<size_t>( tree()->indexOfTopLevelItem( group ) ) );
    return maps.maps.at( static_cast<size_t>( group->indexOfChild( const_cast<QTreeWidgetItem *>( item ) ) ) );
}

void MapBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() != GroupItem ) {
        const h2::MapFile & map = mapOf( item );
        _view->openMap( *_store, map );
        showView( QDir::toNativeSeparators( QString::fromStdString( map.path.u8string() ) ) );
        return;
    }

    std::vector<GalleryItem> items;
    for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
        items.push_back( { child->text( 0 ), overviewLoader( mapOf( child ), _store->palette(), _cache ) } );
    }
    const QString info = tr( "%1, maps: %2" ).arg( item->text( 0 ) ).arg( items.size() );
    showGallery( std::move( items ), info );
}

void MapBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    const std::vector<QTreeWidgetItem *> items = item->type() == GroupItem ? visibleChildren( item ) : std::vector<QTreeWidgetItem *>{ item };
    exportItems( tr( "Choose where to export, each map gets its own folder" ), items,
                 [this]( const QTreeWidgetItem * map, const std::filesystem::path & dir, const h2::ExportOptions & options ) {
                     h2::exportMap( _store->sprites(), _store->palette(), h2::loadMap( mapOf( map ).path ), dir, options );
                 } );
}
