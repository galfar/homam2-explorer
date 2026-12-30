#pragma once

#include "browser.h"

class ImageStore;
class UnitView;

// The Units tab: a tree of races and units.
class UnitBrowser : public Browser
{
    Q_OBJECT

public:
    explicit UnitBrowser( QWidget * parent = nullptr );

    // The store must outlive the browser or the next call.
    void setStore( ImageStore * store );

    UnitView * view() const
    {
        return _view;
    }

    void exportSelection() override;

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    UnitBrowser( UnitView * view, QWidget * parent );

    ImageStore * _store = nullptr;
    UnitView * _view;
};
