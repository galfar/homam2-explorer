#pragma once

#include <memory>

#include <QTimer>
#include <QWidget>

#include "h2core/map.h"

class ImageStore;
class ImageView;
class MapItem;
class QFormLayout;
class QGraphicsRectItem;
class QLabel;
class QTreeWidget;
class QTreeWidgetItem;

// Shows a map, which is animated unless it is zoomed out, next to its texts, rules and a list of its objects.
class MapView : public QWidget
{
    Q_OBJECT

public:
    explicit MapView( QWidget * parent = nullptr );
    ~MapView() override;

    // The store must outlive the view or the next call of a function below. Shows errors instead of throwing them.
    void openMap( ImageStore & store, const h2::MapFile & file );

    void clear();

    ImageView * imageView() const
    {
        return _image;
    }

    QTreeWidget * objectList() const
    {
        return _objects;
    }

protected:
    void showEvent( QShowEvent * event ) override;
    void hideEvent( QHideEvent * event ) override;

    // Watches the mouse over the map.
    bool eventFilter( QObject * object, QEvent * event ) override;

private:
    void showDetails( const h2::Map & map );
    void showObject( const QTreeWidgetItem * item );
    void showWhatIsAt( const QPoint & tile );
    void selectObjectAt( const QPoint & tile );
    QPoint tileAt( const QPoint & viewportPosition ) const;
    void updateTimer();

    std::unique_ptr<const h2::Map> _map;
    MapItem * _item = nullptr;
    QGraphicsRectItem * _marker;
    int _step = 0;
    QTimer _timer;
    QPoint _pressedAt;

    ImageView * _image;
    QLabel * _error;
    QLabel * _position;
    QLabel * _title;
    QLabel * _description;
    QFormLayout * _properties;
    QTreeWidget * _objects;
    QLabel * _object;
};
