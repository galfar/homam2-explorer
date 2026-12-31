#include "browser.h"

#include <utility>

#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QSplitter>
#include <QStackedWidget>
#include <QVBoxLayout>

#include "export_dialog.h"
#include "timing.h"
#include "tree_filter.h"
#include "zoom_slider.h"

Browser::Browser( QWidget * view, ImageView * image, const int treeWidth, QWidget * parent )
    : QWidget( parent )
    , _filter( new QLineEdit )
    , _tree( new QTreeWidget )
    , _stack( new QStackedWidget )
    , _gallery( new Gallery )
    , _view( view )
    , _info( new QLabel )
    , _zoom( new ZoomSlider( _gallery, image ) )
    , _splitter( new QSplitter )
{
    _filter->setPlaceholderText( tr( "Filter" ) );
    _filter->setClearButtonEnabled( true );
    _tree->setHeaderHidden( true );
    _stack->addWidget( _gallery );
    _stack->addWidget( _view );
    _info->setTextInteractionFlags( Qt::TextSelectableByMouse );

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

    _splitter->addWidget( left );
    _splitter->addWidget( right );
    _splitter->setStretchFactor( 1, 1 );
    _splitter->setSizes( { treeWidth, 1180 - treeWidth } );

    auto * layout = new QVBoxLayout( this );
    layout->addWidget( _splitter );

    connect( _tree, &QTreeWidget::currentItemChanged, this, [this]( QTreeWidgetItem * item ) {
        QElapsedTimer timer;
        timer.start();
        showItem( item );
        // Lists are filled while their tab is hidden.
        if ( item != nullptr && isVisible() ) {
            logWhenPainted( this, "Show " + item->text( 0 ), timer );
        }
    } );
    connect( _filter, &QLineEdit::textChanged, this, &Browser::applyFilter );
    connect( _gallery, &Gallery::activated, this, [this]( const QModelIndex & index ) { openGalleryItem( index.row() ); } );
}

void Browser::showGallery( std::vector<GalleryItem> items, const QString & info )
{
    _gallery->setItems( std::move( items ) );
    _info->setText( info );
    _stack->setCurrentWidget( _gallery );
    _zoom->control( true );
}

void Browser::showView( const QString & info )
{
    _info->setText( info );
    _stack->setCurrentWidget( _view );
    _zoom->control( false );
}

void Browser::setExportOptions( const ExportNaming naming, const h2::ExportOptions & options )
{
    _exportNaming = naming;
    _exportOptions = options;
}

QString Browser::exportNameOf( const QTreeWidgetItem * item ) const
{
    return _exportNaming == ExportNaming::Source ? QString{} : ( QStringList{ toFileName( windowTitle() ) } + exportPath( item ) ).join( " - " );
}

void Browser::exportItems( const QString & title, const std::vector<QTreeWidgetItem *> & items,
                           const std::function<void( const QTreeWidgetItem *, const std::filesystem::path &, const h2::ExportOptions & )> & exportItem )
{
    exportToFolder( this, title, items.size(), [&]( const size_t i, const std::filesystem::path & dir ) {
        std::filesystem::path folder = dir;
        h2::ExportOptions options = _exportOptions;
        if ( _exportNaming == ExportNaming::TreeFolders ) {
            QStringList path = exportPath( items[i] );
            options.name = path.takeLast().toStdString();
            for ( const QString & group : QStringList{ toFileName( windowTitle() ) } + path ) {
                folder /= std::filesystem::u8path( group.toStdString() );
            }
        }
        else {
            options.name = exportNameOf( items[i] ).toStdString();
        }
        exportItem( items[i], folder, options );
    } );
}

std::vector<QTreeWidgetItem *> Browser::visibleChildren( const QTreeWidgetItem * item )
{
    std::vector<QTreeWidgetItem *> result;
    for ( int i = 0; i < item->childCount(); ++i ) {
        if ( !item->child( i )->isHidden() ) {
            result.push_back( item->child( i ) );
        }
    }
    return result;
}

void Browser::clearGallery()
{
    _gallery->setItems( {} );
}

void Browser::clearFilter()
{
    _filter->clear();
}

void Browser::refresh()
{
    applyFilter( _filter->text() );
}

void Browser::applyFilter( const QString & text )
{
    const StepTiming timing( "Filter by " + text );
    filterTree( _tree, text, GroupItem, SubgroupItem );

    // The gallery shows the same items as the tree.
    if ( QTreeWidgetItem * current = _tree->currentItem(); current != nullptr && current->type() == GroupItem ) {
        showItem( current );
    }
}

void Browser::openGalleryItem( const int row )
{
    const QTreeWidgetItem * parent = _tree->currentItem();
    if ( parent == nullptr ) {
        return;
    }
    if ( const std::vector<QTreeWidgetItem *> children = visibleChildren( parent ); row >= 0 && row < static_cast<int>( children.size() ) ) {
        _tree->setCurrentItem( children[static_cast<size_t>( row )] );
    }
}
