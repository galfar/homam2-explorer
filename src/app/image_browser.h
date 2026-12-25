#pragma once

#include <vector>

#include <QString>

#include "browser.h"
#include "h2core/catalog.h"

class Gallery;
class ImageStore;
class ImageView;
class QLabel;
class QLineEdit;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;
class ZoomSlider;

// One tab: a tree of groups, files and frames next to a view of the selected one.
// A frame is shown on its own, a file or a group as a gallery of what is directly inside.
class ImageBrowser : public Browser
{
    Q_OBJECT

public:
    explicit ImageBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call. It can be null, which clears the browser.
    void setContents( ImageStore * store, const h2::ImageGroup & catalog );

    void exportSelection() override;

    QTreeWidget * tree() const
    {
        return _tree;
    }

private:
    void addGroup( QTreeWidgetItem * parent, const h2::ImageGroup & group );
    void addFrames( QTreeWidgetItem * fileItem );
    void showItem( QTreeWidgetItem * item );
    void openGalleryItem( int row );
    void applyFilter( const QString & text );
    void showGallery( bool gallery );

    ImageStore * _store = nullptr;
    QLineEdit * _filter;
    QTreeWidget * _tree;
    QStackedWidget * _stack;
    Gallery * _gallery;
    ImageView * _view;
    QLabel * _info;
    ZoomSlider * _zoom;
};
