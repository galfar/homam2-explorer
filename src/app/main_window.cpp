#include "main_window.h"

#include <exception>
#include <utility>
#include <vector>

#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFileDialog>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QTabBar>
#include <QTabWidget>
#include <QVBoxLayout>

#include "asset_browser.h"
#include "h2core/asset.h"
#include "h2core/catalog.h"
#include "h2core/map.h"
#include "h2core/media.h"
#include "image_browser.h"
#include "image_store.h"
#include "map_browser.h"
#include "media_browser.h"
#include "timing.h"
#include "unit_browser.h"

namespace
{
    // Calls a function and logs how long it takes.
    template <typename Function>
    auto timed( const char * step, const Function & function, const int line = __builtin_LINE() )
    {
        const StepTiming timing( step, 1, __FILE__, line );
        return function();
    }
}

MainWindow::MainWindow( QWidget * parent )
    : QMainWindow( parent )
    , _pages( new QStackedWidget )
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
    startLayout->addStretch();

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
    _pages->addWidget( start );
    _pages->addWidget( _tabs );
    setCentralWidget( _pages );

    QMenu * file = menuBar()->addMenu( tr( "&File" ) );
    // Shortcuts are set separately because Qt before 6.3 has no addAction() that takes them in this order.
    file->addAction( tr( "&Open game folder…" ), this, &MainWindow::chooseGameFolder )->setShortcut( QKeySequence::Open );
    _export = file->addAction( tr( "&Export selection…" ), this, [this]() { static_cast<Browser *>( _tabs->currentWidget() )->exportSelection(); } );
    _export->setShortcut( QKeySequence( Qt::CTRL | Qt::Key_E ) );
    _export->setEnabled( false );
    file->addSeparator();
    file->addAction( tr( "&Quit" ), this, &QWidget::close )->setShortcut( QKeySequence::Quit );

    connect( startButton, &QPushButton::clicked, this, &MainWindow::chooseGameFolder );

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

bool MainWindow::openGameFolder( const QString & dir )
{
    QElapsedTimer time;
    time.start();
    try {
        auto store = timed( "Open the archives", [&]() { return std::make_unique<ImageStore>( dir ); } );
        std::vector<h2::AssetGroup> spells = timed( "List spells", [&]() { return h2::spellCatalog( store->data() ); } );
        std::vector<h2::AssetGroup> artifacts = timed( "List artifacts", [&]() { return h2::artifactCatalog( store->data() ); } );
        std::vector<h2::AssetGroup> mapObjects = timed( "List map objects", [&]() { return h2::mapObjectCatalog( store->data() ); } );
        std::vector<h2::MapGroup> maps = timed( "List maps", [&]() { return h2::mapCatalog( store->data() ); } );
        std::vector<h2::MediaGroup> sounds = timed( "List sounds", [&]() { return h2::soundCatalog( store->data() ); } );
        std::vector<h2::MediaGroup> music = timed( "List music", [&]() { return h2::musicCatalog( store->data() ); } );
        std::vector<h2::MediaGroup> videos = timed( "List videos", [&]() { return h2::videoCatalog( store->data() ); } );
        const h2::ImageGroup sprites = timed( "List sprites", [&]() { return h2::spriteCatalog( store->data() ); } );
        const h2::ImageGroup tiles = timed( "List tiles", [&]() { return h2::tileCatalog( store->data() ); } );

        const StepTiming timing( "Fill the tabs" );
        // The old store has to stay alive until no browser uses it.
        _units->setStore( store.get() );
        _spells->setContents( store.get(), std::move( spells ) );
        _artifacts->setContents( store.get(), std::move( artifacts ) );
        _mapObjects->setContents( store.get(), std::move( mapObjects ) );
        _maps->setContents( store.get(), std::move( maps ) );
        _sounds->setContents( std::move( sounds ) );
        _music->setContents( std::move( music ) );
        _videos->setContents( std::move( videos ) );
        _sprites->setContents( store.get(), sprites );
        _tiles->setContents( store.get(), tiles );
        _store = std::move( store );
    }
    catch ( const std::exception & error ) {
        qWarning().noquote() << "Cannot open the game folder" << QDir::toNativeSeparators( dir ) + ":" << QString::fromStdString( error.what() );
        QMessageBox::warning( this, tr( "Cannot open the game folder" ), QString::fromStdString( error.what() ) );
        return false;
    }

    qInfo().noquote() << "Opened the game folder" << QDir::toNativeSeparators( dir ) << "in" << elapsedText( time ) + ", The Price of Loyalty:"
                      << ( _store->data().hasPriceOfLoyalty() ? "yes" : "no" );
    _pages->setCurrentWidget( _tabs );
    _export->setEnabled( true );
    setWindowTitle( tr( "%1 - HoMaM2 Explorer" ).arg( QDir::toNativeSeparators( dir ) ) );
    return true;
}

void MainWindow::chooseGameFolder()
{
    QSettings settings;
    const QString dir = QFileDialog::getExistingDirectory( this, tr( "Open game folder" ), settings.value( "gameFolder" ).toString() );
    if ( dir.isEmpty() ) {
        return;
    }
    qInfo().noquote() << "Game folder chosen:" << QDir::toNativeSeparators( dir );
    if ( openGameFolder( dir ) ) {
        settings.setValue( "gameFolder", dir );
    }
}
