#pragma once

#include <vector>

#include "browser.h"
#include "h2core/unit.h"

class Gallery;
class ImageStore;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class UnitView;
class ZoomSlider;

// The Units tab: a tree of races and units next to the selected unit, or a gallery of the selected race.
class UnitBrowser : public Browser
{
    Q_OBJECT

public:
    explicit UnitBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call.
    void setStore( ImageStore * store );

    void exportSelection() override;

    QTreeWidget * tree() const
    {
        return _tree;
    }

private:
    void showItem( const QTreeWidgetItem * item );
    void showGallery( bool gallery );
    void openGalleryItem( int row );

    ImageStore * _store = nullptr;
    QLineEdit * _filter;
    QTreeWidget * _tree;
    QStackedWidget * _stack;
    Gallery * _gallery;
    UnitView * _view;
    QLabel * _info;
    ZoomSlider * _zoom;
};
