#include "gallery.h"

#include <utility>

#include <QPainter>
#include <QStyledItemDelegate>

#include "image_store.h"

namespace
{
    constexpr int margin = 6;

    class ThumbnailDelegate : public QStyledItemDelegate
    {
    public:
        using QStyledItemDelegate::QStyledItemDelegate;

        QSize sizeHint( const QStyleOptionViewItem & /* option */, const QModelIndex & /* index */ ) const override
        {
            return static_cast<const QListView *>( parent() )->gridSize();
        }

        void paint( QPainter * painter, const QStyleOptionViewItem & option, const QModelIndex & index ) const override
        {
            painter->save();

            const QRect cell = option.rect.adjusted( 2, 2, -2, -2 );
            const bool selected = option.state.testFlag( QStyle::State_Selected );
            painter->fillRect( cell, selected ? option.palette.highlight() : option.palette.alternateBase() );

            const int textHeight = option.fontMetrics.height();
            const QRect textArea( cell.left() + margin, cell.bottom() - textHeight - 2, cell.width() - 2 * margin, textHeight );
            const QRect imageArea( cell.left() + margin, cell.top() + margin, cell.width() - 2 * margin, textArea.top() - cell.top() - 2 * margin );

            const QImage image = index.data( Qt::DecorationRole ).value<QImage>();
            if ( !image.isNull() ) {
                // Shrink large images, but show small ones at their real size.
                QSize size = image.size();
                if ( size.width() > imageArea.width() || size.height() > imageArea.height() ) {
                    size.scale( imageArea.size(), Qt::KeepAspectRatio );
                    painter->setRenderHint( QPainter::SmoothPixmapTransform );
                }
                QRect target( QPoint(), size );
                target.moveCenter( imageArea.center() );
                painter->drawImage( target, image );
            }

            painter->setPen( option.palette.color( selected ? QPalette::HighlightedText : QPalette::Text ) );
            const QString text = option.fontMetrics.elidedText( index.data().toString(), Qt::ElideRight, textArea.width() );
            painter->drawText( textArea, Qt::AlignCenter, text );

            painter->restore();
        }
    };
}

void GalleryModel::setStore( ImageStore * store )
{
    beginResetModel();
    _store = store;
    _items.clear();
    endResetModel();
}

void GalleryModel::setItems( std::vector<GalleryItem> items )
{
    beginResetModel();
    _items = std::move( items );
    endResetModel();
}

int GalleryModel::rowCount( const QModelIndex & parent ) const
{
    return parent.isValid() ? 0 : static_cast<int>( _items.size() );
}

QVariant GalleryModel::data( const QModelIndex & index, const int role ) const
{
    if ( !index.isValid() || index.row() >= rowCount() ) {
        return {};
    }

    const GalleryItem & item = _items[static_cast<size_t>( index.row() )];
    if ( role == Qt::DisplayRole || role == Qt::ToolTipRole ) {
        return item.title;
    }
    if ( role == Qt::DecorationRole && _store != nullptr && !item.file.isEmpty() ) {
        const auto frames = _store->load( item.file );
        const int frame = item.frame < 0 ? representativeFrame( *frames ) : item.frame;
        if ( frame >= 0 && frame < static_cast<int>( frames->size() ) ) {
            return ( *frames )[static_cast<size_t>( frame )].image;
        }
    }
    return {};
}

Gallery::Gallery( QWidget * parent )
    : QListView( parent )
    , _model( new GalleryModel( this ) )
{
    setModel( _model );
    setItemDelegate( new ThumbnailDelegate( this ) );
    setViewMode( QListView::IconMode );
    setResizeMode( QListView::Adjust );
    setMovement( QListView::Static );
    setUniformItemSizes( true );
    setVerticalScrollMode( QAbstractItemView::ScrollPerPixel );
    setThumbnailSize( 128 );
}

void Gallery::setStore( ImageStore * store )
{
    _model->setStore( store );
}

void Gallery::setItems( std::vector<GalleryItem> items )
{
    _model->setItems( std::move( items ) );
    scrollToTop();
}

void Gallery::setThumbnailSize( const int pixels )
{
    setGridSize( { pixels, pixels + fontMetrics().height() } );
}
