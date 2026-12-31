#pragma once

#include <memory>

#include <QElapsedTimer>
#include <QMainWindow>

#include "h2core/game_data.h"
#include "options.h"

class AssetBrowser;
class FileCache;
class ImageBrowser;
class ImageStore;
class MapBrowser;
class MediaBrowser;
class QAction;
class QLabel;
class QProgressBar;
class QStackedWidget;
class QTabWidget;
class UnitBrowser;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    // Keeps the FileCache at the given path. If it is empty, nothing is remembered.
    explicit MainWindow( const QString & cachePath = {}, QWidget * parent = nullptr );
    ~MainWindow() override;

    // Shows the progress until everything is there, meanwhile the window stays responsive.
    // Shows an error message and returns false if the folder has no usable game data.
    // Also returns false if the program is closed before the end.
    bool openGameFolder( const QString & dir );

    // Does the same as soon as the event loop runs. Call it before show(), so that the start page never appears.
    void openGameFolderLater( const QString & dir );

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

protected:
    void closeEvent( QCloseEvent * event ) override;

private:
    // The size, position and state of the window, the selected tab and the widths of the trees.
    void saveLayout() const;
    void restoreLayout();
    void chooseGameFolder();
    bool openAndRemember( const QString & dir );
    void showOptions();
    void applyOptions( const Options & options );
    void applyBackground();
    void applyFitting();
    void applyUnitOptions();
    void applySoundOptions();
    void applyExportOptions();
    h2::Variant variantOf( Options::Version version ) const;
    void listMapsAgain();
    void beginProgress( const QString & dir );
    void endProgress();
    void showProgress( const QString & step, int percent );

    Options _options;
    std::unique_ptr<FileCache> _cache;
    std::unique_ptr<ImageStore> _store;
    QString _openedFolder; // as it was chosen, the store has the path without links and network drives
    QStackedWidget * _pages;
    QWidget * _progressPage;
    QLabel * _progressTitle;
    QLabel * _progressStep;
    QProgressBar * _progressBar;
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
    QAction * _open;
    QAction * _export;
    QAction * _showOptions;
    QElapsedTimer _tabTimer; // valid between a click on a tab and the change
};
