#include <QApplication>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QIcon>
#include <QSettings>
#include <QSysInfo>

#include "log_file.h"
#include "main_window.h"

namespace
{
    void logStart()
    {
        qInfo().noquote() << "Started" << QApplication::applicationName() << QApplication::applicationVersion() << "from"
                          << QDir::toNativeSeparators( QApplication::applicationFilePath() );
        qInfo().noquote() << "Qt" << qVersion() << "(built with " QT_VERSION_STR "), platform" << QApplication::platformName() + ", system"
                          << QSysInfo::prettyProductName() + "," << QSysInfo::currentCpuArchitecture();
        qInfo().noquote() << "Settings in" << QDir::toNativeSeparators( QSettings().fileName() );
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

// The game folder can be given as an argument or in HOMM2_DIR. Otherwise the last one used is opened.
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

    const LogFile log( LogFile::defaultPath() );
    QElapsedTimer time;
    time.start();
    logStart();
    const QString dir = findGameFolder( app.arguments().value( 1 ) );

    MainWindow window;
    window.show();
    if ( !dir.isEmpty() ) {
        window.openGameFolder( dir );
    }
    const int result = QApplication::exec();
    qInfo() << "Closed after" << time.elapsed() / 1000 << "seconds, exit code" << result;
    return result;
}
