#include <QApplication>
#include <QCommandLineParser>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QIcon>
#include <QSettings>
#include <QSysInfo>

#include "file_cache.h"
#include "log_file.h"
#include "main_window.h"
#include "timing.h"

namespace
{
    void logStart()
    {
        qInfo().noquote() << "Started" << QApplication::applicationName() << QApplication::applicationVersion() << "from"
                          << QDir::toNativeSeparators( QApplication::applicationFilePath() );
        qInfo().noquote() << "Qt" << qVersion() << "(built with " QT_VERSION_STR "), platform" << QApplication::platformName() + ", system"
                          << QSysInfo::prettyProductName() + "," << QSysInfo::currentCpuArchitecture();
        qInfo().noquote() << "Settings in" << QDir::toNativeSeparators( QSettings().fileName() ) + ", cache in"
                          << QDir::toNativeSeparators( FileCache::defaultPath() );
    }

    // The game folder to open at the start, empty if there is none.
    QString findGameFolder( const QString & argument )
    {
        if ( !argument.isEmpty() ) {
            qInfo().noquote() << "Game folder from the command line:" << QDir::toNativeSeparators( argument );
            return argument;
        }
        if ( const QString dir = qEnvironmentVariable( "HOMM2_DIR" ); !dir.isEmpty() ) {
            qInfo().noquote() << "Game folder from HOMM2_DIR:" << QDir::toNativeSeparators( dir );
            return dir;
        }
        const QString dir = QSettings().value( "gameFolder" ).toString();
        if ( dir.isEmpty() ) {
            qInfo() << "No game folder in the settings";
            return {};
        }
        // The remembered folder may be gone, for example on a disconnected drive.
        if ( !QDir( dir ).exists() ) {
            qWarning().noquote() << "Game folder from the settings does not exist:" << QDir::toNativeSeparators( dir );
            return {};
        }
        qInfo().noquote() << "Game folder from the settings:" << QDir::toNativeSeparators( dir );
        return dir;
    }
}

int main( int argc, char ** argv )
{
    QApplication app( argc, argv );
    QApplication::setOrganizationName( "galfar.github.io" );
    QApplication::setApplicationName( "HoMaM2 Explorer" );
    QApplication::setApplicationVersion( H2_VERSION );
#ifdef Q_OS_WIN
    // A file in %APPDATA% instead of the registry.
    QSettings::setDefaultFormat( QSettings::IniFormat );
#endif
    QApplication::setWindowIcon( QIcon( ":/icon.png" ) );
    // Wayland takes the icon from the desktop file with this name.
    QApplication::setDesktopFileName( "homam2-explorer" );

    QCommandLineParser arguments;
    arguments.addHelpOption();
    arguments.addVersionOption();
    arguments.addPositionalArgument( "folder", "The game folder. Without it, HOMM2_DIR or the last one used is opened.", "[folder]" );
    const QCommandLineOption timings( "timings", "Write detailed timings to the log file." );
    arguments.addOption( timings );
    arguments.process( app );
    if ( arguments.isSet( timings ) ) {
        QLoggingCategory::setFilterRules( QString( timingLog().categoryName() ) + ".debug=true" );
    }

    const LogFile log( LogFile::defaultPath() );
    QElapsedTimer time;
    time.start();
    logStart();
    const QString dir = findGameFolder( arguments.positionalArguments().value( 0 ) );

    MainWindow window( FileCache::defaultPath() );
    if ( !dir.isEmpty() ) {
        // Not right now, because closing the window can only end the opening when the program runs already.
        window.openGameFolderLater( dir );
    }
    window.show();
    logWhenPainted( &window, "Start", time );
    const int result = QApplication::exec();
    qInfo() << "Closed after" << time.elapsed() / 1000 << "seconds, exit code" << result;
    return result;
}
