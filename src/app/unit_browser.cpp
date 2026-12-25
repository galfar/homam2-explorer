#include "unit_browser.h"

#include <utility>

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSplitter>
#include <QStackedWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "export_dialog.h"
#include "gallery.h"
#include "h2export/unit_export.h"
#include "image_store.h"
#include "tree_filter.h"
#include "unit_view.h"
#include "zoom_slider.h"

namespace
{
    enum ItemType
    {
        RaceItem = QTreeWidgetItem::UserType,
        UnitItem // data: index in h2::units()
    };

    const h2::Unit & unitOf( const QTreeWidgetItem * item )
    {
        return h2::units()[item->data( 0, Qt::UserRole ).toUInt()];
    }

    // The unit itself, or those of a race that the filter has not hidden.
    std::vector<const QTreeWidgetItem *> visibleUnits( const QTreeWidgetItem * item )
    {
        if ( item->type() == UnitItem ) {
            return { item };
        }
        std::vector<const QTreeWidgetItem *> result;
        for ( int i = 0; i < item->childCount(); ++i ) {
            if ( !item->child( i )->isHidden() ) {
                result.push_back( item->child( i ) );
            }
        }
        return result;
    }
}

UnitBrowser::UnitBrowser( QWidget * parent )
    : Browser( parent )
    , _filter( new QLineEdit )
    , _tree( new QTreeWidget )
    , _stack( new QStackedWidget )
    , _gallery( new Gallery )
    , _view( new UnitView )
    , _info( new QLabel )
    , _zoom( new ZoomSlider( _gallery, _view->imageView() ) )
{
    _filter->setPlaceholderText( tr( "Filter" ) );
    _filter->setClearButtonEnabled( true );
    _tree->setHeaderHidden( true );
    _stack->addWidget( _gallery );
    _stack->addWidget( _view );

    // The units are the same for every game folder.
    QTreeWidgetItem * raceItem = nullptr;
    const std::vector<h2::Unit> & units = h2::units();
    for ( size_t i = 0; i < units.size(); ++i ) {
        if ( i == 0 || units[i].race != units[i - 1].race ) {
            QString race = QString::fromUtf8( h2::raceName( units[i].race ).data() );
            race[0] = race[0].toUpper();
            raceItem = new QTreeWidgetItem( _tree, { race }, RaceItem );
        }
        auto * item = new QTreeWidgetItem( raceItem, { QString::fromStdString( units[i].name ) }, UnitItem );
        item->setData( 0, Qt::UserRole, static_cast<uint>( i ) );
    }

    auto * left = new QWidget;
    auto * leftLayout = new QVBoxLayout( left );
    leftLayout->setContentsMargins( 0, 0, 0, 0 );
    leftLayout->addWidget( _filter );
    leftLayout->addWidget( _tree );

    auto * bottom = new QHBoxLayout;
    bottom->addWidget( _info, 1 );
    bottom->addWidget( _zoom );

    auto * right = new QWidget;
    auto * rightLayout = new QVBoxLayout( right );
    rightLayout->setContentsMargins( 0, 0, 0, 0 );
    rightLayout->addWidget( _stack, 1 );
    rightLayout->addLayout( bottom );

    auto * splitter = new QSplitter;
    splitter->addWidget( left );
    splitter->addWidget( right );
    splitter->setStretchFactor( 1, 1 );
    splitter->setSizes( { 220, 960 } );

    auto * layout = new QVBoxLayout( this );
    layout->addWidget( splitter );

    connect( _tree, &QTreeWidget::currentItemChanged, this, [this]( const QTreeWidgetItem * item ) { showItem( item ); } );
    connect( _gallery, &Gallery::activated, this, [this]( const QModelIndex & index ) { openGalleryItem( index.row() ); } );
    connect( _filter, &QLineEdit::textChanged, this, [this]( const QString & text ) {
        filterTree( _tree, text, RaceItem );
        // The gallery shows the same items as the tree.
        if ( const QTreeWidgetItem * current = _tree->currentItem(); current != nullptr && current->type() == RaceItem ) {
            showItem( current );
        }
    } );
}

void UnitBrowser::setStore( ImageStore * store )
{
    _store = store;
    _gallery->setStore( store );
    _view->setStore( store );
    if ( _tree->currentItem() == nullptr ) {
        _tree->topLevelItem( 0 )->setExpanded( true );
        _tree->setCurrentItem( _tree->topLevelItem( 0 ) );
    }
    else {
        showItem( _tree->currentItem() );
    }
}

void UnitBrowser::showItem( const QTreeWidgetItem * item )
{
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    if ( item->type() == UnitItem ) {
        _view->setUnit( unitOf( item ) );
        _info->clear();
        showGallery( false );
        return;
    }

    std::vector<GalleryItem> items;
    for ( const QTreeWidgetItem * child : visibleUnits( item ) ) {
        items.push_back( { child->text( 0 ), QString::fromStdString( unitOf( child ).spriteFile ), -1 } );
    }
    _info->setText( tr( "%1, units: %2" ).arg( item->text( 0 ) ).arg( items.size() ) );
    _gallery->setItems( std::move( items ) );
    showGallery( true );
}

void UnitBrowser::showGallery( const bool gallery )
{
    _stack->setCurrentWidget( gallery ? static_cast<QWidget *>( _gallery ) : _view );
    _zoom->control( gallery );
}

void UnitBrowser::openGalleryItem( const int row )
{
    const QTreeWidgetItem * race = _tree->currentItem();
    if ( race == nullptr || race->type() != RaceItem ) {
        return;
    }
    if ( const auto units = visibleUnits( race ); row >= 0 && row < static_cast<int>( units.size() ) ) {
        _tree->setCurrentItem( const_cast<QTreeWidgetItem *>( units[static_cast<size_t>( row )] ) );
    }
}

void UnitBrowser::exportSelection()
{
    const QTreeWidgetItem * item = _tree->currentItem();
    if ( item == nullptr || _store == nullptr ) {
        return;
    }
    const std::vector<const QTreeWidgetItem *> units = visibleUnits( item );
    exportToFolder( this, tr( "Choose where to export, each unit gets its own folder" ), units.size(), [&]( const size_t i, const std::filesystem::path & dir ) {
        h2::exportUnit( _store->data(), _store->palette(), unitOf( units[i] ), _view->variant(), dir );
    } );
}
