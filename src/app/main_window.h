#pragma once

#include <memory>

#include <QElapsedTimer>
#include <QMainWindow>

class AssetBrowser;
class ImageBrowser;
class ImageStore;
class MapBrowser;
class MediaBrowser;
class QAction;
class QStackedWidget;
class QTabWidget;
class UnitBrowser;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow( QWidget * parent = nullptr );
    ~MainWindow() override;

    // Shows an error message and returns false if the folder has no usable game data.
    bool openGameFolder( const QString & dir );

    UnitBrowser * units() const
    {
        return _units;
    }

    AssetBrowser * spells() const
    {
        return _spells;
    }

    AssetBrowser * artifacts() const
    {
        return _artifacts;
    }

    AssetBrowser * mapObjects() const
    {
        return _mapObjects;
    }

    MapBrowser * maps() const
    {
        return _maps;
    }

    MediaBrowser * sounds() const
    {
        return _sounds;
    }

    MediaBrowser * music() const
    {
        return _music;
    }

    MediaBrowser * videos() const
    {
        return _videos;
    }

    ImageBrowser * sprites() const
    {
        return _sprites;
    }

    ImageBrowser * tiles() const
    {
        return _tiles;
    }

private:
    void chooseGameFolder();

    std::unique_ptr<ImageStore> _store;
    QStackedWidget * _pages;
    QTabWidget * _tabs;
    UnitBrowser * _units;
    AssetBrowser * _spells;
    AssetBrowser * _artifacts;
    AssetBrowser * _mapObjects;
    MapBrowser * _maps;
    MediaBrowser * _sounds;
    MediaBrowser * _music;
    MediaBrowser * _videos;
    ImageBrowser * _sprites;
    ImageBrowser * _tiles;
    QAction * _export;
    QElapsedTimer _tabTimer; // valid between a click on a tab and the change
};
