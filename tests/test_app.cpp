#include <algorithm>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include <QAction>
#include <QApplication>
#include <QBackingStore>
#include <QCheckBox>
#include <QColor>
#include <QComboBox>
#include <QDebug>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QScreen>
#include <QScrollBar>
#include <QSettings>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTransform>
#include <QTreeWidget>

#include "asset_browser.h"
#include "check.h"
#include "elided_label.h"
#include "export_dialog.h"
#include "file_cache.h"
#include "gallery.h"
#include "game_folder.h"
#include "h2core/map.h"
#include "image_browser.h"
#include "image_store.h"
#include "image_view.h"
#include "log_file.h"
#include "main_window.h"
#include "map_browser.h"
#include "map_view.h"
#include "media_browser.h"
#include "media_view.h"
#include "options.h"
#include "options_dialog.h"
#include "problem_log.h"
#include "sound_player.h"
#include "timing.h"
#include "unit_browser.h"
#include "unit_view.h"
#include "volume.h"
#include "zoom_slider.h"

namespace
{
    QTreeWidgetItem * findItem( const QTreeWidget * tree, const QString & text )
    {
        const QList<QTreeWidgetItem *> found = tree->findItems( text, Qt::MatchContains | Qt::MatchRecursive );
        return found.isEmpty() ? nullptr : found.front();
    }

    void capture( MainWindow & window, const QString & name )
    {
        QApplication::processEvents();
        CHECK( window.grab().save( "test_app_images/" + name + ".png" ) );
    }

    // Selects the item whose text contains 'text' and captures the window.
    template <typename BrowserType>
    QTreeWidgetItem * select( MainWindow & window, const BrowserType * browser, const QString & text, const QString & name )
    {
        QTreeWidgetItem * item = findItem( browser->tree(), text );
        CHECK( item != nullptr );
        if ( item != nullptr ) {
            browser->tree()->setCurrentItem( item );
            capture( window, name );
        }
        return item;
    }

    // Keeps dialogs off the screen, like the main window.
    class HideWindows : public QObject
    {
    public:
        using QObject::QObject;

        bool eventFilter( QObject * object, QEvent * event ) override
        {
            if ( event->type() == QEvent::Polish ) {
                if ( auto * widget = qobject_cast<QWidget *>( object ); widget != nullptr && widget->isWindow() ) {
                    widget->setAttribute( Qt::WA_DontShowOnScreen );
                }
            }
            return QObject::eventFilter( object, event );
        }
    };

    // Exports the selection of a tab and chooses 'path' in the dialog that opens, a folder or for single images a file.
    // 'action' starts the export, without it the browser is asked directly.
    void exportTo( Browser * browser, const QString & path, QAction * action = nullptr )
    {
        const QString dir = QFileInfo( path ).isDir() ? path : QFileInfo( path ).path();
        const QString last = lastExportFolder();
        bool answered = false;
        QTimer::singleShot( 0, browser, [&]() {
            auto * dialog = qobject_cast<QFileDialog *>( QApplication::activeModalWidget() );
            CHECK( dialog != nullptr );
            if ( dialog != nullptr ) {
                CHECK( last.isEmpty() || dialog->directory() == QDir( last ) );
                dialog->setDirectory( dir );
                dialog->selectFile( path );
                answered = QMetaObject::invokeMethod( dialog, "accept" );
            }
        } );
        if ( action != nullptr ) {
            action->trigger();
        }
        else {
            browser->exportSelection();
        }
        CHECK( answered );
        CHECK( QDir( lastExportFolder() ) == QDir( dir ) );
    }

    // A right click selects the item and offers to export it, in every tab.
    void testContextMenus( MainWindow & window )
    {
        auto * tabs = window.findChild<QTabWidget *>();
        QAction * action = nullptr;
        for ( int i = 0; i < tabs->count(); ++i ) {
            tabs->setCurrentIndex( i );
            QApplication::processEvents();
            QTreeWidget * tree = static_cast<Browser *>( tabs->widget( i ) )->tree();
            if ( tree->topLevelItemCount() == 0 ) {
                continue; // there may be no music
            }
            QTreeWidgetItem * item = tree->topLevelItem( tree->topLevelItemCount() - 1 );
            tree->scrollToItem( item );
            const QPoint position = tree->visualItemRect( item ).center();
            const QPoint global = tree->viewport()->mapToGlobal( position );
            QMouseEvent press( QEvent::MouseButtonPress, position, global, Qt::RightButton, Qt::RightButton, Qt::NoModifier );
            QApplication::sendEvent( tree->viewport(), &press );
            QMouseEvent release( QEvent::MouseButtonRelease, position, global, Qt::RightButton, Qt::NoButton, Qt::NoModifier );
            QApplication::sendEvent( tree->viewport(), &release );
            CHECK( tree->currentItem() == item );

            action = nullptr;
            QTimer timer;
            QObject::connect( &timer, &QTimer::timeout, tree, [&]() {
                // It is not the active popup, because the tests show nothing on the screen.
                for ( QWidget * widget : QApplication::topLevelWidgets() ) {
                    auto * menu = qobject_cast<QMenu *>( widget );
                    if ( menu != nullptr && menu->isVisible() ) {
                        timer.stop();
                        CHECK( menu->actions().size() == 1 );
                        action = menu->actions().value( 0 );
                        // Older versions of Qt do not close windows that are not on the screen.
                        menu->hide();
                        return;
                    }
                }
            } );
            timer.start( 10 );
            QContextMenuEvent event( QContextMenuEvent::Mouse, position, global );
            QApplication::sendEvent( tree->viewport(), &event );
            CHECK( action != nullptr && action->isEnabled() );
        }

        // It is the export of the tab that is shown.
        tabs->setCurrentWidget( window.units() );
        window.units()->tree()->setCurrentItem( findItem( window.units()->tree(), "Archer" ) );
        QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();
        if ( action != nullptr ) {
            exportTo( window.units(), path, action );
        }
        CHECK( QFile::exists( path + "/archer/archer.json" ) );
    }

    void selectAnimation( const UnitBrowser * browser, const QString & title )
    {
        auto * list = browser->findChild<QListWidget *>();
        const QList<QListWidgetItem *> found = list->findItems( "  " + title, Qt::MatchExactly );
        CHECK( !found.isEmpty() );
        if ( !found.isEmpty() ) {
            list->setCurrentItem( found.front() );
        }
    }

    // Plays silence, twice because the second sound reuses the device.
    void testSound()
    {
        try {
            SoundPlayer player;
            player.play( { 22050, std::vector<uint8_t>( 2205, 0x80 ) } );
            player.play( { 22050, std::vector<uint8_t>( 2205, 0x80 ) } );
        }
        catch ( const std::exception & error ) {
            std::cerr << error.what() << '\n';
            ++failures;
        }
    }

    QString readText( const QString & name )
    {
        QFile file( name );
        return file.open( QIODevice::ReadOnly | QIODevice::Text ) ? QString::fromUtf8( file.readAll() ) : QString{};
    }

    // Only debug builds log the place in the code.
    QString place( const int line )
    {
#ifdef QT_NO_DEBUG
        Q_UNUSED( line );
        return {};
#else
        return QString( " (test_app.cpp:%1)" ).arg( line );
#endif
    }

    void testLog()
    {
        const QTemporaryDir dir( "test_app_log_XXXXXX" );
        const QString path = dir.path() + "/logs/test.log";
        {
            const LogFile log( path );
            qInfo() << "first";
            CHECK( readText( path ).endsWith( " info    first" + place( __LINE__ - 1 ) + "\n" ) ); // written at once
        }
        qInfo() << "not logged";
        {
            const LogFile log( path );
            qWarning() << "second %1"; // must not be taken for a place to fill in
        }
        CHECK( readText( path ).count( '\n' ) == 2 && readText( path ).endsWith( " warning second %1" + place( __LINE__ - 2 ) + "\n" ) );

        // A large file makes room for a new one.
        QFile file( path );
        CHECK( file.open( QIODevice::Append ) );
        file.write( QByteArray( 1024 * 1024, 'x' ) );
        file.close();
        {
            const LogFile log( path );
            qInfo() << "third";
        }
        CHECK( readText( path ).count( '\n' ) == 1 && readText( path + ".old" ).contains( "first" ) );
    }

    void testProblemLog()
    {
        const QTemporaryDir dir( "test_app_problems_XXXXXX" );
        const QString path = dir.path() + "/test.log";
        const LogFile log( path );
        for ( int i = 0; i < 3; ++i ) {
            logProblem( "a.icn", std::runtime_error( "a.icn: damaged" ) );
            logProblem( "Cat", std::runtime_error( "no frame" ) );
            logProblem( "Cat", h2::ArtworkError( "file missing", "No picture, " ) );
            logProblem( "Barrel", h2::ArtworkError( "file missing", "No picture, " ) );
        }
        QString text = readText( path );
        CHECK( text.count( '\n' ) == 3 );
        CHECK( text.contains( " warning Problem with a.icn: damaged" ) && text.contains( " warning Problem with Cat: no frame" ) );
        CHECK( text.contains( " warning file missing" ) );
        forgetProblems();
        logProblem( "Cat", std::runtime_error( "no frame" ) );
        CHECK( readText( path ).count( '\n' ) == 4 );
        forgetProblems();
    }

    void testAbout( MainWindow & window )
    {
        QString text;
        QTimer::singleShot( 0, &window, [&text]() {
            if ( auto * box = qobject_cast<QMessageBox *>( QApplication::activeModalWidget() ) ) {
                text = box->text() + box->informativeText();
                box->grab().save( "test_app_images/about.png" );
                box->close();
            }
        } );
        for ( QAction * action : window.findChildren<QAction *>() ) {
            if ( action->menuRole() == QAction::AboutRole ) {
                action->trigger();
            }
        }
        for ( const char * expected : { "9.8.7", "fheroes2</a> 1.", "Marek Mauder", "https://github.com/galfar/homam2-explorer", "GNU General Public License" } ) {
            CHECK( text.contains( expected ) );
        }
        CHECK( text.contains( QRegularExpression( "9\\.8\\.7 \\(built on 20\\d\\d-\\d\\d-\\d\\d\\)" ) ) );
    }

    // The window shows how far it is, and an unusable folder changes nothing.
    void testOpening( MainWindow & window, const QString & dir )
    {
        auto * bar = window.findChild<QProgressBar *>();
        int last = -1;
        int steps = 0;
        const auto connection = QObject::connect( bar, &QProgressBar::valueChanged, &window, [&]( const int value ) {
            CHECK( bar->isVisible() && !window.units()->isVisible() );
            CHECK( value > last );
            last = value;
            ++steps;
            if ( value >= 40 && value < 80 && !QFile::exists( "test_app_images/opening.png" ) ) {
                capture( window, "opening" );
            }
        } );
        QFile::remove( "test_app_images/opening.png" );
        CHECK( window.openGameFolder( dir ) );
        QObject::disconnect( connection );
        CHECK( steps > 5 && last == 95 );
        CHECK( !bar->isVisible() && window.units()->isVisible() );

        QTemporaryDir empty( "test_app_empty_XXXXXX" );
        bool isTold = false;
        QTimer timer;
        QObject::connect( &timer, &QTimer::timeout, &window, [&]() {
            if ( QWidget * box = QApplication::activeModalWidget() ) {
                isTold = true;
                box->close();
            }
        } );
        timer.start( 10 );
        CHECK( !window.openGameFolder( empty.path() ) );
        CHECK( isTold && !bar->isVisible() && window.units()->isVisible() );
    }

    void writeFile( const QString & path, const QByteArray & bytes )
    {
        QFile file( path );
        CHECK( file.open( QIODevice::WriteOnly ) && file.write( bytes ) == bytes.size() );
    }

    void testCache()
    {
        const QTemporaryDir dir( "test_app_cache_XXXXXX" );
        const QString path = dir.path() + "/folder/cache.sqlite";
        const QString fileName = dir.path() + QString::fromUtf8( "/m\xC3\xA1p.mp2" );
        const std::filesystem::path file = std::filesystem::u8path( fileName.toStdString() );
        writeFile( fileName, "1" );

        int calls = 0;
        const auto titleOf = [&]( FileCache & cache, const std::string & title ) {
            return cache.mapHeader( std::filesystem::directory_entry( file ), [&]() {
                ++calls;
                return h2::MapHeader{ title, 72 };
            } );
        };
        const auto pictureOf = [&]( FileCache & cache, const qint64 part, const QColor & color ) {
            return cache.picture( file, part, [&]() {
                ++calls;
                QImage image( 3, 2, QImage::Format_ARGB32 );
                image.fill( color );
                return image;
            } );
        };
        const QColor red( 255, 0, 0, 100 );
        {
            FileCache cache( path );
            CHECK( titleOf( cache, "" ).name.empty() && calls == 1 );
            CHECK( titleOf( cache, "other" ).name.empty() && calls == 1 );
            CHECK( pictureOf( cache, 0, red ).pixelColor( 2, 1 ) == red && calls == 2 );
            CHECK( pictureOf( cache, 7, Qt::blue ).pixelColor( 2, 1 ) == Qt::blue && calls == 3 );

            // Failures are not remembered.
            for ( int i = 0; i < 2; ++i ) {
                CHECK( cache.picture( file, 8, [&]() { return ++calls, QImage{}; } ).isNull() );
            }
            CHECK( calls == 5 );
            bool isThrown = false;
            try {
                cache.picture( file, 9, []() -> QImage { throw std::runtime_error( "damaged" ); } );
            }
            catch ( const std::runtime_error & ) {
                isThrown = true;
            }
            CHECK( isThrown );
        }
        calls = 0;
        {
            // Another start of the program, and a second instance.
            FileCache cache( path );
            FileCache second( path );
            const h2::MapHeader header = titleOf( cache, "other" );
            CHECK( header.name.empty() && header.size == 72 );
            CHECK( pictureOf( cache, 0, Qt::blue ).pixelColor( 2, 1 ) == red );
            CHECK( pictureOf( second, 7, red ).pixelColor( 2, 1 ) == Qt::blue && calls == 0 );

            writeFile( fileName, "12" );
            CHECK( titleOf( cache, "changed" ).name == "changed" && calls == 1 );
            CHECK( titleOf( second, "other" ).name == "changed" && calls == 1 );
            CHECK( pictureOf( cache, 0, Qt::green ).pixelColor( 0, 0 ) == Qt::green && calls == 2 );

            // The same size, but another date.
            std::filesystem::last_write_time( file, std::filesystem::last_write_time( file ) + std::chrono::seconds( 5 ) );
            CHECK( titleOf( cache, "later" ).name == "later" && calls == 3 );
        }

        // Problems with the database only cost time.
        writeFile( path, QByteArray( 5000, 'x' ) );
        calls = 0;
        const QString logPath = dir.path() + "/test.log";
        {
            const LogFile log( logPath );
            {
                FileCache cache( path );
                CHECK( titleOf( cache, "new" ).name == "new" && titleOf( cache, "other" ).name == "new" && calls == 1 );
            }
            FileCache unusable( dir.path() );
            CHECK( titleOf( unusable, "a" ).name == "a" && titleOf( unusable, "b" ).name == "b" && calls == 3 );
            FileCache none( {} );
            CHECK( titleOf( none, "a" ).name == "a" && titleOf( none, "b" ).name == "b" && calls == 5 );
        }
        CHECK( readText( logPath ).count( "The cache is damaged" ) == 1 && readText( logPath ).count( "Cannot use the cache" ) == 1 );
    }

    // Shows a group of maps and one of videos again after opening the folder anew. Nothing may be read from the game files.
    void testCachedGalleries( MainWindow & window, const QString & dir )
    {
        auto * tabs = window.findChild<QTabWidget *>();
        const auto show = [&]() {
            std::vector<QImage> pictures;
            tabs->setCurrentWidget( window.maps() );
            window.maps()->tree()->setCurrentItem( findItem( window.maps()->tree(), "Maps for fheroes2" ) );
            QApplication::processEvents();
            pictures.push_back( window.maps()->findChild<Gallery *>()->grab().toImage() );
            tabs->setCurrentWidget( window.videos() );
            window.videos()->tree()->setCurrentItem( window.videos()->tree()->topLevelItem( 0 ) );
            QApplication::processEvents();
            pictures.push_back( window.videos()->findChild<Gallery *>()->grab().toImage() );
            return pictures;
        };
        const auto drawn = []() { return readText( "test_app.log" ).count( "Draw the " ); };
        const std::vector<QImage> first = show();
        const auto before = drawn();
        CHECK( before > 0 );
        CHECK( window.openGameFolder( dir ) );
        CHECK( show() == first );
        CHECK( drawn() == before );
    }

    // Has to come last because no event loop runs after that.
    void testClosingWhileOpening( MainWindow & window, const QString & dir )
    {
        auto * bar = window.findChild<QProgressBar *>();
        QObject::connect( bar, &QProgressBar::valueChanged, &window, []( const int value ) {
            if ( value > 0 ) {
                QApplication::exit();
            }
        } );
        CHECK( !window.openGameFolder( dir ) );
        CHECK( bar->value() < 95 );
        CHECK( !bar->isVisible() && window.findChild<QTabWidget *>()->isVisible() );
        capture( window, "closed" );
    }

    void testTimings( MainWindow & window )
    {
        const QTemporaryDir dir( "test_app_log_XXXXXX" );
        const QString path = dir.path() + "/test.log";
        {
            QLoggingCategory::setFilterRules( "timing.debug=false" );
            const LogFile log( path );
            auto * tabs = window.findChild<QTabWidget *>();
            tabs->setCurrentWidget( window.units() );
            QApplication::processEvents();
            tabs->setCurrentWidget( window.maps() );
            QApplication::processEvents();
        }
        CHECK( readText( path ).count( "Show tab Maps: " ) == 1 && !readText( path ).contains( "Draw the overview" ) );
        {
            QLoggingCategory::setFilterRules( "timing.debug=true" );
            const LogFile log( path );
            { const StepTiming slow( "Slow step", 0 ); }
            { const StepTiming fast( "Fast step", 1000 ); }
            CHECK( readText( path ).contains( " debug     Slow step: " ) && !readText( path ).contains( "Fast step" ) );
        }
        QLoggingCategory::setFilterRules( {} );
    }

    // What has been painted step by step must look like a view that is painted at once.
    void testPartialPainting()
    {
        ImageView view;
        view.resize( 300, 300 );
        QImage image( 40, 40, QImage::Format_RGBA8888 );
        image.fill( Qt::transparent );
        image.setPixelColor( 20, 20, Qt::red );
        view.showImageAt( image, { 80, 80 } );
        view.setSceneRect( 0, 0, 200, 200 );
        view.setZoom( 3 );
        view.show();
        QApplication::processEvents();

        const auto isRight = [&view]() {
            QApplication::processEvents();
            const auto * painted = dynamic_cast<const QImage *>( view.backingStore()->paintDevice() );
            CHECK( painted != nullptr );
            if ( painted == nullptr ) {
                return false;
            }
            const qreal ratio = painted->devicePixelRatio();
            const QRect area( view.viewport()->mapTo( &view, QPoint( 0, 0 ) ) * ratio, view.viewport()->size() * ratio );
            const QImage expected = view.viewport()->grab().toImage().convertToFormat( QImage::Format_RGB32 );
            return painted->copy( area ).convertToFormat( QImage::Format_RGB32 ) == expected;
        };
        CHECK( isRight() );
        view.horizontalScrollBar()->setValue( view.horizontalScrollBar()->value() + 13 );
        CHECK( isRight() );
        view.verticalScrollBar()->setValue( view.verticalScrollBar()->value() - 7 );
        CHECK( isRight() );
        // The next picture of an animation.
        view.showImageAt( image, { 83, 79 } );
        CHECK( isRight() );
        view.resize( 330, 290 );
        CHECK( isRight() );
        view.setZoom( 1 );
        CHECK( isRight() );
    }

    // Fitting picks one of the usual zoom steps and follows the image and the size of the view.
    void testFitting()
    {
        const auto imageOf = []( const int width, const int height ) {
            QImage image( width, height, QImage::Format_RGBA8888 );
            image.fill( Qt::red );
            return image;
        };
        Gallery gallery;
        ImageView view;
        ZoomSlider zoom( &gallery, &view );
        zoom.control( false );
        auto * slider = zoom.findChild<QSlider *>();
        auto * button = zoom.findChild<QToolButton *>( "fit" );
        const auto resizeSpace = [&view]( const int width, const int height ) {
            view.resize( QSize( width, height ) + view.size() - view.maximumViewportSize() );
            QApplication::processEvents();
            CHECK( view.maximumViewportSize() == QSize( width, height ) );
        };
        const auto hasScrollBars = [&view]() { return view.horizontalScrollBar()->maximum() > 0 || view.verticalScrollBar()->maximum() > 0; };

        view.setAttribute( Qt::WA_DontShowOnScreen );
        view.show();
        view.setImage( imageOf( 100, 50 ) );
        resizeSpace( 399, 300 );
        button->click();
        CHECK( view.isFitting() && view.zoom() == 3 && slider->value() == 3 && !hasScrollBars() );
        resizeSpace( 400, 300 );
        CHECK( view.zoom() == 4 && slider->value() == 4 && !hasScrollBars() );
        resizeSpace( 400, 199 );
        CHECK( view.zoom() == 3 && !hasScrollBars() );
        view.setImage( imageOf( 10, 10 ) );
        CHECK( view.zoom() == 16 );
        // Nothing to show leaves the zoom alone.
        view.setImage( {} );
        CHECK( view.zoom() == 16 && view.isFitting() );

        // Too big for the smallest step.
        view.setImage( imageOf( 800, 300 ) );
        CHECK( view.zoom() == 1 && hasScrollBars() );
        view.setMinimumZoom( -2 );
        CHECK( view.zoomFactor() == 0.5 && !hasScrollBars() );

        // Choosing a zoom ends it, and leaving it keeps the zoom.
        slider->setValue( 2 );
        CHECK( !view.isFitting() && !button->isChecked() && view.zoom() == 2 );
        button->click();
        CHECK( view.zoomFactor() == 0.5 );
        button->click();
        CHECK( !view.isFitting() && view.zoomFactor() == 0.5 );

        // Galleries have nothing to fit.
        zoom.control( true );
        CHECK( !button->isEnabled() );
    }

    void testAssets( MainWindow & window, const bool demo )
    {
        auto * tabs = window.findChild<QTabWidget *>();
        QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();

        tabs->setCurrentWidget( window.spells() );
        select( window, window.spells(), "Level 3", "spells" );
        CHECK( window.spells()->findChild<Gallery *>()->model()->rowCount() == 16 );
        select( window, window.spells(), "Chain Lightning", "spell" );
        exportTo( window.spells(), path );
        CHECK( QFile::exists( path + "/chain-lightning/chain-lightning-icon.png" ) );
        QFile json( path + "/chain-lightning/chain-lightning.json" );
        CHECK( json.open( QIODevice::ReadOnly ) );
        const QJsonObject spell = QJsonDocument::fromJson( json.readAll() ).object();
        CHECK( spell["name"].toString() == "Chain Lightning" );
        CHECK( spell["properties"].toObject()["spellPoints"].toInt() == 15 );
        CHECK( spell["pictures"].toArray()[0].toObject()["files"].toArray()[0].toString() == "chain-lightning-icon.png" );

        tabs->setCurrentWidget( window.artifacts() );
        select( window, window.artifacts(), "Ultimate", "artifacts" );
        select( window, window.artifacts(), "Golden Bow", "artifact" );
        auto * pictures = window.artifacts()->findChild<QComboBox *>();
        CHECK( pictures->count() == 3 );
        pictures->setCurrentIndex( 2 );
        capture( window, "artifact_on_map" );

        tabs->setCurrentWidget( window.mapObjects() );
        for ( const char * group : { "Dwellings", "Mines", "Other places", "Towns", "Heroes", "Monsters", "Boats", "Mountains", "Trees", "Water objects", "Other landscape", "Roads" } ) {
            select( window, window.mapObjects(), group, QString( "objects_" ) + QString( group ).toLower().replace( ' ', '_' ) );
        }

        // Moving pictures move by themselves.
        select( window, window.mapObjects(), "Black Cat", "object_from_fheroes2" );
        select( window, window.mapObjects(), "Windmill 1", "object_windmill" );
        const auto * pixmap = qgraphicsitem_cast<QGraphicsPixmapItem *>( window.mapObjects()->findChild<ImageView *>()->items().front() );
        const QImage first = pixmap->pixmap().toImage();
        QElapsedTimer time;
        time.start();
        while ( pixmap->pixmap().toImage() == first && time.elapsed() < 3000 ) {
            QApplication::processEvents( QEventLoop::WaitForMoreEvents, 50 );
        }
        CHECK( pixmap->pixmap().toImage() != first );

        select( window, window.mapObjects(), "Water objects", "objects_exported" );
        exportTo( window.mapObjects(), path );
        CHECK( QDir( path ).entryList( QDir::Dirs | QDir::NoDotAndDotDot ).size() == 1 + ( demo ? 12 : 14 ) );
    }

    // A program that knows nothing about the game must be able to draw an exported map. 'id' is also the name of the folder.
    void checkMapExport( const QString & dir, const QString & id )
    {
        const auto load = [&dir]( const QString & name ) {
            const QImage image( dir + "/" + name );
            CHECK( !image.isNull() );
            return image.convertToFormat( QImage::Format_ARGB32 );
        };
        const auto parse = [&dir]( const QString & name ) {
            QFile file( dir + "/" + name );
            CHECK( file.open( QIODevice::ReadOnly ) );
            return QJsonDocument::fromJson( file.readAll() ).object();
        };
        const auto rectOf = []( const int number, const int columns ) { return QRect( number % columns * 32, number / columns * 32, 32, 32 ); };
        const auto mirror = []( const QImage & image, const bool x, const bool y ) { return image.transformed( QTransform::fromScale( x ? -1 : 1, y ? -1 : 1 ) ); };

        const QImage expected = load( id + ".png" ).convertToFormat( QImage::Format_RGB32 );
        // Where the last sprite is translucent, colors only come close.
        const auto compare = [&expected]( const QImage & drawn, const QImage & shade ) {
            size_t wrong = 0;
            for ( int y = 0; y < expected.height(); ++y ) {
                for ( int x = 0; x < expected.width(); ++x ) {
                    wrong += qAlpha( shade.pixel( x, y ) ) == 0 && drawn.pixel( x, y ) != expected.pixel( x, y ) ? 1 : 0;
                }
            }
            CHECK( wrong == 0 );
        };
        QImage drawn( expected.size(), QImage::Format_RGB32 );
        QImage shade( expected.size(), QImage::Format_ARGB32 );
        const auto drawSprite = [&drawn, &shade]( const QImage & sprite, const QPoint & position ) {
            QPainter( &drawn ).drawImage( position, sprite );
            for ( int y = 0; y < sprite.height(); ++y ) {
                for ( int x = 0; x < sprite.width(); ++x ) {
                    if ( const int alpha = qAlpha( sprite.pixel( x, y ) ); alpha != 0 ) {
                        shade.setPixel( position + QPoint( x, y ), alpha == 255 ? 0 : 0xFFFFFFFF );
                    }
                }
            }
        };

        const QJsonObject json = parse( id + ".json" );
        const QJsonObject terrain = json["terrain"].toObject();
        const QImage tiles = load( terrain["sheet"].toString() );
        const QJsonArray rows = terrain["tiles"].toArray();
        shade.fill( 0 );
        for ( int y = 0; y < rows.size(); ++y ) {
            for ( int x = 0; x < rows.size(); ++x ) {
                const int mirrored = terrain["mirrored"].toArray()[y].toArray()[x].toInt();
                const QImage tile = tiles.copy( rectOf( rows[y].toArray()[x].toInt(), terrain["columns"].toInt() ) );
                QPainter( &drawn ).drawImage( x * 32, y * 32, mirror( tile, ( mirrored & 1 ) != 0, ( mirrored & 2 ) != 0 ) );
            }
        }
        const QJsonObject sprites = json["sprites"].toObject();
        const QImage sheet = load( sprites["sheet"].toString() );
        std::vector<QImage> images;
        for ( const auto & value : sprites["images"].toArray() ) {
            const QJsonArray rect = value.toArray();
            images.push_back( sheet.copy( rect[0].toInt(), rect[1].toInt(), rect[2].toInt(), rect[3].toInt() ) );
        }
        bool hasTown = false;
        for ( const auto & value : sprites["placed"].toArray() ) {
            const QJsonObject sprite = value.toObject();
            const QJsonArray position = sprite["position"].toArray();
            for ( const auto & image : sprite["images"].toArray() ) {
                CHECK( images.at( static_cast<size_t>( image.toInt() ) ).size() == images.at( static_cast<size_t>( sprite["images"].toArray()[0].toInt() ) ).size() );
            }
            drawSprite( images.at( static_cast<size_t>( sprite["images"].toArray()[0].toInt() ) ), { position[0].toInt(), position[1].toInt() } );
            // Decorations belong to no object. at() is safe for that, unlike [].
            hasTown = hasTown || json["objects"].toArray().at( sprite["object"].toInt( -1 ) ).toObject()["group"].toString() == "Towns";
        }
        CHECK( hasTown );
        compare( drawn, shade );

        // The same for the file for Tiled.
        const QJsonObject tiled = parse( id + ".tmj" );
        const QJsonObject ground = tiled["tilesets"].toArray()[0].toObject();
        const QJsonObject others = tiled["tilesets"].toArray()[1].toObject();
        CHECK( ground["image"] == terrain["sheet"] );
        drawn.fill( 0 );
        shade.fill( 0 );
        for ( const auto & value : tiled["layers"].toArray() ) {
            const QJsonObject layer = value.toObject();
            const QJsonArray data = layer["data"].toArray();
            for ( int i = 0; i < data.size(); ++i ) {
                const auto number = static_cast<uint32_t>( data[i].toDouble() );
                const QImage tile = tiles.copy( rectOf( static_cast<int>( number & 0x0FFFFFFF ) - 1, ground["columns"].toInt() ) );
                QPainter( &drawn ).drawImage( i % rows.size() * 32, i / rows.size() * 32, mirror( tile, ( number & 0x80000000 ) != 0, ( number & 0x40000000 ) != 0 ) );
            }
            if ( !layer["visible"].toBool() ) {
                CHECK( layer["objects"].toArray().size() == json["objects"].toArray().size() );
                continue;
            }
            for ( const auto & item : layer["objects"].toArray() ) {
                const QJsonObject object = item.toObject();
                const QJsonObject tile = others["tiles"].toArray()[object["gid"].toInt() - others["firstgid"].toInt()].toObject();
                CHECK( tile["width"] == object["width"] && tile["height"] == object["height"] );
                drawSprite( sheet.copy( tile["x"].toInt(), tile["y"].toInt(), tile["width"].toInt(), tile["height"].toInt() ),
                            { object["x"].toInt(), object["y"].toInt() - object["height"].toInt() } );
            }
        }
        compare( drawn, shade );
    }

    // Closing the window remembers how it looks for the next start, damaged settings do not matter.
    void testLayout()
    {
        const auto sizeOf = []( const Browser * browser ) { return browser->splitter()->sizes().front(); };
        // Without a game folder only the start page is visible, and nothing hidden has its final size.
        const auto showTabs = []( MainWindow & window ) {
            static_cast<QStackedWidget *>( window.centralWidget() )->setCurrentWidget( window.findChild<QTabWidget *>() );
            window.show();
            QApplication::processEvents();
        };
        const auto isMaps = []( const MainWindow & window ) { return window.findChild<QTabWidget *>()->currentWidget() == window.maps(); };
        QSize size;
        int treeWidth = 0;
        for ( const bool isMaximized : { false, true } ) {
            MainWindow window;
            CHECK( isMaps( window ) == isMaximized ); // from the first time
            window.resize( 760, 560 );
            window.findChild<QTabWidget *>()->setCurrentWidget( window.maps() );
            window.setWindowState( isMaximized ? Qt::WindowMaximized : Qt::WindowNoState );
            showTabs( window );
            window.maps()->splitter()->setSizes( { 300, 1000 } );
            size = window.size();
            treeWidth = sizeOf( window.maps() );
            CHECK( treeWidth > 100 && treeWidth != 220 );
            window.close();

            MainWindow next;
            CHECK( next.isMaximized() == isMaximized && isMaps( next ) );
            showTabs( next );
            CHECK( next.size() == size && sizeOf( next.maps() ) == treeWidth );
            // Nobody has looked at this one, so it still has its default width.
            next.findChild<QTabWidget *>()->setCurrentWidget( next.sprites() );
            QApplication::processEvents();
            CHECK( sizeOf( next.sprites() ) == 280 );
        }
        CHECK( QSettings().childGroups() == QStringList{ "window" } );

        for ( const char * key : { "window/geometry", "window/tab", "window/splitters/maps" } ) {
            QSettings().setValue( key, "nonsense" );
        }
        const MainWindow window;
        CHECK( window.size() == QSize( 1200, 800 ) && window.findChild<QTabWidget *>()->currentWidget() == window.units() );
        QSettings().remove( "window" );
    }

    // Opens the options dialog and lets 'edit' change something in it, then presses a button.
    template <typename Function>
    void editOptions( MainWindow & window, const Function & edit, const QDialogButtonBox::StandardButton button = QDialogButtonBox::Ok )
    {
        QAction * action = nullptr;
        for ( QAction * other : window.findChildren<QAction *>() ) {
            action = other->menuRole() == QAction::PreferencesRole ? other : action;
        }
        CHECK( action != nullptr );
        if ( action == nullptr ) {
            return;
        }
        bool isEdited = false;
        QTimer::singleShot( 0, &window, [&]() {
            auto * dialog = qobject_cast<OptionsDialog *>( QApplication::activeModalWidget() );
            CHECK( dialog != nullptr );
            if ( dialog != nullptr ) {
                edit( *dialog );
                isEdited = true;
                dialog->findChild<QDialogButtonBox *>()->button( button )->click();
                if ( dialog->isVisible() ) {
                    dialog->reject();
                }
            }
        } );
        action->trigger();
        CHECK( isEdited );
    }

    void setSprites( MainWindow & window, const Options::Version sprites )
    {
        editOptions( window, [sprites]( const OptionsDialog & dialog ) { dialog.findChild<QComboBox *>( "sprites" )->setCurrentIndex( static_cast<int>( sprites ) ); } );
    }

    // Presses a button that asks for a file or folder. Returns whether it was accepted without a message.
    bool choosePath( const OptionsDialog & dialog, const QString & button, const QString & path )
    {
        const QString dir = QDir::cleanPath( path ); // the file dialog does not accept a separator at the end
        bool isAccepted = true;
        QTimer timer;
        QObject::connect( &timer, &QTimer::timeout, &dialog, [&]() {
            QWidget * modal = QApplication::activeModalWidget();
            if ( auto * files = qobject_cast<QFileDialog *>( modal ) ) {
                files->setDirectory( QFileInfo( dir ).isDir() ? dir : QFileInfo( dir ).path() );
                files->selectFile( dir );
                QMetaObject::invokeMethod( files, "accept" );
            }
            else if ( modal != nullptr && modal != &dialog ) {
                isAccepted = false;
                modal->close();
            }
        } );
        timer.start( 10 );
        dialog.findChild<QPushButton *>( button )->click();
        return isAccepted;
    }

    void testOptionsSettings()
    {
        Options options;
        options.fheroes2Folder = "C:/f";
        options.sprites = Options::Version::Corrected;
        options.animationSpeed = 50;
        options.repeatsAnimations = false;
        options.pauseMs = 1300;
        options.playsSelected = false;
        options.playsNextMusic = true;
        options.soundVolume = 35;
        options.musicVolume = 0;
        options.soundFont = "C:/s.sf2";
        options.midiTitles = Options::Version::Original;
        options.background = QColor( 10, 20, 30 );
        options.fitsPictures = true;
        options.exportNaming = ExportNaming::TreePath;
        options.exportsSheets = true;
        options.sheetCells = h2::CellSize::SameSize;
        options.save();
        const Options loaded = Options::load();
        CHECK( loaded.fheroes2Folder == options.fheroes2Folder && loaded.sprites == options.sprites && loaded.animationSpeed == 50 && !loaded.repeatsAnimations );
        CHECK( !loaded.playsSelected && loaded.playsNextMusic && loaded.soundFont == options.soundFont );
        CHECK( loaded.soundVolume == 35 && loaded.musicVolume == 0 && loaded.midiTitles == Options::Version::Original );
        CHECK( loaded.exportNaming == ExportNaming::TreePath && loaded.exportsSheets && loaded.sheetCells == h2::CellSize::SameSize );
        CHECK( loaded.pauseMs == 1300 && loaded.background == options.background && loaded.fitsPictures );

        // Damaged settings.
        QSettings().setValue( "units/animationSpeed", 100000 );
        QSettings().setValue( "units/pauseMs", "x" );
        QSettings().setValue( "sound/soundVolume", -5 );
        QSettings().setValue( "sound/musicVolume", "x" );
        QSettings().setValue( "units/sprites", "x" );
        QSettings().setValue( "display/background", "#x" );
        QSettings().setValue( "export/naming", "x" );
        QSettings().setValue( "export/sheetCells", 7 );
        const Options repaired = Options::load();
        CHECK( repaired.animationSpeed == Options::maximumSpeed && repaired.pauseMs == Options{}.pauseMs );
        CHECK( repaired.exportNaming == ExportNaming::Source && repaired.sheetCells == h2::CellSize::Original );
        CHECK( repaired.soundVolume == 0 && repaired.musicVolume == 100 );
        CHECK( repaired.sprites == Options::Version::Automatic && !repaired.background.isValid() );
        QSettings().clear();
    }

    void testOptions( MainWindow & window, const QString & gameDir )
    {
        auto * view = window.units()->view();
        const auto isCorrected = [view]() { return view->variant() == h2::Variant::Fheroes2; };
        window.findChild<QTabWidget *>()->setCurrentWidget( window.units() );
        select( window, window.units(), "Swordsman", "options_before" );

        editOptions(
            window,
            []( OptionsDialog & dialog ) {
                auto * categories = dialog.findChild<QListWidget *>();
                for ( int i = 0; i < categories->count(); ++i ) {
                    categories->setCurrentRow( i );
                    QApplication::processEvents();
                    CHECK( dialog.grab().save( QString( "test_app_images/options_%1.png" ).arg( i ) ) );
                }
                dialog.findChild<QSlider *>( "speed" )->setValue( 200 / 5 );
            },
            QDialogButtonBox::Cancel );
        CHECK( Options::load().animationSpeed == 100 );

        // The size is remembered, also after canceling, but the dialog always opens in the middle of the window.
        const auto isCentered = [&window]( const OptionsDialog & dialog ) {
            // Without a display, the screen can be smaller than the window. Then the dialog only has to stay on it.
            const QRect screen = window.screen()->availableGeometry();
            if ( !screen.contains( window.frameGeometry() ) ) {
                return screen.contains( dialog.frameGeometry() );
            }
            const QPoint distance = dialog.frameGeometry().center() - window.frameGeometry().center();
            return distance.manhattanLength() < 60; // the frame is not known exactly
        };
        editOptions(
            window,
            [&]( OptionsDialog & dialog ) {
                CHECK( isCentered( dialog ) );
                dialog.move( window.pos() );
                dialog.resize( 660, 420 );
            },
            QDialogButtonBox::Cancel );
        editOptions( window, [&]( OptionsDialog & dialog ) {
            CHECK( dialog.size() == QSize( 660, 420 ) && isCentered( dialog ) );
            // Paths that are too long lose their middle.
            dialog.findChild<QListWidget *>()->setCurrentRow( 2 );
            QApplication::processEvents();
            auto * found = dialog.findChild<ElidedLabel *>( "soundFontFound" );
            CHECK( dialog.grab().save( "test_app_images/options_small.png" ) );
            CHECK( found->text().endsWith( "fheroes2.sf3" ) );
            found->setText( "C:/" + QString( 300, 'x' ) + "/fheroes2.sf3" );
            CHECK( found->shownText().startsWith( "C:/" ) && found->shownText().endsWith( "fheroes2.sf3" ) && found->shownText().size() < 200 );
            CHECK( dialog.size() == QSize( 660, 420 ) );
            found->setText( "C:/short" );
            CHECK( found->shownText() == "C:/short" );
            dialog.resize( 780, 380 );
        } );

        // Without repeating, an attack stays at its end. Selecting the next animation or a click plays again.
        auto * play = view->findChild<QToolButton *>();
        auto * position = view->findChild<QSlider *>();
        const auto waitForEnd = [&]() {
            QElapsedTimer time;
            time.start();
            while ( position->value() < position->maximum() && time.elapsed() < 5000 ) {
                QApplication::processEvents( QEventLoop::WaitForMoreEvents, 20 );
            }
            const qint64 elapsed = time.elapsed();
            time.start();
            while ( time.elapsed() < 150 ) {
                QApplication::processEvents( QEventLoop::AllEvents, 20 );
            }
            CHECK( position->value() == position->maximum() );
            return elapsed;
        };
        const auto setSpeed = [&]( const int percent ) {
            editOptions( window, [percent]( const OptionsDialog & dialog ) {
                dialog.findChild<QSlider *>( "speed" )->setValue( percent / 5 );
                dialog.findChild<QCheckBox *>( "repeat" )->setChecked( false );
                CHECK( !dialog.findChild<QDoubleSpinBox *>( "pause" )->isEnabled() );
            } );
        };
        setSpeed( 50 );
        selectAnimation( window.units(), "Attack" );
        const qint64 slow = waitForEnd();
        setSpeed( 200 );
        play->click();
        CHECK( position->value() == 0 );
        const qint64 fast = waitForEnd();
        CHECK( fast * 2 < slow );
        selectAnimation( window.units(), "Die" );
        waitForEnd();
        editOptions( window, []( const OptionsDialog & dialog ) { dialog.findChild<QCheckBox *>( "repeat" )->setChecked( true ); } );
        QElapsedTimer time;
        time.start();
        while ( position->value() == position->maximum() && time.elapsed() < 3000 ) {
            QApplication::processEvents( QEventLoop::WaitForMoreEvents, 20 );
        }
        CHECK( position->value() < position->maximum() );

        // Corrected sprites are the default if there is a fheroes2, which the settings of this test have.
        CHECK( !isCorrected() );
        setSprites( window, Options::Version::Automatic );
        CHECK( isCorrected() );
        setSprites( window, Options::Version::Original );

        // The background and fitting apply to all tabs. The button of a tab stays as it is until the option changes.
        ImageView * image = window.sprites()->findChild<ImageView *>();
        CHECK( !image->isFitting() );
        editOptions( window, []( const OptionsDialog & dialog ) {
            dialog.findChild<QComboBox *>( "background" )->setCurrentIndex( 1 );
            dialog.findChild<QCheckBox *>( "fit" )->setChecked( true );
        } );
        capture( window, "options_after" );
        CHECK( image->isFitting() && image->backgroundBrush() == QBrush( QColor( Qt::gray ) ) );
        image->setFitting( false );
        editOptions( window, []( const OptionsDialog & ) {} );
        CHECK( !image->isFitting() );

        // Back to the defaults, which leave the game folder alone.
        editOptions( window, []( const OptionsDialog & dialog ) { dialog.findChild<QDialogButtonBox *>()->button( QDialogButtonBox::RestoreDefaults )->click(); } );
        const Options options = Options::load();
        CHECK( options.animationSpeed == 100 && options.repeatsAnimations && !options.background.isValid() && !options.fitsPictures && options.fheroes2Folder.isEmpty() );
        CHECK( image->backgroundBrush().style() == Qt::TexturePattern );

        // The same folder is not opened again, and only a game folder is accepted.
        const QString title = window.windowTitle();
        editOptions( window, [&]( const OptionsDialog & dialog ) {
            CHECK( QDir( dialog.findChild<QLineEdit *>( "gameFolder" )->text() ) == QDir( gameDir ) );
            CHECK( !choosePath( dialog, "chooseGameFolder", FHEROES2_DIR ) );
            CHECK( choosePath( dialog, "chooseGameFolder", gameDir ) );
            CHECK( choosePath( dialog, "chooseFheroes2Folder", FHEROES2_DIR ) );
        } );
        CHECK( window.windowTitle() == title && window.units()->isVisible() );
        CHECK( Options::load().fheroes2Folder == QDir::cleanPath( FHEROES2_DIR ) );
        setSprites( window, Options::Version::Original );
    }

    // Choosing the folder of fheroes2 changes the list of maps at once.
    void testFheroes2Folder( MainWindow & window )
    {
        const auto mapCount = [&]() {
            const QTreeWidgetItem * group = findItem( window.maps()->tree(), "Maps for fheroes2" );
            return group == nullptr ? 0 : group->childCount();
        };
        const auto choose = [&]( const QString & dir ) {
            bool isAccepted = false;
            editOptions( window, [&]( const OptionsDialog & dialog ) {
                isAccepted = choosePath( dialog, "chooseFheroes2Folder", dir );
                CHECK( dialog.findChild<QRadioButton *>( "fheroes2Chosen" )->isChecked() );
            } );
            return isAccepted;
        };
        const int all = mapCount();
        CHECK( all >= 13 );

        // Something else is refused.
        const QTemporaryDir dir( "test_app_fheroes2_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();
        CHECK( !choose( path ) );
        CHECK( mapCount() == all );

        CHECK( QDir( path ).mkdir( "maps" ) );
        CHECK( QFile::copy( QString( FHEROES2_DIR ) + "/maps/Lost_Temple.fh2m", path + "/maps/Only here.fh2m" ) );
        CHECK( choose( path ) );
        CHECK( mapCount() >= 1 && mapCount() < all + 1 );
        const h2::Map map = h2::loadMap( std::filesystem::u8path( ( path + "/maps/Only here.fh2m" ).toStdString() ) );
        CHECK( findItem( window.maps()->tree(), QString::fromStdString( map.name ) ) != nullptr );

        editOptions( window, []( const OptionsDialog & dialog ) { dialog.findChild<QRadioButton *>( "fheroes2Automatic" )->setChecked( true ); } );
        CHECK( Options::load().fheroes2Folder.isEmpty() );
        CHECK( choose( FHEROES2_DIR ) );
        CHECK( mapCount() == all );
    }

    void testMaps( MainWindow & window, const QString & gameDir, const bool demo )
    {
        MapBrowser * browser = window.maps();
        window.findChild<QTabWidget *>()->setCurrentWidget( browser );
        CHECK( browser->tree()->topLevelItemCount() == ( demo ? 2 : 9 ) );
        select( window, browser, "Maps for fheroes2", "maps" );
        CHECK( browser->findChild<Gallery *>()->model()->rowCount() >= 13 );

        if ( !demo ) {
            select( window, browser, "Campaign: Archibald", "maps_campaign" );
            CHECK( browser->tree()->currentItem()->childCount() == 12 );
            select( window, browser, "First Blood", "map_campaign" );
        }

        select( window, browser, "Broken Alliance", "map" );
        auto * view = browser->findChild<MapView *>();
        ImageView * image = view->imageView();
        CHECK( image->sceneRect().size() == QSizeF( 72 * 32, 72 * 32 ) );

        // Only whole multiples can be compared with the export. This is the picture at the first step.
        QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();
        exportTo( browser, path );
        const QImage exported( path + "/brokena-mp2/brokena-mp2.png" );
        CHECK( exported.size() == QSize( 72 * 32, 72 * 32 ) );
        checkMapExport( path + "/brokena-mp2", "brokena-mp2" );
        ImageStore store( gameDir );
        MapView still;
        still.setAttribute( Qt::WA_DontShowOnScreen );
        for ( const h2::MapGroup & group : h2::mapCatalog( store.data() ) ) {
            for ( const h2::MapFile & map : group.maps ) {
                if ( map.id == "brokena-mp2" ) {
                    still.openMap( store, map );
                }
            }
        }
        QImage drawn( 500, 400, QImage::Format_RGB32 );
        QPainter painter( &drawn );
        still.imageView()->scene()->render( &painter, drawn.rect(), QRectF( 700, 900, 500, 400 ) );
        painter.end();

        // A file that is gone gives a message, and the view can still show others.
        h2::MapFile gone;
        gone.path = "gone.mp2";
        gone.name = "Gone";
        still.openMap( store, gone );
        CHECK( still.objectList()->topLevelItemCount() == 0 );
        bool hasMessage = false;
        for ( const QLabel * label : still.findChildren<QLabel *>() ) {
            hasMessage = hasMessage || ( !label->isHidden() && label->text().contains( "gone.mp2" ) );
        }
        CHECK( hasMessage );

        CHECK( drawn == exported.copy( 700, 900, 500, 400 ).convertToFormat( QImage::Format_RGB32 ) );

        // Choosing an object scrolls to it, and clicking on the map chooses an object.
        QTreeWidgetItem * castle = findItem( view->objectList(), "Wizard castle (69, 63)" );
        CHECK( castle != nullptr );
        view->objectList()->setCurrentItem( castle );
        const QPoint position = image->mapFromScene( QPointF( 69.5 * 32, 64.5 * 32 ) );
        CHECK( image->viewport()->rect().contains( position ) );
        capture( window, "map_object" );
        const auto send = [image, position]( const QEvent::Type type, const Qt::MouseButton button ) {
            QMouseEvent event( type, position, image->viewport()->mapToGlobal( position ), button, button, Qt::NoModifier );
            QApplication::sendEvent( image->viewport(), &event );
        };
        send( QEvent::MouseButtonPress, Qt::LeftButton );
        send( QEvent::MouseButtonRelease, Qt::LeftButton );
        CHECK( view->objectList()->currentItem() != nullptr && view->objectList()->currentItem()->text( 0 ) == "Purple Wizard (69, 64)" );

        // Below the list are only the details that some objects have.
        const auto isDetailShown = [view]( const QString & text ) {
            const QList<QLabel *> labels = view->findChildren<QLabel *>();
            return std::any_of( labels.begin(), labels.end(), [&text]( const QLabel * label ) { return !label->isHidden() && label->text().contains( text ); } );
        };
        const h2::Map map = h2::loadMap( h2::findMap( h2::mapCatalog( store.data() ), "brokena-mp2" )->path );
        CHECK( isDetailShown( "72 (M)" ) );
        QTreeWidgetItem * plain = nullptr;
        for ( const h2::MapObject & object : map.objects ) {
            QTreeWidgetItem * item = findItem( view->objectList(), QString( "%1 (%2, %3)" ).arg( QString::fromStdString( object.name ) ).arg( object.x ).arg( object.y ) );
            if ( object.x == 27 && object.y == 40 && !object.properties.empty() ) {
                view->objectList()->setCurrentItem( item );
                CHECK( isDetailShown( "Peacekeeper" ) && isDetailShown( "3 Red Dragons" ) );
                capture( window, "map_object_details" );

                // Also when the list becomes smaller because of them.
                view->objectList()->setCurrentItem( nullptr );
                capture( window, "map_object_none" );
                view->objectList()->scrollToItem( item, QAbstractItemView::PositionAtBottom );
                view->objectList()->setCurrentItem( item );
                capture( window, "map_object_details" );
                CHECK( view->objectList()->viewport()->rect().contains( view->objectList()->visualItemRect( item ) ) );
            }
            else if ( object.properties.empty() ) {
                plain = item;
            }
        }
        CHECK( plain != nullptr );
        view->objectList()->setCurrentItem( plain );
        CHECK( !isDetailShown( "3 Red Dragons" ) );
        capture( window, "map_object_plain" );

        // Zooming out has steps of its own.
        QSlider * slider = browser->findChild<QSlider *>();
        CHECK( slider->minimum() == -2 );
        QElapsedTimer time;
        time.start();
        slider->setValue( 0 );
        CHECK( image->zoomFactor() == 0.5 );
        capture( window, "map_50" );
        std::cout << "  first time at 50 %: " << time.elapsed() << " ms\n";
        slider->setValue( -2 );
        CHECK( image->zoomFactor() == 0.125 );
        capture( window, "map_12" );
        slider->setValue( 1 );

        select( window, browser, demo ? "Broken Alliance" : "Four Horsemen", "map_large" );
        CHECK( isDetailShown( demo ? "72 (M)" : "144 (XL)" ) );
        time.start();
        constexpr int repeats = 10;
        for ( int i = 0; i < repeats; ++i ) {
            image->viewport()->grab();
        }
        std::cout << "  drawing the visible part of the largest map: " << time.elapsed() / repeats << " ms\n";
        time.start();
        slider->setValue( 0 );
        capture( window, "map_large_50" );
        std::cout << "  first time at 50 %: " << time.elapsed() << " ms\n";
        slider->setValue( 1 );
    }

    // Lets the program run for some time.
    void wait( const int ms )
    {
        QEventLoop loop;
        QTimer::singleShot( ms, &loop, &QEventLoop::quit );
        loop.exec();
    }

    // 'group' is a group of recorded music, which can start close to its end.
    void testPlaylist( MainWindow & window, QTreeWidgetItem * group )
    {
        QTreeWidget * tree = window.music()->tree();
        MediaView * music = window.music()->view();
        const auto setOptions = [&window]( const bool playSelected, const bool playNext ) {
            editOptions( window, [=]( const OptionsDialog & dialog ) {
                dialog.findChild<QCheckBox *>( "playSelected" )->setChecked( playSelected );
                dialog.findChild<QCheckBox *>( "playNext" )->setChecked( playNext );
            } );
        };
        // Plays the end of a track. Returns the one that is selected afterwards.
        const auto playEnd = [&]( QTreeWidgetItem * item ) {
            tree->setCurrentItem( item );
            music->setPlaying( true );
            CHECK( music->isPlaying() );
            music->seek( music->length() - 0.3 );
            QElapsedTimer time;
            time.start();
            while ( tree->currentItem() == item && music->isPlaying() && time.elapsed() < 5000 ) {
                wait( 20 );
            }
            CHECK( time.elapsed() < 5000 );
            return tree->currentItem();
        };
        const int count = group->childCount();
        CHECK( count > 3 );

        CHECK( playEnd( group->child( 0 ) ) == group->child( 0 ) );
        CHECK( !music->isPlaying() );

        // The next one plays even if selected files do not.
        setOptions( false, true );
        CHECK( playEnd( group->child( 0 ) ) == group->child( 1 ) );
        CHECK( music->isPlaying() && music->position() < 1 );
        tree->setCurrentItem( group->child( 0 ) );
        CHECK( !music->isPlaying() );

        // What the filter hides is left out, and the end of the group is the end.
        group->child( 1 )->setHidden( true );
        CHECK( playEnd( group->child( 0 ) ) == group->child( 2 ) );
        group->child( 1 )->setHidden( false );
        CHECK( playEnd( group->child( count - 1 ) ) == group->child( count - 1 ) );
        CHECK( !music->isPlaying() );

        // Repeating a single one goes first.
        auto * repeat = music->findChild<QCheckBox *>();
        repeat->setChecked( true );
        tree->setCurrentItem( group->child( 0 ) );
        music->setPlaying( true );
        music->seek( music->length() - 0.3 );
        QElapsedTimer time;
        time.start();
        while ( music->position() > 5 && time.elapsed() < 5000 ) {
            wait( 20 );
        }
        CHECK( music->isPlaying() && music->position() < 5 && tree->currentItem() == group->child( 0 ) );
        repeat->setChecked( false );

        setOptions( true, false );
        tree->setCurrentItem( group->child( 1 ) );
        CHECK( music->isPlaying() );
    }

    void testSoundFont( MainWindow & window )
    {
        const QString standard = QDir::cleanPath( QString( FHEROES2_DIR ) + "/files/soundfonts/fheroes2.sf3" );
        QTreeWidgetItem * group = findItem( window.music()->tree(), "MIDI, The Succession Wars" );
        CHECK( group != nullptr );
        if ( group == nullptr ) {
            return;
        }
        window.music()->tree()->setCurrentItem( group->child( 0 ) );
        MediaView * music = window.music()->view();
        CHECK( music->isPlaying() );
        wait( 400 );
        CHECK( music->isPlaying() && music->position() > 0.3 );

        // Continues after a pause.
        music->setPlaying( false );
        const double paused = music->position();
        music->setPlaying( true );
        CHECK( music->isPlaying() && music->position() >= paused );

        // Seeks while it plays and while it does not, and ends soon after the last note.
        CHECK( music->length() > 30 && music->findChild<QSlider *>()->isEnabled() );
        music->seek( 20 );
        wait( 200 );
        CHECK( music->isPlaying() && music->position() > 20.1 && music->position() < 21 );
        music->setPlaying( false );
        music->seek( music->length() - 0.3 );
        music->setPlaying( true );
        QElapsedTimer time;
        time.start();
        while ( music->isPlaying() && time.elapsed() < 5000 ) {
            wait( 20 );
        }
        CHECK( time.elapsed() > 1000 && time.elapsed() < 2500 && music->position() == 0 );
        music->setPlaying( true );
        music->seek( 10 );

        // Another one is used at once, and the music goes on where it was.
        const QTemporaryDir dir( "test_app_soundfont_XXXXXX" );
        const QString other = QFileInfo( dir.path() ).absoluteFilePath() + QString::fromUtf8( "/P\xc5\x99\xc3\xadklad.sf3" );
        CHECK( QFile::copy( standard, other ) );
        editOptions( window, [&]( const OptionsDialog & dialog ) {
            CHECK( QDir::fromNativeSeparators( dialog.findChild<QLabel *>( "soundFontFound" )->text() ) == standard );
            CHECK( dialog.findChild<QRadioButton *>( "soundFontAutomatic" )->isChecked() );
            CHECK( !choosePath( dialog, "chooseSoundFont", QString( FHEROES2_DIR ) + "/files/soundfonts/README.txt" ) );
            CHECK( dialog.findChild<QRadioButton *>( "soundFontAutomatic" )->isChecked() );
            CHECK( choosePath( dialog, "chooseSoundFont", other ) );
            CHECK( dialog.findChild<QRadioButton *>( "soundFontChosen" )->isChecked() );
        } );
        CHECK( Options::load().soundFont == other );
        CHECK( music->isPlaying() && music->position() > 10 && music->position() < 15 );
        wait( 200 );
        CHECK( music->isPlaying() );

        // Other options leave the music alone.
        const double before = music->position();
        editOptions( window, []( const OptionsDialog & ) {} );
        CHECK( music->isPlaying() && music->position() >= before );

        editOptions( window, []( const OptionsDialog & dialog ) { dialog.findChild<QRadioButton *>( "soundFontAutomatic" )->setChecked( true ); } );
        CHECK( Options::load().soundFont.isEmpty() && music->isPlaying() );
        music->setPlaying( false );
    }

    // The titles change at once, without disturbing what plays.
    void testMidiTitles( MainWindow & window )
    {
        QTreeWidget * tree = window.music()->tree();
        QTreeWidgetItem * group = findItem( tree, "MIDI, The Succession Wars" );
        CHECK( group != nullptr );
        if ( group == nullptr ) {
            return;
        }
        const auto setTitles = [&window]( const Options::Version version ) {
            editOptions( window, [version]( const OptionsDialog & dialog ) {
                dialog.findChild<QComboBox *>( "midiTitles" )->setCurrentIndex( static_cast<int>( version ) );
            } );
        };
        const auto findCastle = [group]() {
            for ( int i = 0; i < group->childCount(); ++i ) {
                if ( group->child( i )->toolTip( 0 ).compare( "MIDI0008.XMI", Qt::CaseInsensitive ) == 0 ) {
                    return group->child( i );
                }
            }
            return group->child( 0 );
        };
        // The default follows fheroes2, which the settings of this test have.
        QTreeWidgetItem * castle = findCastle();
        CHECK( Options::load().midiTitles == Options::Version::Automatic && castle->text( 0 ) == "Wizard Castle" );
        tree->setCurrentItem( castle );
        MediaView * music = window.music()->view();
        music->setPlaying( true );
        music->seek( 10 );
        setTitles( Options::Version::Original );
        CHECK( castle->text( 0 ) == "Knight Castle" && tree->currentItem() == castle );
        CHECK( music->isPlaying() && music->position() >= 10 );
        const QList<QLabel *> labels = music->findChildren<QLabel *>();
        CHECK( std::any_of( labels.begin(), labels.end(), []( const QLabel * label ) { return label->text() == "Knight Castle"; } ) );
        capture( window, "midi_titles" );

        // A selected group and the filter follow too.
        auto * filter = window.music()->findChild<QLineEdit *>();
        tree->setCurrentItem( group );
        filter->setText( "knight" );
        const QAbstractItemModel * gallery = window.music()->findChild<Gallery *>()->model();
        CHECK( !castle->isHidden() && gallery->rowCount() == 1 && gallery->index( 0, 0 ).data().toString() == "Knight Castle" );
        setTitles( Options::Version::Corrected );
        CHECK( castle->text( 0 ) == "Wizard Castle" && castle->isHidden() );
        CHECK( gallery->rowCount() == 1 && gallery->index( 0, 0 ).data().toString() == "Knight Castle" );
        filter->clear();
        setTitles( Options::Version::Automatic );
        CHECK( castle->text( 0 ) == "Wizard Castle" );
    }

    // A changed volume does not start sounds again.
    void testVolume( MainWindow & window )
    {
        CHECK( volumeFactor( 0 ) == 0 && volumeFactor( 100 ) == 1 && volumeFactor( 50 ) > 0.2 && volumeFactor( 50 ) < 0.3 );
        const auto setVolumes = [&window]( const int sound, const int music ) {
            editOptions( window, [=]( const OptionsDialog & dialog ) {
                dialog.findChild<QSlider *>( "soundVolume" )->setValue( sound / 5 );
                dialog.findChild<QSlider *>( "musicVolume" )->setValue( music / 5 );
            } );
        };
        MediaView * view = window.sounds()->view();
        view->setPlaying( true );
        const double before = view->position();
        setVolumes( 40, 65 );
        CHECK( Options::load().soundVolume == 40 && Options::load().musicVolume == 65 );
        CHECK( view->position() >= before );
        setVolumes( 100, 100 );
    }

    void testFileNames()
    {
        CHECK( toFileName( "Phoenix: attack" ) == "Phoenix - attack" );
        CHECK( toFileName( "Sorceress Castle / Warlock Castle" ) == "Sorceress Castle - Warlock Castle" );
        CHECK( toFileName( "  \"Who\"\tare you?..." ) == "'Who' are you" );
        CHECK( toFileName( "" ) == "_" && toFileName( "..." ) == "_" && toFileName( "nul" ) == "_nul" && toFileName( "COM1.x" ) == "_COM1.x" && toFileName( "Command" ) == "Command" );
        CHECK( toFileName( QString( 200, 'x' ) ).size() == 60 );

        // Equal names next to each other get a number, also if they only become equal by the changes.
        QTreeWidget tree;
        auto * group = new QTreeWidgetItem( &tree, { "A/B" } );
        auto * first = new QTreeWidgetItem( group, { "x" } );
        auto * second = new QTreeWidgetItem( group, { "X" } );
        auto * other = new QTreeWidgetItem( &tree, { "A|B" } );
        auto * named = new QTreeWidgetItem( other, { "x" } );
        named->setData( 0, exportNameRole, "y" );
        CHECK( exportPath( first ) == QStringList( { "A-B", "x" } ) && exportPath( second ) == QStringList( { "A-B", "X (2)" } ) );
        CHECK( exportPath( named ) == QStringList( { "A-B (2)", "y" } ) );
    }

    // The names and layouts that the options offer, in all tabs.
    void testExportOptions( MainWindow & window )
    {
        const auto setExport = [&window]( const ExportNaming naming, const bool sheets, const h2::CellSize cells ) {
            editOptions( window, [=]( const OptionsDialog & dialog ) {
                dialog.findChild<QComboBox *>( "naming" )->setCurrentIndex( static_cast<int>( naming ) );
                dialog.findChild<QComboBox *>( "sheets" )->setCurrentIndex( sheets ? 1 : 0 );
                dialog.findChild<QComboBox *>( "cells" )->setCurrentIndex( static_cast<int>( cells ) );
            } );
        };
        auto * tabs = window.findChild<QTabWidget *>();
        const auto show = [&]( Browser * browser, const QString & text ) {
            tabs->setCurrentWidget( browser );
            QTreeWidgetItem * item = findItem( browser->tree(), text );
            CHECK( item != nullptr );
            browser->tree()->setCurrentItem( item );
            return item;
        };
        const auto parse = []( const QString & file ) {
            QFile json( file );
            CHECK( json.open( QIODevice::ReadOnly ) );
            return QJsonDocument::fromJson( json.readAll() ).object();
        };
        const QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();

        setExport( ExportNaming::TreePath, false, h2::CellSize::SameSize );
        show( window.units(), "Archer" );
        exportTo( window.units(), path );
        const QString archer = path + "/Units - Knight - Archer/Units - Knight - Archer";
        const QJsonObject unit = parse( archer + ".json" );
        CHECK( unit["id"].toString() == "archer" && unit["sheet"].toString() == "Units - Knight - Archer.png" );
        CHECK( QFile::exists( path + "/Units - Knight - Archer/" + unit["sounds"].toObject()["attack"].toString() ) && QFile::exists( archer + " - attack.wav" ) );
        // A program that only knows the size of the cells finds all frames.
        const QImage sheet( archer + ".png" );
        const QJsonArray cell = unit["cell"].toArray();
        const QSize size( cell.at( 0 ).toInt(), cell.at( 1 ).toInt() );
        const QJsonArray frames = unit["frames"].toArray();
        CHECK( size.width() > 50 && size.width() < 100 && sheet.width() == unit["columns"].toInt() * size.width() && sheet.height() % size.height() == 0 );
        CHECK( frames.at( 9 ).toObject()["offset"] == frames.at( 30 ).toObject()["offset"] );

        show( window.spells(), "Chain Lightning" );
        exportTo( window.spells(), path );
        const QString spell = path + "/Spells - Level 4 - Chain Lightning/";
        CHECK( QFile::exists( spell + "Spells - Level 4 - Chain Lightning - icon.png" ) );
        CHECK( QFile::exists( spell + parse( spell + "Spells - Level 4 - Chain Lightning.json" )["pictures"].toArray().at( 0 ).toObject()["files"].toArray().at( 0 ).toString() ) );

        show( window.sounds(), "Phoenix: attack" );
        exportTo( window.sounds(), path );
        CHECK( QFile::exists( path + "/Sounds - Units - Phoenix - attack.wav" ) );

        // Not every map is in the same group of the demo.
        const QTreeWidgetItem * map = show( window.maps(), "Broken Alliance" );
        exportTo( window.maps(), path );
        const QString mapName = "Maps - " + toFileName( map->parent()->text( 0 ) ) + " - Broken Alliance";
        checkMapExport( path + "/" + mapName, mapName );

        // Files of the tree have a title and a name, and only the title is used.
        const QTreeWidgetItem * goblin = show( window.sprites(), "GOBLIN.ICN" );
        exportTo( window.sprites(), path );
        const QString goblins = "Sprites - Units - Barbarian - Goblin";
        CHECK( goblin->text( 0 ) == "Goblin (GOBLIN.ICN)" );
        CHECK( QFile::exists( path + "/" + goblins + "/" + goblins + " - Frame 001.png" ) );

        setExport( ExportNaming::TreeFolders, true, h2::CellSize::SameHeight );
        exportTo( window.sprites(), path );
        const QJsonObject sprites = parse( path + "/Sprites/Units/Barbarian/Goblin/Goblin.json" );
        CHECK( sprites["source"].toString() == "GOBLIN.ICN" && sprites["frames"].toArray().size() == goblin->childCount() );
        const QImage rows( path + "/Sprites/Units/Barbarian/Goblin/" + sprites["sheet"].toString() );
        CHECK( !rows.isNull() && rows.height() % sprites["rowHeight"].toInt( 1000 ) == 0 );
        show( window.units(), "Knight" );
        exportTo( window.units(), path );
        CHECK( QDir( path + "/Units/Knight" ).entryList( QDir::Dirs | QDir::NoDotAndDotDot ).size() == 11 );
        CHECK( QFile::exists( path + "/Units/Knight/Master Swordsman/Master Swordsman.png" ) );

        // Sheets with short names. Parts of a file do not replace the whole one.
        setExport( ExportNaming::Source, true, h2::CellSize::Original );
        show( window.tiles(), "GROUND32.TIL" );
        exportTo( window.tiles(), path );
        show( window.tiles(), "Lava" );
        exportTo( window.tiles(), path );
        CHECK( parse( path + "/GROUND32/GROUND32.json" )["frames"].toArray().size() == 432 );
        const QJsonObject lava = parse( path + "/GROUND32/GROUND32-208.json" );
        CHECK( lava["firstFrame"].toInt() == 208 && lava["frames"].toArray().size() == 54 && QFile::exists( path + "/GROUND32/" + lava["sheet"].toString() ) );
        setExport( ExportNaming::Source, false, h2::CellSize::Original );
    }

    void testMedia( MainWindow & window )
    {
        auto * tabs = window.findChild<QTabWidget *>();
        QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();

        tabs->setCurrentWidget( window.sounds() );
        select( window, window.sounds(), "Spells", "sounds" );
        select( window, window.sounds(), "Phoenix: attack", "sound" );
        const MediaView * sound = window.sounds()->view();
        CHECK( sound->isPlaying() );
        wait( 300 );
        CHECK( sound->position() > 0.2 && sound->position() < sound->length() );
        exportTo( window.sounds(), path );
        CHECK( QFile::exists( path + "/sound-phoeattk.wav" ) );
        testVolume( window );

        // Changing the tab ends the noise.
        tabs->setCurrentWidget( window.music() );
        CHECK( !sound->isPlaying() );
        capture( window, "music" );
        if ( QTreeWidgetItem * recorded = findItem( window.music()->tree(), "Recorded music" ) ) {
            window.music()->tree()->setCurrentItem( recorded->child( 0 ) );
            MediaView * music = window.music()->view();
            CHECK( music->isPlaying() && music->length() > 10 );
            music->seek( 5 );
            wait( 200 );
            CHECK( music->isPlaying() && music->position() > 5.1 && music->position() < 6 );
            music->setPlaying( false );
            const double paused = music->position();
            wait( 50 );
            CHECK( music->position() == paused );
            capture( window, "track" );
            testPlaylist( window, recorded );
        }
        testSoundFont( window );
        testMidiTitles( window );

        tabs->setCurrentWidget( window.videos() );
        capture( window, "videos" );
        CHECK( window.videos()->tree()->topLevelItemCount() > 0 );
        QTreeWidgetItem * group = window.videos()->tree()->topLevelItem( 0 );
        window.videos()->tree()->setCurrentItem( group->child( 0 ) );
        MediaView * video = window.videos()->view();
        CHECK( video->isPlaying() );
        video->seek( video->length() / 2 );
        wait( 300 );
        CHECK( video->position() > video->length() / 2 );
        capture( window, "video" );
        // It stops at the end.
        video->setPlaying( true ); // a short one may have ended already
        video->seek( video->length() - 0.1 );
        wait( 300 );
        CHECK( !video->isPlaying() && video->position() == video->length() );
        exportTo( window.videos(), path );
        CHECK( !QDir( path ).entryList( { "video-*.avi" } ).isEmpty() );
    }

    void testUnits( MainWindow & window )
    {
        UnitBrowser * browser = window.units();
        window.findChild<QTabWidget *>()->setCurrentWidget( browser );
        CHECK( browser->tree()->topLevelItemCount() == 7 );
        select( window, browser, "Knight", "units_race" );
        CHECK( browser->findChild<Gallery *>()->model()->rowCount() == 11 );

        // The chosen animation stays, and comes back after a unit that does not have it.
        const auto animationOf = [&]( const QString & unit ) {
            select( window, browser, unit, "unit_animation" );
            return browser->findChild<QListWidget *>()->currentItem()->text().trimmed();
        };
        CHECK( animationOf( "Archer" ) == "Stand" );
        selectAnimation( browser, "Shoot" );
        CHECK( animationOf( "Ranger" ) == "Shoot" );
        CHECK( animationOf( "Pikeman" ) == "Stand" );
        CHECK( animationOf( "Swordsman" ) == "Stand" );
        CHECK( animationOf( "Archer" ) == "Shoot" );
        selectAnimation( browser, "Attack" );
        CHECK( animationOf( "Pikeman" ) == "Attack" );

        select( window, browser, "Phoenix", "unit_phoenix" );
        selectAnimation( browser, "Two-tile attack" );
        capture( window, "unit_phoenix_attack" );

        // The standing unit is in the middle.
        selectAnimation( browser, "Stand" );
        const ImageView * image = browser->findChild<UnitView *>()->imageView();
        const QPointF center = image->items().front()->sceneBoundingRect().center();
        CHECK( ( image->mapFromScene( center ) - image->viewport()->rect().center() ).manhattanLength() < 12 );
        selectAnimation( browser, "Two-tile attack" );

        // Playing moves on by itself.
        QWidget * view = browser->findChild<UnitView *>();
        QSlider * position = nullptr;
        for ( QSlider * slider : view->findChildren<QSlider *>() ) {
            position = slider;
        }
        CHECK( position != nullptr && position->maximum() == 5 );
        QElapsedTimer time;
        time.start();
        while ( position->value() == 0 && time.elapsed() < 3000 ) {
            QApplication::processEvents( QEventLoop::WaitForMoreEvents, 50 );
        }
        CHECK( position->value() > 0 );

        select( window, browser, "Swordsman", "unit_swordsman" );
        CHECK( position->maximum() >= 0 );
        selectAnimation( browser, "Move" );
        CHECK( position->maximum() == 6 );
        setSprites( window, Options::Version::Corrected );
        CHECK( browser->view()->variant() == h2::Variant::Fheroes2 );
        CHECK( position->maximum() == 7 ); // still the same animation, which has one more frame now
        capture( window, "unit_swordsman_corrected" );

        QTemporaryDir dir( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( dir.path() ).absoluteFilePath();
        exportTo( browser, path );
        QFile json( path + "/swordsman-fheroes2/swordsman.json" );
        CHECK( json.open( QIODevice::ReadOnly ) );
        const QJsonObject unit = QJsonDocument::fromJson( json.readAll() ).object();
        CHECK( unit["name"].toString() == "Swordsman" );
        CHECK( unit["source"].toObject()["variant"].toString() == "fheroes2" );
        CHECK( unit["frames"].toArray().size() == 46 );
        CHECK( unit["animations"].toObject()["move"].toObject()["frames"].toArray().size() == 8 );
        CHECK( unit["animations"].toObject()["move"].toObject()["shiftX"].toArray().size() == 8 );
        CHECK( QFile::exists( path + "/swordsman-fheroes2/" + unit["sounds"].toObject()["attack"].toString() ) );

        // The picture on the sheet is the one from the game.
        const QImage sheet( path + "/swordsman-fheroes2/" + unit["sheet"].toString() );
        const QJsonArray rect = unit["frames"].toArray()[1].toObject()["rect"].toArray();
        const QImage onSheet = sheet.copy( rect[0].toInt(), rect[1].toInt(), rect[2].toInt(), rect[3].toInt() );
        ImageStore store( qEnvironmentVariable( "HOMM2_DIR" ) );
        CHECK( onSheet.convertToFormat( QImage::Format_RGBA8888 ) == store.load( "SWORDSMN.ICN" )->at( 1 ).image );

        // A whole race, this time original again.
        setSprites( window, Options::Version::Original );
        select( window, browser, "Sorceress", "units_sorceress" );
        exportTo( browser, path );
        CHECK( QDir( path ).entryList( QDir::Dirs | QDir::NoDotAndDotDot ).size() == 1 + 9 );
        CHECK( QFile::exists( path + "/phoenix/phoenix.json" ) );

        // The same for the older tabs.
        window.findChild<QTabWidget *>()->setCurrentWidget( window.sprites() );
        window.sprites()->tree()->setCurrentItem( findItem( window.sprites()->tree(), "PHOENIX.ICN" ) );
        exportTo( window.sprites(), path );
        CHECK( QFile::exists( path + "/PHOENIX/001.png" ) );

        // A single frame, in another folder.
        QTreeWidgetItem * file = window.sprites()->tree()->currentItem();
        CHECK( file->childCount() > 1 );
        window.sprites()->tree()->setCurrentItem( file->child( 1 ) );
        CHECK( QDir( path ).mkdir( "frames" ) );
        exportTo( window.sprites(), path + "/frames/one.png" );
        CHECK( QFile::exists( path + "/frames/one.png" ) );

        // A folder that is gone is not suggested.
        CHECK( QDir( path + "/frames" ).removeRecursively() );
        CHECK( lastExportFolder().isEmpty() );
    }
}

int main( int argc, char ** argv )
{
    QApplication::setAttribute( Qt::AA_DontUseNativeDialogs );
    QApplication app( argc, argv );
    HideWindows hideWindows;
    app.installEventFilter( &hideWindows );
    QDir().mkpath( "test_app_images" );

    // Keep away from the settings of the user.
    QTemporaryDir settings( "test_app_settings_XXXXXX" );
    QApplication::setOrganizationName( "test" );
    QSettings::setDefaultFormat( QSettings::IniFormat );
    QSettings::setPath( QSettings::IniFormat, QSettings::UserScope, QFileInfo( settings.path() ).absoluteFilePath() );

    testOptionsSettings();
    testFileNames();
    testLayout();
    // The tests must not depend on what is installed.
    QSettings().setValue( "fheroes2Folder", FHEROES2_DIR );
    QSettings().setValue( "units/sprites", "original" );
    MainWindow window( settings.path() + "/cache.sqlite" );
    window.setAttribute( Qt::WA_DontShowOnScreen );
    window.show();
    capture( window, "start" );
    QApplication::setApplicationVersion( "9.8.7" );
    testAbout( window );
    testSound();
    testPartialPainting();
    testFitting();
    testLog();
    testProblemLog();
    testCache();

    const QString dir = qEnvironmentVariable( "HOMM2_DIR" );
    if ( dir.isEmpty() ) {
        std::cout << "HOMM2_DIR is not set, only the start page was tested\n";
        return failures == 0 ? 77 : 1;
    }

    testOpening( window, dir );
    testTimings( window );

    // Shows how long everything below takes.
    QFile::remove( "test_app.log" );
    QLoggingCategory::setFilterRules( "timing.debug=true" );
    const LogFile log( "test_app.log" );
    testUnits( window );
    const bool demo = isDemo( dir.toStdString() );
    testAssets( window, demo );
    testOptions( window, dir );
    testFheroes2Folder( window );
    testMaps( window, dir, demo );
    testMedia( window );
    testExportOptions( window );
    window.findChild<QTabWidget *>()->setCurrentWidget( window.sprites() );
    select( window, window.sprites(), "Units", "group" );
    select( window, window.sprites(), "Sorceress", "race" );

    if ( QTreeWidgetItem * phoenix = select( window, window.sprites(), "PHOENIX.ICN", "file" ) ) {
        CHECK( phoenix->childCount() == 48 );

        // Thumbnails have a sensible size and do not overlap.
        auto * gallery = window.sprites()->findChild<Gallery *>();
        CHECK( gallery->model()->rowCount() == 48 );
        const QRect first = gallery->visualRect( gallery->model()->index( 0, 0 ) );
        const QRect second = gallery->visualRect( gallery->model()->index( 1, 0 ) );
        CHECK( first.width() >= 64 && first.height() >= 64 );
        CHECK( !first.intersects( second ) );

        // Zooming scales the cards, and the slider keeps the gallery and the single image apart.
        auto * slider = window.sprites()->findChild<QSlider *>( QString(), Qt::FindChildrenRecursively );
        slider->setValue( slider->value() * 2 );
        CHECK( gallery->zoom() == 200 );
        CHECK( gallery->visualRect( gallery->model()->index( 0, 0 ) ).width() == 2 * first.width() );
        capture( window, "file_zoomed" );
        slider->setValue( slider->value() / 2 );
        CHECK( gallery->zoom() == 100 );

        window.sprites()->tree()->setCurrentItem( phoenix->child( 1 ) );
        capture( window, "frame" );
    }

    // A file with a single image shows it directly, like the image itself.
    if ( QTreeWidgetItem * heroes = select( window, window.sprites(), "HEROES.ICN", "file_single" ) ) {
        CHECK( heroes->childCount() == 1 );
        auto * gallery = window.sprites()->findChild<Gallery *>();
        auto * view = window.sprites()->findChild<ImageView *>();
        CHECK( view->isVisible() && !gallery->isVisible() );
        const QImage direct = view->grab().toImage();
        window.sprites()->tree()->setCurrentItem( heroes->child( 0 ) );
        QApplication::processEvents();
        CHECK( view->grab().toImage() == direct );
        auto * fit = window.sprites()->findChild<QToolButton *>( "fit" );
        fit->click();
        capture( window, "file_single_fit" );
        CHECK( view->isFitting() );
        fit->click();
        view->setZoom( 2 );
        window.sprites()->tree()->setCurrentItem( findItem( window.sprites()->tree(), "PHOENIX.ICN" ) );
        CHECK( gallery->isVisible() && !view->isVisible() );
    }

    auto * filter = window.sprites()->findChild<QLineEdit *>();
    filter->setText( "phoenix" );
    CHECK( !findItem( window.sprites()->tree(), "PHOENIX.ICN" )->isHidden() );
    CHECK( findItem( window.sprites()->tree(), "UNICORN.ICN" )->isHidden() );
    filter->clear();
    CHECK( !findItem( window.sprites()->tree(), "UNICORN.ICN" )->isHidden() );

    window.findChild<QTabWidget *>()->setCurrentWidget( window.tiles() );
    if ( QTreeWidgetItem * terrain = select( window, window.tiles(), "GROUND32.TIL", "tiles" ) ) {
        // One for each kind of terrain.
        CHECK( terrain->childCount() == 9 );
        CHECK( window.tiles()->findChild<Gallery *>()->model()->rowCount() == 9 );
        select( window, window.tiles(), "Lava", "tiles_lava" );
        CHECK( window.tiles()->findChild<Gallery *>()->model()->rowCount() == 54 );
        QTemporaryDir target( "test_app_export_XXXXXX" );
        const QString path = QFileInfo( target.path() ).absoluteFilePath();
        exportTo( window.tiles(), path );
        CHECK( QDir( path + "/GROUND32" ).entryList( QDir::Files ).size() == 54 && QFile::exists( path + "/GROUND32/208.png" ) );
        window.tiles()->findChild<QLineEdit *>()->setText( "lava" );
        CHECK( !terrain->isHidden() && terrain->child( 0 )->isHidden() && !findItem( window.tiles()->tree(), "Lava" )->isHidden() );
        window.tiles()->findChild<QLineEdit *>()->clear();
    }

    testCachedGalleries( window, dir );
    testContextMenus( window );

    // Opening the folder again replaces everything the browsers refer to.
    CHECK( window.openGameFolder( dir ) );
    capture( window, "reopened" );
    testClosingWhileOpening( window, dir );

    return failures == 0 ? 0 : 1;
}
