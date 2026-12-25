#pragma once

#include <vector>

#include "browser.h"
#include "h2core/media.h"

class MediaView;

// A tab for sounds, music or videos.
class MediaBrowser : public Browser
{
    Q_OBJECT

public:
    explicit MediaBrowser( QWidget * parent = nullptr );

    void setContents( std::vector<h2::MediaGroup> catalog );

    void exportSelection() override;

    MediaView * view() const
    {
        return _view;
    }

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    MediaBrowser( MediaView * view, QWidget * parent );

    const h2::MediaFile & fileOf( const QTreeWidgetItem * item ) const;

    std::vector<h2::MediaGroup> _catalog;
    MediaView * _view;
};
