#include "main_window.h"

#include <algorithm>
#include <atomic>
#include <exception>
#include <filesystem>
#include <memory>
#include <utility>
#include <vector>

#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFileDialog>
#include <QFileInfo>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QThread>
#include <QVBoxLayout>

#include "about_dialog.h"
#include "asset_browser.h"
#include "file_cache.h"
#include "h2core/asset.h"
#include "h2core/catalog.h"
#include "h2core/fheroes2_folder.h"
#include "h2core/map.h"
#include "h2core/media.h"
#include "image_browser.h"
#include "image_store.h"
#include "image_view.h"
#include "map_browser.h"
#include "media_browser.h"
#include "media_view.h"
#include "options_dialog.h"
#include "problem_log.h"
#include "timing.h"
#include "unit_browser.h"
#include "unit_view.h"

namespace
{
    // Calls a function and logs how long it takes.
    template <typename Function>
    auto timed( const char * step, const Function & function, const int line = __builtin_LINE() )
    {
        const StepTiming timing( step, 1, __FILE__, line );
        return function();
    }

    constexpr const char * windowGroup = "window";

    // Everything that the tabs show.
    struct Contents
    {
        std::unique_ptr<ImageStore> store;
        std::vector<h2::AssetGroup> spells;
        std::vector<h2::AssetGroup> artifacts;
        std::vector<h2::AssetGroup> mapObjects;
        std::vector<h2::MapGroup> maps;
        std::vector<h2::MediaGroup> sounds;
        std::vector<h2::MediaGroup> music;
        std::vector<h2::MediaGroup> videos;
        h2::ImageGroup sprites;
        h2::ImageGroup tiles;
    };

    // 'progress' gets a description and the percentage that is done. Exceptions from it end the loading.
    template <typename Progress>
    Contents loadContents( const QString & dir, const std::filesystem::path & fheroes2Dir, const QString & cachePath, const Progress & progress )
    {
        // Reading the maps takes most of the time by far if they are not in the cache, then come the videos.
        constexpr int mapsBegin = 5;
        constexpr int mapsEnd = 80;

        Contents contents;
        progress( MainWindow::tr( "Opening the archives…" ), 0 );
        contents.store = timed( "Open the archives", [&]() { return std::make_unique<ImageStore>( dir ); } );
        const h2::GameData & data = contents.store->data();
        contents.spells = timed( "List spells", [&]() { return h2::spellCatalog( data ); } );
        contents.artifacts = timed( "List artifacts", [&]() { return h2::artifactCatalog( data ); } );
        contents.mapObjects = timed( "List map objects", [&]() { return h2::mapObjectCatalog( data ); } );
        contents.maps = timed( "List maps", [&]() {
            // The one of the window belongs to another thread.
            FileCache cache( cachePath );
            return h2::mapCatalog(
                data, h2::fheroes2Dirs( fheroes2Dir ),
                [&]( const size_t done, const size_t total ) {
                    progress( MainWindow::tr( "Reading map %1 of %2…" ).arg( done + 1 ).arg( total ),
                              mapsBegin + static_cast<int>( done * ( mapsEnd - mapsBegin ) / total ) );
                },
                [&]( const auto & file, const auto & read ) { return cache.mapHeader( file, read ); } );
        } );
        progress( MainWindow::tr( "Looking for sounds, music and videos…" ), mapsEnd );
        contents.sounds = timed( "List sounds", [&]() { return h2::soundCatalog( data ); } );
        contents.music = timed( "List music", [&]() { return h2::musicCatalog( data ); } );
        contents.videos = timed( "List videos", [&]() { return h2::videoCatalog( data ); } );
        progress( MainWindow::tr( "Listing the images…" ), 95 );
        contents.sprites = timed( "List sprites", [&]() { return h2::spriteCatalog( data ); } );
        contents.tiles = timed( "List tiles", [&]() { return h2::tileCatalog( data ); } );
        return contents;
    }

    struct Cancelled
    {};
}

MainWindow::MainWindow( const QString & cachePath, QWidget * parent )
    : QMainWindow( parent )
    , _options( Options::load() )
    , _cache( std::make_unique<FileCache>( cachePath ) )
    , _pages( new QStackedWidget )
    , _progressPage( new QWidget )
    , _progressTitle( new QLabel )
    , _progressStep( new QLabel )
    , _progressBar( new QProgressBar )
    , _tabs( new QTabWidget )
    , _units( new UnitBrowser )
    , _spells( new AssetBrowser )
    , _artifacts( new AssetBrowser )
    , _mapObjects( new AssetBrowser )
    , _maps( new MapBrowser )
    , _sounds( new MediaBrowser )
    , _music( new MediaBrowser )
    , _videos( new MediaBrowser )
    , _sprites( new ImageBrowser )
    , _tiles( new ImageBrowser )
{
    setWindowTitle( tr( "HoMaM2 Explorer" ) );
    resize( 1200, 800 );

    auto * start = new QWidget;
    auto * startLayout = new QVBoxLayout( start );
    auto * startButton = new QPushButton( tr( "Open game folder…" ) );
    startLayout->addStretch();
    startLayout->addWidget( new QLabel( tr( "Choose the folder where Heroes of Might and Magic II is installed, the one that contains DATA." ) ), 0, Qt::AlignCenter );
    startLayout->addWidget( startButton, 0, Qt::AlignCenter );
    // The scripts of fheroes2 copy the game data to one of its folders.
    for ( const std::filesystem::path & dir : h2::fheroes2Dirs( toPath( _options.fheroes2Folder ) ) ) {
        if ( h2::isGameDir( dir ) ) {
            const QString path = QString::fromStdString( dir.u8string() );
            auto * button = new QPushButton( tr( "Open the game data of fheroes2 in %1" ).arg( toText( dir ) ) );
            connect( button, &QPushButton::clicked, this, [this, path]() { openAndRemember( path ); } );
            startLayout->addWidget( button, 0, Qt::AlignCenter );
        }
    }
    startLayout->addStretch();

    auto * progressLayout = new QVBoxLayout( _progressPage );
    _progressBar->setFixedWidth( 400 );
    _progressBar->setTextVisible( false );
    progressLayout->addStretch();
    progressLayout->addWidget( _progressTitle, 0, Qt::AlignCenter );
    progressLayout->addWidget( _progressBar, 0, Qt::AlignCenter );
    progressLayout->addWidget( _progressStep, 0, Qt::AlignCenter );
    progressLayout->addStretch();

    _tabs->addTab( _units, tr( "Units" ) );
    _tabs->addTab( _spells, tr( "Spells" ) );
    _tabs->addTab( _artifacts, tr( "Artifacts" ) );
    _tabs->addTab( _mapObjects, tr( "Map objects" ) );
    _tabs->addTab( _maps, tr( "Maps" ) );
    _tabs->addTab( _sounds, tr( "Sounds" ) );
    _tabs->addTab( _music, tr( "Music" ) );
    _tabs->addTab( _videos, tr( "Videos" ) );
    _tabs->addTab( _sprites, tr( "Sprites" ) );
    _tabs->addTab( _tiles, tr( "Tiles" ) );
    for ( int i = 0; i < _tabs->count(); ++i ) {
        _tabs->widget( i )->setWindowTitle( _tabs->tabText( i ) ); // for the names of exported files
    }
    _pages->addWidget( start );
    _pages->addWidget( _progressPage );
    _pages->addWidget( _tabs );
    setCentralWidget( _pages );

    QMenu * file = menuBar()->addMenu( tr( "&File" ) );
    // Shortcuts are set separately because Qt before 6.3 has no addAction() that takes them in this order.
    _open = file->addAction( tr( "&Open game folder…" ), this, &MainWindow::chooseGameFolder );
    _open->setShortcut( QKeySequence::Open );
    _export = file->addAction( tr( "&Export selection…" ), this, [this]() { static_cast<Browser *>( _tabs->currentWidget() )->exportSelection(); } );
    _export->setShortcut( QKeySequence( Qt::CTRL | Qt::Key_E ) );
    // Also for a right click in the trees, which selects the item first.
    for ( const Browser * browser : _tabs->findChildren<Browser *>() ) {
        browser->tree()->addAction( _export );
        browser->tree()->setContextMenuPolicy( Qt::ActionsContextMenu );
    }
    _export->setEnabled( false );
    file->addSeparator();
    // macOS shows it in the menu of the program instead.
    _showOptions = file->addAction( tr( "&Options…" ), this, &MainWindow::showOptions );
    _showOptions->setShortcut( QKeySequence( Qt::CTRL | Qt::Key_Comma ) );
    _showOptions->setMenuRole( QAction::PreferencesRole );
    file->addSeparator();
    file->addAction( tr( "&Quit" ), this, &QWidget::close )->setShortcut( QKeySequence::Quit );

    QMenu * help = menuBar()->addMenu( tr( "&Help" ) );
    // macOS shows it in the menu of the program instead.
    help->addAction( tr( "&About HoMaM2 Explorer" ), this, [this]() { showAbout( this ); } )->setMenuRole( QAction::AboutRole );

    connect( startButton, &QPushButton::clicked, this, &MainWindow::chooseGameFolder );

    // Names for the settings, which stay the same in every language and order.
    _units->setObjectName( "units" );
    _spells->setObjectName( "spells" );
    _artifacts->setObjectName( "artifacts" );
    _mapObjects->setObjectName( "mapObjects" );
    _maps->setObjectName( "maps" );
    _sounds->setObjectName( "sounds" );
    _music->setObjectName( "music" );
    _videos->setObjectName( "videos" );
    _sprites->setObjectName( "sprites" );
    _tiles->setObjectName( "tiles" );
    restoreLayout();
    applyBackground();
    applyFitting();
    applyUnitOptions();
    applySoundOptions();
    applyExportOptions();

    // A click is known before the tab changes, so that the time to lay it out counts too.
    connect( _tabs, &QTabWidget::tabBarClicked, this, [this]( const int index ) {
        if ( index >= 0 && index != _tabs->currentIndex() ) {
            _tabTimer.start();
        }
    } );
    connect( _tabs, &QTabWidget::currentChanged, this, [this]( const int index ) {
        if ( !_tabTimer.isValid() ) {
            _tabTimer.start();
        }
        logWhenPainted( this, "Show tab " + _tabs->tabText( index ), _tabTimer );
        _tabTimer.invalidate();
    } );
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent( QCloseEvent * event )
{
    saveLayout();
    QMainWindow::closeEvent( event );
}

void MainWindow::saveLayout() const
{
    QSettings settings;
    settings.beginGroup( windowGroup );
    settings.setValue( "geometry", saveGeometry() );
    settings.setValue( "tab", _tabs->currentWidget()->objectName() );
    for ( const Browser * browser : _tabs->findChildren<Browser *>() ) {
        settings.setValue( "splitters/" + browser->objectName(), browser->splitter()->saveState() );
    }
}

void MainWindow::restoreLayout()
{
    QSettings settings;
    settings.beginGroup( windowGroup );
    // Qt moves the window if it would be outside of the screens. Missing or damaged values change nothing.
    restoreGeometry( settings.value( "geometry" ).toByteArray() );
    const QString tab = settings.value( "tab" ).toString();
    for ( Browser * browser : _tabs->findChildren<Browser *>() ) {
        browser->splitter()->restoreState( settings.value( "splitters/" + browser->objectName() ).toByteArray() );
        if ( browser->objectName() == tab ) {
            _tabs->setCurrentWidget( browser );
        }
    }
}

bool MainWindow::openGameFolder( const QString & dir )
{
    QElapsedTimer time;
    time.start();

    // This also hides the tabs. Hidden views do nothing, so only the thread below uses the game data.
    beginProgress( dir );

    Contents contents;
    std::exception_ptr error;
    std::atomic<bool> isCancelled = false;
    const std::filesystem::path fheroes2Dir = toPath( _options.fheroes2Folder );
    const std::unique_ptr<QThread> thread( QThread::create( [&]() {
        try {
            contents = loadContents( dir, fheroes2Dir, _cache->path(), [&]( const QString & step, const int percent ) {
                if ( isCancelled ) {
                    throw Cancelled{};
                }
                QMetaObject::invokeMethod( this, [this, step, percent]() { showProgress( step, percent ); }, Qt::QueuedConnection );
            } );
        }
        catch ( ... ) {
            error = std::current_exception();
        }
    } ) );

    QEventLoop loop;
    bool isFinished = false;
    connect( thread.get(), &QThread::finished, &loop, [&]() {
        isFinished = true;
        loop.quit();
    } );
    thread->start();
    // Closing the program ends this loop early.
    loop.exec();
    isCancelled = !isFinished;
    thread->wait();

    if ( !isFinished ) {
        qInfo().noquote() << "Closed while opening the game folder" << QDir::toNativeSeparators( dir );
        endProgress();
        return false;
    }

    try {
        if ( error ) {
            std::rethrow_exception( error );
        }

        forgetProblems();
        try {
            h2::checkArtwork();
        }
        catch ( const h2::ArtworkError & artworkError ) {
            // Not a reason to stop, the original images are there.
            logProblem( {}, artworkError );
        }

        const StepTiming timing( "Fill the tabs" );
        // The old store has to stay alive until no browser uses it.
        ImageStore * const store = contents.store.get();
        _units->setStore( store );
        _spells->setContents( store, std::move( contents.spells ) );
        _artifacts->setContents( store, std::move( contents.artifacts ) );
        _mapObjects->setContents( store, std::move( contents.mapObjects ) );
        _maps->setContents( store, _cache.get(), std::move( contents.maps ) );
        _sounds->setContents( _cache.get(), std::move( contents.sounds ) );
        _music->setContents( _cache.get(), std::move( contents.music ) );
        _videos->setContents( _cache.get(), std::move( contents.videos ) );
        _sprites->setContents( store, contents.sprites );
        _tiles->setContents( store, contents.tiles );
        _store = std::move( contents.store );
        _openedFolder = QFileInfo( dir ).absoluteFilePath();
        applyUnitOptions();
        applySoundOptions();
    }
    catch ( const std::exception & exception ) {
        const QString reason = QString::fromStdString( exception.what() );
        qWarning().noquote() << "Cannot open the game folder" << QDir::toNativeSeparators( dir ) + ":" << reason;
        endProgress();
        QMessageBox::warning( this, tr( "Cannot open the game folder" ), reason );
        return false;
    }

    qInfo().noquote() << "Opened the game folder" << QDir::toNativeSeparators( dir ) << "in" << elapsedText( time ) + ", The Price of Loyalty:"
                      << ( _store->data().hasPriceOfLoyalty() ? "yes" : "no" );
    endProgress();
    setWindowTitle( tr( "%1 - HoMaM2 Explorer" ).arg( QDir::toNativeSeparators( dir ) ) );
    return true;
}

void MainWindow::openGameFolderLater( const QString & dir )
{
    beginProgress( dir );
    QMetaObject::invokeMethod( this, [this, dir]() { openGameFolder( dir ); }, Qt::QueuedConnection );
}

void MainWindow::beginProgress( const QString & dir )
{
    _open->setEnabled( false );
    _showOptions->setEnabled( false );
    _export->setEnabled( false );
    _progressTitle->setText( tr( "Opening %1" ).arg( QDir::toNativeSeparators( dir ) ) );
    _pages->setCurrentWidget( _progressPage );
    showProgress( {}, 0 );
}

// Shows the tabs if a folder is open, otherwise the start page.
void MainWindow::endProgress()
{
    _open->setEnabled( true );
    _showOptions->setEnabled( true );
    _export->setEnabled( _store != nullptr );
    _pages->setCurrentIndex( _store != nullptr ? _pages->indexOf( _tabs ) : 0 );
}

void MainWindow::showProgress( const QString & step, const int percent )
{
    _progressStep->setText( step );
    _progressBar->setValue( percent );
}

void MainWindow::chooseGameFolder()
{
    const QString dir = QFileDialog::getExistingDirectory( this, tr( "Open game folder" ), _options.gameFolder );
    if ( !dir.isEmpty() ) {
        openAndRemember( dir );
    }
}

bool MainWindow::openAndRemember( const QString & dir )
{
    qInfo().noquote() << "Game folder chosen:" << QDir::toNativeSeparators( dir );
    if ( !openGameFolder( dir ) ) {
        return false;
    }
    _options.gameFolder = dir;
    Options::saveGameFolder( dir );
    return true;
}

void MainWindow::showOptions()
{
    Options options = _options;
    if ( _store != nullptr ) {
        // It can also come from the command line.
        options.gameFolder = _openedFolder;
    }
    OptionsDialog dialog( options, this );
    connect( &dialog, &OptionsDialog::applied, this, &MainWindow::applyOptions );
    dialog.exec();
}

void MainWindow::applyOptions( const Options & options )
{
    const Options old = _options;
    _options = options;
    _options.gameFolder = old.gameFolder; // until the new one is open
    _options.save();

    applyBackground();
    if ( options.fitsPictures != old.fitsPictures ) {
        // Otherwise the buttons in the tabs stay as they are.
        applyFitting();
    }
    const bool hasOtherFheroes2 = options.fheroes2Folder != old.fheroes2Folder;
    if ( hasOtherFheroes2 ) {
        qInfo().noquote() << "fheroes2 folder chosen:" << ( options.fheroes2Folder.isEmpty() ? "automatic" : QDir::toNativeSeparators( options.fheroes2Folder ) );
    }
    const bool isOtherGame = !options.gameFolder.isEmpty() && ( _store == nullptr || QDir( options.gameFolder ) != QDir( _openedFolder ) );
    const bool isOpened = isOtherGame && openAndRemember( options.gameFolder );
    if ( hasOtherFheroes2 && !isOpened ) {
        listMapsAgain();
    }
    applyUnitOptions();
    applySoundOptions();
    applyExportOptions();
}

void MainWindow::applyBackground()
{
    for ( ImageView * view : _tabs->findChildren<ImageView *>() ) {
        view->setBackground( _options.background );
    }
}

void MainWindow::applyFitting()
{
    for ( ImageView * view : _tabs->findChildren<ImageView *>() ) {
        view->setFitting( _options.fitsPictures );
    }
}

void MainWindow::applyUnitOptions()
{
    UnitView * view = _units->view();
    view->setAnimation( _options.animationSpeed, _options.repeatsAnimations, _options.pauseMs );
    view->setVariant( variantOf( _options.sprites ) );
}

h2::Variant MainWindow::variantOf( const Options::Version version ) const
{
    const bool isCorrected = version == Options::Version::Corrected
                             || ( version == Options::Version::Automatic && !findFheroes2( _openedFolder, _options.fheroes2Folder ).empty() );
    return isCorrected ? h2::Variant::Fheroes2 : h2::Variant::Original;
}

void MainWindow::applySoundOptions()
{
    for ( const MediaBrowser * browser : { _sounds, _music, _videos } ) {
        browser->view()->setAutoPlay( _options.playsSelected );
        browser->view()->setVolume( _options.soundVolume, _options.musicVolume );
    }
    _units->view()->setVolume( _options.soundVolume );
    _music->setPlaylist( _options.playsNextMusic );

    std::filesystem::path soundFont = toPath( _options.soundFont );
    if ( !h2::isSoundFont( soundFont ) ) {
        soundFont = findSoundFont( _openedFolder, _options.fheroes2Folder );
    }
    _music->view()->setSoundFont( soundFont );
    if ( _store != nullptr ) {
        _music->setTitles( h2::musicCatalog( _store->data(), variantOf( _options.midiTitles ) ) );
    }
}

void MainWindow::applyExportOptions()
{
    h2::ExportOptions options;
    options.cells = _options.sheetCells;
    options.asSheet = _options.exportsSheets;
    for ( Browser * browser : _tabs->findChildren<Browser *>() ) {
        browser->setExportOptions( _options.exportNaming, options );
    }
}

void MainWindow::listMapsAgain()
{
    if ( _store == nullptr ) {
        return;
    }
    const StepTiming timing( "List maps again" );
    _maps->setContents( _store.get(), _cache.get(),
                        h2::mapCatalog( _store->data(), h2::fheroes2Dirs( toPath( _options.fheroes2Folder ) ), {},
                                        [this]( const auto & file, const auto & read ) { return _cache->mapHeader( file, read ); } ) );
}
