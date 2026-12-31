#pragma once

#include <vector>

#include "browser.h"
#include "h2core/media.h"

class FileCache;
class MediaView;

// A tab for sounds, music or videos.
class MediaBrowser : public Browser
{
    Q_OBJECT

public:
    explicit MediaBrowser( QWidget * parent = nullptr );

    // The cache must outlive the browser or the next call.
    void setContents( FileCache * cache, std::vector<h2::MediaGroup> catalog );

    // Takes the titles from another catalog of the same files. What is open and plays stays as it is.
    void setTitles( const std::vector<h2::MediaGroup> & catalog );

    // Whether the next file of the group plays when one ends.
    void setPlaylist( bool isPlaylist )
    {
        _isPlaylist = isPlaylist;
    }

    void exportSelection() override;

    MediaView * view() const
    {
        return _view;
    }

protected:
    void showItem( QTreeWidgetItem * item ) override;

private:
    MediaBrowser( MediaView * view, QWidget * parent );

    void playNext();
    const h2::MediaFile & fileOf( const QTreeWidgetItem * item ) const;

    bool _isPlaylist = false;
    FileCache * _cache = nullptr;
    std::vector<h2::MediaGroup> _catalog;
    MediaView * _view;
};
