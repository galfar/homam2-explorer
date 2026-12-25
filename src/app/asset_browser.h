#pragma once

#include <vector>

#include "browser.h"
#include "h2core/asset.h"

class AssetView;
class ImageStore;

// The Spells, Artifacts and Map objects tabs: a tree of groups and assets.
class AssetBrowser : public Browser
{
    Q_OBJECT

public:
    explicit AssetBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call.
    void setContents( ImageStore * store, std::vector<h2::AssetGroup> catalog );

    void exportSelection() override;

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    AssetBrowser( AssetView * view, QWidget * parent );

    const h2::Asset & assetOf( const QTreeWidgetItem * item ) const;

    ImageStore * _store = nullptr;
    std::vector<h2::AssetGroup> _catalog;
    AssetView * _view;
};
