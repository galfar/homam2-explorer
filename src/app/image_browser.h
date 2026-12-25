#pragma once

#include <vector>

#include <QString>
#include <QWidget>

#include "h2core/catalog.h"

class Gallery;
class ImageStore;
class ImageView;
class QLabel;
class QLineEdit;
class QSlider;
class QStackedWidget;
class QTreeWidget;
class QTreeWidgetItem;

// One tab: a tree of groups, files and frames next to a view of the selected one.
// A frame is shown on its own, a file or a group as a gallery of what is directly inside.
class ImageBrowser : public QWidget
{
    Q_OBJECT

public:
    explicit ImageBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call. It can be null, which clears the browser.
    void setContents( ImageStore * store, const h2::ImageGroup & catalog );

    // Asks where to save the selected frame, file or group.
    void exportSelection();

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
    void zoomSliderMoved( int value );
    void updateZoomLabel();
    void showGallery( bool gallery );
    void exportFiles( const std::vector<QString> & files );

    ImageStore * _store = nullptr;
    QLineEdit * _filter;
    QTreeWidget * _tree;
    QStackedWidget * _stack;
    Gallery * _gallery;
    ImageView * _view;
    QLabel * _info;
    QSlider * _zoom;
    QLabel * _zoomLabel;
};
