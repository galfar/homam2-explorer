#pragma once

#include "browser.h"
#include "h2core/catalog.h"

class ImageStore;

// The Sprites and Tiles tabs: a tree of groups, files and frames. The terrain also has groups of frames.
// A frame is shown on its own, a file or a group as a gallery of what is directly inside. If that is just one frame,
// it is shown as if it was selected itself.
class ImageBrowser : public Browser
{
    Q_OBJECT

public:
    explicit ImageBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call.
    void setContents( ImageStore * store, const h2::ImageGroup & catalog );

    void exportSelection() override;

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    ImageBrowser( ImageView * view, QWidget * parent );

    void addGroup( QTreeWidgetItem * parent, const h2::ImageGroup & group );
    void addFrames( QTreeWidgetItem * parent );

    // The frame if there is nothing else inside of the item, otherwise the item itself.
    QTreeWidgetItem * singleFrame( QTreeWidgetItem * item );

    ImageStore * _store = nullptr;
    ImageView * _view;
};
