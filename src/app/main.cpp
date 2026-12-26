#include <QApplication>
#include <QDir>
#include <QIcon>
#include <QSettings>

#include "main_window.h"

// The game folder can be given as an argument or in HOMM2_DIR. Otherwise the last one used is opened.
int main( int argc, char ** argv )
{
    QApplication app( argc, argv );
    QApplication::setOrganizationName( "galfar.github.io" );
    QApplication::setApplicationName( "HoMaM2 Explorer" );
#ifdef Q_OS_WIN
    // A file in %APPDATA% instead of the registry.
    QSettings::setDefaultFormat( QSettings::IniFormat );
#endif
    QApplication::setWindowIcon( QIcon( ":/icon.png" ) );
    // Wayland takes the icon from the desktop file with this name.
    QApplication::setDesktopFileName( "homam2-explorer" );

    QString dir = app.arguments().value( 1 );
    if ( dir.isEmpty() ) {
        dir = qEnvironmentVariable( "HOMM2_DIR" );
    }
    if ( dir.isEmpty() ) {
        dir = QSettings().value( "gameFolder" ).toString();
        // The remembered folder may be gone, for example on a disconnected drive.
        if ( !QDir( dir ).exists() ) {
            dir.clear();
        }
    }

    MainWindow window;
    window.show();
    if ( !dir.isEmpty() ) {
        window.openGameFolder( dir );
    }
    return QApplication::exec();
}
