#include "export_dialog.h"

#include <exception>

#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QMessageBox>
#include <QObject>
#include <QProgressDialog>
#include <QSettings>

namespace
{
    constexpr const char * folderKey = "exportFolder";
}

QString lastExportFolder()
{
    const QString dir = QSettings().value( folderKey ).toString();
    return !dir.isEmpty() && QDir( dir ).exists() ? dir : QString{};
}

void setLastExportFolder( const QString & dir )
{
    QSettings().setValue( folderKey, dir );
}

void exportToFolder( QWidget * parent, const QString & title, const size_t itemCount,
                     const std::function<void( size_t, const std::filesystem::path & )> & exportItem )
{
    const QString dir = QFileDialog::getExistingDirectory( parent, title, lastExportFolder() );
    if ( dir.isEmpty() ) {
        return;
    }
    setLastExportFolder( dir );
    const std::filesystem::path path = QFileInfo( dir ).filesystemFilePath();

    QProgressDialog progress( QObject::tr( "Exporting…" ), QObject::tr( "Cancel" ), 0, static_cast<int>( itemCount ), parent );
    progress.setWindowModality( Qt::WindowModal );

    QStringList errors;
    for ( size_t i = 0; i < itemCount && !progress.wasCanceled(); ++i ) {
        try {
            exportItem( i, path );
        }
        catch ( const std::exception & error ) {
            errors << QString::fromStdString( error.what() );
        }
        progress.setValue( static_cast<int>( i ) + 1 );
    }
    if ( !errors.isEmpty() ) {
        QMessageBox::warning( parent, QObject::tr( "Some items were not exported" ), errors.mid( 0, 10 ).join( '\n' ) );
    }
}
