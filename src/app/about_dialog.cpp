#include "about_dialog.h"

#include <QApplication>
#include <QIcon>
#include <QMessageBox>
#include <QObject>
#include <QPixmap>

#include "build_date.h"
#include "h2core/engine.h"

void showAbout( QWidget * parent )
{
    const auto link = []( const QString & url, const QString & text ) { return QString( "<a href=\"%1\">%2</a>" ).arg( url, text ); };
    const auto row = []( const QString & name, const QString & value ) {
        return QString( "<tr><td style=\"padding-right: 16px\">%1</td><td>%2</td></tr>" ).arg( name, value );
    };

    QMessageBox box( parent );
    box.setWindowTitle( QObject::tr( "About HoMaM2 Explorer" ) );
    box.setIconPixmap( QApplication::windowIcon().pixmap( 64 ) );
    box.setTextFormat( Qt::RichText );
    // Links open in the browser.
    box.setTextInteractionFlags( Qt::TextBrowserInteraction );
    box.setText( QObject::tr( "<h3>HoMaM2 Explorer</h3>A tool for exploring the data of Heroes of Might and Magic II." ) );
    const QString unofficial = QObject::tr( "This is an unofficial fan project, not affiliated with or endorsed by Ubisoft or the fheroes2 project. "
                                            "Heroes of Might and Magic is a trademark of Ubisoft Entertainment." );
    box.setInformativeText(
        "<table>" + row( QObject::tr( "Version" ), QObject::tr( "%1 (built on %2)" ).arg( QApplication::applicationVersion(), H2_BUILD_DATE ) )
        + row( QObject::tr( "Built with" ), link( "https://github.com/ihhub/fheroes2", "fheroes2" ) + ' ' + QString::fromStdString( h2::engineVersion() ) )
        + row( QObject::tr( "Libraries" ), link( "https://www.qt.io", "Qt" ) + ' ' + qVersion() + ", " + link( "https://www.libsdl.org", "SDL" ) )
        + row( QObject::tr( "Author" ), "Marek Mauder" )
        + row( QObject::tr( "Website" ), link( "https://github.com/galfar/homam2-explorer", "github.com/galfar/homam2-explorer" ) )
        + row( QObject::tr( "License" ), link( "https://www.gnu.org/licenses/gpl-3.0.html", QObject::tr( "GNU General Public License, version 3" ) ) ) + "</table><p>" + unofficial + "</p>" );
    box.setStandardButtons( QMessageBox::Close );
    box.exec();
}
