#include "unit_browser.h"

#include <utility>

#include "h2core/unit.h"
#include "h2export/unit_export.h"
#include "image_store.h"
#include "unit_view.h"

namespace
{
    const h2::Unit & unitOf( const QTreeWidgetItem * item )
    {
        return h2::units()[item->data( 0, Qt::UserRole ).toUInt()];
    }
}

UnitBrowser::UnitBrowser( QWidget * parent )
    : UnitBrowser( new UnitView, parent )
{}

UnitBrowser::UnitBrowser( UnitView * view, QWidget * parent )
    : Browser( view, view->imageView(), 220, parent )
    , _view( view )
{
    // The units are the same for every game folder.
    QTreeWidgetItem * raceItem = nullptr;
    const std::vector<h2::Unit> & units = h2::units();
    for ( size_t i = 0; i < units.size(); ++i ) {
        if ( i == 0 || units[i].race != units[i - 1].race ) {
            QString race = QString::fromUtf8( h2::raceName( units[i].race ).data() );
            race[0] = race[0].toUpper();
            raceItem = new QTreeWidgetItem( tree(), { race }, GroupItem );
        }
        auto * item = new QTreeWidgetItem( raceItem, { QString::fromStdString( units[i].name ) }, FirstOwnItem );
        item->setData( 0, Qt::UserRole, static_cast<uint>( i ) );
    }
}

void UnitBrowser::setStore( ImageStore * store )
{
    clearGallery();
    _store = store;
    _view->setStore( store );
    if ( tree()->currentItem() == nullptr ) {
        tree()->topLevelItem( 0 )->setExpanded( true );
        tree()->setCurrentItem( tree()->topLevelItem( 0 ) );
    }
    else {
        showItem( tree()->currentItem() );
    }
}

void UnitBrowser::showItem( QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() != GroupItem ) {
        _view->setUnit( unitOf( item ) );
        showView( {} );
        return;
    }

    std::vector<GalleryItem> items;
    for ( const QTreeWidgetItem * child : visibleChildren( item ) ) {
        items.push_back( { child->text( 0 ), _store->imageLoader( QString::fromStdString( unitOf( child ).spriteFile ) ) } );
    }
    const QString info = tr( "%1, units: %2" ).arg( item->text( 0 ) ).arg( items.size() );
    showGallery( std::move( items ), info );
}

void UnitBrowser::exportSelection()
{
    QTreeWidgetItem * item = tree()->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    const std::vector<QTreeWidgetItem *> units = item->type() == GroupItem ? visibleChildren( item ) : std::vector<QTreeWidgetItem *>{ item };
    exportItems( tr( "Choose where to export, each unit gets its own folder" ), units,
                 [this]( const QTreeWidgetItem * unit, const std::filesystem::path & dir, const h2::ExportOptions & options ) {
                     h2::exportUnit( _store->data(), _store->palette(), unitOf( unit ), _view->variant(), dir, options );
                 } );
}
