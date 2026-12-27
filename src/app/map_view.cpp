#include "map_view.h"

#include <exception>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include <QApplication>
#include <QFormLayout>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QScrollArea>
#include <QSplitter>
#include <QStyleOptionGraphicsItem>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "h2core/asset.h"
#include "h2core/map_painter.h"
#include "image_store.h"
#include "image_view.h"
#include "problem_log.h"
#include "property_form.h"
#include "timing.h"

namespace
{
    // The object list remembers the index of each object.
    constexpr int objectIndexRole = Qt::UserRole;

    constexpr int smallestZoom = -2; // 12.5 %

    QLabel * makeTextLabel()
    {
        auto * label = new QLabel;
        label->setTextFormat( Qt::PlainText );
        label->setWordWrap( true );
        label->setTextInteractionFlags( Qt::TextSelectableByMouse );
        return label;
    }

    // What the game calls the size of a map. Empty for sizes it does not have.
    std::string sizeLetters( const int size )
    {
        switch ( size ) {
        case 36:
            return "S";
        case 72:
            return "M";
        case 108:
            return "L";
        case 144:
            return "XL";
        default:
            return {};
        }
    }

    // The size with its letters, for example "144 (XL)". Exports only have the number.
    std::vector<h2::Property> shownProperties( const h2::Map & map )
    {
        std::vector<h2::Property> properties = map.properties;
        if ( const std::string letters = sizeLetters( map.size ); !letters.empty() ) {
            for ( h2::Property & property : properties ) {
                if ( property.name == "Size" ) {
                    property.value = std::to_string( map.size ) + " (" + letters + ")";
                }
            }
        }
        return properties;
    }
}

// Draws only what is visible, as whole maps have up to 21 million pixels.
class MapItem : public QGraphicsItem
{
public:
    MapItem( ImageStore & store, const h2::Map & map )
        : _palette( store.palette() )
        , _painter( map, store.sprites() )
    {
        setFlag( ItemUsesExtendedStyleOption ); // for the exposed area
    }

    const h2::MapPainter & painter() const
    {
        return _painter;
    }

    void setStep( const int step )
    {
        _step = step;
        update();
    }

    QRectF boundingRect() const override
    {
        return { 0, 0, static_cast<qreal>( _painter.size() ), static_cast<qreal>( _painter.size() ) };
    }

    void paint( QPainter * painter, const QStyleOptionGraphicsItem * option, QWidget * /* widget */ ) override
    {
        const StepTiming timing( "Paint the map", 20 );
        const double factor = option->levelOfDetailFromTransform( painter->worldTransform() );
        if ( factor < 1 ) {
            painter->setRenderHint( QPainter::SmoothPixmapTransform );
            painter->drawImage( boundingRect(), shrunkImage( factor ) );
            return;
        }
        const QRect area = option->exposedRect.toAlignedRect().intersected( boundingRect().toRect() );
        if ( !area.isEmpty() ) {
            painter->drawImage( area.topLeft(), opaqueImage( _painter.draw( area.x(), area.y(), area.width(), area.height(), _step ), _palette ) );
        }
    }

private:
    // The whole map at 50 %, 25 % and so on, whichever is the smallest that is not smaller than needed. Does not move.
    const QImage & shrunkImage( const double factor )
    {
        int divisor = 2;
        while ( factor * divisor * 2 <= 1 ) {
            divisor *= 2;
        }
        const auto it = _shrunk.find( divisor );
        if ( it != _shrunk.end() ) {
            return it->second;
        }

        const StepTiming timing( QString( "Shrink the map to 1/%1" ).arg( divisor ) );
        const int side = _painter.size() / divisor;
        QImage image( side, side, QImage::Format_RGB32 );
        if ( divisor > 2 ) {
            image = shrunkImage( 2.0 / divisor ).scaled( side, side, Qt::IgnoreAspectRatio, Qt::SmoothTransformation );
        }
        else {
            // In parts, to never have the whole map in full size in memory.
            constexpr int part = 16 * h2::mapTileSize;
            QPainter target( &image );
            for ( int y = 0; y < _painter.size(); y += part ) {
                for ( int x = 0; x < _painter.size(); x += part ) {
                    const QImage original = opaqueImage( _painter.draw( x, y, part, part ), _palette );
                    target.drawImage( x / 2, y / 2,
                                      original.convertToFormat( QImage::Format_RGB32 ).scaled( part / 2, part / 2, Qt::IgnoreAspectRatio, Qt::SmoothTransformation ) );
                }
            }
        }
        return _shrunk.emplace( divisor, std::move( image ) ).first->second;
    }

    const h2::Palette _palette;
    const h2::MapPainter _painter;
    std::map<int, QImage> _shrunk;
    int _step = 0;
};

MapView::MapView( QWidget * parent )
    : QWidget( parent )
    , _image( new ImageView )
    , _error( new QLabel )
    , _position( new QLabel )
    , _title( makeTextLabel() )
    , _description( makeTextLabel() )
    , _properties( new QFormLayout )
    , _objects( new QTreeWidget )
    , _object( makeTextLabel() )
{
    QFont titleFont = _title->font();
    titleFont.setPointSizeF( titleFont.pointSizeF() * 1.5 );
    titleFont.setBold( true );
    _title->setFont( titleFont );
    _properties->setRowWrapPolicy( QFormLayout::WrapLongRows );
    _error->setTextFormat( Qt::PlainText );
    _error->setWordWrap( true );
    _error->hide();
    _object->hide();
    _position->setTextFormat( Qt::PlainText );
    _objects->setHeaderHidden( true );
    _timer.setInterval( h2::animationStepMs );

    _image->setMinimumZoom( smallestZoom );
    _image->viewport()->setMouseTracking( true );
    _image->viewport()->installEventFilter( this );
    // A black line inside of a white one is visible on every terrain.
    _marker = _image->scene()->addRect( {} );
    auto * inner = new QGraphicsRectItem( _marker );
    for ( QGraphicsRectItem * rect : { _marker, inner } ) {
        QPen pen( rect == _marker ? Qt::white : Qt::black, rect == _marker ? 3 : 1 );
        pen.setCosmetic( true );
        rect->setPen( pen );
        rect->setRect( 0, 0, h2::mapTileSize, h2::mapTileSize );
    }
    _marker->setZValue( 1 );
    _marker->hide();

    auto * left = new QVBoxLayout;
    left->addWidget( _error );
    left->addWidget( _image, 1 );
    left->addWidget( _position );

    auto * texts = new QWidget;
    auto * textLayout = new QVBoxLayout( texts );
    textLayout->setSpacing( 12 );
    textLayout->addWidget( _title );
    textLayout->addWidget( _description );
    textLayout->addLayout( _properties );
    textLayout->addStretch();
    auto * scroll = new QScrollArea;
    scroll->setWidget( texts );
    scroll->setWidgetResizable( true );
    scroll->setHorizontalScrollBarPolicy( Qt::ScrollBarAlwaysOff );
    scroll->setFrameShape( QFrame::NoFrame );

    auto * objects = new QWidget;
    auto * objectLayout = new QVBoxLayout( objects );
    objectLayout->setContentsMargins( 0, 0, 0, 0 );
    objectLayout->addWidget( _objects, 1 );
    objectLayout->addWidget( _object );

    auto * side = new QSplitter( Qt::Vertical );
    side->setFixedWidth( 300 );
    side->addWidget( scroll );
    side->addWidget( objects );
    side->setSizes( { 350, 350 } );

    auto * layout = new QHBoxLayout( this );
    layout->setContentsMargins( 0, 0, 0, 0 );
    layout->addLayout( left, 1 );
    layout->addWidget( side );

    connect( _objects, &QTreeWidget::currentItemChanged, this, [this]( const QTreeWidgetItem * item ) { showObject( item ); } );
    connect( _image, &ImageView::zoomChanged, this, &MapView::updateTimer );
    connect( &_timer, &QTimer::timeout, this, [this]() { _item->setStep( ++_step ); } );
}

MapView::~MapView() = default;

void MapView::openMap( ImageStore & store, const h2::MapFile & file )
{
    clear();
    _title->setText( QString::fromStdString( file.name ) );
    const QString fileName = QString::fromStdString( file.path.filename().u8string() );

    try {
        std::unique_ptr<const h2::Map> map;
        std::unique_ptr<MapItem> item;
        {
            const StepTiming timing( "Load the map" );
            map = std::make_unique<const h2::Map>( h2::loadMap( file.path ) );
        }
        {
            const StepTiming timing( "Prepare to draw the map" );
            item = std::make_unique<MapItem>( store, *map );
        }
        _map = std::move( map );
        _item = item.release();
    }
    catch ( const std::exception & exception ) {
        logProblem( fileName, exception );
        _error->setText( QString::fromStdString( exception.what() ) );
        _error->show();
        return;
    }

    if ( !_item->painter().missing().empty() ) {
        QStringList missing;
        for ( const std::string & text : _item->painter().missing() ) {
            missing << QString::fromStdString( text );
            if ( text == store.sprites().artworkProblem() ) {
                logProblem( fileName, h2::ArtworkError( text ) );
            }
            else {
                logProblem( fileName, missing.last() );
            }
        }
        _error->setText( tr( "Not all of the map can be shown: %1" ).arg( missing.join( ", " ) ) );
        _error->show();
    }
    _image->scene()->addItem( _item );
    _image->setSceneRect( _item->boundingRect() );
    _image->centerOn( _item );
    showDetails( *_map );
    updateTimer();
}

void MapView::clear()
{
    _timer.stop();
    _marker->hide();
    _objects->clear();
    fillForm( _properties, {}, {} );
    for ( QLabel * label : { _error, _position, _title, _description, _object } ) {
        label->clear();
    }
    _error->hide();
    _object->hide();
    delete std::exchange( _item, nullptr );
    _map.reset();
    _step = 0;
}

void MapView::showDetails( const h2::Map & map )
{
    _title->setText( QString::fromStdString( map.name ) );
    _description->setText( QString::fromStdString( map.description ) );
    _description->setVisible( !map.description.empty() );
    fillForm( _properties, shownProperties( map ), "\n" );

    const StepTiming timing( "List the objects of the map" );
    std::map<QString, QTreeWidgetItem *> groups;
    for ( size_t i = 0; i < map.objects.size(); ++i ) {
        const h2::MapObject & object = map.objects[i];
        const QString title = QString::fromStdString( object.group );
        QTreeWidgetItem *& group = groups[title];
        if ( group == nullptr ) {
            group = new QTreeWidgetItem( QStringList{ title } );
        }
        auto * item = new QTreeWidgetItem( group, { tr( "%1 (%2, %3)" ).arg( QString::fromStdString( object.name ) ).arg( object.x ).arg( object.y ) } );
        item->setData( 0, objectIndexRole, static_cast<int>( i ) );
    }
    for ( const auto & [title, group] : groups ) {
        group->setText( 0, tr( "%1: %2" ).arg( title ).arg( group->childCount() ) );
        group->sortChildren( 0, Qt::AscendingOrder );
        _objects->addTopLevelItem( group );
    }
}

void MapView::showObject( const QTreeWidgetItem * item )
{
    const QVariant index = item == nullptr ? QVariant{} : item->data( 0, objectIndexRole );
    _marker->setVisible( index.isValid() );
    if ( !index.isValid() ) {
        _object->hide();
        return;
    }
    const h2::MapObject & object = _map->objects.at( static_cast<size_t>( index.toInt() ) );
    // The list already shows the name and the position.
    QStringList lines;
    for ( const h2::Property & property : object.properties ) {
        lines << QString( "%1: %2" ).arg( QString::fromStdString( property.name ), propertyText( property, ", " ) );
    }
    _object->setText( lines.join( '\n' ) );
    _object->setVisible( !lines.isEmpty() );
    // The details make the list smaller, which must not hide the chosen object.
    _object->parentWidget()->layout()->activate();
    _objects->scrollToItem( item );

    _marker->setPos( object.x * h2::mapTileSize, object.y * h2::mapTileSize );
    // Does nothing if it is visible already, so that the map does not jump after a click on it.
    _image->ensureVisible( _marker, 100, 100 );
}

QPoint MapView::tileAt( const QPoint & viewportPosition ) const
{
    const QPointF position = _image->mapToScene( viewportPosition ) / h2::mapTileSize;
    const QPoint tile( qFloor( position.x() ), qFloor( position.y() ) );
    return QRect( 0, 0, _map->size, _map->size ).contains( tile ) ? tile : QPoint( -1, -1 );
}

void MapView::showWhatIsAt( const QPoint & tile )
{
    if ( tile.x() < 0 ) {
        _position->clear();
        return;
    }
    QStringList parts{ tr( "Tile %1, %2" ).arg( tile.x() ).arg( tile.y() ) };
    for ( const h2::MapObject & object : _map->objects ) {
        if ( object.x == tile.x() && object.y == tile.y() ) {
            parts << QString::fromStdString( object.name );
        }
    }
    _position->setText( parts.join( " – " ) );
}

void MapView::selectObjectAt( const QPoint & tile )
{
    for ( int i = 0; i < _objects->topLevelItemCount(); ++i ) {
        QTreeWidgetItem * group = _objects->topLevelItem( i );
        for ( int k = 0; k < group->childCount(); ++k ) {
            const h2::MapObject & object = _map->objects.at( static_cast<size_t>( group->child( k )->data( 0, objectIndexRole ).toInt() ) );
            if ( object.x == tile.x() && object.y == tile.y() ) {
                _objects->setCurrentItem( group->child( k ) );
                return;
            }
        }
    }
    _objects->setCurrentItem( nullptr );
}

bool MapView::eventFilter( QObject * object, QEvent * event )
{
    if ( _map != nullptr ) {
        switch ( event->type() ) {
        case QEvent::MouseMove:
            showWhatIsAt( tileAt( static_cast<const QMouseEvent *>( event )->pos() ) );
            break;
        case QEvent::Leave:
            _position->clear();
            break;
        case QEvent::MouseButtonPress:
            _pressedAt = static_cast<const QMouseEvent *>( event )->pos();
            break;
        case QEvent::MouseButtonRelease: {
            // Otherwise the map was dragged.
            const auto * mouse = static_cast<const QMouseEvent *>( event );
            if ( mouse->button() == Qt::LeftButton && ( mouse->pos() - _pressedAt ).manhattanLength() < QApplication::startDragDistance() ) {
                selectObjectAt( tileAt( mouse->pos() ) );
            }
            break;
        }
        default:
            break;
        }
    }
    return QWidget::eventFilter( object, event );
}

void MapView::showEvent( QShowEvent * event )
{
    QWidget::showEvent( event );
    updateTimer();
}

void MapView::hideEvent( QHideEvent * event )
{
    QWidget::hideEvent( event );
    updateTimer();
}

void MapView::updateTimer()
{
    if ( _item == nullptr || !isVisible() || _image->zoom() < 1 ) {
        _timer.stop();
    }
    else if ( !_timer.isActive() ) {
        _timer.start();
    }
}
