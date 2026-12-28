#pragma once

#include <vector>

#include "browser.h"
#include "h2core/map.h"

class FileCache;
class ImageStore;
class MapView;

// The Maps tab.
class MapBrowser : public Browser
{
    Q_OBJECT

public:
    explicit MapBrowser( QWidget * parent = nullptr );

    // The store and the cache must outlive the browser or the next call.
    void setContents( ImageStore * store, FileCache * cache, std::vector<h2::MapGroup> catalog );

    void exportSelection() override;

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    MapBrowser( MapView * view, QWidget * parent );

    const h2::MapFile & mapOf( const QTreeWidgetItem * item ) const;

    ImageStore * _store = nullptr;
    FileCache * _cache = nullptr;
    std::vector<h2::MapGroup> _catalog;
    MapView * _view;
};
